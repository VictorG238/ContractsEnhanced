#include "../../src/common/capture_format.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
    if (!condition) {
        std::printf("FAILED: %s\n", what);
        ++g_failures;
    }
}

void CheckEqual(const std::string& actual, const char* expected, const char* what) {
    if (actual != expected) {
        std::printf("FAILED: %s: got \"%s\", expected \"%s\"\n", what, actual.c_str(), expected);
        ++g_failures;
    }
}

uint32_t FloatBits(float value) {
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof bits);
    return bits;
}

}  // namespace

int main() {
    using K = capture::StateInfo::Kind;
    CheckEqual(capture::FormatValue(K::Blend, 5), "SRCALPHA", "blend factor");
    CheckEqual(capture::FormatValue(K::Cmp, 8), "ALWAYS", "comparison");
    CheckEqual(capture::FormatValue(K::Op, 22), "BUMPENVMAP", "texture op");
    CheckEqual(capture::FormatValue(K::Arg, 0x12), "TEXTURE|COMPLEMENT", "texture argument");
    CheckEqual(capture::FormatValue(K::Arg, 0x21), "CURRENT|ALPHAREPLICATE", "replicated argument");
    CheckEqual(capture::FormatValue(K::Float, FloatBits(1.5f)), "1.5", "float state");
    CheckEqual(capture::FormatValue(K::TexCoord, 0x30001), "1|CAMERAREFLECTION", "texture coordinate generation");
    CheckEqual(capture::FormatValue(K::Blend, 99), "99", "unknown enum value");
    CheckEqual(capture::FormatValue(K::Hex, 0xff00ff00u), "0xff00ff00", "hex state");

    CheckEqual(capture::FormatName(0x31545844), "DXT1", "FourCC format");
    CheckEqual(capture::FormatName(60), "V8U8", "bump format");
    CheckEqual(capture::FormatName(75), "D24S8", "depth format");
    CheckEqual(capture::FvfName(0x144), "XYZRHW|DIFFUSE|TEX1", "pre-transformed FVF");
    CheckEqual(capture::FvfName(0x252), "XYZ|NORMAL|DIFFUSE|TEX2", "lit FVF");
    CheckEqual(std::to_string(capture::DiffuseOffset(0x152)), "24", "diffuse after position and normal");
    CheckEqual(std::to_string(capture::DiffuseOffset(0x144)), "16", "diffuse after a pre-transformed position");
    CheckEqual(std::to_string(capture::DiffuseOffset(0x112)), "-1", "no diffuse");
    CheckEqual(capture::PrimitiveName(5), "TRISTRIP", "primitive type");

    // Only changed, readable states are listed, unless `all` is set.
    const capture::StateInfo states[] = {{19, "SRCBLEND", K::Blend}, {20, "DESTBLEND", K::Blend},
                                         {27, "ALPHABLENDENABLE", K::Bool}};
    const uint32_t before[] = {2, 1, 0}, after[] = {5, 1, 1};
    const bool known[] = {true, true, false};
    std::string line;
    capture::AppendChanges(line, states, 3, before, after, known, false);
    CheckEqual(line, " SRCBLEND=SRCALPHA", "changed states");
    line.clear();
    capture::AppendChanges(line, states, 3, before, after, known, true);
    CheckEqual(line, " SRCBLEND=SRCALPHA DESTBLEND=ZERO", "all readable states");
    Check(capture::kRenderStateCount <= capture::kMaxStates && capture::kStageStateCount <= capture::kMaxStates,
          "state tables fit the buffers");

    // DXT1 block: colour 0 pure red, colour 1 pure blue, indices 0,1,2,3 on the first row and 0 elsewhere.
    const uint8_t dxt1[8] = {0x00, 0xf8, 0x1f, 0x00, 0xe4, 0x00, 0x00, 0x00};
    std::vector<uint8_t> rgba;
    Check(capture::DecodeToRgba(0x31545844, dxt1, 8, 4, 4, rgba), "DXT1 decodes");
    const uint8_t expected[4][4] = {{255, 0, 0, 255}, {0, 0, 255, 255}, {170, 0, 85, 255}, {85, 0, 170, 255}};
    Check(rgba.size() == 64 && std::memcmp(rgba.data(), expected, 16) == 0, "DXT1 first row palette");
    Check(std::memcmp(&rgba[16], expected[0], 4) == 0, "DXT1 second row");

    // DXT1 with colour 0 <= colour 1 has transparent black at index 3.
    const uint8_t transparent[8] = {0x1f, 0x00, 0x00, 0xf8, 0xff, 0xff, 0xff, 0xff};
    Check(capture::DecodeToRgba(0x31545844, transparent, 8, 4, 4, rgba) && rgba[3] == 0 && rgba[0] == 0,
          "DXT1 punch-through alpha");

    // DXT3: four explicit alpha bits per pixel, low nibble first; colour white.
    const uint8_t dxt3[16] = {0xf0, 0x08, 0, 0, 0, 0, 0, 0xf0, 0xff, 0xff, 0xff, 0xff, 0, 0, 0, 0};
    Check(capture::DecodeToRgba(0x33545844, dxt3, 16, 4, 4, rgba) && rgba[0] == 255 && rgba[3] == 0 &&
              rgba[7] == 255 && rgba[11] == 0x88 && rgba[15] == 0 && rgba[63] == 255,
          "DXT3 explicit alpha");

    // DXT5 alpha block: a0=255, a1=0, all indices 1 (alpha 0); colour white.
    const uint8_t dxt5[16] = {255, 0, 0x49, 0x92, 0x24, 0x49, 0x92, 0x24, 0xff, 0xff, 0xff, 0xff, 0, 0, 0, 0};
    Check(capture::DecodeToRgba(0x35545844, dxt5, 16, 4, 4, rgba) && rgba[0] == 255 && rgba[3] == 0 &&
              rgba[63] == 0,
          "DXT5 interpolated alpha");

    // A8R8G8B8 is stored as B, G, R, A.
    const uint8_t argb[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    Check(capture::DecodeToRgba(21, argb, 8, 2, 1, rgba) && rgba == std::vector<uint8_t>({3, 2, 1, 4, 7, 6, 5, 8}),
          "A8R8G8B8 order");
    // V8U8: signed bytes around 128.
    const uint8_t bump[2] = {0x80, 0x7f};
    Check(capture::DecodeToRgba(60, bump, 2, 1, 1, rgba) && rgba[0] == 0 && rgba[1] == 255, "V8U8 mapping");
    Check(!capture::DecodeToRgba(41, argb, 8, 2, 1, rgba), "palettized formats are not decoded");

    // PNG: signature, IHDR size fields and the fixed IEND chunk CRC.
    const uint8_t pixels[8] = {255, 0, 0, 255, 0, 255, 0, 128};
    const auto png = capture::EncodePng(pixels, 2, 1);
    Check(png.size() > 33 && std::memcmp(png.data(), "\x89PNG\r\n\x1a\n", 8) == 0, "PNG signature");
    Check(png[16] == 0 && png[19] == 2 && png[23] == 1 && png[24] == 8 && png[25] == 6, "PNG header");
    const uint8_t iend[12] = {0, 0, 0, 0, 'I', 'E', 'N', 'D', 0xae, 0x42, 0x60, 0x82};
    Check(std::memcmp(png.data() + png.size() - 12, iend, 12) == 0, "PNG trailer");

    if (g_failures == 0) std::printf("capture_test: all checks passed\n");
    return g_failures == 0 ? 0 : 1;
}
