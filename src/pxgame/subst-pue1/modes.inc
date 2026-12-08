// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/modes.inc
// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions
// ported for PUE1 (docs/port/pue1.md); 2 of PT-BR's 19.
// The game modes and the state machine's glue (src/game/gamemodes.h,
// states.h): the substitutes, with the originals' conventions (thiscall; the
// x87 values in long double).
//
// The mode frame functions' entries are naked thunks that keep the incoming
// EDI (the main loop's, as the original's tick leaves it) in pux_loop_edi
// before the port runs: the AI think methods they call read it from the
// stack (gamemodes.cpp, ai_think).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/states.h"
namespace {

using X87 = long double;

int64_t PUX_THISCALL s_0x423e60(Game* g) { return race_time_0x423e60(g); }
void* PUX_THISCALL s_0x41a5d0(void* msg, u32 a, u32 type) { return st::msg_init_0x41a5d0(msg, a, type); }

}  // namespace
namespace {

const Entry kTable_modes[] = {
    {0x423e60, reinterpret_cast<void*>(&s_0x423e60), "race time limit"},
    {0x41a5d0, reinterpret_cast<void*>(&s_0x41a5d0), "message 0x50 init"},
};
