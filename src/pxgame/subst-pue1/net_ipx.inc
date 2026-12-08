// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/net_ipx.inc
// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions
// ported for PUE1 (docs/port/pue1.md); 10 of PT-BR's 22.
// The IPX links (src/game/net_ipx.h): the substitutes, thiscall as the
// originals, the receive thread's entry 0x401f20 stdcall (CreateThread). Not
// here: 0x401040, 0x401300 (net_host.inc), the NetClient's 0x401d70
// (net_client.inc).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/net_ipx.h"
namespace {

// ---- IpxHost ----
void PUX_THISCALL s_0x401310(void* h) { ipxhost_close_0x401310(h); }
void PUX_THISCALL s_0x401850(void* h) { ipxhost_resend_0x401850(h); }
void PUX_THISCALL s_0x401a80(void* h) { ipxhost_flush_0x401a80(h); }
void PUX_THISCALL s_0x401b30(void* h) { ipxhost_timeouts_0x401b30(h); }
// ---- IpxClient ----
bool PUX_THISCALL s_0x401d90(void* c, u32 port) { return ipxclient_query_0x401d90(c, port); }
bool PUX_THISCALL s_0x401e20(void* c) { return ipxclient_open_0x401e20(c); }
void PUX_THISCALL s_0x402160(void* c) { ipxclient_disconnect_0x402160(c); }
void PUX_THISCALL s_0x402210(void* c) { ipxclient_close_0x402210(c); }
void PUX_THISCALL s_0x402b30(void* c) { ipxclient_resend_0x402b30(c); }
void PUX_THISCALL s_0x402d10(void* c) { ipxclient_flush_0x402d10(c); }

#define PUX_IN(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_net_ipx[] = {
    PUX_IN(0x401310, "IpxHost close"),
    PUX_IN(0x401850, "IpxHost resend unacknowledged"),
    PUX_IN(0x401a80, "IpxHost flush (slot 2)"),
    PUX_IN(0x401b30, "IpxHost drop timed-out peers"),
    PUX_IN(0x401d90, "IpxClient server query (slot 6)"),
    PUX_IN(0x401e20, "IpxClient open the socket"),
    PUX_IN(0x402160, "IpxClient disconnect"),
    PUX_IN(0x402210, "IpxClient close (slot 5)"),
    PUX_IN(0x402b30, "IpxClient resend unacknowledged"),
    PUX_IN(0x402d10, "IpxClient flush (slot 2)"),
};
#undef PUX_IN
