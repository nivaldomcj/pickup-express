// pux-game-headers-check-pue2 (ROADMAP 10.5.4): tests/game_headers_check.cpp
// for PUE2's copy, src/pue2/game (built with src/pue2 first on the include
// path).
//
// pux-game-headers-check: every header of src/game compiles natively and its
// float instances link (the substitution build compiles them with long double).
// Areas add their header here.
#include "game/clock.h"
#include "game/crt.h"
#include "game/frame.h"
#include "game/modes.h"
#include "game/game.h"
// AREA HEADERS

template void pux::pue2::game::clock_tick<float>(pux::pue2::game::Game*, bool);
template void pux::pue2::game::frame_tick<float>(pux::pue2::game::Game*);

int main() { return 0; }
