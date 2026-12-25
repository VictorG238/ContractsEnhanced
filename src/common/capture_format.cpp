#include "capture_format.h"

#include <cstdio>
#include <cstring>

namespace capture {

using K = StateInfo::Kind;

// D3DRENDERSTATETYPE values of the D3D8 headers.
const StateInfo kRenderStates[] = {
    {7, "ZENABLE", K::Number},          {8, "FILLMODE", K::Number},
    {9, "SHADEMODE", K::Number},        {14, "ZWRITEENABLE", K::Bool},
    {15, "ALPHATESTENABLE", K::Bool},   {16, "LASTPIXEL", K::Bool},
    {19, "SRCBLEND", K::Blend},         {20, "DESTBLEND", K::Blend},
    {22, "CULLMODE", K::Cull},          {23, "ZFUNC", K::Cmp},
    {24, "ALPHAREF", K::Number},        {25, "ALPHAFUNC", K::Cmp},
    {26, "DITHERENABLE", K::Bool},      {27, "ALPHABLENDENABLE", K::Bool},
    {28, "FOGENABLE", K::Bool},         {29, "SPECULARENABLE", K::Bool},
    {34, "FOGCOLOR", K::Hex},           {35, "FOGTABLEMODE", K::Fog},
    {36, "FOGSTART", K::Float},         {37, "FOGEND", K::Float},
    {38, "FOGDENSITY", K::Float},       {40, "EDGEANTIALIAS", K::Bool},
    {47, "ZBIAS", K::Number},           {48, "RANGEFOGENABLE", K::Bool},
    {52, "STENCILENABLE", K::Bool},     {53, "STENCILFAIL", K::Stencil},
    {54, "STENCILZFAIL", K::Stencil},   {55, "STENCILPASS", K::Stencil},
    {56, "STENCILFUNC", K::Cmp},        {57, "STENCILREF", K::Number},
    {58, "STENCILMASK", K::Hex},        {59, "STENCILWRITEMASK", K::Hex},
    {60, "TEXTUREFACTOR", K::Hex},      {128, "WRAP0", K::Hex},
    {129, "WRAP1", K::Hex},             {130, "WRAP2", K::Hex},
    {131, "WRAP3", K::Hex},             {136, "CLIPPING", K::Bool},
    {137, "LIGHTING", K::Bool},         {139, "AMBIENT", K::Hex},
    {140, "FOGVERTEXMODE", K::Fog},     {141, "COLORVERTEX", K::Bool},
    {142, "LOCALVIEWER", K::Bool},      {143, "NORMALIZENORMALS", K::Bool},
    {145, "DIFFUSEMATERIALSOURCE", K::Number},
    {146, "SPECULARMATERIALSOURCE", K::Number},
    {147, "AMBIENTMATERIALSOURCE", K::Number},
    {148, "EMISSIVEMATERIALSOURCE", K::Number},
    {151, "VERTEXBLEND", K::Number},    {152, "CLIPPLANEENABLE", K::Hex},
    {154, "POINTSIZE", K::Float},       {155, "POINTSIZE_MIN", K::Float},
    {156, "POINTSPRITEENABLE", K::Bool}, {157, "POINTSCALEENABLE", K::Bool},
    {158, "POINTSCALE_A", K::Float},    {159, "POINTSCALE_B", K::Float},
    {160, "POINTSCALE_C", K::Float},    {161, "MULTISAMPLEANTIALIAS", K::Bool},
    {162, "MULTISAMPLEMASK", K::Hex},   {166, "POINTSIZE_MAX", K::Float},
    {167, "INDEXEDVERTEXBLENDENABLE", K::Bool},
    {168, "COLORWRITEENABLE", K::Hex},  {170, "TWEENFACTOR", K::Float},
    {171, "BLENDOP", K::BlendOp},
};
const size_t kRenderStateCount = sizeof kRenderStates / sizeof kRenderStates[0];

// D3DTEXTURESTAGESTATETYPE values of the D3D8 headers.
const StateInfo kStageStates[] = {
    {1, "COLOROP", K::Op},           {2, "COLORARG1", K::Arg},        {3, "COLORARG2", K::Arg},
    {4, "ALPHAOP", K::Op},           {5, "ALPHAARG1", K::Arg},        {6, "ALPHAARG2", K::Arg},
    {7, "BUMPENVMAT00", K::Float},   {8, "BUMPENVMAT01", K::Float},   {9, "BUMPENVMAT10", K::Float},
    {10, "BUMPENVMAT11", K::Float},  {11, "TEXCOORDINDEX", K::TexCoord},
    {13, "ADDRESSU", K::Address},    {14, "ADDRESSV", K::Address},    {15, "BORDERCOLOR", K::Hex},
    {16, "MAGFILTER", K::Filter},    {17, "MINFILTER", K::Filter},    {18, "MIPFILTER", K::Filter},
    {19, "MIPMAPLODBIAS", K::Float}, {20, "MAXMIPLEVEL", K::Number},  {21, "MAXANISOTROPY", K::Number},
    {22, "BUMPENVLSCALE", K::Float}, {23, "BUMPENVLOFFSET", K::Float},
    {24, "TEXTURETRANSFORMFLAGS", K::Hex}, {25, "ADDRESSW", K::Address},
    {26, "COLORARG0", K::Arg},       {27, "ALPHAARG0", K::Arg},       {28, "RESULTARG", K::Arg},
};
const size_t kStageStateCount = sizeof kStageStates / sizeof kStageStates[0];
static_assert(sizeof kRenderStates / sizeof kRenderStates[0] <= kMaxStates, "render state table");
static_assert(sizeof kStageStates / sizeof kStageStates[0] <= kMaxStates, "stage state table");

namespace {

std::string Named(const char* const* names, size_t count, uint32_t value) {
    if (value < count && names[value]) return names[value];
    return std::to_string(value);
}

template <size_t N>
std::string Named(const char* const (&names)[N], uint32_t value) {
    return Named(names, N, value);
}

const char* const kBlend[] = {nullptr, "ZERO", "ONE", "SRCCOLOR", "INVSRCCOLOR", "SRCALPHA", "INVSRCALPHA",
                              "DESTALPHA", "INVDESTALPHA", "DESTCOLOR", "INVDESTCOLOR", "SRCALPHASAT",
                              "BOTHSRCALPHA", "BOTHINVSRCALPHA"};
const char* const kCmp[] = {nullptr, "NEVER", "LESS", "EQUAL", "LESSEQUAL", "GREATER", "NOTEQUAL",
                            "GREATEREQUAL", "ALWAYS"};
const char* const kCull[] = {nullptr, "NONE", "CW", "CCW"};
const char* const kFog[] = {"NONE", "EXP", "EXP2", "LINEAR"};
const char* const kOp[] = {nullptr, "DISABLE", "SELECTARG1", "SELECTARG2", "MODULATE", "MODULATE2X",
                           "MODULATE4X", "ADD", "ADDSIGNED", "ADDSIGNED2X", "SUBTRACT", "ADDSMOOTH",
                           "BLENDDIFFUSEALPHA", "BLENDTEXTUREALPHA", "BLENDFACTORALPHA", "BLENDTEXTUREALPHAPM",
                           "BLENDCURRENTALPHA", "PREMODULATE", "MODULATEALPHA_ADDCOLOR", "MODULATECOLOR_ADDALPHA",
                           "MODULATEINVALPHA_ADDCOLOR", "MODULATEINVCOLOR_ADDALPHA", "BUMPENVMAP",
                           "BUMPENVMAPLUMINANCE", "DOTPRODUCT3", "MULTIPLYADD", "LERP"};
const char* const kArg[] = {"DIFFUSE", "CURRENT", "TEXTURE", "TFACTOR", "SPECULAR", "TEMP"};
const char* const kFilter[] = {"NONE", "POINT", "LINEAR", "ANISOTROPIC", "FLATCUBIC", "GAUSSIANCUBIC"};
const char* const kAddress[] = {nullptr, "WRAP", "MIRROR", "CLAMP", "BORDER", "MIRRORONCE"};
const char* const kStencil[] = {nullptr, "KEEP", "ZERO", "REPLACE", "INCRSAT", "DECRSAT", "INVERT", "INCR", "DECR"};
const char* const kBlendOp[] = {nullptr, "ADD", "SUBTRACT", "REVSUBTRACT", "MIN", "MAX"};

}  // namespace

std::string FormatValue(StateInfo::Kind kind, uint32_t value) {
    char text[32];
    switch (kind) {
        case K::Number: return std::to_string(value);
        case K::Bool: return value == 0 ? "0" : value == 1 ? "1" : std::to_string(value);
        case K::Float: {
            float f;
            std::memcpy(&f, &value, sizeof f);
            std::snprintf(text, sizeof text, "%g", f);
            return text;
        }
        case K::Blend: return Named(kBlend, value);
        case K::Cmp: return Named(kCmp, value);
        case K::Cull: return Named(kCull, value);
        case K::Fog: return Named(kFog, value);
        case K::Op: return Named(kOp, value);
        case K::Arg: {
            std::string result = Named(kArg, value & 0xf);
            if (value & 0x10) result += "|COMPLEMENT";
            if (value & 0x20) result += "|ALPHAREPLICATE";
            if (value & ~0x3fu) result += "|" + std::to_string(value & ~0x3fu);
            return result;
        }
        case K::Filter: return Named(kFilter, value);
        case K::Address: return Named(kAddress, value);
        case K::Stencil: return Named(kStencil, value);
        case K::BlendOp: return Named(kBlendOp, value);
        case K::TexCoord: {
            static const char* const kGen[] = {"", "|CAMERANORMAL", "|CAMERAPOSITION", "|CAMERAREFLECTION"};
            const uint32_t generator = value >> 16;
            std::string result = std::to_string(value & 0xffff);
            return result + (generator < 4 ? kGen[generator] : "|GEN" + std::to_string(generator));
        }
        case K::Hex:
        default:
            std::snprintf(text, sizeof text, "0x%x", value);
            return text;
    }
}

std::string FormatName(uint32_t format) {
    switch (format) {
        case 0: return "UNKNOWN";
        case 20: return "R8G8B8";
        case 21: return "A8R8G8B8";
        case 22: return "X8R8G8B8";
        case 23: return "R5G6B5";
        case 24: return "X1R5G5B5";
        case 25: return "A1R5G5B5";
        case 26: return "A4R4G4B4";
        case 27: return "R3G3B2";
        case 28: return "A8";
        case 29: return "A8R3G3B2";
        case 30: return "X4R4G4B4";
        case 40: return "A8P8";
        case 41: return "P8";
        case 50: return "L8";
        case 51: return "A8L8";
        case 52: return "A4L4";
        case 60: return "V8U8";
        case 61: return "L6V5U5";
        case 62: return "X8L8V8U8";
        case 63: return "Q8W8V8U8";
        case 64: return "V16U16";
        case 65: return "W11V11U10";
        case 70: return "D16_LOCKABLE";
        case 71: return "D32";
        case 73: return "D15S1";
        case 75: return "D24S8";
        case 77: return "D24X8";
        case 79: return "D24X4S4";
        case 80: return "D16";
        case 100: return "VERTEXDATA";
        case 101: return "INDEX16";
        case 102: return "INDEX32";
        default: break;
    }
    const char fourcc[5] = {static_cast<char>(format), static_cast<char>(format >> 8),
                            static_cast<char>(format >> 16), static_cast<char>(format >> 24), 0};
    bool printable = true;
    for (int i = 0; i < 4; ++i) printable &= fourcc[i] >= 0x20 && fourcc[i] < 0x7f;
    return printable ? std::string(fourcc) : std::to_string(format);
}

const char* PrimitiveName(uint32_t type) {
    static const char* const kNames[] = {"?", "POINTLIST", "LINELIST", "LINESTRIP", "TRILIST", "TRISTRIP", "TRIFAN"};
    return type < 7 ? kNames[type] : "?";
}

std::string FvfName(uint32_t fvf) {
    static const char* const kPosition[] = {"", "?", "XYZ", "?", "XYZRHW", "?", "XYZB1", "?", "XYZB2", "?", "XYZB3",
                                            "?", "XYZB4", "?", "XYZB5", "?"};
    std::string result = kPosition[fvf & 0xe];
    auto add = [&](uint32_t bit, const char* name) {
        if (fvf & bit) result += result.empty() ? name : std::string("|") + name;
    };
    add(0x010, "NORMAL");
    add(0x020, "PSIZE");
    add(0x040, "DIFFUSE");
    add(0x080, "SPECULAR");
    const uint32_t textures = (fvf >> 8) & 0xf;
    if (textures) result += (result.empty() ? "TEX" : "|TEX") + std::to_string(textures);
    if (fvf & 0xffff0000u) {
        char sizes[24];
        std::snprintf(sizes, sizeof sizes, "|TCSIZE=0x%x", fvf >> 16);
        result += sizes;
    }
    return result.empty() ? "NONE" : result;
}

int DiffuseOffset(uint32_t fvf) {
    if (!(fvf & 0x040)) return -1;
    static const int kPositionSize[] = {0, 12, 16, 16, 20, 24, 28, 32};  // none, XYZ, XYZRHW, XYZB1..XYZB5
    return kPositionSize[(fvf >> 1) & 7] + (fvf & 0x010 ? 12 : 0) + (fvf & 0x020 ? 4 : 0);
}

void AppendChanges(std::string& line, const StateInfo* states, size_t count, const uint32_t* previous,
                   const uint32_t* current, const bool* known, bool all) {
    for (size_t i = 0; i < count; ++i) {
        if (!known[i] || (!all && previous[i] == current[i])) continue;
        line += ' ';
        line += states[i].name;
        line += '=';
        line += FormatValue(states[i].kind, current[i]);
    }
}

namespace {

void Rgb565(uint16_t c, uint8_t* out) {
    out[0] = static_cast<uint8_t>(((c >> 11) & 31) * 255 / 31);
    out[1] = static_cast<uint8_t>(((c >> 5) & 63) * 255 / 63);
    out[2] = static_cast<uint8_t>((c & 31) * 255 / 31);
}

uint16_t Read16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }
uint32_t Read32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }

