// The IPX links (src/game/net_ipx.h): the substitutes, thiscall as the
// originals, the receive thread's entry 0x401f30 stdcall (CreateThread). Not
// here: 0x401040, 0x401320 (net_host.inc), the NetClient's 0x401d80
// (net_client.inc).
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/net_ipx.h"
namespace {

// ---- IpxHost ----
void* PUX_THISCALL s_0x401240(void* h) { return ipxhost_ctor_0x401240(h); }
void* PUX_THISCALL s_0x4012d0(void* h, u32 flags) { return ipxhost_delete_0x4012d0(h, flags); }
void PUX_THISCALL s_0x401330(void* h) { ipxhost_close_0x401330(h); }
bool PUX_THISCALL s_0x401500(void* h, void* msg) { return ipxhost_receive_0x401500(h, msg); }
bool PUX_THISCALL s_0x401600(void* h, void* msg) { return ipxhost_send_0x401600(h, msg); }
void PUX_THISCALL s_0x401860(void* h) { ipxhost_resend_0x401860(h); }
void PUX_THISCALL s_0x401a90(void* h) { ipxhost_flush_0x401a90(h); }
void PUX_THISCALL s_0x401b40(void* h) { ipxhost_timeouts_0x401b40(h); }
// ---- IpxClient ----
void* PUX_THISCALL s_0x401ca0(void* c) { return ipxclient_ctor_0x401ca0(c); }
void* PUX_THISCALL s_0x401d40(void* c, u32 flags) { return ipxclient_delete_0x401d40(c, flags); }
bool PUX_THISCALL s_0x401da0(void* c, u32 port) { return ipxclient_query_0x401da0(c, port); }
bool PUX_THISCALL s_0x401e30(void* c) { return ipxclient_open_0x401e30(c); }
u32 PUX_STDCALL s_0x401f30(void* c) { return ipxclient_thread_0x401f30(c); }
bool PUX_THISCALL s_0x401f50(void* c) { return ipxclient_open_disconnected_0x401f50(c); }
bool PUX_THISCALL s_0x401f80(void* c, const char* addr, u32 port) { return ipxclient_connect_0x401f80(c, addr, port); }
void PUX_THISCALL s_0x402170(void* c) { ipxclient_disconnect_0x402170(c); }
void PUX_THISCALL s_0x402220(void* c) { ipxclient_close_0x402220(c); }
void PUX_THISCALL s_0x402340(void* c) { ipxclient_receive_0x402340(c); }
bool PUX_THISCALL s_0x402720(void* c, void* msg) { return ipxclient_receive_0x402720(c, msg); }
bool PUX_THISCALL s_0x4028c0(void* c, void* msg) { return ipxclient_send_0x4028c0(c, msg); }
void PUX_THISCALL s_0x402b40(void* c) { ipxclient_resend_0x402b40(c); }
void PUX_THISCALL s_0x402d10(void* c) { ipxclient_flush_0x402d10(c); }

#define PUX_IN(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_net_ipx[] = {
    PUX_IN(0x401240, "IpxHost ctor"),
    PUX_IN(0x4012d0, "IpxHost delete"),
    PUX_IN(0x401330, "IpxHost close"),
    PUX_IN(0x401500, "IpxHost receive (slot 0)"),
    PUX_IN(0x401600, "IpxHost send (slot 1)"),
    PUX_IN(0x401860, "IpxHost resend unacknowledged"),
    PUX_IN(0x401a90, "IpxHost flush (slot 2)"),
    PUX_IN(0x401b40, "IpxHost drop timed-out peers"),
    PUX_IN(0x401ca0, "IpxClient ctor"),
    PUX_IN(0x401d40, "IpxClient delete"),
    PUX_IN(0x401da0, "IpxClient server query (slot 6)"),
    PUX_IN(0x401e30, "IpxClient open the socket"),
    PUX_IN(0x401f30, "IpxClient receive thread entry"),
    PUX_IN(0x401f50, "IpxClient open and disconnect (slot 4)"),
    PUX_IN(0x401f80, "IpxClient connect to an address"),
    PUX_IN(0x402170, "IpxClient disconnect"),
    PUX_IN(0x402220, "IpxClient close (slot 5)"),
    PUX_IN(0x402340, "IpxClient receive thread"),
    PUX_IN(0x402720, "IpxClient receive (slot 0)"),
    PUX_IN(0x4028c0, "IpxClient send (slot 1)"),
    PUX_IN(0x402b40, "IpxClient resend unacknowledged"),
    PUX_IN(0x402d10, "IpxClient flush (slot 2)"),
};
#undef PUX_IN
