#include "menuscale.h"
#include "fix.h"

namespace contracts {
namespace {

bool RetireMenuScale(const FixContext& context) {
    // 0.2.0 used a projection shared by the UI and the animated scene.
    context.log("menuscale: legacy setting ignored; using the native main-menu projection");
    return false;
}

}  // namespace

const Fix kMenuScaleFix = {L"menuscale", RetireMenuScale, nullptr};

}  // namespace contracts
