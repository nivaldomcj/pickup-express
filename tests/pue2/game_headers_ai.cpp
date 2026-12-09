// pux-game-headers-check: the computer drivers' header (src/game/ai.h)
// compiles natively and its float instances link (no main here).
#include "game/ai.h"
#include "game/game.h"

namespace pux::pue2::game {
template void driver_bump_0x40ab10<float>(void*, void*);
template void driver_touch_0x40ac80<float>(void*, void*);
template void thunderai_think_0x40ae50<float>(void*, float);
template void demoai_think_0x40bd10<float>(void*, float);
template bool deliveryai_nearest_package_0x40c610<float>(void*, const CcCoord3d*, CcCoord3d**, float*);
template int32_t deliveryai_choose_target_0x40c6f0<float>(void*, const CcCoord3d*);
template void deliveryai_think_0x40c980<float>(void*, float);
template void formulaai_think_0x40d360<float>(void*, float);
}  // namespace pux::pue2::game
