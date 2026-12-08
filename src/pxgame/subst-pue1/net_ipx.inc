// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/net_ipx.inc
// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions
// ported for PUE1 (docs/port/pue1.md); 22 of PT-BR's 22.
// The IPX links (src/game/net_ipx.h): the substitutes, thiscall as the
// originals, the receive thread's entry 0x401f20 stdcall (CreateThread). Not
// here: 0x401040, 0x401300 (net_host.inc), the NetClient's 0x401d70
// (net_client.inc).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/net_ipx.h"
namespace {

// ---- IpxHost ----
void* PUX_THISCALL s_0x401220(void* h) { return ipxhost_ctor_0x401220(h); }
void* PUX_THISCALL s_0x4012b0(void* h, u32 flags) { return ipxhost_delete_0x4012b0(h, flags); }
void PUX_THISCALL s_0x401310(void* h) { ipxhost_close_0x401310(h); }
bool PUX_THISCALL s_0x4014e0(void* h, void* msg) { return ipxhost_receive_0x4014e0(h, msg); }
bool PUX_THISCALL s_0x4015f0(void* h, void* msg) { return ipxhost_send_0x4015f0(h, msg); }
void PUX_THISCALL s_0x401850(void* h) { ipxhost_resend_0x401850(h); }
void PUX_THISCALL s_0x401a80(void* h) { ipxhost_flush_0x401a80(h); }
void PUX_THISCALL s_0x401b30(void* h) { ipxhost_timeouts_0x401b30(h); }
// ---- IpxClient ----
void* PUX_THISCALL s_0x401c90(void* c) { return ipxclient_ctor_0x401c90(c); }
void* PUX_THISCALL s_0x401d30(void* c, u32 flags) { return ipxclient_delete_0x401d30(c, flags); }
bool PUX_THISCALL s_0x401d90(void* c, u32 port) { return ipxclient_query_0x401d90(c, port); }
bool PUX_THISCALL s_0x401e20(void* c) { return ipxclient_open_0x401e20(c); }
u32 PUX_STDCALL s_0x401f20(void* c) { return ipxclient_thread_0x401f20(c); }
bool PUX_THISCALL s_0x401f40(void* c) { return ipxclient_open_disconnected_0x401f40(c); }
bool PUX_THISCALL s_0x401f70(void* c, const char* addr, u32 port) { return ipxclient_connect_0x401f70(c, addr, port); }
void PUX_THISCALL s_0x402160(void* c) { ipxclient_disconnect_0x402160(c); }
void PUX_THISCALL s_0x402210(void* c) { ipxclient_close_0x402210(c); }
void PUX_THISCALL s_0x402330(void* c) { ipxclient_receive_0x402330(c); }
bool PUX_THISCALL s_0x402710(void* c, void* msg) { return ipxclient_receive_0x402710(c, msg); }
bool PUX_THISCALL s_0x4028b0(void* c, void* msg) { return ipxclient_send_0x4028b0(c, msg); }
void PUX_THISCALL s_0x402b30(void* c) { ipxclient_resend_0x402b30(c); }
void PUX_THISCALL s_0x402d10(void* c) { ipxclient_flush_0x402d10(c); }

#define PUX_IN(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_net_ipx[] = {
    PUX_IN(0x401220, "IpxHost ctor"),
    PUX_IN(0x4012b0, "IpxHost delete"),
    PUX_IN(0x401310, "IpxHost close"),
    PUX_IN(0x4014e0, "IpxHost receive (slot 0)"),
    PUX_IN(0x4015f0, "IpxHost send (slot 1)"),
    PUX_IN(0x401850, "IpxHost resend unacknowledged"),
    PUX_IN(0x401a80, "IpxHost flush (slot 2)"),
    PUX_IN(0x401b30, "IpxHost drop timed-out peers"),
    PUX_IN(0x401c90, "IpxClient ctor"),
    PUX_IN(0x401d30, "IpxClient delete"),
    PUX_IN(0x401d90, "IpxClient server query (slot 6)"),
    PUX_IN(0x401e20, "IpxClient open the socket"),
    PUX_IN(0x401f20, "IpxClient receive thread entry"),
    PUX_IN(0x401f40, "IpxClient open and disconnect (slot 4)"),
    PUX_IN(0x401f70, "IpxClient connect to an address"),
    PUX_IN(0x402160, "IpxClient disconnect"),
    PUX_IN(0x402210, "IpxClient close (slot 5)"),
    PUX_IN(0x402330, "IpxClient receive thread"),
    PUX_IN(0x402710, "IpxClient receive (slot 0)"),
    PUX_IN(0x4028b0, "IpxClient send (slot 1)"),
    PUX_IN(0x402b30, "IpxClient resend unacknowledged"),
    PUX_IN(0x402d10, "IpxClient flush (slot 2)"),
};
#undef PUX_IN
