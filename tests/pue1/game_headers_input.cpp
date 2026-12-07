// The platform area's headers (src/game/input.h, platform_stubs.h) compile
// natively and their float instances link (pux-game-headers-check; no main here).
#include "game/input.h"
#include "game/platform_stubs.h"
#include "game/game.h"

namespace pux::pue1::game {
template void joystick_force_0x4110d0<float>(void*, float, float, float);
template void driving_keys_0x41fa70<float>(Game*, void*);
template void input_events_0x41e680<float>(Game*, void*);
}  // namespace pux::pue1::game
