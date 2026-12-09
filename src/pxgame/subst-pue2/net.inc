// PUE2's substitutes of this area: PT-BR's src/pxgame/subst/net.inc
// by tools/re/pue1_subst.py --release pue2, with PUE2's addresses and only the
// functions ported for PUE2; 7 of PT-BR's 7.
// The network links' shared code (src/game/net.h): the substitutes, thiscall
// as the originals. The classes' own: net_host.inc, net_client.inc,
// net_ipx.inc; the game's network input: net_input.inc.
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/net.h"
namespace {

void PUX_THISCALL s_0x401000(void* m) { net_msg_clear_0x401000(m); }
void PUX_THISCALL s_0x401010(void* m) { net_msg_free_0x401010(m); }
void PUX_THISCALL s_0x401030(void* m) { net_msg_dtor_0x401030(m); }
void PUX_THISCALL s_0x401060(void* link, void* info) { net_set_info_0x401060(link, info); }
void* PUX_THISCALL s_0x4010f0(void* pkt, void* host, u32 unacked) { return net_host_packet_0x4010f0(pkt, host, unacked); }
void PUX_THISCALL s_0x402df0(void* pkt) { net_packet_free_0x402df0(pkt); }
void* PUX_THISCALL s_0x402d20(void* pkt, void* client, u32 unacked) { return net_client_packet_0x402d20(pkt, client, unacked); }

#define PUX_IN(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_net[] = {
    PUX_IN(0x401000, "net message clear"),
    PUX_IN(0x401010, "net message free"),
    PUX_IN(0x401030, "net message dtor"),
    PUX_IN(0x401060, "net host server info"),
    PUX_IN(0x4010f0, "net host packet ctor"),
    PUX_IN(0x402df0, "net packet free"),
    PUX_IN(0x402d20, "net client packet ctor"),
};
#undef PUX_IN
