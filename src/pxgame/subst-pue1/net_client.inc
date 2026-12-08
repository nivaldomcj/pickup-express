// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/net_client.inc
// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions
// ported for PUE1 (docs/port/pue1.md); 14 of PT-BR's 14.
// The client links' substitutes (src/game/net_client.h): thiscall as the
// originals, the receive thread's entry stdcall (CreateThread's procedure).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/net_client.h"
namespace {
using namespace pux::pue1::game;

void* PUX_THISCALL s_0x401d70(void* c, u32 flags) { return netclient_delete_0x401d70(c, flags); }
void* PUX_THISCALL s_0x404170(void* c) { return udpclient_ctor_0x404170(c); }
void* PUX_THISCALL s_0x404200(void* c, u32 flags) { return udpclient_delete_0x404200(c, flags); }
bool PUX_THISCALL s_0x404240(void* c, u32 port) { return udpclient_query_0x404240(c, port); }
bool PUX_THISCALL s_0x4042c0(void* c) { return udpclient_open_0x4042c0(c); }
u32 PUX_STDCALL s_0x4043b0(void* c) { return udpclient_thread_0x4043b0(c); }
bool PUX_THISCALL s_0x4043d0(void* c) { return udpclient_disconnect_0x4043d0(c); }
bool PUX_THISCALL s_0x404490(void* c, const char* addr, u32 port) { return udpclient_connect_0x404490(c, addr, port); }
void PUX_THISCALL s_0x404680(void* c) { udpclient_close_0x404680(c); }
void PUX_THISCALL s_0x404790(void* c) { udpclient_receive_thread_0x404790(c); }
bool PUX_THISCALL s_0x404ba0(void* c, void* m) { return udpclient_receive_0x404ba0(c, m); }
bool PUX_THISCALL s_0x404de0(void* c, void* m) { return udpclient_send_0x404de0(c, m); }
void PUX_THISCALL s_0x4050e0(void* c) { udpclient_resend_0x4050e0(c); }
void PUX_THISCALL s_0x4052b0(void* c) { udpclient_flush_0x4052b0(c); }

#define PUX_IN(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_net_client[] = {
    PUX_IN(0x401d70, "NetClient delete"),
    PUX_IN(0x404170, "UdpClient ctor"),
    PUX_IN(0x404200, "UdpClient delete"),
    PUX_IN(0x404240, "UdpClient query servers"),
    PUX_IN(0x4042c0, "UdpClient open socket"),
    PUX_IN(0x4043b0, "UdpClient receive thread entry"),
    PUX_IN(0x4043d0, "UdpClient disconnect"),
    PUX_IN(0x404490, "UdpClient connect"),
    PUX_IN(0x404680, "UdpClient close"),
    PUX_IN(0x404790, "UdpClient receive thread"),
    PUX_IN(0x404ba0, "UdpClient receive"),
    PUX_IN(0x404de0, "UdpClient send"),
    PUX_IN(0x4050e0, "UdpClient resend"),
    PUX_IN(0x4052b0, "UdpClient flush"),
};
#undef PUX_IN
