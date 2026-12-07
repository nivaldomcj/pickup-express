// The network links of Pickup.exe (0x401000-0x405280; milestone 7.3),
// ported from the assembly: what the four links share. The protocol, the
// classes and their fields: docs/game/network-protocol.md. The system calls go
// through sys:: (src/game/sys.h, "network"): the original's imports in the
// substitution build, sys_net.cpp in our exe and natively.
//
// The files of the area:
//   net.h         this: the layouts, the links' clock, the message the game
//                 and a link hand each other (0x401000..0x401060), the queued
//                 packet (0x4010f0, 0x4011c0, 0x402da0), the vtables
//   net_host.h    NetHost and UdpHost (0x401040, 0x4010d0, 0x401320,
//                 0x402e70..0x403f80)
//   net_client.h  NetClient and UdpClient (0x401d80, 0x4040e0..0x405200)
//   net_ipx.h     IpxHost and IpxClient (0x401240..0x402d10)
//   net_input.h   the game's side: the links' messages read (0x41e030)
//   net.cpp       the native vtables and the platform functions the game calls
//                 by name (src/game/pending/platform.def)
//
// Objects are the original's raw 32-bit layouts (docs/port/game-port.md, "Object
// model"); a link's methods are thiscall. A link's threads run our code too
// (sys::create_thread), on their own thread: they share the link's fields
// with the main thread under its critical sections, as the original does,
// and nothing in them is recorded by pxrec (docs/dev/replay.md).
#pragma once

#include "game/core.h"
#include "game/exe.h"
#include "game/messages.h"
#include "game/sys.h"

