#include "fix.h"
#include "menuscale.h"
#include "settings.h"

namespace contracts {

extern const Fix kFrameLimitFix;
extern const Fix kTimerFix;

const Fix* const kFixes[] = {&kFrameLimitFix, &kTimerFix, &kMenuScaleFix, &kSettingsFix};
const size_t kFixCount = sizeof kFixes / sizeof kFixes[0];

}  // namespace contracts