// Colour block of DXT1-5: four palette entries indexed by two bits per pixel. `opaque` forces four colours.
void ColorBlock(const uint8_t* block, bool opaque, uint8_t (&pixels)[16][4]) {
    const uint16_t c0 = Read16(block), c1 = Read16(block + 2);
    uint8_t palette[4][4]{};
    Rgb565(c0, palette[0]);
    Rgb565(c1, palette[1]);
    palette[0][3] = palette[1][3] = palette[2][3] = palette[3][3] = 255;
    for (int k = 0; k < 3; ++k) {
        if (opaque || c0 > c1) {
            palette[2][k] = static_cast<uint8_t>((2 * palette[0][k] + palette[1][k]) / 3);
            palette[3][k] = static_cast<uint8_t>((palette[0][k] + 2 * palette[1][k]) / 3);
        } else {
            palette[2][k] = static_cast<uint8_t>((palette[0][k] + palette[1][k]) / 2);
            palette[3][k] = 0;
        }
    }
    if (!opaque && c0 <= c1) palette[3][3] = 0;
    const uint32_t indices = Read32(block + 4);
    for (int i = 0; i < 16; ++i) std::memcpy(pixels[i], palette[(indices >> (2 * i)) & 3], 4);
}

void Dxt5Alpha(const uint8_t* block, uint8_t (&pixels)[16][4]) {
    const uint8_t a0 = block[0], a1 = block[1];
    uint8_t alpha[8] = {a0, a1};
    for (int i = 2; i < 8; ++i) {
        alpha[i] = a0 > a1 ? static_cast<uint8_t>(((8 - i) * a0 + (i - 1) * a1) / 7)
                 : i < 6   ? static_cast<uint8_t>(((6 - i) * a0 + (i - 1) * a1) / 5)
                 : i == 6  ? 0
                           : 255;
    }
    uint64_t bits = 0;
    for (int i = 0; i < 6; ++i) bits |= static_cast<uint64_t>(block[2 + i]) << (8 * i);
    for (int i = 0; i < 16; ++i) pixels[i][3] = alpha[(bits >> (3 * i)) & 7];
}

