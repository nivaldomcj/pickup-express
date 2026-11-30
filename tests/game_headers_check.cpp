// pux-game-headers-check: every header of src/game compiles natively and its
// float instances link (the substitution build compiles them with long double).
// Areas add their header here.
#include "game/clock.h"
#include "game/crt.h"
#include "game/frame.h"
#include "game/modes.h"
#include "game/game.h"
// AREA HEADERS

template void pux::game::clock_tick<float>(pux::game::Game*, bool);
template void pux::game::frame_tick<float>(pux::game::Game*);

int main() { return 0; }
