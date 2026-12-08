// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/net_input.inc
// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions
// ported for PUE1 (docs/port/pue1.md); 1 of PT-BR's 1.
// The game's network input (src/game/net_input.h): the substitute, thiscall
// on the game with the link's word, as the original.
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/net_input.h"
namespace {

void PUX_THISCALL s_0x41d9e0(Game* g, u32 link) { net_poll_0x41d9e0(g, link); }

#define PUX_IN(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_net_input[] = {
    PUX_IN(0x41d9e0, "network input"),
};
#undef PUX_IN