uint32_t Crc32(const uint8_t* data, size_t size, uint32_t crc) {
    static uint32_t table[256];
    static bool ready = false;
    if (!ready) {
        for (uint32_t n = 0; n < 256; ++n) {
            uint32_t c = n;
            for (int k = 0; k < 8; ++k) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1;
            table[n] = c;
        }
        ready = true;
    }
    crc = ~crc;
    for (size_t i = 0; i < size; ++i) crc = table[(crc ^ data[i]) & 0xff] ^ (crc >> 8);
    return ~crc;
}

void PutBig32(std::vector<uint8_t>& out, uint32_t value) {
    for (int shift = 24; shift >= 0; shift -= 8) out.push_back(static_cast<uint8_t>(value >> shift));
}

void Chunk(std::vector<uint8_t>& out, const char* type, const std::vector<uint8_t>& data) {
    PutBig32(out, static_cast<uint32_t>(data.size()));
    const size_t start = out.size();
    out.insert(out.end(), type, type + 4);
    out.insert(out.end(), data.begin(), data.end());
    PutBig32(out, Crc32(out.data() + start, out.size() - start, 0));
}

}  // namespace

bool DecodeToRgba(uint32_t format, const uint8_t* data, size_t pitch, unsigned width, unsigned height,
                  std::vector<uint8_t>& rgba) {
    constexpr uint32_t kDxt1 = 0x31545844, kDxt2 = 0x32545844, kDxt3 = 0x33545844, kDxt4 = 0x34545844,
                       kDxt5 = 0x35545844;
    rgba.assign(static_cast<size_t>(width) * height * 4, 0);
    if (format == kDxt1 || format == kDxt2 || format == kDxt3 || format == kDxt4 || format == kDxt5) {
        const size_t blockSize = format == kDxt1 ? 8 : 16;
        for (unsigned by = 0; by < (height + 3) / 4; ++by) {
            const uint8_t* row = data + by * pitch;
            for (unsigned bx = 0; bx < (width + 3) / 4; ++bx) {
                const uint8_t* block = row + bx * blockSize;
                uint8_t pixels[16][4];
                if (format == kDxt1) {
                    ColorBlock(block, false, pixels);
                } else {
                    ColorBlock(block + 8, true, pixels);
                    if (format == kDxt4 || format == kDxt5) {
                        Dxt5Alpha(block, pixels);
                    } else {
                        for (int i = 0; i < 16; ++i) {
                            const uint8_t nibble = (block[i / 2] >> (4 * (i & 1))) & 0xf;
                            pixels[i][3] = static_cast<uint8_t>(nibble * 17);
                        }
                    }
                }
                for (int i = 0; i < 16; ++i) {
                    const unsigned x = bx * 4 + i % 4, y = by * 4 + i / 4;
                    if (x < width && y < height) std::memcpy(&rgba[(static_cast<size_t>(y) * width + x) * 4], pixels[i], 4);
                }
            }
        }
        return true;
    }
    for (unsigned y = 0; y < height; ++y) {
        const uint8_t* row = data + y * pitch;
        for (unsigned x = 0; x < width; ++x) {
            uint8_t* out = &rgba[(static_cast<size_t>(y) * width + x) * 4];
            switch (format) {
                case 21:  // A8R8G8B8
                case 22: {  // X8R8G8B8
                    const uint8_t* p = row + 4 * x;
                    out[0] = p[2], out[1] = p[1], out[2] = p[0], out[3] = format == 21 ? p[3] : 255;
                    break;
                }
                case 20: {  // R8G8B8
                    const uint8_t* p = row + 3 * x;
                    out[0] = p[2], out[1] = p[1], out[2] = p[0], out[3] = 255;
                    break;
                }
                case 23:  // R5G6B5
                    Rgb565(Read16(row + 2 * x), out);
                    out[3] = 255;
                    break;
                case 24:  // X1R5G5B5
                case 25: {  // A1R5G5B5
                    const uint16_t c = Read16(row + 2 * x);
                    out[0] = static_cast<uint8_t>(((c >> 10) & 31) * 255 / 31);
                    out[1] = static_cast<uint8_t>(((c >> 5) & 31) * 255 / 31);
                    out[2] = static_cast<uint8_t>((c & 31) * 255 / 31);
                    out[3] = format == 24 || (c & 0x8000) ? 255 : 0;
                    break;
                }
                case 26:  // A4R4G4B4
                case 30: {  // X4R4G4B4
                    const uint16_t c = Read16(row + 2 * x);
                    out[0] = static_cast<uint8_t>(((c >> 8) & 15) * 17);
                    out[1] = static_cast<uint8_t>(((c >> 4) & 15) * 17);
                    out[2] = static_cast<uint8_t>((c & 15) * 17);
                    out[3] = format == 30 ? 255 : static_cast<uint8_t>((c >> 12) * 17);
                    break;
                }
                case 28:  // A8
                    out[0] = out[1] = out[2] = 255;
                    out[3] = row[x];
                    break;
                case 50:  // L8
                    out[0] = out[1] = out[2] = row[x];
                    out[3] = 255;
                    break;
                case 51:  // A8L8
                    out[0] = out[1] = out[2] = row[2 * x];
                    out[3] = row[2 * x + 1];
                    break;
                case 60:  // V8U8: signed U (low byte) and V
                    out[0] = static_cast<uint8_t>(static_cast<int8_t>(row[2 * x]) + 128);
                    out[1] = static_cast<uint8_t>(static_cast<int8_t>(row[2 * x + 1]) + 128);
                    out[2] = 128;
                    out[3] = 255;
                    break;
                default:
                    rgba.clear();
                    return false;
            }
        }
    }
    return true;
}

