#include "fix.h"
#include "menuscale.h"
#include "settings.h"

namespace contracts {

extern const Fix kFrameLimitFix;
extern const Fix kTimerFix;
extern const Fix kAspectFix;
extern const Fix kTwoSidedFix;
extern const Fix kGlowFix;
extern const Fix kScrollFix;
extern const Fix kMenuLightFix;
extern const Fix kSmokeFix;
extern const Fix kTexturesFix;
extern const Fix kSplashFix;
extern const Fix kIndoorRainFix;
extern const Fix kShadowsFix;
extern const Fix kReticleFix;

// settings stays after framelimit and aspect: it reconfigures both live.
const Fix* const kFixes[] = {&kFrameLimitFix, &kTimerFix,     &kAspectFix, &kTwoSidedFix, &kGlowFix,
                             &kScrollFix,     &kMenuLightFix, &kSmokeFix,  &kTexturesFix, &kSplashFix,
                             &kIndoorRainFix, &kShadowsFix,   &kReticleFix, &kMenuScaleFix, &kSettingsFix};
const size_t kFixCount = sizeof kFixes / sizeof kFixes[0];

}  // namespace contracts
