// The client links of Pickup.exe (milestone 7.3), ported from the assembly:
// NetClient's delete (0x401d70, base vtable 0x43c4b4) and UdpClient (0x88
// bytes, vtable 0x43c4e4; 0x404170..0x405330). The protocol and the fields:
// docs/game/network-protocol.md; the layouts and what the links share: net.h.
//
// The receive thread (0x4043b0 -> 0x404790) runs on its own thread with our
// code, as the original's: it shares the link's fields with the main thread
// under the critical sections +0x58 (the incoming queue) and +0x70 (the
// unacknowledged queue), exactly where the original takes them, and writes
// the others (+0x48, +0x1c, +0x1d) without one, as the original does.
//
// Quirks kept (each commented where it happens): a failed operator new is
// written through (the original crashes there); slot 4 and the connect open
// a socket, three buffers and a thread whenever neither +0x1c nor +0x1d is
// set, so joining from the server list opens a second socket and a second
// receive thread (the first ones leak; both threads then read +0x24); the
// receive thread zeroes the sequence of a received ack in the datagram; a
// datagram shorter than its header is still parsed; the timeouts' clock is
// the negated one of 0x43c478 (-1000.0).
#pragma once

#include "game/crt.h"
#include "game/net.h"

namespace pux::pue1::game {

namespace net_client_detail {
// Datagram bytes, which are not aligned (a header follows the previous
// message's payload).
inline u32 ld32(const u8* p) {
    u32 v;
    __builtin_memcpy(&v, p, 4);
    return v;
}
inline void st32(u8* p, u32 v) { __builtin_memcpy(p, &v, 4); }
inline u16 ld16(const u8* p) {
    u16 v;
    __builtin_memcpy(&v, p, 2);
    return v;
}
inline void st16(u8* p, u16 v) { __builtin_memcpy(p, &v, 2); }

// The clock as slots 0 and 1 and the resend (0x4050e0) inline it: as
// net::now_ms, with -1000.0 (0x43c478) for 1000.0: minus the time in ms. The
// callers then compute -time - this (the original's neg/adc/neg, sub/sbb).
inline i64 neg_now_ms() {
    i64 f = 0, t = 0;
    sys::qpf(&f);
    sys::qpc(&t);
#ifdef CC_PORTABLE
    return f ? static_cast<i64>(static_cast<double>(t) * -1000.0 / static_cast<double>(f)) : 0;
#else
    return msg_detail::ftol<long double>(static_cast<long double>(t) * static_cast<long double>(exe::ref<double>(0x43c478)) /
                                         static_cast<long double>(f));
#endif
}
// -since - neg (the 64-bit difference, wrapping as the registers do): the ms
// elapsed since `since`, compared signed by the callers (js / jg / jbe on the
// halves, which is `> limit` on the 64-bit value).
inline i64 elapsed(i64 since, i64 neg) { return static_cast<i64>(uint64_t{0} - static_cast<uint64_t>(since) - static_cast<uint64_t>(neg)); }

// The 9-byte header: u32 type, u32 sequence or size, u8 reliable.
inline void header(u8* h, u32 type, u32 seq, u8 reliable) {
    st32(h, type);
    st32(h + 4, seq);
    h[8] = reliable;
}
// sendto (#20) on the link's socket (+0x24, read after htons as the original
// does) to a sockaddr_in made on the stack: family 2, htons(port) (#9), the
// address, eight zeros.
inline int32_t send_to(void* c, const void* buf, u32 len, u32 addr, u16 port) {
    alignas(4) u8 sa[16] = {};
    st16(sa, 2);
    st32(sa + 4, addr);
    const u16 p = sys::net_htons(port);
    st16(sa + 2, p);
    return sys::net_sendto(at<u32>(c, net::kCliSocket), buf, int32_t(len), 0, sa, 0x10);
}
// The same to the server (+0x50, the low word of +0x54).
inline int32_t send_server(void* c, const void* buf, u32 len) {
    return send_to(c, buf, len, at<u32>(c, net::kCliServer), at<u16>(c, 0x54));
}
// A disconnect (0x11, sequence 0, unreliable) to the server; sendto's result
// is never looked at.
inline void send_disconnect(void* c) {
    alignas(4) u8 h[net::kHeader];
    header(h, net::kDisconnect, 0, 0);
    send_server(c, h, net::kHeader);
}
// The unacknowledged queue (+0x18) emptied: each packet unlinked and its
// payload freed (0x402e70), then freed (operator delete). No critical
// section of its own: the callers' (if any).
inline void drop_unacked(void* c) {
    while (u8* p = ptr<u8>(c, net::kCliUnacked)) {
        net_packet_free_0x402e70(p);
        ::operator delete(p);
    }
}
// A new packet (operator new 0x38, 0x402da0) on the client's unacknowledged
// (1) or incoming (0) queue. A failed operator new gives 0, which the
// callers write through as the original does (it would crash there).
inline u8* new_packet(void* c, u32 unacked) {
    void* m = ::operator new(net::kPktSize);
    return m ? static_cast<u8*>(net_client_packet_0x402da0(m, c, unacked)) : nullptr;
}
// The inlined strlen (repne scasb).
inline u32 length(const char* s) {
    u32 n = 0;
    while (s[n]) ++n;
    return n;
}
// Slots 0 and 1's timeout of the server (both inline it): the game gets
// event 0x18 with the text at 0x44004c ("Timeout", _strdup); a disconnect
// goes to the server if connected (+0x1c set); the unacknowledged queue is
// dropped and the link is disconnected. Under +0x58 only.
inline void server_timeout(void* c) {
    u8* cs = static_cast<u8*>(c) + 0x58;
    sys::cs_enter(cs);
    u8* p = new_packet(c, 0);
    at<u32>(p, net::kPktType) = net::kEvServerGone;
    char* s = crt::strdup(exe::str(0x44004c));
    set_ptr(p, net::kPktData, s);
    at<u32>(p, net::kPktDataSize) = length(s);
    if (at<u8>(c, net::kCliConnected)) {
        send_disconnect(c);
        at<u8>(c, net::kCliDisconnected) = 1;
    }
    drop_unacked(c);
    at<u8>(c, net::kCliConnected) = 0;
    sys::cs_leave(cs);
}
}  // namespace net_client_detail

// 0x401d70 (flags): NetClient's scalar deleting destructor (base vtable
// 0x43c4b4 slot 3; IpxClient's and UdpClient's end in the same): the base's
// vtable, freed (operator delete) with flag 1.
inline void* PUX_THISCALL netclient_delete_0x401d70(void* c, u32 flags) {
    set_vtable(c, vt::netclient());
    if (u8(flags) & 1) ::operator delete(c);
    return c;
}

// 0x404170: UdpClient's constructor: its vtable, not disconnected nor
// connected, no queues, thread or buffers, the socket -1, the buffer size
// 0x400, the server heard now (net::now_ms), no server address or port, the
// critical sections +0x58 (incoming) and +0x70 (unacknowledged) made. The
// sequences (+0x3c, +0x40) and the word +0x44 are left as they were.
inline void* PUX_THISCALL udpclient_ctor_0x404170(void* c) {
    set_vtable(c, vt::udpclient());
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
    at<u32>(c, net::kCliServer) = 0;
    at<u32>(c, 0x54) = 0;
    sys::cs_init(static_cast<u8*>(c) + 0x58);
    sys::cs_init(static_cast<u8*>(c) + 0x70);
    return c;
}

// 0x404240 (port): slot 6, the server query: without a socket false; else a
// 0x21 header (sequence 0, unreliable) to 255.255.255.255:port; true if all 9
// bytes went.
inline bool PUX_THISCALL udpclient_query_0x404240(void* c, u32 port) {
    using namespace net_client_detail;
    if (at<u32>(c, net::kCliSocket) == sys::kInvalidSocket) return false;
    alignas(4) u8 h[net::kHeader];
    header(h, net::kQuery, 0, 0);
    const bool sent = send_to(c, h, net::kHeader, 0xffffffffu, u16(port)) == 9;
    net_connect::query(c);  // PUX_CONNECT (7.6): ours, not the original's
    return sent;
}

inline void PUX_THISCALL udpclient_receive_thread_0x404790(void* c);

// 0x4043b0 (link): the receive thread's entry (CreateThread's procedure):
// 0x404790, then 1.
inline u32 PUX_STDCALL udpclient_thread_0x4043b0(void* param) {
    udpclient_receive_thread_0x404790(param);
    return 1;
}

// 0x4042c0: the socket opened: WSAStartup(1.1) (false if it fails), a UDP
// socket (2, 2, 0x11) into +0x24 (false if -1), SO_BROADCAST (0xffff, 0x20)
// set to 1 (result ignored), the receive, send and batch buffers of +0x2c
// bytes each (operator new), bound to any port of any address (false if it
// fails: the socket and buffers stay), the receive thread created
// (0x4043b0, the link; its handle into +0x20), true. Nothing is checked or
// freed first: a second call leaks the first socket, buffers and thread.
inline bool PUX_THISCALL udpclient_open_0x4042c0(void* c) {
    alignas(4) u8 wsa[0x190];  // WSADATA
    if (sys::wsa_startup(0x101, wsa) != 0) return false;
    const u32 s = sys::net_socket(2, 2, 0x11);
    at<u32>(c, net::kCliSocket) = s;
    if (s == sys::kInvalidSocket) return false;
    const u32 one = 1;
    sys::net_setsockopt(s, 0xffff, 0x20, &one, 4);
    set_ptr(c, net::kCliRecvBuf, ::operator new(at<u32>(c, net::kCliBufSize)));
    set_ptr(c, net::kCliSendBuf, ::operator new(at<u32>(c, net::kCliBufSize)));
    set_ptr(c, net::kCliBatch, ::operator new(at<u32>(c, net::kCliBufSize)));
    alignas(4) u8 sa[16] = {};
    net_client_detail::st16(sa, 2);  // port 0, INADDR_ANY
    if (sys::net_bind(at<u32>(c, net::kCliSocket), sa, 0x10) == sys::kSocketError) return false;
    u32 tid = 0;  // the original's lies inside its (used) WSADATA
    at<u32>(c, net::kCliThread) = sys::create_thread(&udpclient_thread_0x4043b0, c, &tid);
    return true;
}

// 0x404680: slot 5, closed: the receive thread killed (TerminateThread, exit
// code 0) and its handle closed; both queues emptied (no critical section);
// the batch, send and receive buffers freed; with a socket: a disconnect to
// the server if connected (+0x1c is not set), closesocket, -1; neither
// disconnected nor connected.
inline void PUX_THISCALL udpclient_close_0x404680(void* c) {
    if (const u32 h = at<u32>(c, net::kCliThread)) {
        sys::terminate_thread(h, 0);
        sys::close_handle(at<u32>(c, net::kCliThread));
        at<u32>(c, net::kCliThread) = 0;
    }
    while (u8* p = ptr<u8>(c, net::kCliIn)) {
        net_packet_free_0x402e70(p);
        ::operator delete(p);
    }
    net_client_detail::drop_unacked(c);
    ::operator delete(ptr<void>(c, net::kCliBatch));
    at<u32>(c, net::kCliBatch) = 0;
    ::operator delete(ptr<void>(c, net::kCliSendBuf));
    at<u32>(c, net::kCliSendBuf) = 0;
    ::operator delete(ptr<void>(c, net::kCliRecvBuf));
    const u32 s = at<u32>(c, net::kCliSocket);
    at<u32>(c, net::kCliRecvBuf) = 0;
    if (s != sys::kInvalidSocket) {
        if (at<u8>(c, net::kCliConnected)) net_client_detail::send_disconnect(c);
        sys::net_closesocket(at<u32>(c, net::kCliSocket));
        at<u32>(c, net::kCliSocket) = sys::kInvalidSocket;
    }
    at<u8>(c, net::kCliDisconnected) = 0;
    at<u8>(c, net::kCliConnected) = 0;
}

// 0x404200 (flags): slot 3, UdpClient's scalar deleting destructor: its
// vtable, closed (0x404680, called directly), the critical sections +0x70 and
// +0x58 deleted, the base's vtable, freed with flag 1.
inline void* PUX_THISCALL udpclient_delete_0x404200(void* c, u32 flags) {
    set_vtable(c, vt::udpclient());
    udpclient_close_0x404680(c);
    sys::cs_delete(static_cast<u8*>(c) + 0x70);
    sys::cs_delete(static_cast<u8*>(c) + 0x58);
    set_vtable(c, vt::netclient());
    if (u8(flags) & 1) ::operator delete(c);
    return c;
}

// 0x4043d0: slot 4, disconnected (the server list calls it on entry): when
// neither disconnected (+0x1c) nor connected (+0x1d), the socket is opened
// first (0x4042c0; if that fails: slot 5 and false), whether or not one is
// already open; when connected, a disconnect to the server and +0x1c set;
// the unacknowledged queue dropped (no critical section), not connected,
// true.
inline bool PUX_THISCALL udpclient_disconnect_0x4043d0(void* c) {
    using namespace net_client_detail;
    if (!at<u8>(c, net::kCliDisconnected) && !at<u8>(c, net::kCliConnected)) {
        if (!udpclient_open_0x4042c0(c)) {
            vcall(c, 5);
            return false;
        }
    }
    if (at<u8>(c, net::kCliConnected)) {
        send_disconnect(c);
        at<u8>(c, net::kCliDisconnected) = 1;
    }
    drop_unacked(c);
    at<u8>(c, net::kCliConnected) = 0;
    return true;
}

// 0x404490 (address text, port): connect to a server (the menu's join, called
// directly). First as slot 4 (the socket opened when neither flag is set:
// from the server list that is a second socket and thread; a disconnect to
// the previous server if connected; the unacknowledged queue dropped; not
// connected). Then the address: gethostbyname (#52), its first address; if
// that fails, inet_addr (#10), called a second time for the value; if that
// is INADDR_NONE too: slot 5 and false. The port into +0x54, the sequences
// reset (send 0, expect 1), the server heard now, then 0x22 (sequence 0,
// reliable; +0x3c becomes 1) queued as unacknowledged (no payload, under
// +0x70) and sent to the server. True whatever sendto returns.
inline bool PUX_THISCALL udpclient_connect_0x404490(void* c, const char* addr, u32 port) {
    using namespace net_client_detail;
    if (!at<u8>(c, net::kCliDisconnected) && !at<u8>(c, net::kCliConnected)) {
        if (!udpclient_open_0x4042c0(c)) {
            vcall(c, 5);
            return false;
        }
    }
    if (at<u8>(c, net::kCliConnected)) {
        send_disconnect(c);
        at<u8>(c, net::kCliDisconnected) = 1;
    }
    drop_unacked(c);
    at<u8>(c, net::kCliConnected) = 0;
    if (u8* h = sys::net_gethostbyname(addr)) {
        // hostent +0xc: the address list; its first entry; the IPv4 address.
        at<u32>(c, net::kCliServer) = at<u32>(ptr<u8>(ptr<u8>(h, 0xc), 0), 0);
    } else {
        if (sys::net_inet_addr(addr) == 0xffffffffu) {
            vcall(c, 5);
            return false;
        }
        at<u32>(c, net::kCliServer) = sys::net_inet_addr(addr);
    }
    at<u32>(c, 0x54) = net_connect::port(addr, port);  // PUX_CONNECT's port (7.6, ours); else `port`
    at<u32>(c, net::kCliSendSeq) = 0;
    at<u32>(c, net::kCliRecvSeq) = 1;
    at<i64>(c, net::kCliHeard) = net::now_ms();
    alignas(4) u8 hdr[net::kHeader];
    const u32 seq = at<u32>(c, net::kCliSendSeq);
    st32(hdr + 4, seq);
    st32(hdr, net::kConnect);
    at<u32>(c, net::kCliSendSeq) = seq + 1;
    hdr[8] = 1;
    u8* cs = static_cast<u8*>(c) + 0x70;
    sys::cs_enter(cs);
    u8* p = new_packet(c, 1);
    at<u32>(p, net::kPktType) = ld32(hdr);
    at<u32>(p, net::kPktSeq) = ld32(hdr + 4);
    at<u8>(p, net::kPktReliable) = hdr[8];
    at<u32>(p, net::kPktDataSize) = 0;
    at<u32>(p, net::kPktData) = 0;
    sys::cs_leave(cs);
    send_server(c, hdr, net::kHeader);
    return true;
}

// 0x404790: the receive thread's body, until recvfrom (#17) fails. Per
// datagram (into +0x30, +0x2c bytes; the socket +0x24 read each time):
// - from the server (+0x50 and +0x54 against the sender, the port through
//   ntohs #15): the server heard now (+0x48, no critical section);
// - the first header's reliable flag set: an ack (0x12, its sequence) to the
//   sender, whoever it is, before anything else (even for an empty datagram,
//   whose flag is then the buffer's previous byte);
// - then each message (the reader steps 9 + size and stops at a reliable
//   header, a size of 0 or the end):
//   0x12 from the server: the unacknowledged packets with that sequence
//   dropped (under +0x70), and the sequence in the datagram zeroed (so an
//   ack, unreliable with its sequence where a size would be, ends the
//   datagram); 0x13 from anyone: a pong (0x14) to the sender; 0x34 from
//   anyone: event 0x17 queued (+0x58) and connected; 0x11 from the server:
//   event 0x18 "Server shutdown." (0x440054), a disconnect back if connected
//   (+0x1c set), the unacknowledged queue dropped, not connected (all under
//   +0x58); 0x31 from anyone: the sender's name (gethostbyaddr #51) over the
//   info's address text (payload +0x13) if it resolves, then queued; any
//   other type from the server queued as it came (a reliable one, or one of
//   size 0, with the rest of the datagram as payload), from others ignored.
inline void PUX_THISCALL udpclient_receive_thread_0x404790(void* c) {
    using namespace net_client_detail;
    for (;;) {
        alignas(4) u8 from[16];
        int32_t fromlen = 0x10;
        int32_t left = sys::net_recvfrom(at<u32>(c, net::kCliSocket), ptr<u8>(c, net::kCliRecvBuf),
                                         int32_t(at<u32>(c, net::kCliBufSize)), 0, from, &fromlen);
        if (left == -1) return;
        u8* cur = ptr<u8>(c, net::kCliRecvBuf);
        bool server = false;
        if (at<u32>(c, net::kCliServer) == ld32(from + 4) && at<u32>(c, 0x54) == u32(sys::net_ntohs(ld16(from + 2)))) {
            server = true;
            at<i64>(c, net::kCliHeard) = net::now_ms();
        }
        if (cur[8]) {
            alignas(4) u8 ack[net::kHeader];
            header(ack, net::kAck, ld32(cur + 4), 0);
            sys::net_sendto(at<u32>(c, net::kCliSocket), ack, net::kHeader, 0, from, 0x10);
        }
        if (left <= 0) continue;
        for (;;) {
            const u32 type = ld32(cur);
            switch (type) {
                case net::kAck:
                    if (!server) break;
                    {
                        u8* cs = static_cast<u8*>(c) + 0x70;
                        sys::cs_enter(cs);
                        for (u8* p = ptr<u8>(c, net::kCliUnacked); p;) {
                            u8* next = ptr<u8>(p, net::kPktNext);
                            if (at<u32>(p, net::kPktSeq) == ld32(cur + 4)) {
                                net_packet_free_0x402e70(p);
                                ::operator delete(p);
                            }
                            p = next;
                        }
                        sys::cs_leave(cs);
                        st32(cur + 4, 0);  // the datagram's own bytes: the reader stops here
                    }
                    break;
                case net::kPing: {
                    alignas(4) u8 pong[net::kHeader];
                    header(pong, net::kPong, 0, 0);
                    sys::net_sendto(at<u32>(c, net::kCliSocket), pong, net::kHeader, 0, from, 0x10);
                    break;
                }
                case net::kAccepted: {
                    u8* cs = static_cast<u8*>(c) + 0x58;
                    sys::cs_enter(cs);
                    u8* p = new_packet(c, 0);
                    at<u32>(p, net::kPktType) = net::kEvAccepted;
                    sys::cs_leave(cs);
                    at<u8>(c, net::kCliConnected) = 1;
                    break;
                }
                case net::kDisconnect:
                    if (!server) break;
                    {
                        u8* cs = static_cast<u8*>(c) + 0x58;
                        sys::cs_enter(cs);
                        u8* p = new_packet(c, 0);
                        at<u32>(p, net::kPktType) = net::kEvServerGone;
                        char* s = crt::strdup(exe::str(0x440054));
                        set_ptr(p, net::kPktData, s);
                        at<u32>(p, net::kPktDataSize) = length(s);
                        if (at<u8>(c, net::kCliConnected)) {
                            send_disconnect(c);
                            at<u8>(c, net::kCliDisconnected) = 1;
                        }
                        drop_unacked(c);
                        at<u8>(c, net::kCliConnected) = 0;
                        sys::cs_leave(cs);
                    }
                    break;
                default: {
                    if (type == net::kServerInfo) {
                        // PUX_CONNECT's server (7.6, ours): the host as typed.
                        if (net_connect::info(from, reinterpret_cast<char*>(cur + net::kHeader + 0x13))) {
                        } else if (u8* h = sys::net_gethostbyaddr(from + 4, 4, 2)) {
                            const char* name = ptr<const char>(h, 0);  // hostent +0: the name
                            char* d = reinterpret_cast<char*>(cur + net::kHeader + 0x13);
                            while ((*d++ = *name++)) {
                            }
                        }
                    } else if (!server) {
                        break;
                    }
                    u8* cs = static_cast<u8*>(c) + 0x58;
                    sys::cs_enter(cs);
                    u8* p = new_packet(c, 0);
                    at<u32>(p, net::kPktType) = ld32(cur);
                    at<u32>(p, net::kPktSeq) = ld32(cur + 4);
                    at<u8>(p, net::kPktReliable) = cur[8];
                    u32 n = 0;
                    if (cur[8] || (n = ld32(cur + 4)) == 0) n = u32(left) - net::kHeader;  // may wrap: the original's too
                    if (n) {
                        void* d = ::operator new(n);
                        set_ptr(p, net::kPktData, d);
                        at<u32>(p, net::kPktDataSize) = n;
                        crt::memcpy(d, cur + net::kHeader, n);
                    }
                    sys::cs_leave(cs);
                    break;
                }
            }
            // The next message: none after a reliable one or a size of 0.
            if (cur[8]) break;
            const u32 size = ld32(cur + 4);
            if (!size) break;
            left = int32_t(u32(left) - net::kHeader - size);
            cur += size + net::kHeader;
            if (left <= 0) break;
        }
    }
}

// 0x4050e0: the unacknowledged packets resent (from slots 0 and 1), under
// +0x70: each one with a link (host +0xc or client +0x10, the packet
// constructor's test) older than 1,000 ms gets its time restarted (now) and
// goes again to the server with its own header, in the send buffer (+0x34,
// the header written where it pointed at entry). No retry limit; nothing is
// counted.
inline void PUX_THISCALL udpclient_resend_0x4050e0(void* c) {
    using namespace net_client_detail;
    u8* buf = ptr<u8>(c, net::kCliSendBuf);
    u8* cs = static_cast<u8*>(c) + 0x70;
    sys::cs_enter(cs);
    for (u8* p = ptr<u8>(c, net::kCliUnacked); p; p = ptr<u8>(p, net::kPktNext)) {
        i64 neg;
        if (at<u32>(p, net::kPktHost) || at<u32>(p, net::kPktClient)) {
            neg = neg_now_ms();  // two identical inlined copies, one per test
        } else {
            continue;
        }
        if (!(elapsed(at<i64>(p, net::kPktTime), neg) > 1000)) continue;
        if (at<u32>(p, net::kPktHost) || at<u32>(p, net::kPktClient)) at<i64>(p, net::kPktTime) = net::now_ms();
        at<u32>(buf, 0) = at<u32>(p, net::kPktType);
        at<u32>(buf, 4) = at<u32>(p, net::kPktSeq);
        at<u8>(buf, 8) = at<u8>(p, net::kPktReliable);
        crt::memcpy(ptr<u8>(c, net::kCliSendBuf) + net::kHeader, ptr<u8>(p, net::kPktData), at<u32>(p, net::kPktDataSize));
        send_server(c, ptr<u8>(c, net::kCliSendBuf), at<u32>(p, net::kPktDataSize) + net::kHeader);
    }
    sys::cs_leave(cs);
}

// 0x404ba0 (message): slot 0, one message for the game. When connected: the
// server timed out after more than 10,000 ms of silence (event 0x18
// "Timeout", net_client_detail::server_timeout), then the resend (0x4050e0).
// Then under +0x58, from the incoming queue: when connected, the first
// unreliable packet, or the reliable one with the expected sequence (+0x40
// advanced; a type 0 is skipped, and dropped on the next pass as a
// duplicate), reliable ones below it (duplicates) dropped on the way; when
// not connected, the head whatever it is. It goes into the message (0x401010
// first; its payload handed over), is freed, and is counted (+0x4, +0x8):
// true. None: false.
inline bool PUX_THISCALL udpclient_receive_0x404ba0(void* c, void* m) {
    using namespace net_client_detail;
    if (at<u8>(c, net::kCliConnected)) {
        const i64 neg = neg_now_ms();
        if (elapsed(at<i64>(c, net::kCliHeard), neg) > 10000) server_timeout(c);
        udpclient_resend_0x4050e0(c);
    }
    u8* cs = static_cast<u8*>(c) + 0x58;
    sys::cs_enter(cs);
    u8* p = ptr<u8>(c, net::kCliIn);
    if (at<u8>(c, net::kCliConnected)) {
        for (;;) {
            if (!p) {
                sys::cs_leave(cs);
                return false;
            }
            u8* next = ptr<u8>(p, net::kPktNext);
            if (!at<u8>(p, net::kPktReliable)) break;
            const int32_t seq = at<int32_t>(p, net::kPktSeq), want = at<int32_t>(c, net::kCliRecvSeq);
            if (seq < want) {
                net_packet_free_0x402e70(p);
                ::operator delete(p);
            } else if (seq == want) {
                at<int32_t>(c, net::kCliRecvSeq) = int32_t(u32(want) + 1);
                if (at<u32>(p, net::kPktType) != 0) break;
            }
            p = next;
        }
    } else if (!p) {
        sys::cs_leave(cs);
        return false;
    }
    net_msg_free_0x401010(m);
    const u32 z = 0;
    __builtin_memcpy(static_cast<u8*>(m) + net::kMsgPeer, &z, 4);  // unaligned
    at<u32>(m, net::kMsgType) = at<u32>(p, net::kPktType);
    at<u32>(m, net::kMsgSize) = at<u32>(p, net::kPktDataSize);
    at<u32>(m, net::kMsgData) = at<u32>(p, net::kPktData);
    const u8 rel = at<u8>(p, net::kPktReliable);
    at<u32>(p, net::kPktData) = 0;
    at<u8>(m, net::kMsgReliable) = rel;
    net_packet_free_0x402e70(p);
    ::operator delete(p);
    sys::cs_leave(cs);
    at<u32>(c, net::kCliMsgs) += 1;
    at<u32>(c, net::kCliMsgBytes) += at<u32>(m, net::kMsgSize);
    return true;
}

// 0x404de0 (message): slot 1, one message to the server. Not connected:
// false. The server's timeout as slot 0 (the message still goes out after
// it), the resend (0x4050e0). A message with size + 9 over the buffer
// (unsigned): false. Reliable: its header (the next sequence, +0x3c
// advanced) and payload in the send buffer, a copy queued as unacknowledged
// (under +0x70), sent at once, counted (+0xc, +0x10). Unreliable: the batch
// flushed through slot 2 first if it would not fit, then appended (size in
// the header, reliable 0; not counted until the flush). True either way.
inline bool PUX_THISCALL udpclient_send_0x404de0(void* c, void* m) {
    using namespace net_client_detail;
    if (!at<u8>(c, net::kCliConnected)) return false;
    {
        const i64 neg = neg_now_ms();
        if (elapsed(at<i64>(c, net::kCliHeard), neg) > 10000) server_timeout(c);
    }
    udpclient_resend_0x4050e0(c);
    const u32 size = at<u32>(m, net::kMsgSize);
    const u32 room = at<u32>(c, net::kCliBufSize);
    if (size + net::kHeader > room) return false;
    if (at<u8>(m, net::kMsgReliable)) {
        u8* b = ptr<u8>(c, net::kCliSendBuf);
        at<u32>(b, 0) = at<u32>(m, net::kMsgType);
        at<u32>(b, 4) = at<u32>(c, net::kCliSendSeq);
        at<u32>(c, net::kCliSendSeq) += 1;
        at<u8>(b, 8) = 1;
        crt::memcpy(ptr<u8>(c, net::kCliSendBuf) + net::kHeader, ptr<u8>(m, net::kMsgData), at<u32>(m, net::kMsgSize));
        u8* cs = static_cast<u8*>(c) + 0x70;
        sys::cs_enter(cs);
        u8* p = new_packet(c, 1);
        at<u32>(p, net::kPktType) = at<u32>(b, 0);
        at<u32>(p, net::kPktSeq) = at<u32>(b, 4);
        at<u8>(p, net::kPktReliable) = at<u8>(b, 8);
        const u32 n = at<u32>(m, net::kMsgSize);
        at<u32>(p, net::kPktDataSize) = n;
        void* d = ::operator new(n);
        set_ptr(p, net::kPktData, d);
        crt::memcpy(d, ptr<u8>(m, net::kMsgData), at<u32>(p, net::kPktDataSize));
        sys::cs_leave(cs);
        send_server(c, ptr<u8>(c, net::kCliSendBuf), at<u32>(m, net::kMsgSize) + net::kHeader);
        at<u32>(c, net::kCliSent) += 1;
        at<u32>(c, net::kCliSentBytes) += at<u32>(m, net::kMsgSize);
        return true;
    }
    if (at<u32>(c, net::kCliBatchLen) + size + net::kHeader > room) vcall(c, 2);
    u8* e = ptr<u8>(c, net::kCliBatch) + at<u32>(c, net::kCliBatchLen);
    st32(e, at<u32>(m, net::kMsgType));
    st32(e + 4, at<u32>(m, net::kMsgSize));
    e[8] = 0;
    crt::memcpy(ptr<u8>(c, net::kCliBatch) + at<u32>(c, net::kCliBatchLen) + net::kHeader, ptr<u8>(m, net::kMsgData),
                at<u32>(m, net::kMsgSize));
    at<u32>(c, net::kCliBatchLen) += at<u32>(m, net::kMsgSize) + net::kHeader;
    return true;
}

// 0x4052b0: slot 2, the batch flushed: if it holds anything, sent to the
// server as one datagram (sendto's result ignored), counted (+0xc, +0x10)
// and emptied.
inline void PUX_THISCALL udpclient_flush_0x4052b0(void* c) {
    if (!at<u32>(c, net::kCliBatchLen)) return;
    net_client_detail::send_server(c, ptr<u8>(c, net::kCliBatch), at<u32>(c, net::kCliBatchLen));
    at<u32>(c, net::kCliSent) += 1;
    const u32 n = at<u32>(c, net::kCliBatchLen);
    at<u32>(c, net::kCliBatchLen) = 0;
    at<u32>(c, net::kCliSentBytes) += n;
}

}  // namespace pux::pue1::game
