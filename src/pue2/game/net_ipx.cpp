// The IPX links (src/game/net_ipx.h), ported from Pickup.exe's assembly
// (0x4011c0..0x402c90), and natively their vtables.
//
// The original builds every datagram header (9 bytes) and sockaddr_ipx (14
// bytes) on its stack; every byte it sends is written there first, so plain
// local buffers hold the same bytes. Where it leaves bytes unwritten that is
// said at the site.
#include "game/net_ipx.h"

#include "game/crt.h"

namespace pux::pue2::game {

namespace {

inline u8* bytes(void* p) { return static_cast<u8*>(p); }
// Unaligned words (headers inside a batch or a received datagram).
inline u32 ld32(const void* p) {
    u32 v;
    __builtin_memcpy(&v, p, 4);
    return v;
}
inline void st32(void* p, u32 v) { __builtin_memcpy(p, &v, 4); }
inline u16 ld16(const void* p) {
    u16 v;
    __builtin_memcpy(&v, p, 2);
    return v;
}

// A datagram header: u32 type, u32 sequence or size, u8 reliable.
inline void header(u8* d, u32 type, u32 seq, u8 reliable) {
    st32(d, type);
    st32(d + 4, seq);
    d[8] = reliable;
}

// The sockaddr_ipx every send builds inline: three dwords and a word zeroed,
// the family AF_IPX (6), the 10 bytes of network and node from `addr`, then
// htons of the socket number (#9, after the address is read) as its last word.
inline void sockaddr_ipx(u8* sa, const void* addr, u16 socket) {
    for (unsigned i = 0; i < ipx::kSockaddrIpx; ++i) sa[i] = 0;
    sa[0] = 6;
    for (unsigned i = 0; i < 10; ++i) sa[2 + i] = static_cast<const u8*>(addr)[i];
    const u16 s = sys::net_htons(socket);
    __builtin_memcpy(sa + 12, &s, 2);
}

// The links' other clock sequence, inlined by every elapsed-time test:
// QueryPerformanceFrequency, QueryPerformanceCounter, counter x -1000.0
// (0x43c490) / frequency on the x87, _ftol: minus now, in ms (net::now_ms's
// order and rounding, negated before the truncation).
inline i64 neg_now_ms() {
    i64 f = 0, t = 0;
    sys::qpf(&f);
    sys::qpc(&t);
#ifdef CC_PORTABLE
    return f ? static_cast<i64>(static_cast<double>(t) * -1000.0 / static_cast<double>(f)) : 0;
#else
    return msg_detail::ftol<long double>(static_cast<long double>(t) * static_cast<long double>(exe::ref<double>(0x43c490)) /
                                         static_cast<long double>(f));
#endif
}
// The elapsed time the tests compute: -then (neg, adc, neg) minus -now (sub,
// sbb), on 64 bits with wrap-around.
inline u64 elapsed(i64 then, i64 neg_now) { return (u64(0) - u64(then)) - u64(neg_now); }
// The resends' test (test, jl, jg, then the low word unsigned): the elapsed
// time above 1,000 ms as a signed 64-bit value.
inline bool past_1s(i64 then) { return i64(elapsed(then, neg_now_ms())) > 1000; }
// The timeouts' test, on the sbb's own flags (no test): js keeps, jg (SF = OF,
// ZF clear: the high word only) times out, else the low word above 10,000
// unsigned. It differs from a signed 64-bit compare only when the high word's
// subtraction overflows (an i64 gap past 2^63 ms), where it is reproduced.
inline bool past_10s(i64 then) {
    const i64 neg_now = neg_now_ms();
    const u64 a = u64(0) - u64(then), b = u64(neg_now);
    const u32 alo = u32(a), ahi = u32(a >> 32), blo = u32(b), bhi = u32(b >> 32);
    const u32 borrow = alo < blo ? 1u : 0u;
    const u32 hi = ahi - bhi - borrow, lo = alo - blo;
    const int64_t exact = int64_t(int32_t(ahi)) - int64_t(int32_t(bhi)) - int64_t(borrow);
    const bool sf = (hi >> 31) != 0, of = exact != int64_t(int32_t(hi)), zf = hi == 0;
    if (sf) return false;
    if (!zf && sf == of) return true;
    return lo > 10000;
}

// operator new (0x43b3d6) then the packet's constructor when it gave memory;
// on a null the original goes on writing through the null packet, and so does
// its port (the sites below write through what this returns).
inline u8* host_packet(void* h, u32 unacked) {
    void* m = ::operator new(net::kPktSize);
    return m ? bytes(net_host_packet_0x4010f0(m, h, unacked)) : nullptr;
}
inline u8* client_packet(void* c, u32 unacked) {
    void* m = ::operator new(net::kPktSize);
    return m ? bytes(net_client_packet_0x402d20(m, c, unacked)) : nullptr;
}
// A packet unlinked (0x402df0) and freed (0x43b3ca).
inline void packet_delete(u8* p) {
    net_packet_free_0x402df0(p);
    ::operator delete(p);
}
// The host's peer whose id is `id`, walked from +0x90.
inline u8* find_peer(void* h, u32 id) {
    for (u8* p = ptr<u8>(h, net::kHostPeers); p; p = ptr<u8>(p, net::kPeerNext))
        if (at<u32>(p, net::kPeerId) == id) return p;
    return nullptr;
}
// A peer removed as 0x4012b0 and 0x401ac0 inline it: its host's count
// lowered, its batch freed, unlinked (without a previous its host's +0x90
// gets its next), freed.
inline void peer_remove(u8* peer) {
    --at<u32>(ptr<u8>(peer, net::kPeerHost), net::kHostPeerCount);
    ::operator delete(ptr<void>(peer, ipx::kPeerBatch));
    if (u8* n = ptr<u8>(peer, net::kPeerNext)) at<u32>(n, net::kPeerPrev) = at<u32>(peer, net::kPeerPrev);
    if (u8* p = ptr<u8>(peer, net::kPeerPrev))
        at<u32>(p, net::kPeerNext) = at<u32>(peer, net::kPeerNext);
    else
        at<u32>(ptr<u8>(peer, net::kPeerHost), net::kHostPeers) = at<u32>(peer, net::kPeerNext);
    ::operator delete(peer);
}
// An event's text: msvcrt's _strdup (freed later by the game with operator
// delete, as in the original) and its length (repne scasb).
inline void event_text(u8* pkt, u32 str_addr) {
    char* s = crt::strdup(exe::str(str_addr));
    set_ptr(pkt, net::kPktData, s);
    at<u32>(pkt, net::kPktDataSize) = u32(crt::strlen(s));
}
// A sockaddr_ipx to the peer (+0x18, +0x24) / to the client's server (+0x50,
// +0x5c: its low word).
inline void peer_sockaddr(u8* sa, u8* peer) { sockaddr_ipx(sa, peer + ipx::kPeerAddr, at<u16>(peer, ipx::kPeerSocket)); }
inline void server_sockaddr(u8* sa, void* c) {
    sockaddr_ipx(sa, bytes(c) + ipx::kCliServerAddr, at<u16>(c, ipx::kCliServerSocket));
}
// The client's server timeout, inlined by its slots 0 and 1: event 0x18
// "Timeout" (0x44004c) queued and the client disconnected (0x4020f0), under
// the incoming queue's critical section.
inline void client_timeout(void* c) {
    if (!past_10s(at<i64>(c, net::kCliHeard))) return;
    void* cs = bytes(c) + ipx::kCliCsIn;
    sys::cs_enter(cs);
    u8* pkt = client_packet(c, 0);
    at<u32>(pkt, net::kPktType) = net::kEvServerGone;
    event_text(pkt, 0x44004c);
    ipxclient_disconnect_0x4020f0(c);
    sys::cs_leave(cs);
}

}  // namespace

// ---- IpxHost ----

void* PUX_THISCALL ipxhost_ctor_0x4011c0(void* h) {
    nethost_ctor_0x401040(h);
    static constexpr unsigned kZero[8] = {net::kHostPeerCount, net::kHostPeers,      net::kHostIn,      net::kHostUnacked,
                                          net::kHostThread,    net::kHostPingThread, net::kHostRecvBuf, net::kHostSendBuf};
    for (unsigned off : kZero) at<u32>(h, off) = 0;
    set_vtable(h, vt::ipxhost());
    at<u32>(h, net::kHostPeerMax) = 0x100;
    at<u32>(h, net::kHostSocket) = sys::kInvalidSocket;
    at<u32>(h, net::kHostBufSize) = 0x400;
    sys::cs_init(bytes(h) + net::kHostCsPeers);
    sys::cs_init(bytes(h) + net::kHostCsIn);
    sys::cs_init(bytes(h) + net::kHostCsUnacked);
    return h;
}

void* PUX_THISCALL ipxhost_delete_0x401250(void* h, u32 flags) {
    set_vtable(h, vt::ipxhost());
    ipxhost_close_0x4012b0(h);
    sys::cs_delete(bytes(h) + net::kHostCsUnacked);
    sys::cs_delete(bytes(h) + net::kHostCsIn);
    sys::cs_delete(bytes(h) + net::kHostCsPeers);
    set_vtable(h, vt::nethost());
    if (flags & 1) ::operator delete(h);
    return h;
}

void PUX_THISCALL ipxhost_close_0x4012b0(void* h) {
    // The ping thread first, then the receive thread (TerminateThread(h, 0),
    // CloseHandle). The PT-BR IpxHost never starts either.
    if (const u32 t = at<u32>(h, net::kHostPingThread)) {
        sys::terminate_thread(t, 0);
        sys::close_handle(at<u32>(h, net::kHostPingThread));
        at<u32>(h, net::kHostPingThread) = 0;
    }
    if (const u32 t = at<u32>(h, net::kHostThread)) {
        sys::terminate_thread(t, 0);
        sys::close_handle(at<u32>(h, net::kHostThread));
        at<u32>(h, net::kHostThread) = 0;
    }
    // Each peer, from the head: a disconnect (0x11, sequence 0, unreliable)
    // sent to it, then removed.
    while (u8* peer = ptr<u8>(h, net::kHostPeers)) {
        u8 hdr[net::kHeader], sa[ipx::kSockaddrIpx];
        header(hdr, net::kDisconnect, 0, 0);
        peer_sockaddr(sa, peer);
        sys::net_sendto(at<u32>(h, net::kHostSocket), hdr, net::kHeader, 0, sa, ipx::kSockaddrIpx);
        if (u8* p = ptr<u8>(h, net::kHostPeers)) peer_remove(p);
    }
    while (u8* p = ptr<u8>(h, net::kHostIn)) packet_delete(p);
    while (u8* p = ptr<u8>(h, net::kHostUnacked)) packet_delete(p);
    ::operator delete(ptr<void>(h, net::kHostSendBuf));
    at<u32>(h, net::kHostSendBuf) = 0;
    ::operator delete(ptr<void>(h, net::kHostRecvBuf));
    at<u32>(h, net::kHostRecvBuf) = 0;
    if (at<u32>(h, net::kHostSocket) != sys::kInvalidSocket) {
        sys::net_closesocket(at<u32>(h, net::kHostSocket));
        at<u32>(h, net::kHostSocket) = sys::kInvalidSocket;
    }
}

bool PUX_THISCALL ipxhost_receive_0x401480(void* h, void* msg) {
    ipxhost_timeouts_0x401ac0(h);
    ipxhost_resend_0x4017e0(h);
    void* cs_peers = bytes(h) + net::kHostCsPeers;
    void* cs_in = bytes(h) + net::kHostCsIn;
    sys::cs_enter(cs_peers);
    sys::cs_enter(cs_in);
    u8* p = ptr<u8>(h, net::kHostIn);
    while (p) {
        u8* next = ptr<u8>(p, net::kPktNext);
        if (at<u8>(p, net::kPktReliable)) {
            u8* peer = find_peer(h, at<u32>(p, net::kPktPeer));
            if (!peer) {  // from a peer gone: dropped
                packet_delete(p);
                p = next;
                continue;
            }
            if (at<u32>(p, net::kPktSeq) != at<u32>(peer, net::kPeerRecvSeq)) {  // not its turn: it waits
                p = next;
                continue;
            }
            ++at<u32>(peer, net::kPeerRecvSeq);
            // A reliable packet of type 0 is counted in but never handed out,
            // and stays queued (docs/game/network-protocol.md, "Quirks").
            if (at<u32>(p, net::kPktType) == 0) {
                p = next;
                continue;
            }
        }
        net_msg_free_0x401010(msg);
        at<u32>(msg, net::kMsgType) = at<u32>(p, net::kPktType);
        st32(bytes(msg) + net::kMsgPeer, at<u32>(p, net::kPktPeer));
        at<u32>(msg, net::kMsgSize) = at<u32>(p, net::kPktDataSize);
        at<u32>(msg, net::kMsgData) = at<u32>(p, net::kPktData);
        at<u32>(p, net::kPktData) = 0;
        at<u8>(msg, net::kMsgReliable) = at<u8>(p, net::kPktReliable);
        packet_delete(p);
        ++at<u32>(h, net::kHostMsgs);
        at<u32>(h, net::kHostMsgBytes) += at<u32>(msg, net::kMsgSize);
        break;  // p stays non-null: true
    }
    sys::cs_leave(cs_in);
    sys::cs_leave(cs_peers);
    return p != nullptr;
}

bool PUX_THISCALL ipxhost_send_0x401580(void* h, void* msg) {
    ipxhost_resend_0x4017e0(h);
    ipxhost_timeouts_0x401ac0(h);
    void* cs_peers = bytes(h) + net::kHostCsPeers;
    sys::cs_enter(cs_peers);
    u8* peer = find_peer(h, ld32(bytes(msg) + net::kMsgPeer));
    if (!peer) {
        sys::cs_leave(cs_peers);
        return false;
    }
    const u32 size = at<u32>(msg, net::kMsgSize);
    if (size + 9 > at<u32>(h, net::kHostBufSize)) {  // unsigned, as jbe
        sys::cs_leave(cs_peers);
        return false;
    }
    if (at<u8>(msg, net::kMsgReliable)) {
        // Alone, at once, with the peer's next sequence.
        u8* buf = ptr<u8>(h, net::kHostSendBuf);
        at<u32>(buf, 0) = at<u32>(msg, net::kMsgType);
        at<u32>(buf, 4) = at<u32>(peer, net::kPeerSendSeq);
        ++at<u32>(peer, net::kPeerSendSeq);
        at<u8>(buf, 8) = 1;
        crt::memcpy(ptr<u8>(h, net::kHostSendBuf) + net::kHeader, ptr<void>(msg, net::kMsgData), size);
        // A copy on the unacknowledged queue.
        void* cs_unacked = bytes(h) + net::kHostCsUnacked;
        sys::cs_enter(cs_unacked);
        u8* pkt = host_packet(h, 1);
        at<u32>(pkt, net::kPktType) = at<u32>(buf, 0);
        at<u32>(pkt, net::kPktSeq) = at<u32>(buf, 4);
        at<u8>(pkt, net::kPktReliable) = at<u8>(buf, 8);
        at<u32>(pkt, net::kPktDataSize) = at<u32>(msg, net::kMsgSize);
        set_ptr(pkt, net::kPktData, ::operator new(at<u32>(pkt, net::kPktDataSize)));
        crt::memcpy(ptr<void>(pkt, net::kPktData), ptr<void>(msg, net::kMsgData), at<u32>(pkt, net::kPktDataSize));
        at<u32>(pkt, net::kPktPeer) = at<u32>(peer, net::kPeerId);
        sys::cs_leave(cs_unacked);
        u8 sa[ipx::kSockaddrIpx];
        peer_sockaddr(sa, peer);
        sys::net_sendto(at<u32>(h, net::kHostSocket), ptr<u8>(h, net::kHostSendBuf), int32_t(at<u32>(msg, net::kMsgSize) + 9), 0,
                        sa, ipx::kSockaddrIpx);
        ++at<u32>(h, net::kHostSent);
        at<u32>(h, net::kHostSentBytes) += at<u32>(msg, net::kMsgSize);  // the payload only, not the header
    } else {
        // Into the peer's batch, flushed first (slot 2, every peer's) if it
        // would not fit.
        if (at<u32>(peer, ipx::kPeerBatchLen) + size + 9 > at<u32>(h, net::kHostBufSize)) vcall(h, 2);
        u8* d = ptr<u8>(peer, ipx::kPeerBatch) + at<u32>(peer, ipx::kPeerBatchLen);
        header(d, at<u32>(msg, net::kMsgType), at<u32>(msg, net::kMsgSize), 0);
        crt::memcpy(ptr<u8>(peer, ipx::kPeerBatch) + at<u32>(peer, ipx::kPeerBatchLen) + net::kHeader, ptr<void>(msg, net::kMsgData),
                    at<u32>(msg, net::kMsgSize));
        at<u32>(peer, ipx::kPeerBatchLen) += at<u32>(msg, net::kMsgSize) + 9;
    }
    sys::cs_leave(cs_peers);
    return true;
}

void PUX_THISCALL ipxhost_resend_0x4017e0(void* h) {
    u8* buf = ptr<u8>(h, net::kHostSendBuf);  // read before the locks; the payload goes to +0xb0 read again
    void* cs_peers = bytes(h) + net::kHostCsPeers;
    void* cs_unacked = bytes(h) + net::kHostCsUnacked;
    sys::cs_enter(cs_peers);
    sys::cs_enter(cs_unacked);
    u8* p = ptr<u8>(h, net::kHostUnacked);
    while (p) {
        u8* next = ptr<u8>(p, net::kPktNext);
        // A packet of neither link has no time to test (never on this queue).
        if ((at<u32>(p, net::kPktHost) || at<u32>(p, net::kPktClient)) && past_1s(at<i64>(p, net::kPktTime))) {
            u8* peer = find_peer(h, at<u32>(p, net::kPktPeer));
            if (!peer) {
                packet_delete(p);
            } else {
                if (at<u32>(p, net::kPktHost) || at<u32>(p, net::kPktClient)) at<i64>(p, net::kPktTime) = net::now_ms();
                at<u32>(buf, 0) = at<u32>(p, net::kPktType);
                at<u32>(buf, 4) = at<u32>(p, net::kPktSeq);
                at<u8>(buf, 8) = at<u8>(p, net::kPktReliable);
                crt::memcpy(ptr<u8>(h, net::kHostSendBuf) + net::kHeader, ptr<void>(p, net::kPktData), at<u32>(p, net::kPktDataSize));
                u8 sa[ipx::kSockaddrIpx];
                peer_sockaddr(sa, peer);
                // Not counted in +0xc / +0x10.
                sys::net_sendto(at<u32>(h, net::kHostSocket), ptr<u8>(h, net::kHostSendBuf),
                                int32_t(at<u32>(p, net::kPktDataSize) + 9), 0, sa, ipx::kSockaddrIpx);
            }
        }
        p = next;
    }
    sys::cs_leave(cs_unacked);
    sys::cs_leave(cs_peers);
}

void PUX_THISCALL ipxhost_flush_0x401a10(void* h) {
    // No critical section taken.
    for (u8* peer = ptr<u8>(h, net::kHostPeers); peer; peer = ptr<u8>(peer, net::kPeerNext)) {
        if (!at<u32>(peer, ipx::kPeerBatchLen)) continue;
        u8 sa[ipx::kSockaddrIpx];
        peer_sockaddr(sa, peer);
        sys::net_sendto(at<u32>(h, net::kHostSocket), ptr<u8>(peer, ipx::kPeerBatch), int32_t(at<u32>(peer, ipx::kPeerBatchLen)), 0,
                        sa, ipx::kSockaddrIpx);
        ++at<u32>(h, net::kHostSent);
        at<u32>(h, net::kHostSentBytes) += at<u32>(peer, ipx::kPeerBatchLen);
        at<u32>(peer, ipx::kPeerBatchLen) = 0;
    }
}

void PUX_THISCALL ipxhost_timeouts_0x401ac0(void* h) {
    void* cs_peers = bytes(h) + net::kHostCsPeers;
    sys::cs_enter(cs_peers);
    u8* peer = ptr<u8>(h, net::kHostPeers);
    while (peer) {
        u8* next = ptr<u8>(peer, net::kPeerNext);
        if (past_10s(at<i64>(peer, ipx::kPeerHeard))) {
            // Event 0x16 "Timeout" (0x44004c) with the peer's id, for the game.
            void* cs_in = bytes(h) + net::kHostCsIn;
            sys::cs_enter(cs_in);
            u8* pkt = host_packet(h, 0);
            at<u32>(pkt, net::kPktType) = net::kEvGone;
            at<u32>(pkt, net::kPktPeer) = at<u32>(peer, net::kPeerId);
            event_text(pkt, 0x44004c);
            sys::cs_leave(cs_in);
            peer_remove(peer);
        }
        peer = next;
    }
    sys::cs_leave(cs_peers);
}

// ---- IpxClient ----

void* PUX_THISCALL ipxclient_ctor_0x401c20(void* c) {
    set_vtable(c, vt::ipxclient());
    at<u8>(c, net::kCliDisconnected) = 0;
    at<u8>(c, net::kCliConnected) = 0;
    at<u32>(c, net::kCliIn) = 0;
    at<u32>(c, net::kCliUnacked) = 0;
    at<u32>(c, net::kCliThread) = 0;
    at<u32>(c, net::kCliSocket) = sys::kInvalidSocket;
    at<u32>(c, net::kCliBatchLen) = 0;
    at<u32>(c, net::kCliBufSize) = 0x400;
    at<u32>(c, net::kCliRecvBuf) = 0;
    at<u32>(c, net::kCliSendBuf) = 0;
    at<u32>(c, net::kCliBatch) = 0;
    at<i64>(c, net::kCliHeard) = net::now_ms();
    at<u32>(c, ipx::kCliServerAddr) = 0;
    at<u32>(c, ipx::kCliServerAddr + 4) = 0;
    at<u16>(c, ipx::kCliServerAddr + 8) = 0;
    at<u32>(c, ipx::kCliServerSocket) = 0;
    sys::cs_init(bytes(c) + ipx::kCliCsIn);
    sys::cs_init(bytes(c) + ipx::kCliCsUnacked);
    return c;
}

void* PUX_THISCALL ipxclient_delete_0x401cc0(void* c, u32 flags) {
    set_vtable(c, vt::ipxclient());
    ipxclient_close_0x4021a0(c);
    sys::cs_delete(bytes(c) + ipx::kCliCsUnacked);
    sys::cs_delete(bytes(c) + ipx::kCliCsIn);
    set_vtable(c, vt::netclient());
    if (flags & 1) ::operator delete(c);
    return c;
}

bool PUX_THISCALL ipxclient_query_0x401d20(void* c, u32 port) {
    if (at<u32>(c, net::kCliSocket) == sys::kInvalidSocket) return false;
    u8 hdr[net::kHeader], sa[ipx::kSockaddrIpx];
    header(hdr, net::kQuery, 0, 0);
    // Network 0 (this one), node ff:ff:ff:ff:ff:ff (every node).
    static constexpr u8 kBroadcast[10] = {0, 0, 0, 0, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
    sockaddr_ipx(sa, kBroadcast, u16(port));
    // flags 4: MSG_DONTROUTE.
    return sys::net_sendto(at<u32>(c, net::kCliSocket), hdr, net::kHeader, 4, sa, ipx::kSockaddrIpx) == 9;
}

bool PUX_THISCALL ipxclient_open_0x401db0(void* c) {
    u8 wsadata[0x190];
    if (sys::wsa_startup(2, wsadata) != 0) return false;
    // socket(AF_IPX 6, SOCK_DGRAM 2, NSPROTO_IPX 1000).
    const u32 s = sys::net_socket(6, 2, 0x3e8);
    at<u32>(c, net::kCliSocket) = s;
    if (s == sys::kInvalidSocket) return false;
    // SO_BROADCAST (0x20) at SOL_SOCKET (0xffff); the result is not checked.
    const u32 on = 1;
    sys::net_setsockopt(s, 0xffff, 0x20, &on, 4);
    // Bound to any socket number: a sockaddr_ipx, all zero but its family,
    // passed with length 0x10: its last two bytes are the original's stack,
    // never written (left unwritten here too).
    u8 sa[0x10];
    for (unsigned i = 0; i < ipx::kSockaddrIpx; ++i) sa[i] = 0;
    sa[0] = 6;
    if (sys::net_bind(at<u32>(c, net::kCliSocket), sa, 0x10) == sys::kSocketError) return false;
    set_ptr(c, net::kCliRecvBuf, ::operator new(at<u32>(c, net::kCliBufSize)));
    set_ptr(c, net::kCliSendBuf, ::operator new(at<u32>(c, net::kCliBufSize)));
    set_ptr(c, net::kCliBatch, ::operator new(at<u32>(c, net::kCliBufSize)));
    u32 tid = 0;
    at<u32>(c, net::kCliThread) = sys::create_thread(&ipxclient_thread_0x401eb0, c, &tid);
    return true;
}

u32 PUX_STDCALL ipxclient_thread_0x401eb0(void* c) {
    ipxclient_receive_0x4022c0(c);
    return 1;
}

bool PUX_THISCALL ipxclient_open_disconnected_0x401ed0(void* c) {
    if (!at<u8>(c, net::kCliDisconnected) && !at<u8>(c, net::kCliConnected) && !ipxclient_open_0x401db0(c)) {
        vcall(c, 5);
        return false;
    }
    ipxclient_disconnect_0x4020f0(c);
    return true;
}

bool PUX_THISCALL ipxclient_connect_0x401f00(void* c, const char* addr, u32 port) {
    if (!at<u8>(c, net::kCliDisconnected) && !at<u8>(c, net::kCliConnected) && !ipxclient_open_0x401db0(c)) {
        vcall(c, 5);
        return false;
    }
    ipxclient_disconnect_0x4020f0(c);
    if (crt::strlen(addr) != 0x15) return false;
    if (addr[8] != ':') return false;
    // Each pair of characters through a 3-byte buffer and strtol(…, 0, 16),
    // keeping its low byte: 4 of network, the ':' skipped, 6 of node. Nothing
    // checks that they are hex digits.
    char pair[3];
    pair[2] = 0;
    u8 net_node[10];
    const char* s = addr;
    for (unsigned i = 0; i < 4; ++i, s += 2) {
        pair[0] = s[0];
        pair[1] = s[1];
        net_node[i] = u8(crt::strtol(pair, nullptr, 16));
    }
    ++s;
    for (unsigned i = 0; i < 6; ++i, s += 2) {
        pair[0] = s[0];
        pair[1] = s[1];
        net_node[4 + i] = u8(crt::strtol(pair, nullptr, 16));
    }
    at<u32>(c, net::kCliSendSeq) = 0;
    at<u32>(c, net::kCliRecvSeq) = 1;
    for (unsigned i = 0; i < 10; ++i) at<u8>(c, ipx::kCliServerAddr + i) = net_node[i];
    at<u32>(c, ipx::kCliServerSocket) = port;  // the whole word
    at<i64>(c, net::kCliHeard) = net::now_ms();
    // The connect (0x22), reliable, with sequence 0; a copy (no payload) on
    // the unacknowledged queue.
    u8 hdr[net::kHeader];
    header(hdr, net::kConnect, at<u32>(c, net::kCliSendSeq), 1);
    ++at<u32>(c, net::kCliSendSeq);
    void* cs_unacked = bytes(c) + ipx::kCliCsUnacked;
    sys::cs_enter(cs_unacked);
    u8* pkt = client_packet(c, 1);
    at<u32>(pkt, net::kPktType) = ld32(hdr);
    at<u32>(pkt, net::kPktSeq) = ld32(hdr + 4);
    at<u8>(pkt, net::kPktReliable) = hdr[8];
    at<u32>(pkt, net::kPktDataSize) = 0;
    at<u32>(pkt, net::kPktData) = 0;
    sys::cs_leave(cs_unacked);
    u8 sa[ipx::kSockaddrIpx];
    server_sockaddr(sa, c);
    sys::net_sendto(at<u32>(c, net::kCliSocket), hdr, net::kHeader, 0, sa, ipx::kSockaddrIpx);
    return true;  // whatever sendto returned
}

void PUX_THISCALL ipxclient_disconnect_0x4020f0(void* c) {
    if (at<u8>(c, net::kCliConnected)) {
        u8 hdr[net::kHeader], sa[ipx::kSockaddrIpx];
        header(hdr, net::kDisconnect, 0, 0);
        server_sockaddr(sa, c);
        sys::net_sendto(at<u32>(c, net::kCliSocket), hdr, net::kHeader, 0, sa, ipx::kSockaddrIpx);
        at<u8>(c, net::kCliDisconnected) = 1;
    }
    // Without the unacknowledged queue's critical section (the receive
    // thread calls this under the incoming queue's).
    while (u8* p = ptr<u8>(c, net::kCliUnacked)) packet_delete(p);
    at<u8>(c, net::kCliConnected) = 0;
}

void PUX_THISCALL ipxclient_close_0x4021a0(void* c) {
    if (const u32 t = at<u32>(c, net::kCliThread)) {
        sys::terminate_thread(t, 0);
        sys::close_handle(at<u32>(c, net::kCliThread));
        at<u32>(c, net::kCliThread) = 0;
    }
    while (u8* p = ptr<u8>(c, net::kCliIn)) packet_delete(p);
    while (u8* p = ptr<u8>(c, net::kCliUnacked)) packet_delete(p);
    ::operator delete(ptr<void>(c, net::kCliBatch));
    at<u32>(c, net::kCliBatch) = 0;
    ::operator delete(ptr<void>(c, net::kCliSendBuf));
    at<u32>(c, net::kCliSendBuf) = 0;
    ::operator delete(ptr<void>(c, net::kCliRecvBuf));
    at<u32>(c, net::kCliRecvBuf) = 0;
    if (at<u32>(c, net::kCliSocket) != sys::kInvalidSocket) {
        if (at<u8>(c, net::kCliConnected)) {
            u8 hdr[net::kHeader], sa[ipx::kSockaddrIpx];
            header(hdr, net::kDisconnect, 0, 0);
            server_sockaddr(sa, c);
            sys::net_sendto(at<u32>(c, net::kCliSocket), hdr, net::kHeader, 0, sa, ipx::kSockaddrIpx);
        }
        sys::net_closesocket(at<u32>(c, net::kCliSocket));
        at<u32>(c, net::kCliSocket) = sys::kInvalidSocket;
    }
    at<u8>(c, net::kCliDisconnected) = 0;
    at<u8>(c, net::kCliConnected) = 0;
}

void PUX_THISCALL ipxclient_receive_0x4022c0(void* c) {
    for (;;) {
        // The sender's sockaddr_ipx; ntohs (#15) is passed the dword at its
        // +0xc, whose upper half is the original's stack beyond it (only the
        // low word counts).
        u8 from[0x10];
        int32_t fromlen = ipx::kSockaddrIpx;
        int32_t n = sys::net_recvfrom(at<u32>(c, net::kCliSocket), ptr<void>(c, net::kCliRecvBuf), int32_t(at<u32>(c, net::kCliBufSize)), 0,
                                      from, &fromlen);
        if (n == sys::kSocketError) return;
        u8* m = ptr<u8>(c, net::kCliRecvBuf);
        // From the server: its network and node (rep cmpsw, 5 words) and its
        // socket number (+0x5c, the whole word, against ntohs's low word).
        bool from_server = false;
        bool same = true;
        for (unsigned i = 0; i < 10; ++i)
            if (at<u8>(c, ipx::kCliServerAddr + i) != from[2 + i]) same = false;
        if (same && at<u32>(c, ipx::kCliServerSocket) == u32(sys::net_ntohs(ld16(from + 12)))) {
            from_server = true;
            at<i64>(c, net::kCliHeard) = net::now_ms();
        }
        // Every reliable datagram acknowledged first (0x12, its sequence), to
        // whoever sent it.
        if (m[8]) {
            u8 ack[net::kHeader];
            header(ack, net::kAck, ld32(m + 4), 0);
            sys::net_sendto(at<u32>(c, net::kCliSocket), ack, net::kHeader, 0, from, ipx::kSockaddrIpx);
        }
        if (n <= 0) continue;
        for (;;) {
            const u32 type = ld32(m);
            if (type == net::kDisconnect) {
                if (from_server) {
                    // Event 0x18 "Server shutdown." (0x440054), then
                    // disconnected (a 0x11 back if connected), all under the
                    // incoming queue's critical section.
                    void* cs_in = bytes(c) + ipx::kCliCsIn;
                    sys::cs_enter(cs_in);
                    u8* pkt = client_packet(c, 0);
                    at<u32>(pkt, net::kPktType) = net::kEvServerGone;
                    event_text(pkt, 0x440054);
                    ipxclient_disconnect_0x4020f0(c);
                    sys::cs_leave(cs_in);
                }
            } else if (type == net::kAck) {
                if (from_server) {
                    void* cs_unacked = bytes(c) + ipx::kCliCsUnacked;
                    sys::cs_enter(cs_unacked);
                    u8* p = ptr<u8>(c, net::kCliUnacked);
                    while (p) {
                        u8* next = ptr<u8>(p, net::kPktNext);
                        if (at<u32>(p, net::kPktSeq) == ld32(m + 4)) packet_delete(p);
                        p = next;
                    }
                    sys::cs_leave(cs_unacked);
                    // The sequence zeroed in the received datagram: read
                    // below as the message's size, it ends the datagram.
                    st32(m + 4, 0);
                }
            } else if (type == net::kPing) {
                // Answered to any sender.
                u8 pong[net::kHeader];
                header(pong, net::kPong, 0, 0);
                sys::net_sendto(at<u32>(c, net::kCliSocket), pong, net::kHeader, 0, from, ipx::kSockaddrIpx);
            } else if (type == net::kAccepted) {
                // From any sender: event 0x17, connected.
                void* cs_in = bytes(c) + ipx::kCliCsIn;
                sys::cs_enter(cs_in);
                u8* pkt = client_packet(c, 0);
                at<u32>(pkt, net::kPktType) = net::kEvAccepted;
                sys::cs_leave(cs_in);
                at<u8>(c, net::kCliConnected) = 1;
            } else if (from_server || type == net::kServerInfo) {
                if (type == net::kServerInfo) {
                    // The info's address text (+0x13 of the payload) becomes
                    // the sender's "network:node" in hex (0x440020); the
                    // datagram's length is not checked.
                    crt::sprintf(reinterpret_cast<char*>(m + net::kHeader + 0x13), exe::str(0x440020), from[2], from[3], from[4], from[5],
                                 from[6], from[7], from[8], from[9], from[10], from[11]);
                }
                // Queued for the game unchanged: a reliable one's payload is
                // the rest of the datagram, an unreliable one's its size (0:
                // the rest); none allocated for an empty payload.
                void* cs_in = bytes(c) + ipx::kCliCsIn;
                sys::cs_enter(cs_in);
                u8* pkt = client_packet(c, 0);
                at<u32>(pkt, net::kPktType) = ld32(m);
                at<u32>(pkt, net::kPktSeq) = ld32(m + 4);
                at<u8>(pkt, net::kPktReliable) = m[8];
                u32 size = 0;
                if (!m[8]) size = ld32(m + 4);
                if (m[8] || size == 0) size = u32(n - 9);
                if (size) {
                    set_ptr(pkt, net::kPktData, ::operator new(size));
                    at<u32>(pkt, net::kPktDataSize) = size;
                    crt::memcpy(ptr<void>(pkt, net::kPktData), m + net::kHeader, size);
                }
                sys::cs_leave(cs_in);
            }
            // The next message of the datagram: none after a reliable one or
            // one of size 0, or past its end.
            if (m[8]) break;
            const u32 size = ld32(m + 4);
            if (!size) break;
            n = int32_t(u32(n) + (0xfffffff7u - size));
            m = m + size + 9;
            if (n <= 0) break;
        }
    }
}

bool PUX_THISCALL ipxclient_receive_0x4026a0(void* c, void* msg) {
    if (at<u8>(c, net::kCliConnected)) {
        client_timeout(c);
        ipxclient_resend_0x402ac0(c);
    }
    void* cs_in = bytes(c) + ipx::kCliCsIn;
    sys::cs_enter(cs_in);
    u8* p = ptr<u8>(c, net::kCliIn);
    if (at<u8>(c, net::kCliConnected)) {
        // Unreliable ones at once; reliable ones in sequence (signed compare):
        // older duplicates dropped, later ones wait. A reliable one of type 0
        // is counted in but stays queued.
        while (p) {
            u8* next = ptr<u8>(p, net::kPktNext);
            if (!at<u8>(p, net::kPktReliable)) break;
            const int32_t seq = int32_t(at<u32>(p, net::kPktSeq)), want = int32_t(at<u32>(c, net::kCliRecvSeq));
            if (seq < want) {
                packet_delete(p);
            } else if (seq == want) {
                at<u32>(c, net::kCliRecvSeq) = u32(want + 1);
                if (at<u32>(p, net::kPktType) != 0) break;
            }
            p = next;
        }
    }
    // Not connected: the head is handed out, whatever it is.
    if (!p) {
        sys::cs_leave(cs_in);
        return false;
    }
    net_msg_free_0x401010(msg);
    at<u32>(msg, net::kMsgType) = at<u32>(p, net::kPktType);
    st32(bytes(msg) + net::kMsgPeer, 0);
    at<u32>(msg, net::kMsgSize) = at<u32>(p, net::kPktDataSize);
    at<u32>(msg, net::kMsgData) = at<u32>(p, net::kPktData);
    at<u32>(p, net::kPktData) = 0;
    at<u8>(msg, net::kMsgReliable) = at<u8>(p, net::kPktReliable);
    packet_delete(p);
    sys::cs_leave(cs_in);
    ++at<u32>(c, net::kCliMsgs);
    at<u32>(c, net::kCliMsgBytes) += at<u32>(msg, net::kMsgSize);
    return true;
}

bool PUX_THISCALL ipxclient_send_0x402840(void* c, void* msg) {
    if (!at<u8>(c, net::kCliConnected)) return false;
    // A timeout here disconnects, and the message still goes out below.
    client_timeout(c);
    ipxclient_resend_0x402ac0(c);
    const u32 size = at<u32>(msg, net::kMsgSize);
    if (size + 9 > at<u32>(c, net::kCliBufSize)) return false;  // unsigned, as jbe
    if (at<u8>(msg, net::kMsgReliable)) {
        u8* buf = ptr<u8>(c, net::kCliSendBuf);
        at<u32>(buf, 0) = at<u32>(msg, net::kMsgType);
        at<u32>(buf, 4) = at<u32>(c, net::kCliSendSeq);
        ++at<u32>(c, net::kCliSendSeq);
        at<u8>(buf, 8) = 1;
        crt::memcpy(ptr<u8>(c, net::kCliSendBuf) + net::kHeader, ptr<void>(msg, net::kMsgData), at<u32>(msg, net::kMsgSize));
        void* cs_unacked = bytes(c) + ipx::kCliCsUnacked;
        sys::cs_enter(cs_unacked);
        u8* pkt = client_packet(c, 1);
        at<u32>(pkt, net::kPktType) = at<u32>(buf, 0);
        at<u32>(pkt, net::kPktSeq) = at<u32>(buf, 4);
        at<u8>(pkt, net::kPktReliable) = at<u8>(buf, 8);
        at<u32>(pkt, net::kPktDataSize) = at<u32>(msg, net::kMsgSize);
        set_ptr(pkt, net::kPktData, ::operator new(at<u32>(pkt, net::kPktDataSize)));
        crt::memcpy(ptr<void>(pkt, net::kPktData), ptr<void>(msg, net::kMsgData), at<u32>(pkt, net::kPktDataSize));
        sys::cs_leave(cs_unacked);
        u8 sa[ipx::kSockaddrIpx];
        server_sockaddr(sa, c);
        sys::net_sendto(at<u32>(c, net::kCliSocket), ptr<u8>(c, net::kCliSendBuf), int32_t(at<u32>(msg, net::kMsgSize) + 9), 0, sa,
                        ipx::kSockaddrIpx);
        ++at<u32>(c, net::kCliSent);
        at<u32>(c, net::kCliSentBytes) += at<u32>(msg, net::kMsgSize);  // the payload only
        return true;
    }
    if (at<u32>(c, net::kCliBatchLen) + size + 9 > at<u32>(c, net::kCliBufSize)) vcall(c, 2);
    u8* d = ptr<u8>(c, net::kCliBatch) + at<u32>(c, net::kCliBatchLen);
    header(d, at<u32>(msg, net::kMsgType), at<u32>(msg, net::kMsgSize), 0);
    crt::memcpy(ptr<u8>(c, net::kCliBatch) + at<u32>(c, net::kCliBatchLen) + net::kHeader, ptr<void>(msg, net::kMsgData),
                at<u32>(msg, net::kMsgSize));
    at<u32>(c, net::kCliBatchLen) += at<u32>(msg, net::kMsgSize) + 9;
    return true;
}

void PUX_THISCALL ipxclient_resend_0x402ac0(void* c) {
    u8* buf = ptr<u8>(c, net::kCliSendBuf);  // read before the lock; the payload goes to +0x34 read again
    void* cs_unacked = bytes(c) + ipx::kCliCsUnacked;
    sys::cs_enter(cs_unacked);
    for (u8* p = ptr<u8>(c, net::kCliUnacked); p; p = ptr<u8>(p, net::kPktNext)) {
        if (!at<u32>(p, net::kPktHost) && !at<u32>(p, net::kPktClient)) continue;
        if (!past_1s(at<i64>(p, net::kPktTime))) continue;
        if (at<u32>(p, net::kPktHost) || at<u32>(p, net::kPktClient)) at<i64>(p, net::kPktTime) = net::now_ms();
        at<u32>(buf, 0) = at<u32>(p, net::kPktType);
        at<u32>(buf, 4) = at<u32>(p, net::kPktSeq);
        at<u8>(buf, 8) = at<u8>(p, net::kPktReliable);
        crt::memcpy(ptr<u8>(c, net::kCliSendBuf) + net::kHeader, ptr<void>(p, net::kPktData), at<u32>(p, net::kPktDataSize));
        u8 sa[ipx::kSockaddrIpx];
        server_sockaddr(sa, c);
        // Not counted in +0xc / +0x10.
        sys::net_sendto(at<u32>(c, net::kCliSocket), ptr<u8>(c, net::kCliSendBuf), int32_t(at<u32>(p, net::kPktDataSize) + 9), 0, sa,
                        ipx::kSockaddrIpx);
    }
    sys::cs_leave(cs_unacked);
}

void PUX_THISCALL ipxclient_flush_0x402c90(void* c) {
    // No socket check: with none (-1) sendto fails.
    if (!at<u32>(c, net::kCliBatchLen)) return;
    u8 sa[ipx::kSockaddrIpx];
    server_sockaddr(sa, c);
    sys::net_sendto(at<u32>(c, net::kCliSocket), ptr<u8>(c, net::kCliBatch), int32_t(at<u32>(c, net::kCliBatchLen)), 0, sa,
                    ipx::kSockaddrIpx);
    ++at<u32>(c, net::kCliSent);
    at<u32>(c, net::kCliSentBytes) += at<u32>(c, net::kCliBatchLen);
    at<u32>(c, net::kCliBatchLen) = 0;
}

// ---- the native vtables ----
#ifndef PUX_SUBST
namespace vt {
#define PUX_IPX(f) ::pux::pue2::game::slot(&f)
void* const kIpxHost[6] = {PUX_IPX(ipxhost_receive_0x401480), PUX_IPX(ipxhost_send_0x401580),
                           PUX_IPX(ipxhost_flush_0x401a10),   PUX_IPX(ipxhost_delete_0x401250),
                           PUX_IPX(net_host_set_max_0x4012a0), PUX_IPX(ipxhost_close_0x4012b0)};
void* const kIpxClient[7] = {PUX_IPX(ipxclient_receive_0x4026a0),           PUX_IPX(ipxclient_send_0x402840),
                             PUX_IPX(ipxclient_flush_0x402c90),             PUX_IPX(ipxclient_delete_0x401cc0),
                             PUX_IPX(ipxclient_open_disconnected_0x401ed0), PUX_IPX(ipxclient_close_0x4021a0),
                             PUX_IPX(ipxclient_query_0x401d20)};
#undef PUX_IPX
}  // namespace vt
#endif

}  // namespace pux::pue2::game
