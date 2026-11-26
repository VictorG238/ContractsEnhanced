#include "fix.h"
#include "menuscale.h"
#include "settings.h"

namespace contracts {

extern const Fix kFrameLimitFix;
extern const Fix kTimerFix;
extern const Fix kAspectFix;

// settings stays after framelimit and aspect: it reconfigures both live.
const Fix* const kFixes[] = {&kFrameLimitFix, &kTimerFix, &kAspectFix, &kMenuScaleFix, &kSettingsFix};
const size_t kFixCount = sizeof kFixes / sizeof kFixes[0];

}  // namespace contracts
