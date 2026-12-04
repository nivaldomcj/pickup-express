// The game's network input (src/game/net_input.h): the substitute, thiscall
// on the game with the link's word, as the original.
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/net_input.h"
namespace {

void PUX_THISCALL s_0x41e030(Game* g, u32 link) { net_poll_0x41e030(g, link); }

#define PUX_IN(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_net_input[] = {
    PUX_IN(0x41e030, "network input"),
};
#undef PUX_IN
