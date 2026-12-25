// Keeps the post filter's light beams and glow soft at high resolutions (VD-01a).
//
// The D3D post filter blurs with four samples per pass in three buffers of half the screen size (VA 0x5de0d0). The
// samples are a fixed part of the screen apart, so at high resolutions they skip pixels and a beam breaks into separate
// rays. The passes read each buffer's real size, so creating them at the size they had at 640x480 is enough.
#include "glow.h"

#include "fix.h"

namespace contracts {

bool GlowBufferSize(unsigned& width, unsigned& height, unsigned screenWidth, unsigned screenHeight) {
    if (width != screenWidth / 2 || height != screenHeight / 2 || height <= kGlowHeight) return false;
    width = (screenWidth * kGlowHeight + screenHeight / 2) / screenHeight;
    height = kGlowHeight;
    return true;
}

namespace {

void (*g_log)(const char*, ...) = nullptr;

bool Initialize(const FixContext& context) {
    g_log = context.log;
    return true;
}

void OnCreateRenderTarget(unsigned& width, unsigned& height, unsigned screenWidth, unsigned screenHeight) {
    const unsigned originalWidth = width, originalHeight = height;
    if (GlowBufferSize(width, height, screenWidth, screenHeight))
        g_log("glow: blur buffer %ux%u instead of %ux%u", width, height, originalWidth, originalHeight);
}

constexpr Fix MakeFix() {
    Fix fix{L"glow", Initialize, nullptr};
    fix.onCreateRenderTarget = OnCreateRenderTarget;
    return fix;
}

}  // namespace

extern const Fix kGlowFix = MakeFix();

}  // namespace contracts
