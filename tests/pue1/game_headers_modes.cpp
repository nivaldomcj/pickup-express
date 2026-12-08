// pux-game-headers-check: the game modes' and the state machine's headers
// (src/game/gamemodes.h, states.h) compile natively and their float
// instances link.
#include "game/states.h"
#include "game/game.h"

namespace pux::pue1::game {
template void mode4_enter_0x405330<float>(Game*);
template void mode4_frame_0x405410<float>(Game*);
template void mode1_enter_0x405a60<float>(Game*);
template void mode1_leave_0x405b70<float>(Game*);
template void mode1_frame_0x405c70<float>(Game*);
template void mode3_enter_0x406910<float>(Game*);
template void mode3_frame_0x406a20<float>(Game*);
template void mode2_enter_0x4074f0<float>(Game*);
template void mode2_frame_0x4076a0<float>(Game*);
template void state3_enter_0x41a600<float>(Game*);
template void state2_leave_0x41a760<float>(Game*);
template void state2_frame_0x41b610<float>(Game*);
template void state1_frame_0x41a920<float>(Game*);
template void state2_enter_0x419c40<float>(Game*);
}  // namespace pux::pue1::game
