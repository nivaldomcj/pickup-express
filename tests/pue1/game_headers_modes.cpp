// pux-game-headers-check: the game modes' and the state machine's headers
// (src/game/gamemodes.h, states.h) compile natively and their float
// instances link.
#include "game/states.h"
#include "game/game.h"

namespace pux::pue1::game {
template void mode4_enter_0x405280<float>(Game*);
template void mode4_frame_0x405370<float>(Game*);
template void mode1_enter_0x4059a0<float>(Game*);
template void mode1_leave_0x405ac0<float>(Game*);
template void mode1_frame_0x405bd0<float>(Game*);
template void mode3_enter_0x406830<float>(Game*);
template void mode3_frame_0x406960<float>(Game*);
template void mode2_enter_0x407440<float>(Game*);
template void mode2_frame_0x407610<float>(Game*);
template void state3_enter_0x41aa20<float>(Game*);
template void state2_leave_0x41ab80<float>(Game*);
template void state2_frame_0x41bc10<float>(Game*);
template void state1_frame_0x41adc0<float>(Game*);
template void state2_enter_0x419f80<float>(Game*);
}  // namespace pux::pue1::game
