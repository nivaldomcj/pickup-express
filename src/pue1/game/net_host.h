// The network links of Pickup.exe (milestone 7.3), ported from the assembly:
// the host side, NetHost (base, vtable 0x43d478) and UdpHost (vtable
// 0x43d4ec, 0xfc bytes): 0x401040, 0x4010d0, 0x401320 and 0x402e70..0x403f80.
// The protocol, the fields and the quirks: docs/game/network-protocol.md; the
// layouts and the shared helpers: net.h. Slot functions are thiscall
// (PUX_THISCALL) so they can sit in our vtables (net_host.cpp); the thread
// procedures are stdcall (sys::ThreadProc).
//
// The receive thread (0x403320) and the ping thread (0x4030b0) run our code
// on their own threads and share the host's fields with the main thread
// under the host's three critical sections, as the original: +0xb4 the peers,
// +0xcc the incoming queue, +0xe4 the unacknowledged queue. Datagram headers
// sit at any byte offset in the buffers, so they are read and written with
// net_host_detail::ld32 / st32.
#pragma once

#include "game/net.h"

namespace pux::pue1::game {

namespace net_host_detail {
inline u32 ld32(const void* p) {
    u32 v;
    __builtin_memcpy(&v, p, 4);
    return v;
}
inline void st32(void* p, u32 v) { __builtin_memcpy(p, &v, 4); }
inline u8* cs(void* h, unsigned off) { return static_cast<u8*>(h) + off; }
// A datagram header: u32 type, u32 sequence or size, u8 reliable.
inline void header(u8* b, u32 type, u32 seq, u8 reliable) {
    st32(b, type);
    st32(b + 4, seq);
    b[8] = reliable;
}
// A sockaddr_in (0x10): AF_INET, the port (network order), the address, 8 zeros.
inline void addr_in(u8* sa, u32 addr, u16 port_net) {
    sa[0] = 2;
    sa[1] = 0;
    __builtin_memcpy(sa + 2, &port_net, 2);
    st32(sa + 4, addr);
    st32(sa + 8, 0);
    st32(sa + 12, 0);
}
// The peer whose id (+0xc) is `id` (the host's +0x90 list), or null.
inline u8* peer_by_id(void* h, u32 id) {
    u8* p = ptr<u8>(h, net::kHostPeers);
    while (p && at<u32>(p, net::kPeerId) != id) p = ptr<u8>(p, net::kPeerNext);
    return p;
}
// 0x403160, 0x40377d, 0x403f80 (inlined in each): a peer taken out: its host's
// count (+0x88) lowered, its batch buffer freed, unlinked (without a previous,
// its host's list head becomes its next), freed.
inline void peer_remove(u8* peer) {
    u8* host = ptr<u8>(peer, net::kPeerHost);
    at<u32>(host, net::kHostPeerCount) -= 1;
    ::operator delete(ptr<void>(peer, net::kPeerBatch));
    if (u8* n = ptr<u8>(peer, net::kPeerNext)) at<u32>(n, net::kPeerPrev) = at<u32>(peer, net::kPeerPrev);
    if (u8* p = ptr<u8>(peer, net::kPeerPrev)) {
        at<u32>(p, net::kPeerNext) = at<u32>(peer, net::kPeerNext);
    } else {
        at<u32>(ptr<u8>(peer, net::kPeerHost), net::kHostPeers) = at<u32>(peer, net::kPeerNext);
    }
    ::operator delete(peer);
}
// A new packet (operator new 0x38, 0x4010f0 when not null) on the host's
// incoming (unacked 0) or unacknowledged queue. The original writes through
// the result even when operator new returned null.
inline u8* new_packet(void* h, u32 unacked) {
    void* m = ::operator new(net::kPktSize);
    return m ? static_cast<u8*>(net_host_packet_0x4010f0(m, h, unacked)) : nullptr;
}
// The event 0x16 a host's game gets when a peer leaves ("Shutdown", 0x441014)
// or times out ("Timeout", 0x44104c): type, the peer's id, the text strdup'ed
// (msvcrt, 0x43d320) without its NUL counted. +0x4 and +0x8 stay 0.
inline void event_gone(void* h, u8* peer, const char* text) {
    u8* pkt = new_packet(h, 0);
    at<u32>(pkt, net::kPktType) = net::kEvGone;
    at<u32>(pkt, net::kPktPeer) = at<u32>(peer, net::kPeerId);
    char* s = crt::strdup(text);
    set_ptr(pkt, net::kPktData, s);
    at<u32>(pkt, net::kPktDataSize) = crt::strlen(s);
}
// The resend and timeout checks' clock (0x403cc0, 0x403f80): as net::now_ms
// (QPF, then QPC) but with -1000.0 (0x43d498), so minus the time in ms.
inline i64 neg_now_ms() {
    i64 f = 0, t = 0;
    sys::qpf(&f);
    sys::qpc(&t);
#ifdef CC_PORTABLE
    return f ? static_cast<i64>(static_cast<double>(t) * -1000.0 / static_cast<double>(f)) : 0;
#else
    return msg_detail::ftol<long double>(static_cast<long double>(t) * static_cast<long double>(exe::ref<double>(0x43d498)) /
                                         static_cast<long double>(f));
#endif
}
// 0x403f80's test of a peer's age: -heard (neg, adc, neg) - -now (sub, sbb),
// then `js` keep, `jg` drop (on sbb's flags: overflow counts, unlike a plain
// signed compare), else the low word unsigned above `limit`.
inline bool sbb_older(i64 heard, i64 neg_now, u32 limit) {
    const uint64_t a = 0 - static_cast<uint64_t>(heard);
    const uint64_t b = static_cast<uint64_t>(neg_now);
    const u32 alo = u32(a), ahi = u32(a >> 32), blo = u32(b), bhi = u32(b >> 32);
    const u32 lo = alo - blo;
    const u32 borrow = alo < blo ? 1u : 0u;
    const u32 hi = ahi - bhi - borrow;
    const bool sf = int32_t(hi) < 0;
    if (sf) return false;  // js
    const bool zf = hi == 0;
    const bool of = int64_t(int32_t(ahi)) - int64_t(int32_t(bhi)) - int64_t(borrow) != int64_t(int32_t(hi));
    if (!zf && sf == of) return true;  // jg
    return lo > limit;                 // jbe keeps
}
}  // namespace net_host_detail

// ---- NetHost (base) ----
// Out of line (net_host.cpp): the IPX host (net_ipx.h) declares and calls
// them too.

// 0x401040: the base constructor: the base vtable (0x43d478) and the server
// info +0x14..+0x86 cleared (0x1c dwords, a word, a byte). The counters
// +0x4..+0x10 are never initialised by any host constructor (quirk: they
// start with what the heap held). Called (not inlined) by 0x402e70 and 0x401240.
void* PUX_THISCALL nethost_ctor_0x401040(void* h);
// 0x4010d0 (flags): the base's slot 3, scalar deleting destructor: the base
// vtable, freed (operator delete 0x43c9aa) with flag 1.
void* PUX_THISCALL nethost_delete_0x4010d0(void* h, u32 flags);
// 0x401320 (n): the hosts' slot 4 (UdpHost and IpxHost): the peer limit +0x8c.
void PUX_THISCALL net_host_set_max_0x401320(void* h, u32 n);

// ---- UdpHost ----

inline void PUX_THISCALL udphost_close_0x403160(void* h);
inline void PUX_THISCALL udphost_recv_0x403320(void* h);
inline void PUX_THISCALL udphost_resend_0x403cc0(void* h);
inline void PUX_THISCALL udphost_timeout_0x403f80(void* h);

// 0x402e70: the constructor: the base's (0x401040), the lists, queues,
// threads and buffers 0, the UdpHost vtable, peer limit 0x100, no socket
// (-1), buffer size 0x400, the three critical sections made (+0xb4, +0xcc,
// +0xe4).
inline void* PUX_THISCALL udphost_ctor_0x402e70(void* h) {
    using namespace net;
    nethost_ctor_0x401040(h);
    at<u32>(h, kHostPeerCount) = 0;
    at<u32>(h, kHostPeers) = 0;
    at<u32>(h, kHostIn) = 0;
    at<u32>(h, kHostUnacked) = 0;
    at<u32>(h, kHostThread) = 0;
    at<u32>(h, kHostPingThread) = 0;
    at<u32>(h, kHostRecvBuf) = 0;
    at<u32>(h, kHostSendBuf) = 0;
    set_vtable(h, vt::udphost());
    at<u32>(h, kHostPeerMax) = 0x100;
    at<u32>(h, kHostSocket) = sys::kInvalidSocket;
    at<u32>(h, kHostBufSize) = 0x400;
    sys::cs_init(net_host_detail::cs(h, kHostCsPeers));
    sys::cs_init(net_host_detail::cs(h, kHostCsIn));
    sys::cs_init(net_host_detail::cs(h, kHostCsUnacked));
    return h;
}
// 0x402f00 (flags): slot 3, scalar deleting destructor: the UdpHost vtable,
// closed (0x403160, called directly), the critical sections deleted (+0xe4,
// +0xcc, +0xb4), the base vtable, freed with flag 1.
inline void* PUX_THISCALL udphost_delete_0x402f00(void* h, u32 flags) {
    using namespace net;
    set_vtable(h, vt::udphost());
    udphost_close_0x403160(h);
    sys::cs_delete(net_host_detail::cs(h, kHostCsUnacked));
    sys::cs_delete(net_host_detail::cs(h, kHostCsIn));
    sys::cs_delete(net_host_detail::cs(h, kHostCsPeers));
    set_vtable(h, vt::nethost());
    if (flags & 1) ::operator delete(h);
    return h;
}

// 0x403090 (host): the receive thread's entry: 0x403320, then 1.
inline u32 PUX_STDCALL udphost_recv_entry_0x403090(void* h) {
    udphost_recv_0x403320(h);
    return 1;
}
// 0x4030b0 (host): the ping thread: forever, under the peers' section, a ping
// (0x13, sequence 0, unreliable; 9 bytes) to every peer, then Sleep(5000).
// Ended only by close's TerminateThread.
inline u32 PUX_STDCALL udphost_ping_thread_0x4030b0(void* h) {
    using namespace net;
    for (;;) {
        sys::cs_enter(net_host_detail::cs(h, kHostCsPeers));
        for (u8* peer = ptr<u8>(h, kHostPeers); peer; peer = ptr<u8>(peer, kPeerNext)) {
            u8 hdr[12];
            u8 sa[0x10];
            net_host_detail::header(hdr, kPing, 0, 0);
            const u32 addr = at<u32>(peer, kPeerAddr);
            net_host_detail::addr_in(sa, addr, sys::net_htons(at<u16>(peer, kPeerPort)));
            sys::net_sendto(at<u32>(h, kHostSocket), hdr, 9, 0, sa, 0x10);
        }
        sys::cs_leave(net_host_detail::cs(h, kHostCsPeers));
        sys::sleep(5000);
    }
}

// 0x402f50 (port): opened on a port (the game: 19900): WSAStartup(1.1), a UDP
// socket (AF_INET, SOCK_DGRAM, IPPROTO_UDP) in +0xa4, SO_BROADCAST on (the
// result not checked), the receive and send buffers (+0xa8 bytes each), bound
// to INADDR_ANY:port, then the receive (0x403090) and ping (0x4030b0) threads,
// both given the same thread-id word, and true. WSAStartup or socket failing:
// false with nothing undone (no WSACleanup; anywhere). bind failing: slot 5
// (close) and false.
inline bool PUX_THISCALL udphost_open_0x402f50(void* h, u32 port) {
    using namespace net;
    u8 wsa[0x190];  // WSADATA
    if (sys::wsa_startup(0x101, wsa) != 0) return false;
    const u32 s = sys::net_socket(2, 2, 0x11);
    at<u32>(h, kHostSocket) = s;
    if (s == sys::kInvalidSocket) return false;
    int32_t on = 1;
    sys::net_setsockopt(s, 0xffff /* SOL_SOCKET */, 0x20 /* SO_BROADCAST */, &on, 4);
    set_ptr(h, kHostRecvBuf, ::operator new(at<u32>(h, kHostBufSize)));
    set_ptr(h, kHostSendBuf, ::operator new(at<u32>(h, kHostBufSize)));
    u8 sa[0x10];
    net_host_detail::addr_in(sa, 0, sys::net_htons(u16(port)));
    if (sys::net_bind(at<u32>(h, kHostSocket), sa, 0x10) == sys::kSocketError) {
        vcall(h, 5);
        return false;
    }
    u32 tid;
    at<u32>(h, kHostThread) = sys::create_thread(&udphost_recv_entry_0x403090, h, &tid);
    at<u32>(h, kHostPingThread) = sys::create_thread(&udphost_ping_thread_0x4030b0, h, &tid);
    return true;
}

// 0x403160: slot 5, closed: the ping thread, then the receive thread, killed
// (TerminateThread, exit code 0) and their handles closed; every peer sent a
// disconnect (0x11, 9 bytes) and removed; both queues' packets freed; the
// send and receive buffers freed; the socket closed (-1). No critical section
// is entered (the threads are dead), and no event goes to the game.
inline void PUX_THISCALL udphost_close_0x403160(void* h) {
    using namespace net;
    if (u32 t = at<u32>(h, kHostPingThread)) {
        sys::terminate_thread(t, 0);
        sys::close_handle(at<u32>(h, kHostPingThread));
        at<u32>(h, kHostPingThread) = 0;
    }
    if (u32 t = at<u32>(h, kHostThread)) {
        sys::terminate_thread(t, 0);
        sys::close_handle(at<u32>(h, kHostThread));
        at<u32>(h, kHostThread) = 0;
    }
    while (u8* peer = ptr<u8>(h, kHostPeers)) {
        u8 hdr[12];
        u8 sa[0x10];
        net_host_detail::header(hdr, kDisconnect, 0, 0);
        const u32 addr = at<u32>(peer, kPeerAddr);
        net_host_detail::addr_in(sa, addr, sys::net_htons(at<u16>(peer, kPeerPort)));
        sys::net_sendto(at<u32>(h, kHostSocket), hdr, 9, 0, sa, 0x10);
        net_host_detail::peer_remove(ptr<u8>(h, kHostPeers));
    }
    while (u8* p = ptr<u8>(h, kHostIn)) {
        net_packet_free_0x4011c0(p);
        ::operator delete(p);
    }
    while (u8* p = ptr<u8>(h, kHostUnacked)) {
        net_packet_free_0x4011c0(p);
        ::operator delete(p);
    }
    ::operator delete(ptr<void>(h, kHostSendBuf));
    at<u32>(h, kHostSendBuf) = 0;
    ::operator delete(ptr<void>(h, kHostRecvBuf));
    at<u32>(h, kHostRecvBuf) = 0;
    if (at<u32>(h, kHostSocket) != sys::kInvalidSocket) {
        sys::net_closesocket(at<u32>(h, kHostSocket));
        at<u32>(h, kHostSocket) = sys::kInvalidSocket;
    }
}

// 0x403320: the receive thread's body: recvfrom into +0xac until it fails
// (then the thread ends). For each datagram, under the peers' section:
// - the sender looked up by address and port (ntohs); a known peer's
//   last-heard time (+0x20) refreshed;
// - a datagram whose first type is 0x14 (pong) ends there, before any ack;
// - a set reliable flag (first header) is acknowledged at once (0x12, the
//   same sequence) to any sender, known or not;
// - then, while bytes are left (the length is tested only now: a 0-byte
//   datagram still had its stale first header read), each message by type
//   (jump table 0x40393c, index bytes 0x403954 for 0x11..0x22, other types
//   the default):
//   0x12 ack (any sender): every unacknowledged packet with that sequence
//        freed, whichever peer it was for (quirk: acks are not per peer);
//        then the message's own +0x4 zeroed in the buffer, which ends the
//        datagram;
//   0x13 ping (any sender): pong (0x14) to the sender;
//   0x21 query (any sender): the server info (0x31, sequence 0, 9 + 0x73
//        bytes from +0x14) to the sender;
//   0x22 connect from a new sender: refused (0x35) at the limit
//        (+0x88 >= +0x8c, signed); else a new peer (0x30) at the list's
//        head, its sequences 1 then reset to 0, the event 0x15 queued (the
//        connect's reliable flag and the peer's expected sequence 0, so
//        slot 0 hands it out in order and moves the peer on to 1; payload
//        inet_ntoa of the sender, strdup'ed), and the accept (0x34,
//        reliable, the peer's send sequence, then +1) sent and kept on the
//        unacknowledged queue (no payload). From a known peer: ignored
//        (it was still acknowledged above);
//   0x11 disconnect from a peer: the event 0x16 "Shutdown", the peer
//        removed. The peer pointer is not cleared: a following message in
//        the same datagram would read the freed peer (only a crafted
//        datagram has one: a disconnect's size word 0 ends it);
//   other types from a peer: queued for the game as received (type, +0x4,
//        reliable byte, the peer's id) with the payload copied: an
//        unreliable message's size, or, reliable or size 0, the rest of
//        the datagram. Neither size is checked against the datagram (an
//        over-long size copies beyond it). The host keeps duplicates
//        (quirk: no sequence check here or in slot 0).
//   After each message: a reliable one or a size of 0 ends the datagram,
//   else the next is 9 + size bytes on while bytes are left (signed).
// A null from operator new is written through, as the original.
inline void PUX_THISCALL udphost_recv_0x403320(void* h) {
    using namespace net;
    using net_host_detail::ld32;
    using net_host_detail::st32;
    u8 from[0x10];  // sockaddr_in of the sender
    for (;;) {
        int32_t fromlen = 0x10;
        const int32_t n = sys::net_recvfrom(at<u32>(h, kHostSocket), ptr<u8>(h, kHostRecvBuf), int32_t(at<u32>(h, kHostBufSize)), 0,
                                            from, &fromlen);
        if (n == sys::kSocketError) return;
        int32_t left = n;
        u8* m = ptr<u8>(h, kHostRecvBuf);
        sys::cs_enter(net_host_detail::cs(h, kHostCsPeers));
        const u32 port = sys::net_ntohs(u16(ld32(from + 2)));
        u8* peer = ptr<u8>(h, kHostPeers);
        while (peer && !(at<u32>(peer, kPeerAddr) == ld32(from + 4) && at<u32>(peer, kPeerPort) == port)) {
            peer = ptr<u8>(peer, kPeerNext);
        }
        if (peer) at<i64>(peer, kPeerHeard) = now_ms();
        if (ld32(m) == kPong) {
            sys::cs_leave(net_host_detail::cs(h, kHostCsPeers));
            continue;
        }
        if (m[8]) {
            u8 ack[12];
            net_host_detail::header(ack, kAck, ld32(m + 4), 0);
            sys::net_sendto(at<u32>(h, kHostSocket), ack, 9, 0, from, 0x10);
        }
        if (left > 0) {
            for (;;) {
                const u32 type = ld32(m);
                if (type == kAck) {
                    sys::cs_enter(net_host_detail::cs(h, kHostCsUnacked));
                    for (u8* p = ptr<u8>(h, kHostUnacked); p;) {
                        u8* next = ptr<u8>(p, kPktNext);
                        if (at<u32>(p, kPktSeq) == ld32(m + 4)) {
                            net_packet_free_0x4011c0(p);
                            ::operator delete(p);
                        }
                        p = next;
                    }
                    sys::cs_leave(net_host_detail::cs(h, kHostCsUnacked));
                    st32(m + 4, 0);
                } else if (type == kPing) {
                    u8 pong[12];
                    net_host_detail::header(pong, kPong, 0, 0);
                    sys::net_sendto(at<u32>(h, kHostSocket), pong, 9, 0, from, 0x10);
                } else if (type == kQuery) {
                    u8 info[9 + 0x73];
                    net_host_detail::header(info, kServerInfo, 0, 0);
                    for (unsigned i = 0; i < 0x73; ++i) info[9 + i] = at<u8>(h, kHostInfo + i);
                    sys::net_sendto(at<u32>(h, kHostSocket), info, 0x7c, 0, from, 0x10);
                } else if (type == kConnect) {
                    if (!peer) {
                        if (int32_t(at<u32>(h, kHostPeerCount)) >= int32_t(at<u32>(h, kHostPeerMax))) {
                            u8 full[12];
                            net_host_detail::header(full, kRefused, 0, 0);
                            sys::net_sendto(at<u32>(h, kHostSocket), full, 9, 0, from, 0x10);
                        } else {
                            peer = static_cast<u8*>(::operator new(kPeerSize));
                            if (peer) {
                                set_ptr(peer, kPeerHost, h);
                                at<u32>(peer, kPeerNext) = at<u32>(h, kHostPeers);
                                if (u8* head = ptr<u8>(h, kHostPeers)) set_ptr(head, kPeerPrev, peer);
                                set_ptr(h, kHostPeers, peer);
                                at<u32>(peer, kPeerPrev) = 0;
                                set_ptr(peer, kPeerId, peer);
                                at<u32>(peer, kPeerSendSeq) = 1;
                                at<u32>(peer, kPeerRecvSeq) = 1;
                                at<u32>(peer, kPeerAddr) = 0;
                                at<u32>(peer, kPeerPort) = 0;
                                at<i64>(peer, kPeerHeard) = now_ms();
                                at<u32>(peer, kPeerBatchLen) = 0;
                                set_ptr(peer, kPeerBatch, ::operator new(at<u32>(h, kHostBufSize)));
                                at<u32>(h, kHostPeerCount) += 1;
                            }
                            at<u32>(peer, kPeerAddr) = ld32(from + 4);
                            const u32 pport = sys::net_ntohs(u16(ld32(from + 2)));
                            at<u32>(peer, kPeerRecvSeq) = 0;
                            at<u32>(peer, kPeerPort) = pport;
                            at<u32>(peer, kPeerSendSeq) = 0;
                            at<i64>(peer, kPeerHeard) = now_ms();
                            // the event 0x15 for the game
                            sys::cs_enter(net_host_detail::cs(h, kHostCsIn));
                            u8* ev = net_host_detail::new_packet(h, 0);
                            at<u32>(ev, kPktType) = kEvConnect;
                            at<u32>(ev, kPktSeq) = at<u32>(peer, kPeerRecvSeq);
                            at<u8>(ev, kPktReliable) = m[8];
                            at<u32>(ev, kPktPeer) = at<u32>(peer, kPeerId);
                            char* text = crt::strdup(sys::net_inet_ntoa(ld32(from + 4)));
                            set_ptr(ev, kPktData, text);
                            at<u32>(ev, kPktDataSize) = crt::strlen(text);
                            sys::cs_leave(net_host_detail::cs(h, kHostCsIn));
                            // the accept, reliable
                            u8 acc[12];
                            st32(acc, kAccepted);
                            st32(acc + 4, at<u32>(peer, kPeerSendSeq));
                            at<u32>(peer, kPeerSendSeq) += 1;
                            sys::cs_enter(net_host_detail::cs(h, kHostCsUnacked));
                            acc[8] = 1;
                            u8* pkt = net_host_detail::new_packet(h, 1);
                            at<u32>(pkt, kPktType) = ld32(acc);
                            at<u32>(pkt, kPktSeq) = ld32(acc + 4);
                            at<u8>(pkt, kPktReliable) = acc[8];
                            at<u32>(pkt, kPktPeer) = at<u32>(peer, kPeerId);
                            sys::cs_leave(net_host_detail::cs(h, kHostCsUnacked));
                            sys::net_sendto(at<u32>(h, kHostSocket), acc, 9, 0, from, 0x10);
                        }
                    }
                } else if (type == kDisconnect) {
                    if (peer) {
                        sys::cs_enter(net_host_detail::cs(h, kHostCsIn));
                        net_host_detail::event_gone(h, peer, exe::str(0x441014));  // "Shutdown"
                        sys::cs_leave(net_host_detail::cs(h, kHostCsIn));
                        net_host_detail::peer_remove(peer);  // `peer` left dangling, as the original's EBP
                    }
                } else if (peer) {
                    sys::cs_enter(net_host_detail::cs(h, kHostCsIn));
                    u8* pkt = net_host_detail::new_packet(h, 0);
                    at<u32>(pkt, kPktType) = ld32(m);
                    at<u32>(pkt, kPktSeq) = ld32(m + 4);
                    at<u8>(pkt, kPktReliable) = m[8];
                    at<u32>(pkt, kPktPeer) = at<u32>(peer, kPeerId);
                    u32 size;
                    if (!m[8] && ld32(m + 4) != 0) {
                        size = ld32(m + 4);
                    } else {
                        size = u32(left) - 9;
                    }
                    if (size) {
                        void* data = ::operator new(size);
                        set_ptr(pkt, kPktData, data);
                        at<u32>(pkt, kPktDataSize) = size;
                        crt::memcpy(data, m + 9, size);
                    }
                    sys::cs_leave(net_host_detail::cs(h, kHostCsIn));
                }
                // the next message (0x4038ee)
                if (m[8]) break;
                const u32 size = ld32(m + 4);
                if (!size) break;
                m += size + 9;
                left = int32_t(u32(left) + (0xfffffff7u - size));
                if (!(left > 0)) break;
            }
        }
        sys::cs_leave(net_host_detail::cs(h, kHostCsPeers));
    }
}

// 0x403970 (msg): slot 0, one message for the game: peers timed out
// (0x403f80) and packets resent (0x403cc0) first; then, under the peers' and
// incoming sections, the first packet of the incoming queue that can go:
// unreliable at once; reliable only from a known peer (else freed) and only
// with the peer's expected sequence (+0x14, then +1). A reliable packet of
// type 0 moves the sequence on and stays queued, never handed out (quirk);
// one with another sequence (early, or a duplicate) waits. The message (the
// game's, 0x14) is freed and cleared (0x401010), then gets the type, the
// size, the payload (taken from the packet), the flag and the peer's id; the
// packet is freed; +0x4 counts messages and +0x8 their bytes. True when a
// message was handed out.
inline bool PUX_THISCALL udphost_receive_0x403970(void* h, void* msg) {
    using namespace net;
    udphost_timeout_0x403f80(h);
    udphost_resend_0x403cc0(h);
    sys::cs_enter(net_host_detail::cs(h, kHostCsPeers));
    sys::cs_enter(net_host_detail::cs(h, kHostCsIn));
    u8* p = ptr<u8>(h, kHostIn);
    while (p) {
        u8* next = ptr<u8>(p, kPktNext);
        if (at<u8>(p, kPktReliable)) {
            u8* peer = net_host_detail::peer_by_id(h, at<u32>(p, kPktPeer));
            if (!peer) {
                net_packet_free_0x4011c0(p);
                ::operator delete(p);
                p = next;
                continue;
            }
            if (at<u32>(p, kPktSeq) != at<u32>(peer, kPeerRecvSeq)) {
                p = next;
                continue;
            }
            at<u32>(peer, kPeerRecvSeq) += 1;
            if (at<u32>(p, kPktType) == 0) {
                p = next;
                continue;
            }
        }
        net_msg_free_0x401010(msg);
        at<u32>(msg, kMsgType) = at<u32>(p, kPktType);
        net_host_detail::st32(static_cast<u8*>(msg) + kMsgPeer, at<u32>(p, kPktPeer));
        at<u32>(msg, kMsgSize) = at<u32>(p, kPktDataSize);
        at<u32>(msg, kMsgData) = at<u32>(p, kPktData);
        at<u32>(p, kPktData) = 0;
        at<u8>(msg, kMsgReliable) = at<u8>(p, kPktReliable);
        net_packet_free_0x4011c0(p);
        ::operator delete(p);
        at<u32>(h, kHostMsgs) += 1;
        at<u32>(h, kHostMsgBytes) += at<u32>(msg, kMsgSize);
        break;
    }
    sys::cs_leave(net_host_detail::cs(h, kHostCsIn));
    sys::cs_leave(net_host_detail::cs(h, kHostCsPeers));
    return p != nullptr;
}

// 0x403a70 (msg): slot 1, one message from the game to the peer whose id is
// the message's +0xd: packets resent (0x403cc0) and peers timed out (0x403f80)
// first (the other order than slot 0). Under the peers' section: false for an
// unknown peer or a size with its header over the buffer (+0xa8, unsigned).
// Reliable: the send buffer gets the header (the peer's send sequence, then
// +1, flag 1) and the payload, a copy goes on the unacknowledged queue (with
// its own copy of the payload: operator new even for 0 bytes), the datagram
// is sent (the result not checked), +0xc counts it and +0x10 its payload
// bytes. Unreliable: the peer's batch is flushed first (slot 2, every peer's)
// if the message would not fit, then the header (flag 0) and payload are
// appended to it. True.
inline bool PUX_THISCALL udphost_send_0x403a70(void* h, void* msg) {
    using namespace net;
    using net_host_detail::st32;
    udphost_resend_0x403cc0(h);
    udphost_timeout_0x403f80(h);
    u8* const cs_peers = net_host_detail::cs(h, kHostCsPeers);
    sys::cs_enter(cs_peers);
    u8* peer = net_host_detail::peer_by_id(h, net_host_detail::ld32(static_cast<u8*>(msg) + kMsgPeer));
    if (!peer) {
        sys::cs_leave(cs_peers);
        return false;
    }
    const u32 size = at<u32>(msg, kMsgSize);
    const u32 bufsize = at<u32>(h, kHostBufSize);
    if (size + 9 > bufsize) {
        sys::cs_leave(cs_peers);
        return false;
    }
    if (at<u8>(msg, kMsgReliable)) {
        u8* buf = ptr<u8>(h, kHostSendBuf);
        st32(buf, at<u32>(msg, kMsgType));
        st32(buf + 4, at<u32>(peer, kPeerSendSeq));
        at<u32>(peer, kPeerSendSeq) += 1;
        buf[8] = 1;
        crt::memcpy(ptr<u8>(h, kHostSendBuf) + 9, ptr<u8>(msg, kMsgData), at<u32>(msg, kMsgSize));
        sys::cs_enter(net_host_detail::cs(h, kHostCsUnacked));
        u8* pkt = net_host_detail::new_packet(h, 1);
        at<u32>(pkt, kPktType) = net_host_detail::ld32(buf);
        at<u32>(pkt, kPktSeq) = net_host_detail::ld32(buf + 4);
        at<u8>(pkt, kPktReliable) = buf[8];
        at<u32>(pkt, kPktDataSize) = at<u32>(msg, kMsgSize);
        void* data = ::operator new(at<u32>(msg, kMsgSize));
        set_ptr(pkt, kPktData, data);
        crt::memcpy(data, ptr<u8>(msg, kMsgData), at<u32>(pkt, kPktDataSize));
        at<u32>(pkt, kPktPeer) = at<u32>(peer, kPeerId);
        sys::cs_leave(net_host_detail::cs(h, kHostCsUnacked));
        u8 sa[0x10];
        const u32 addr = at<u32>(peer, kPeerAddr);
        net_host_detail::addr_in(sa, addr, sys::net_htons(at<u16>(peer, kPeerPort)));
        sys::net_sendto(at<u32>(h, kHostSocket), ptr<u8>(h, kHostSendBuf), int32_t(at<u32>(msg, kMsgSize) + 9), 0, sa, 0x10);
        at<u32>(h, kHostSent) += 1;
        at<u32>(h, kHostSentBytes) += at<u32>(msg, kMsgSize);
    } else {
        if (at<u32>(peer, kPeerBatchLen) + size + 9 > bufsize) vcall(h, 2);
        u8* b = ptr<u8>(peer, kPeerBatch) + at<u32>(peer, kPeerBatchLen);
        st32(b, at<u32>(msg, kMsgType));
        st32(b + 4, at<u32>(msg, kMsgSize));
        b[8] = 0;
        crt::memcpy(ptr<u8>(peer, kPeerBatch) + at<u32>(peer, kPeerBatchLen) + 9, ptr<u8>(msg, kMsgData), at<u32>(msg, kMsgSize));
        at<u32>(peer, kPeerBatchLen) += at<u32>(msg, kMsgSize) + 9;
    }
    sys::cs_leave(cs_peers);
    return true;
}

// 0x403cc0: the unacknowledged packets resent: under the peers' and
// unacknowledged sections, each packet of a link (+0xc or +0x10 set; both
// branches compute the same) older than 1000 ms (now - time as an i64, from
// the -1000.0 clock) goes again, with its own sequence, from the send buffer
// to its peer, and its time restarts (the +1000.0 clock); a packet whose peer
// is gone is freed. No retry limit, and the counters +0xc / +0x10 are not
// touched. The send buffer's address is read once, at the start.
inline void PUX_THISCALL udphost_resend_0x403cc0(void* h) {
    using namespace net;
    u8* const buf = ptr<u8>(h, kHostSendBuf);
    u8 sa[0x10];
    net_host_detail::addr_in(sa, 0, 0);
    sys::cs_enter(net_host_detail::cs(h, kHostCsPeers));
    sys::cs_enter(net_host_detail::cs(h, kHostCsUnacked));
    for (u8* p = ptr<u8>(h, kHostUnacked); p;) {
        u8* next = ptr<u8>(p, kPktNext);
        if (at<u32>(p, kPktHost) || at<u32>(p, kPktClient)) {
            const i64 neg = net_host_detail::neg_now_ms();
            const i64 age = static_cast<i64>(0 - static_cast<uint64_t>(at<i64>(p, kPktTime)) - static_cast<uint64_t>(neg));
            if (age > 1000) {
                u8* peer = net_host_detail::peer_by_id(h, at<u32>(p, kPktPeer));
                if (!peer) {
                    net_packet_free_0x4011c0(p);
                    ::operator delete(p);
                } else {
                    if (at<u32>(p, kPktHost) || at<u32>(p, kPktClient)) at<i64>(p, kPktTime) = now_ms();
                    net_host_detail::header(buf, at<u32>(p, kPktType), at<u32>(p, kPktSeq), at<u8>(p, kPktReliable));
                    crt::memcpy(ptr<u8>(h, kHostSendBuf) + 9, ptr<u8>(p, kPktData), at<u32>(p, kPktDataSize));
                    net_host_detail::st32(sa + 4, at<u32>(peer, kPeerAddr));
                    const u16 port = sys::net_htons(at<u16>(peer, kPeerPort));
                    __builtin_memcpy(sa + 2, &port, 2);
                    sys::net_sendto(at<u32>(h, kHostSocket), ptr<u8>(h, kHostSendBuf), int32_t(at<u32>(p, kPktDataSize) + 9), 0, sa,
                                    0x10);
                }
            }
        }
        p = next;
    }
    sys::cs_leave(net_host_detail::cs(h, kHostCsUnacked));
    sys::cs_leave(net_host_detail::cs(h, kHostCsPeers));
}

// 0x403ee0: slot 2, every peer's batch of unreliable messages sent (one
// datagram each, when not empty): +0xc counts it, +0x10 its bytes (headers
// included, unlike slot 1's reliable count), the batch emptied. No critical
// section (quirk: the game calls this on the main thread while the receive
// thread may add or remove peers; slot 1 calls it holding the peers').
inline void PUX_THISCALL udphost_flush_0x403ee0(void* h) {
    using namespace net;
    for (u8* peer = ptr<u8>(h, kHostPeers); peer; peer = ptr<u8>(peer, kPeerNext)) {
        if (!at<u32>(peer, kPeerBatchLen)) continue;
        u8 sa[0x10];
        const u32 addr = at<u32>(peer, kPeerAddr);
        net_host_detail::addr_in(sa, addr, sys::net_htons(at<u16>(peer, kPeerPort)));
        sys::net_sendto(at<u32>(h, kHostSocket), ptr<u8>(peer, kPeerBatch), int32_t(at<u32>(peer, kPeerBatchLen)), 0, sa, 0x10);
        at<u32>(h, kHostSent) += 1;
        at<u32>(h, kHostSentBytes) += at<u32>(peer, kPeerBatchLen);
        at<u32>(peer, kPeerBatchLen) = 0;
    }
}

// 0x403f80: the peers timed out: under the peers' section, every peer not
// heard from for more than 10,000 ms (net_host_detail::sbb_older, the -1000.0
// clock read once per peer) gets the event 0x16 "Timeout" queued (under the
// incoming section) and is removed. Nothing is sent to it.
inline void PUX_THISCALL udphost_timeout_0x403f80(void* h) {
    using namespace net;
    sys::cs_enter(net_host_detail::cs(h, kHostCsPeers));
    for (u8* peer = ptr<u8>(h, kHostPeers); peer;) {
        u8* next = ptr<u8>(peer, kPeerNext);
        const i64 neg = net_host_detail::neg_now_ms();
        if (net_host_detail::sbb_older(at<i64>(peer, kPeerHeard), neg, 10000)) {
            sys::cs_enter(net_host_detail::cs(h, kHostCsIn));
            net_host_detail::event_gone(h, peer, exe::str(0x44104c));  // "Timeout"
            sys::cs_leave(net_host_detail::cs(h, kHostCsIn));
            net_host_detail::peer_remove(peer);
        }
        peer = next;
    }
    sys::cs_leave(net_host_detail::cs(h, kHostCsPeers));
}

}  // namespace pux::pue1::game
