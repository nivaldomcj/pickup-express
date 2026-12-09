// PUE2's substitutes of this area: PT-BR's src/pxgame/subst/net_host.inc
// by tools/re/pue1_subst.py --release pue2, with PUE2's addresses and only the
// functions ported for PUE2; 15 of PT-BR's 15.
// The network area's host links (src/game/net_host.h): NetHost and UdpHost,
// with the originals' conventions (thiscall; the thread entries 0x403090 and
// 0x4030b0 stdcall). Their Winsock, thread and critical-section calls go
// through the exe's import slots (sys::), so pxrec's PXNETLOG hooks log them
// as the original's.
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/net_host.h"
namespace {
using namespace pux::pue2::game;

// ---- NetHost (base) ----
void* PUX_THISCALL s_0x401040(void* h) { return nethost_ctor_0x401040(h); }
void* PUX_THISCALL s_0x4010d0(void* h, u32 flags) { return nethost_delete_0x4010d0(h, flags); }
void PUX_THISCALL s_0x4012a0(void* h, u32 n) { net_host_set_max_0x4012a0(h, n); }
// ---- UdpHost ----
void* PUX_THISCALL s_0x402e70(void* h) { return udphost_ctor_0x402e70(h); }
void* PUX_THISCALL s_0x402f00(void* h, u32 flags) { return udphost_delete_0x402f00(h, flags); }
bool PUX_THISCALL s_0x402f50(void* h, u32 port) { return udphost_open_0x402f50(h, port); }
u32 PUX_STDCALL s_0x403090(void* h) { return udphost_recv_entry_0x403090(h); }
u32 PUX_STDCALL s_0x4030b0(void* h) { return udphost_ping_thread_0x4030b0(h); }
void PUX_THISCALL s_0x403160(void* h) { udphost_close_0x403160(h); }
void PUX_THISCALL s_0x403320(void* h) { udphost_recv_0x403320(h); }
bool PUX_THISCALL s_0x403970(void* h, void* msg) { return udphost_receive_0x403970(h, msg); }
bool PUX_THISCALL s_0x403a70(void* h, void* msg) { return udphost_send_0x403a70(h, msg); }
void PUX_THISCALL s_0x403cc0(void* h) { udphost_resend_0x403cc0(h); }
void PUX_THISCALL s_0x403ee0(void* h) { udphost_flush_0x403ee0(h); }
void PUX_THISCALL s_0x403f80(void* h) { udphost_timeout_0x403f80(h); }

#define PUX_IN(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_net_host[] = {
    PUX_IN(0x401040, "NetHost ctor"),
    PUX_IN(0x4010d0, "NetHost delete"),
    PUX_IN(0x4012a0, "host set peer limit"),
    PUX_IN(0x402e70, "UdpHost ctor"),
    PUX_IN(0x402f00, "UdpHost delete"),
    PUX_IN(0x402f50, "UdpHost open"),
    PUX_IN(0x403090, "UdpHost receive thread entry"),
    PUX_IN(0x4030b0, "UdpHost ping thread"),
    PUX_IN(0x403160, "UdpHost close"),
    PUX_IN(0x403320, "UdpHost receive thread"),
    PUX_IN(0x403970, "UdpHost receive"),
    PUX_IN(0x403a70, "UdpHost send"),
    PUX_IN(0x403cc0, "UdpHost resend"),
    PUX_IN(0x403ee0, "UdpHost flush"),
    PUX_IN(0x403f80, "UdpHost timeout"),
};
#undef PUX_IN
