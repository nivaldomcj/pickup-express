// pux-game-headers-check: the computer drivers' header (src/game/ai.h)
// compiles natively and its float instances link (no main here).
#include "game/ai.h"
#include "game/game.h"

namespace pux::pue1::game {
template void driver_bump_0x40ac00<float>(void*, void*);
template void driver_touch_0x40ada0<float>(void*, void*);
template void thunderai_think_0x40af80<float>(void*, float);
template void demoai_think_0x40be50<float>(void*, float);
template bool deliveryai_nearest_package_0x40c780<float>(void*, const CcCoord3d*, CcCoord3d**, float*);
template int32_t deliveryai_choose_target_0x40c860<float>(void*, const CcCoord3d*);
template void deliveryai_think_0x40cae0<float>(void*, float);
template void formulaai_think_0x40d4b0<float>(void*, float);
}  // namespace pux::pue1::game
