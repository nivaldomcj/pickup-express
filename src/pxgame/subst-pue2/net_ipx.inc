// PUE2's substitutes of this area: PT-BR's src/pxgame/subst/net_ipx.inc
// by tools/re/pue1_subst.py --release pue2, with PUE2's addresses and only the
// functions ported for PUE2; 22 of PT-BR's 22.
// The IPX links (src/game/net_ipx.h): the substitutes, thiscall as the
// originals, the receive thread's entry 0x401eb0 stdcall (CreateThread). Not
// here: 0x401040, 0x4012a0 (net_host.inc), the NetClient's 0x401d00
// (net_client.inc).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/net_ipx.h"
namespace {

// ---- IpxHost ----
void* PUX_THISCALL s_0x4011c0(void* h) { return ipxhost_ctor_0x4011c0(h); }
void* PUX_THISCALL s_0x401250(void* h, u32 flags) { return ipxhost_delete_0x401250(h, flags); }
void PUX_THISCALL s_0x4012b0(void* h) { ipxhost_close_0x4012b0(h); }
bool PUX_THISCALL s_0x401480(void* h, void* msg) { return ipxhost_receive_0x401480(h, msg); }
bool PUX_THISCALL s_0x401580(void* h, void* msg) { return ipxhost_send_0x401580(h, msg); }
void PUX_THISCALL s_0x4017e0(void* h) { ipxhost_resend_0x4017e0(h); }
void PUX_THISCALL s_0x401a10(void* h) { ipxhost_flush_0x401a10(h); }
void PUX_THISCALL s_0x401ac0(void* h) { ipxhost_timeouts_0x401ac0(h); }
// ---- IpxClient ----
void* PUX_THISCALL s_0x401c20(void* c) { return ipxclient_ctor_0x401c20(c); }
void* PUX_THISCALL s_0x401cc0(void* c, u32 flags) { return ipxclient_delete_0x401cc0(c, flags); }
bool PUX_THISCALL s_0x401d20(void* c, u32 port) { return ipxclient_query_0x401d20(c, port); }
bool PUX_THISCALL s_0x401db0(void* c) { return ipxclient_open_0x401db0(c); }
u32 PUX_STDCALL s_0x401eb0(void* c) { return ipxclient_thread_0x401eb0(c); }
bool PUX_THISCALL s_0x401ed0(void* c) { return ipxclient_open_disconnected_0x401ed0(c); }
bool PUX_THISCALL s_0x401f00(void* c, const char* addr, u32 port) { return ipxclient_connect_0x401f00(c, addr, port); }
void PUX_THISCALL s_0x4020f0(void* c) { ipxclient_disconnect_0x4020f0(c); }
void PUX_THISCALL s_0x4021a0(void* c) { ipxclient_close_0x4021a0(c); }
void PUX_THISCALL s_0x4022c0(void* c) { ipxclient_receive_0x4022c0(c); }
bool PUX_THISCALL s_0x4026a0(void* c, void* msg) { return ipxclient_receive_0x4026a0(c, msg); }
bool PUX_THISCALL s_0x402840(void* c, void* msg) { return ipxclient_send_0x402840(c, msg); }
void PUX_THISCALL s_0x402ac0(void* c) { ipxclient_resend_0x402ac0(c); }
void PUX_THISCALL s_0x402c90(void* c) { ipxclient_flush_0x402c90(c); }

#define PUX_IN(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_net_ipx[] = {
    PUX_IN(0x4011c0, "IpxHost ctor"),
    PUX_IN(0x401250, "IpxHost delete"),
    PUX_IN(0x4012b0, "IpxHost close"),
    PUX_IN(0x401480, "IpxHost receive (slot 0)"),
    PUX_IN(0x401580, "IpxHost send (slot 1)"),
    PUX_IN(0x4017e0, "IpxHost resend unacknowledged"),
    PUX_IN(0x401a10, "IpxHost flush (slot 2)"),
    PUX_IN(0x401ac0, "IpxHost drop timed-out peers"),
    PUX_IN(0x401c20, "IpxClient ctor"),
    PUX_IN(0x401cc0, "IpxClient delete"),
    PUX_IN(0x401d20, "IpxClient server query (slot 6)"),
    PUX_IN(0x401db0, "IpxClient open the socket"),
    PUX_IN(0x401eb0, "IpxClient receive thread entry"),
    PUX_IN(0x401ed0, "IpxClient open and disconnect (slot 4)"),
    PUX_IN(0x401f00, "IpxClient connect to an address"),
    PUX_IN(0x4020f0, "IpxClient disconnect"),
    PUX_IN(0x4021a0, "IpxClient close (slot 5)"),
    PUX_IN(0x4022c0, "IpxClient receive thread"),
    PUX_IN(0x4026a0, "IpxClient receive (slot 0)"),
    PUX_IN(0x402840, "IpxClient send (slot 1)"),
    PUX_IN(0x402ac0, "IpxClient resend unacknowledged"),
    PUX_IN(0x402c90, "IpxClient flush (slot 2)"),
};
#undef PUX_IN