std::vector<uint8_t> EncodePng(const uint8_t* rgba, unsigned width, unsigned height) {
    std::vector<uint8_t> out = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    std::vector<uint8_t> header;
    PutBig32(header, width);
    PutBig32(header, height);
    header.insert(header.end(), {8, 6, 0, 0, 0});  // 8-bit RGBA, no interlace
    Chunk(out, "IHDR", header);

    // Raw scanlines with filter type 0, wrapped in stored deflate blocks.
    const size_t rowBytes = static_cast<size_t>(width) * 4 + 1;
    std::vector<uint8_t> raw;
    raw.reserve(rowBytes * height);
    for (unsigned y = 0; y < height; ++y) {
        raw.push_back(0);
        raw.insert(raw.end(), rgba + static_cast<size_t>(y) * width * 4, rgba + static_cast<size_t>(y + 1) * width * 4);
    }
    std::vector<uint8_t> zlib = {0x78, 0x01};
    size_t offset = 0;
    do {
        const size_t size = raw.size() - offset < 65535 ? raw.size() - offset : 65535;
        const bool last = offset + size == raw.size();
        zlib.push_back(last ? 1 : 0);
        zlib.push_back(static_cast<uint8_t>(size));
        zlib.push_back(static_cast<uint8_t>(size >> 8));
        zlib.push_back(static_cast<uint8_t>(~size));
        zlib.push_back(static_cast<uint8_t>(~size >> 8));
        zlib.insert(zlib.end(), raw.begin() + offset, raw.begin() + offset + size);
        offset += size;
    } while (offset < raw.size());
    uint32_t a = 1, b = 0;
    for (uint8_t byte : raw) {
        a = (a + byte) % 65521;
        b = (b + a) % 65521;
    }
    PutBig32(zlib, b << 16 | a);
    Chunk(out, "IDAT", zlib);
    Chunk(out, "IEND", {});
    return out;
}

}  // namespace capture
