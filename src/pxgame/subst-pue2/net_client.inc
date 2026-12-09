// PUE2's substitutes of this area: PT-BR's src/pxgame/subst/net_client.inc
// by tools/re/pue1_subst.py --release pue2, with PUE2's addresses and only the
// functions ported for PUE2; 14 of PT-BR's 14.
// The client links' substitutes (src/game/net_client.h): thiscall as the
// originals, the receive thread's entry stdcall (CreateThread's procedure).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/net_client.h"
namespace {
using namespace pux::pue2::game;

void* PUX_THISCALL s_0x401d00(void* c, u32 flags) { return netclient_delete_0x401d00(c, flags); }
void* PUX_THISCALL s_0x4040e0(void* c) { return udpclient_ctor_0x4040e0(c); }
void* PUX_THISCALL s_0x404170(void* c, u32 flags) { return udpclient_delete_0x404170(c, flags); }
bool PUX_THISCALL s_0x4041b0(void* c, u32 port) { return udpclient_query_0x4041b0(c, port); }
bool PUX_THISCALL s_0x404230(void* c) { return udpclient_open_0x404230(c); }
u32 PUX_STDCALL s_0x404320(void* c) { return udpclient_thread_0x404320(c); }
bool PUX_THISCALL s_0x404340(void* c) { return udpclient_disconnect_0x404340(c); }
bool PUX_THISCALL s_0x404400(void* c, const char* addr, u32 port) { return udpclient_connect_0x404400(c, addr, port); }
void PUX_THISCALL s_0x4045f0(void* c) { udpclient_close_0x4045f0(c); }
void PUX_THISCALL s_0x404700(void* c) { udpclient_receive_thread_0x404700(c); }
bool PUX_THISCALL s_0x404b00(void* c, void* m) { return udpclient_receive_0x404b00(c, m); }
bool PUX_THISCALL s_0x404d40(void* c, void* m) { return udpclient_send_0x404d40(c, m); }
void PUX_THISCALL s_0x405040(void* c) { udpclient_resend_0x405040(c); }
void PUX_THISCALL s_0x405200(void* c) { udpclient_flush_0x405200(c); }

#define PUX_IN(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_net_client[] = {
    PUX_IN(0x401d00, "NetClient delete"),
    PUX_IN(0x4040e0, "UdpClient ctor"),
    PUX_IN(0x404170, "UdpClient delete"),
    PUX_IN(0x4041b0, "UdpClient query servers"),
    PUX_IN(0x404230, "UdpClient open socket"),
    PUX_IN(0x404320, "UdpClient receive thread entry"),
    PUX_IN(0x404340, "UdpClient disconnect"),
    PUX_IN(0x404400, "UdpClient connect"),
    PUX_IN(0x4045f0, "UdpClient close"),
    PUX_IN(0x404700, "UdpClient receive thread"),
    PUX_IN(0x404b00, "UdpClient receive"),
    PUX_IN(0x404d40, "UdpClient send"),
    PUX_IN(0x405040, "UdpClient resend"),
    PUX_IN(0x405200, "UdpClient flush"),
};
#undef PUX_IN