namespace pux::pue1::game {

namespace net {
// The message a link hands the game (slot 0) or takes from it (slot 1), 0x14.
constexpr unsigned kMsgType = 0x0, kMsgSize = 0x4, kMsgData = 0x8, kMsgReliable = 0xc, kMsgPeer = 0xd /* unaligned */;
// A queued packet, 0x38 (0x4010f0 host, 0x402da0 client).
constexpr unsigned kPktType = 0x0, kPktSeq = 0x4 /* or size */, kPktReliable = 0x8, kPktHost = 0xc, kPktClient = 0x10,
                   kPktNext = 0x14, kPktPrev = 0x18, kPktPeer = 0x1c, kPktAcked = 0x20 /* byte: on the unacked queue */,
                   kPktData = 0x24, kPktDataSize = 0x28, kPktTime = 0x30 /* i64 ms */, kPktSize = 0x38;
// The hosts (UdpHost, IpxHost: 0xfc).
constexpr unsigned kHostMsgs = 0x4, kHostMsgBytes = 0x8, kHostSent = 0xc, kHostSentBytes = 0x10, kHostInfo = 0x14,
                   kHostPeerCount = 0x88, kHostPeerMax = 0x8c, kHostPeers = 0x90, kHostIn = 0x94, kHostUnacked = 0x98,
                   kHostThread = 0x9c, kHostPingThread = 0xa0, kHostSocket = 0xa4, kHostBufSize = 0xa8,
                   kHostRecvBuf = 0xac, kHostSendBuf = 0xb0, kHostCsPeers = 0xb4, kHostCsIn = 0xcc, kHostCsUnacked = 0xe4,
                   kHostSize = 0xfc;
// A host's peer (0x30, made by its receive thread).
constexpr unsigned kPeerHost = 0x0, kPeerNext = 0x4, kPeerPrev = 0x8, kPeerId = 0xc, kPeerSendSeq = 0x10,
                   kPeerRecvSeq = 0x14, kPeerAddr = 0x18, kPeerPort = 0x1c, kPeerHeard = 0x20 /* i64 ms */,
                   kPeerBatchLen = 0x28, kPeerBatch = 0x2c, kPeerSize = 0x30;
// The clients (UdpClient 0x88, IpxClient 0x90).
constexpr unsigned kCliMsgs = 0x4, kCliMsgBytes = 0x8, kCliSent = 0xc, kCliSentBytes = 0x10, kCliIn = 0x14,
                   kCliUnacked = 0x18, kCliDisconnected = 0x1c /* byte */, kCliConnected = 0x1d /* byte */,
                   kCliThread = 0x20, kCliSocket = 0x24, kCliBatchLen = 0x28, kCliBufSize = 0x2c, kCliRecvBuf = 0x30,
                   kCliSendBuf = 0x34, kCliBatch = 0x38, kCliSendSeq = 0x3c, kCliRecvSeq = 0x40,
                   kCliHeard = 0x48 /* i64 ms */, kCliServer = 0x50;
// The datagram's header: u32 type, u32 sequence or size, u8 reliable.
constexpr unsigned kHeader = 9;
constexpr u32 kPort = 0x4dbc;  // 19900
// Link types (docs/game/network-protocol.md, "Datagram format").
constexpr u32 kDisconnect = 0x11, kAck = 0x12, kPing = 0x13, kPong = 0x14, kQuery = 0x21, kConnect = 0x22,
              kServerInfo = 0x31, kFull = 0x33, kAccepted = 0x34, kRefused = 0x35, kGame = 0x36;
// Events handed to the game (no datagram of their own).
constexpr u32 kEvConnect = 0x15, kEvGone = 0x16, kEvAccepted = 0x17, kEvServerGone = 0x18;

// The links' clock: QueryPerformanceFrequency, then QueryPerformanceCounter
// (in that order: pxrec feeds the main thread's reads back in call order),
// counter x 1000.0 (0x43d490) / frequency on the x87, _ftol (0x43c9c0). Every
// link function inlines it in this order, with the result in milliseconds.
inline i64 now_ms() {
    i64 f = 0, t = 0;
    sys::qpf(&f);
    sys::qpc(&t);
#ifdef CC_PORTABLE
    return f ? static_cast<i64>(static_cast<double>(t) * 1000.0 / static_cast<double>(f)) : 0;
#else
    return msg_detail::ftol<long double>(static_cast<long double>(t) * static_cast<long double>(exe::ref<double>(0x43d490)) /
                                         static_cast<long double>(f));
#endif
}
}  // namespace net

// ---- the message between the game and a link (0x14) ----

// 0x401000: cleared: +0x0, +0x4, +0x8 and the dword at +0xd (the byte +0xc
// is left as it was).
inline void net_msg_clear_0x401000(void* m) {
    at<u32>(m, 0x0) = 0;
    at<u32>(m, 0x4) = 0;
    at<u32>(m, 0x8) = 0;
    const u32 z = 0;
    __builtin_memcpy(static_cast<u8*>(m) + 0xd, &z, 4);  // unaligned, as the original
}
// 0x401010: its payload (+0x8) freed (operator delete, 0x43c9aa), then
// cleared as 0x401000.
inline void net_msg_free_0x401010(void* m) {
    ::operator delete(ptr<void>(m, 0x8));
    net_msg_clear_0x401000(m);
}
// 0x401030: the message's destructor: nothing.
inline void net_msg_dtor_0x401030(void*) {}

// 0x401060 (info): the server info copied into a host link: 16 bytes to
// +0x14, the bytes +0x10, +0x11 to +0x24, +0x25, the strings at +0x13, +0x33,
// +0x53 to +0x27, +0x47, +0x67, then the byte +0x12 to +0x26.
inline void net_set_info_0x401060(void* link, void* info) {
    for (unsigned i = 0; i < 16; i += 4) at<u32>(link, 0x14 + i) = at<u32>(info, i);
    at<u8>(link, 0x24) = at<u8>(info, 0x10);
    at<u8>(link, 0x25) = at<u8>(info, 0x11);
    crt::strcpy(&at<char>(link, 0x27), &at<char>(info, 0x13));
    crt::strcpy(&at<char>(link, 0x47), &at<char>(info, 0x33));
    crt::strcpy(&at<char>(link, 0x67), &at<char>(info, 0x53));
    at<u8>(link, 0x26) = at<u8>(info, 0x12);
}

// ---- the queued packet (0x38) ----

namespace net_detail {
// The packet appended at the tail of the queue at `head` (a link's word): its
// previous is the old tail (0 when the queue was empty).
inline void append(void* pkt, void* head_word) {
    u8* last = ptr<u8>(head_word, 0);
    if (!last) {
        set_ptr(head_word, 0, pkt);
    } else {
        while (u8* n = ptr<u8>(last, net::kPktNext)) last = n;
        set_ptr(last, net::kPktNext, pkt);
    }
    set_ptr(pkt, net::kPktPrev, last);
}
// The fields both constructors clear, then the time (net::now_ms).
inline void init(void* pkt) {
    at<u32>(pkt, net::kPktNext) = 0;
    at<u32>(pkt, net::kPktPeer) = 0;
    at<u32>(pkt, net::kPktType) = 0;
    at<u32>(pkt, net::kPktSeq) = 0;
    at<u8>(pkt, net::kPktReliable) = 0;
    at<u32>(pkt, net::kPktData) = 0;
    at<u32>(pkt, net::kPktDataSize) = 0;
}
}  // namespace net_detail

// 0x4010f0 (host link, unacked): a host's packet: +0xc the host, +0x20 the
// flag, +0x10 = 0, appended to the host's unacknowledged queue (+0x98) when
// the flag is set, else to its incoming queue (+0x94); the other fields
// cleared; its time (+0x30) now, in ms (the host is set, so always).
inline void* net_host_packet_0x4010f0(void* pkt, void* host, u32 unacked) {
    set_ptr(pkt, net::kPktHost, host);
    at<u8>(pkt, net::kPktAcked) = u8(unacked);
    at<u32>(pkt, net::kPktClient) = 0;
    net_detail::append(pkt, static_cast<u8*>(host) + (u8(unacked) ? net::kHostUnacked : net::kHostIn));
    net_detail::init(pkt);
    at<i64>(pkt, net::kPktTime) = net::now_ms();
    return pkt;
}
// 0x402da0 (client link, unacked): a client's packet, as 0x4010f0 with +0x10
// the client, +0xc = 0, its queues +0x18 (unacknowledged) and +0x14.
inline void* net_client_packet_0x402da0(void* pkt, void* client, u32 unacked) {
    set_ptr(pkt, net::kPktClient, client);
    at<u8>(pkt, net::kPktAcked) = u8(unacked);
    at<u32>(pkt, net::kPktHost) = 0;
    net_detail::append(pkt, static_cast<u8*>(client) + (u8(unacked) ? net::kCliUnacked : net::kCliIn));
    net_detail::init(pkt);
    at<i64>(pkt, net::kPktTime) = net::now_ms();
    return pkt;
}
// 0x4011c0: a packet unlinked from its queue and its payload (+0x24) freed
// (operator delete; the packet itself is its caller's to free). The next one
// gets its previous; the previous one its next; without a previous, the head
// of its link's queue (the host's +0x98 / +0x94 or the client's +0x18 / +0x14
// by +0x20) becomes its next. A packet of neither link with no previous only
// has its payload freed.
inline void net_packet_free_0x4011c0(void* pkt) {
    if (u8* n = ptr<u8>(pkt, net::kPktNext)) at<u32>(n, net::kPktPrev) = at<u32>(pkt, net::kPktPrev);
    if (u8* p = ptr<u8>(pkt, net::kPktPrev)) {
        at<u32>(p, net::kPktNext) = at<u32>(pkt, net::kPktNext);
    } else if (u8* h = ptr<u8>(pkt, net::kPktHost)) {
        at<u32>(h, at<u8>(pkt, net::kPktAcked) ? net::kHostUnacked : net::kHostIn) = at<u32>(pkt, net::kPktNext);
    } else if (u8* c = ptr<u8>(pkt, net::kPktClient)) {
        at<u32>(c, at<u8>(pkt, net::kPktAcked) ? net::kCliUnacked : net::kCliIn) = at<u32>(pkt, net::kPktNext);
    }
    ::operator delete(ptr<void>(pkt, net::kPktData));
}

// ---- the vtables ----
// The original's in the substitution build (pxrec patches their slots 0 and 1
// to record and replay what the links hand the game: docs/dev/replay.md); ours
// natively (net.cpp).
namespace vt {
#ifdef PUX_SUBST
inline void* const* original(u32 a) { return reinterpret_cast<void* const*>(a); }
inline void* const* nethost() { return original(0x43d478); }
inline void* const* udphost() { return original(0x43d4ec); }
inline void* const* ipxhost() { return original(0x43d4a0); }
inline void* const* netclient() { return original(0x43d4d4); }
inline void* const* udpclient() { return original(0x43d504); }
inline void* const* ipxclient() { return original(0x43d4b8); }
#else
extern void* const kNetHost[6];
extern void* const kUdpHost[6];
extern void* const kIpxHost[6];
extern void* const kNetClient[6];
extern void* const kUdpClient[7];
extern void* const kIpxClient[7];
inline void* const* nethost() { return kNetHost; }
inline void* const* udphost() { return kUdpHost; }
inline void* const* ipxhost() { return kIpxHost; }
inline void* const* netclient() { return kNetClient; }
inline void* const* udpclient() { return kUdpClient; }
inline void* const* ipxclient() { return kIpxClient; }
#endif
}  // namespace vt

// Join by address (milestone 7.6; docs/game/network-protocol.md, "Join by
// address"): our addition, natively and in our exe, not in the substitution
// build. PUX_CONNECT=host[:port] (the port 19900 by default) puts that server
// in the server list as if a broadcast had found it, which the original
// cannot do across a router: the server query (0x4041b0) also goes to that
// address, its answer (0x31) gets the host as typed for its address text,
// and the join (0x404400) with that text goes to that port. The menus are
// unchanged. Unset, the links behave as the original's.
namespace net_connect {
#ifdef PUX_SUBST
inline void query(void*) {}
inline bool info(const u8*, char*) { return false; }
inline u32 port(const char*, u32 port) { return port; }
#else
// After the broadcast, a 0x21 to the address (the client's socket, open:
// WSAStartup done). The host is resolved here on the main thread, as the
// join resolves (gethostbyname, then inet_addr), until it succeeds.
void query(void* client);
// The receive thread, for a 0x31 from `from` (a sockaddr_in): true, with the
// host's text written over `text` (0x20 bytes), if it came from the address.
bool info(const u8* from, char* text);
// The join's port: the address's for its text, else `port`.
u32 port(const char* addr, u32 port);
#endif
}  // namespace net_connect

}  // namespace pux::pue1::game
