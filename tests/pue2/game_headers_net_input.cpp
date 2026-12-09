// pux-game-headers-check: the game's network input (src/game/net_input.h,
// 0x41e030) compiles natively (no floating point: nothing to instantiate).
#include "game/net_input.h"

namespace {
[[maybe_unused]] void (*const kNetInput)(pux::pue2::game::Game*, pux::pue2::game::u32) = &pux::pue2::game::net_poll_0x41e030;
}  // namespace
