// The platform area's headers (src/game/input.h, platform_stubs.h) compile
// natively and their float instances link (pux-game-headers-check; no main here).
#include "game/input.h"
#include "game/platform_stubs.h"
#include "game/game.h"

namespace pux::pue2::game {
template void joystick_force_0x410de0<float>(void*, float, float, float);
template void driving_keys_0x41efa0<float>(Game*, void*);
template void input_events_0x41dc50<float>(Game*, void*);
}  // namespace pux::pue2::game
