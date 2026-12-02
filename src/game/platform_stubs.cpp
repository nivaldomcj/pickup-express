// The platform layer's game-facing functions, natively (src/game/platform_stubs.h:
// what each does in the original and what replaces it). In the substitution
// build these names are the original's (pending.cpp, platform.def).
#include "game/platform_stubs.h"

#include "game/game.h"
#include "game/input.h"

#include "cc/ccmath.h"

#ifndef PUX_SUBST
namespace pux::game {

// ---- input: none here (input.cpp) ----

// ---- network (milestone 7) ----

// 0x41e030 (link): the link's messages (NETMSG_*) read: none natively.
void net_poll(Game*, u32) {}
// 0x401000: a message buffer cleared: +0x00, +0x04, +0x08 and the dword at +0x0d.
void fn_0x401000(void* p) {
    at<u32>(p, 0x0) = 0;
    at<u32>(p, 0x4) = 0;
    at<u32>(p, 0x8) = 0;
    const u32 z = 0;
    __builtin_memcpy(static_cast<u8*>(p) + 0xd, &z, 4);  // unaligned, as the original
}
// 0x401030: the message buffer's destructor: nothing.
void fn_0x401030(void*) {}
// 0x401060 (info): the server info copied into the link: 16 bytes to +0x14,
// bytes +0x10, +0x11, +0x12 to +0x24, +0x25, +0x26, the strings at +0x13,
// +0x33, +0x53 to +0x27, +0x47, +0x67. (Natively the links may not exist yet:
// the original always has them.)
void fn_0x401060(void* link, void* info) {
    if (!link) return;
    for (unsigned i = 0; i < 16; i += 4) at<u32>(link, 0x14 + i) = at<u32>(info, i);
    at<u8>(link, 0x24) = at<u8>(info, 0x10);
    at<u8>(link, 0x25) = at<u8>(info, 0x11);
    crt::strcpy(&at<char>(link, 0x27), &at<char>(info, 0x13));
    crt::strcpy(&at<char>(link, 0x47), &at<char>(info, 0x33));
    crt::strcpy(&at<char>(link, 0x67), &at<char>(info, 0x53));
    at<u8>(link, 0x26) = at<u8>(info, 0x12);
}
// 0x402f50 (port): the UDP host's socket: WSAStartup fails natively (false;
// nothing changed).
void fn_0x402f50(void*, u32) {}

// ---- the network links (milestone 7) ----
// NetHost (base vtable 0x43d478): UdpHost (0xfc, 0x43d4ec), IpxHost? (0xfc,
// 0x43d4a0): +0x14..+0x86 cleared, +0x88 the peers counted, +0x8c the
// maximum (0x100), +0x90 the peers, +0x94 / +0x98 packet queues, +0x9c /
// +0xa0 threads, +0xa4 the socket (-1), +0xa8 the buffer size (0x400), +0xac
// / +0xb0 buffers, +0xb4 / +0xcc / +0xe4 critical sections.
// NetClient (0x43d4d4): UdpClient (0x88, 0x43d504), IpxClient (0x90,
// 0x43d4b8): +0x14 / +0x18 packet queues, +0x1c / +0x1d (bytes) connecting /
// connected, +0x20 the thread, +0x24 the socket (-1), +0x28, +0x2c the buffer
// size (0x400), +0x30..+0x38 buffers, +0x48 (i64) the start time (QPC in ms),
// +0x50 the server's address, then two critical sections.
// Natively no socket ever opens (WSAStartup fails): no peers, no messages,
// connecting fails; the critical sections are not made (nothing else reads
// them).
namespace platform_detail {
bool PUX_THISCALL link_receive(void*, void*) { return false; }  // slot 0: no message (and no peer to time out)
bool PUX_THISCALL link_send(void*, void*) { return false; }     // slot 1: no peer, not connected: nothing sent
void PUX_THISCALL link_service(void*) {}                        // slot 2: no peer to resend to / not connected
void PUX_THISCALL link_nop(void*) {}                            // 0x401030: the bases' slot 2
// 0x401320 (n): the hosts' slot 4, the maximum of peers +0x8c.
void PUX_THISCALL host_set_max(void* h, u32 n) { at<u32>(h, 0x8c) = n; }
// 0x403160 / 0x401330: the hosts' slot 5, closed: no thread, peer, queued
// packet or socket natively; the buffers +0xb0, +0xac freed.
void PUX_THISCALL host_close(void* h) {
    ::operator delete(ptr<void>(h, 0xb0));
    at<u32>(h, 0xb0) = 0;
    ::operator delete(ptr<void>(h, 0xac));
    at<u32>(h, 0xac) = 0;
}
// 0x4045f0 / 0x402220: the clients' slot 5, closed: the buffers +0x38, +0x34,
// +0x30 freed, not connecting nor connected.
void PUX_THISCALL client_close(void* c) {
    static constexpr unsigned kBufs[3] = {0x38, 0x34, 0x30};
    for (unsigned off : kBufs) {
        ::operator delete(ptr<void>(c, off));
        at<u32>(c, off) = 0;
    }
    at<u8>(c, 0x1c) = 0;
    at<u8>(c, 0x1d) = 0;
}
// 0x404340 / 0x401f50: the clients' slot 4, connect: the socket does not
// open, so slot 5 (close) and false.
bool PUX_THISCALL client_connect(void* c) {
    if (at<u8>(c, 0x1c) || at<u8>(c, 0x1d)) return true;  // not reachable natively
    vcall(c, 5);
    return false;
}
// 0x4041b0 / 0x401da0 (port): the clients' slot 6, a datagram to the server:
// no socket (-1), false.
bool PUX_THISCALL client_send_to(void*, u32) { return false; }
void* PUX_THISCALL host_delete(void* h, u32 flags);
void* PUX_THISCALL client_delete(void* c, u32 flags);
void* PUX_THISCALL nethost_delete(void* h, u32 flags);    // 0x4010d0
void* PUX_THISCALL netclient_delete(void* c, u32 flags);  // 0x401d80
#define PUX_NET(f) ::pux::game::slot(&f)
void* const kNetHost[6] = {nullptr, nullptr, PUX_NET(link_nop), PUX_NET(nethost_delete), nullptr, nullptr};  // slots 0, 1, 4, 5 pure
void* const kNetClient[6] = {nullptr, nullptr, PUX_NET(link_nop), PUX_NET(netclient_delete), nullptr, nullptr};
void* const kUdpHost[6] = {PUX_NET(link_receive), PUX_NET(link_send),    PUX_NET(link_service),
                           PUX_NET(host_delete),  PUX_NET(host_set_max), PUX_NET(host_close)};
void* const kIpxHost[6] = {PUX_NET(link_receive), PUX_NET(link_send),    PUX_NET(link_service),
                           PUX_NET(host_delete),  PUX_NET(host_set_max), PUX_NET(host_close)};
void* const kUdpClient[7] = {PUX_NET(link_receive),   PUX_NET(link_send),    PUX_NET(link_service), PUX_NET(client_delete),
                             PUX_NET(client_connect), PUX_NET(client_close), PUX_NET(client_send_to)};
void* const kIpxClient[7] = {PUX_NET(link_receive),   PUX_NET(link_send),    PUX_NET(link_service), PUX_NET(client_delete),
                             PUX_NET(client_connect), PUX_NET(client_close), PUX_NET(client_send_to)};
#undef PUX_NET
void* PUX_THISCALL nethost_delete(void* h, u32 flags) {
    set_vtable(h, kNetHost);
    if (flags & 1) ::operator delete(h);
    return h;
}
void* PUX_THISCALL netclient_delete(void* c, u32 flags) {
    set_vtable(c, kNetClient);
    if (flags & 1) ::operator delete(c);
    return c;
}
// 0x402f00 / 0x4012d0 (flags): the hosts' slot 3: closed, (the critical
// sections deleted,) the base's vtable, freed with flag 1.
void* PUX_THISCALL host_delete(void* h, u32 flags) {
    host_close(h);
    return nethost_delete(h, flags);
}
// 0x404170 / 0x401d40 (flags): the clients' slot 3.
void* PUX_THISCALL client_delete(void* c, u32 flags) {
    client_close(c);
    return netclient_delete(c, flags);
}
// 0x401040 + the hosts' constructors (0x402e70, 0x401240).
void* host_ctor(void* h, void* const* vt) {
    set_vtable(h, kNetHost);
    for (unsigned off = 0x14; off < 0x87; ++off) at<u8>(h, off) = 0;  // 0x1c dwords, a word and a byte
    static constexpr unsigned kZero[8] = {0x88, 0x90, 0x94, 0x98, 0x9c, 0xa0, 0xac, 0xb0};
    for (unsigned off : kZero) at<u32>(h, off) = 0;
    set_vtable(h, vt);
    at<u32>(h, 0x8c) = 0x100;
    at<u32>(h, 0xa4) = 0xffffffffu;
    at<u32>(h, 0xa8) = 0x400;
    return h;
}
// The clients' constructors (0x4040e0, 0x401ca0): the start time is
// QPC x 1000 (0x43d490) / QPF, _ftol (here in double: it is no game value).
void* client_ctor(void* c, void* const* vt, bool ipx) {
    set_vtable(c, vt);
    at<u8>(c, 0x1c) = 0, at<u8>(c, 0x1d) = 0;
    static constexpr unsigned kZero[7] = {0x14, 0x18, 0x20, 0x28, 0x30, 0x34, 0x38};
    for (unsigned off : kZero) at<u32>(c, off) = 0;
    at<u32>(c, 0x24) = 0xffffffffu;
    at<u32>(c, 0x2c) = 0x400;
    i64 f = 0, t = 0;
    sys::qpf(&f);
    sys::qpc(&t);
    at<i64>(c, 0x48) = f ? static_cast<i64>(double(t) * exe::ref<double>(0x43d490) / double(f)) : 0;
    if (ipx) {
        for (unsigned off = 0x50; off < 0x5a; ++off) at<u8>(c, off) = 0;
        at<u32>(c, 0x5c) = 0;
    } else {
        at<u32>(c, 0x50) = 0, at<u32>(c, 0x54) = 0;
    }
    return c;
}
}  // namespace platform_detail

void* fn_0x402e70(void* h) { return platform_detail::host_ctor(h, platform_detail::kUdpHost); }
void* fn_0x401240(void* h) { return platform_detail::host_ctor(h, platform_detail::kIpxHost); }
void* fn_0x4040e0(void* c) { return platform_detail::client_ctor(c, platform_detail::kUdpClient, false); }
void* fn_0x401ca0(void* c) { return platform_detail::client_ctor(c, platform_detail::kIpxClient, true); }

// ---- CD audio (milestone 6) ----

// 0x425150 (track) / 0x425270: play a CD track / resume it (MCI). The CD
// device (+0x08) is never open natively: nothing.
// 0x424fc0: the CD device and the mixer's CD line opened (MCI "cdaudio"):
// with +0x21 (no CD audio) nothing (true); else the device +0x08 (never open
// natively) and the mixer control +0x1c cleared, and the open fails (false).
void fn_0x424fc0(Game* g) {
    if (at<u8>(g, 0x21)) return;
    at<u32>(g, 0x8) = 0;
    at<u32>(g, 0x1c) = 0;
}
void fn_0x425150(Game*, u32) {}
void fn_0x425270(Game*) {}

// ---- AVI video (a decoder, not scheduled) ----

// The AVI object (0x1c): +0x00 PAVIFILE, +0x04 PAVISTREAM, +0x08 PGETFRAME,
// +0x0c (byte) ended / closed, +0x10 the frame last decoded (-1), +0x14 /
// +0x18 width, height.
namespace platform_detail {
inline void avi_reset(void* a) {
    at<u32>(a, 0x14) = 0;
    at<u32>(a, 0x18) = 0;
    at<u8>(a, 0xc) = 1;
    at<u32>(a, 0x10) = 0xffffffffu;
}
}  // namespace platform_detail
// 0x43b1c0: constructor (then AVIFileInit: none natively).
void* fn_0x43b1c0(void* a) {
    at<u32>(a, 0x0) = 0;
    at<u32>(a, 0x4) = 0;
    at<u32>(a, 0x8) = 0;
    at<u8>(a, 0xc) = 1;
    at<u32>(a, 0x10) = 0xffffffffu;
    at<u32>(a, 0x14) = 0;
    at<u32>(a, 0x18) = 0;
    return a;
}
// 0x43b1f0: closed (the frame decoder, stream and file released: never had
// natively), reset (then AVIFileExit: none natively).
void obj_0x43b1f0(void* a) {
    at<u32>(a, 0x8) = 0;
    at<u32>(a, 0x4) = 0;
    at<u32>(a, 0x0) = 0;
    platform_detail::avi_reset(a);
}
// 0x43b240 (path): closed and reset as 0x43b1f0, then AVIFileOpenA, which
// fails natively: false.
bool fn_0x43b240(void* a, const char*) {
    obj_0x43b1f0(a);
    return false;
}
// 0x43b340 (seconds, image): without a stream (+0x04) +0x0c = 1 and false.
bool fn_0x43b340(void* a, float, void*) {
    at<u8>(a, 0xc) = 1;
    return false;
}

}  // namespace pux::game
#endif
