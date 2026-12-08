// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/net_host.inc
// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions
// ported for PUE1 (docs/port/pue1.md); 15 of PT-BR's 15.
// The network area's host links (src/game/net_host.h): NetHost and UdpHost,
// with the originals' conventions (thiscall; the thread entries 0x403110 and
// 0x403130 stdcall). Their Winsock, thread and critical-section calls go
// through the exe's import slots (sys::), so pxrec's PXNETLOG hooks log them
// as the original's.
}  // namespace: pxgame.cpp includes this file inside an anonymous namespace
#include "game/net_host.h"
namespace {
using namespace pux::pue1::game;

// ---- NetHost (base) ----
void* PUX_THISCALL s_0x401040(void* h) { return nethost_ctor_0x401040(h); }
void* PUX_THISCALL s_0x401130(void* h, u32 flags) { return nethost_delete_0x401130(h, flags); }
void PUX_THISCALL s_0x401300(void* h, u32 n) { net_host_set_max_0x401300(h, n); }
// ---- UdpHost ----
void* PUX_THISCALL s_0x402ef0(void* h) { return udphost_ctor_0x402ef0(h); }
void* PUX_THISCALL s_0x402f80(void* h, u32 flags) { return udphost_delete_0x402f80(h, flags); }
bool PUX_THISCALL s_0x402fd0(void* h, u32 port) { return udphost_open_0x402fd0(h, port); }
u32 PUX_STDCALL s_0x403110(void* h) { return udphost_recv_entry_0x403110(h); }
u32 PUX_STDCALL s_0x403130(void* h) { return udphost_ping_thread_0x403130(h); }
void PUX_THISCALL s_0x4031e0(void* h) { udphost_close_0x4031e0(h); }
void PUX_THISCALL s_0x4033a0(void* h) { udphost_recv_0x4033a0(h); }
bool PUX_THISCALL s_0x4039f0(void* h, void* msg) { return udphost_receive_0x4039f0(h, msg); }
bool PUX_THISCALL s_0x403b00(void* h, void* msg) { return udphost_send_0x403b00(h, msg); }
void PUX_THISCALL s_0x403d50(void* h) { udphost_resend_0x403d50(h); }
void PUX_THISCALL s_0x403f70(void* h) { udphost_flush_0x403f70(h); }
void PUX_THISCALL s_0x404010(void* h) { udphost_timeout_0x404010(h); }

#define PUX_IN(a, n) {a, reinterpret_cast<void*>(&s_##a), n}
const Entry kTable_net_host[] = {
    PUX_IN(0x401040, "NetHost ctor"),
    PUX_IN(0x401130, "NetHost delete"),
    PUX_IN(0x401300, "host set peer limit"),
    PUX_IN(0x402ef0, "UdpHost ctor"),
    PUX_IN(0x402f80, "UdpHost delete"),
    PUX_IN(0x402fd0, "UdpHost open"),
    PUX_IN(0x403110, "UdpHost receive thread entry"),
    PUX_IN(0x403130, "UdpHost ping thread"),
    PUX_IN(0x4031e0, "UdpHost close"),
    PUX_IN(0x4033a0, "UdpHost receive thread"),
    PUX_IN(0x4039f0, "UdpHost receive"),
    PUX_IN(0x403b00, "UdpHost send"),
    PUX_IN(0x403d50, "UdpHost resend"),
    PUX_IN(0x403f70, "UdpHost flush"),
    PUX_IN(0x404010, "UdpHost timeout"),
};
#undef PUX_IN
