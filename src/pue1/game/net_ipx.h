// The IPX links of Pickup.exe (0x401240..0x402d10; milestone 7.3), ported
// from the assembly: IpxHost (vtable 0x43d4a0, 0xfc bytes, base NetHost
// 0x43d478) and IpxClient (vtable 0x43d4b8, 0x90 bytes, base NetClient
// 0x43d4d4). The same protocol as the UDP links (docs/game/network-protocol.md)
// over socket(AF_IPX, SOCK_DGRAM, NSPROTO_IPX) with 14-byte sockaddr_ipx
// addresses (family 6, 4 bytes of network, 6 of node, the socket number in
// network order).
//
// In the PT-BR game IPX is never used: the IpxHost has no open function (no
// socket, thread or peer ever), and the IpxClient is never asked to look for
// servers, so its connect is never reached. Both are made at startup and
// their slots 0 and 2 are called every frame. Natively (and in our exe) the
// IPX socket does not open, as on a PC without IPX (decided 2026-12-03).
//
// The bodies are in net_ipx.cpp. Methods are thiscall, as the original's.
#pragma once

#include "game/net.h"

namespace pux::pue1::game {

namespace ipx {
// The IpxHost's peer (made by a receive thread the PT-BR IpxHost does not
// have; its size is not known, at least 0x38): +0x0 host, +0x4 next, +0x8
// previous, +0xc id, +0x10 / +0x14 sequences, as the UDP peer's (net.h), then:
constexpr unsigned kPeerAddr = 0x18 /* 10 bytes: network, node */, kPeerSocket = 0x24 /* u16, host order */,
                   kPeerHeard = 0x28 /* i64 ms */, kPeerBatchLen = 0x30, kPeerBatch = 0x34;
// The IpxClient's server address and its two critical sections (after the
// fields net::kCli* shared with the UdpClient).
constexpr unsigned kCliServerAddr = 0x50 /* 10 bytes: network, node */, kCliServerSocket = 0x5c /* u32, host order */,
                   kCliCsIn = 0x60, kCliCsUnacked = 0x78, kCliSize = 0x90;
// The NetHost's critical sections (net::kHostCs*), sockaddr_ipx's size.
constexpr unsigned kSockaddrIpx = 0xe;
}  // namespace ipx

// ---- what the other link areas define (net_host.h) ----

// 0x401040: the NetHost constructor's body (its vtable, +0x14..+0x86
// cleared); returns the host.
void* PUX_THISCALL nethost_ctor_0x401040(void* h);
// 0x401320 (n): the hosts' slot 4, the peer limit +0x8c.
void PUX_THISCALL net_host_set_max_0x401320(void* host, u32 n);

// ---- IpxHost ----

// 0x401240: constructor: the NetHost's body (0x401040), the fields +0x88..
// +0xb0 cleared, the vtable 0x43d4a0, the peer limit 0x100, no socket (-1),
// the buffer size 0x400, the three critical sections made. The counters
// +0x4..+0x10 are not written (operator new's bytes, as in the original).
void* PUX_THISCALL ipxhost_ctor_0x401240(void* h);
// 0x4012d0 (flags): slot 3, the scalar deleting destructor: closed (0x401330),
// the critical sections deleted, the NetHost's vtable (0x4010d0's body,
// inlined), freed with flag 1.
void* PUX_THISCALL ipxhost_delete_0x4012d0(void* h, u32 flags);
// 0x401330: slot 5, closed: the threads +0xa0, +0x9c terminated; each peer
// sent a disconnect (0x11) and removed; both queues freed; the buffers freed;
// the socket closed. No critical section is taken.
void PUX_THISCALL ipxhost_close_0x401330(void* h);
// 0x401500 (message): slot 0: timeouts (0x401b40), resends (0x401860), then
// the first deliverable packet of the incoming queue handed to the game:
// unreliable ones at once, reliable ones only from a known peer in sequence
// (a reliable one from no peer is dropped). False when there is none.
bool PUX_THISCALL ipxhost_receive_0x401500(void* h, void* msg);
// 0x401600 (message): slot 1: resends, timeouts, then the message sent to the
// peer whose id is the message's +0xd: reliable alone at once (and a copy on
// the unacknowledged queue), unreliable into the peer's batch. False for no
// such peer or a message too big.
bool PUX_THISCALL ipxhost_send_0x401600(void* h, void* msg);
// 0x401860: every unacknowledged packet older than 1,000 ms sent again to its
// peer, its time restarted; one whose peer is gone is dropped.
void PUX_THISCALL ipxhost_resend_0x401860(void* h);
// 0x401a90: slot 2: every peer's batch sent and emptied.
void PUX_THISCALL ipxhost_flush_0x401a90(void* h);
// 0x401b40: every peer silent for more than 10,000 ms removed, and event
// 0x16 "Timeout" queued for the game.
void PUX_THISCALL ipxhost_timeouts_0x401b40(void* h);

// ---- IpxClient ----

// 0x401ca0: constructor: the vtable 0x43d4b8 (the NetClient's constructor is
// not called), not disconnecting nor connected, no queues, thread or socket
// (-1), the buffer size 0x400, +0x48 now (ms), no server address, the two
// critical sections made. +0x4..+0x10, +0x3c, +0x40, +0x44 and +0x5e are
// not written (operator new's bytes, as in the original).
void* PUX_THISCALL ipxclient_ctor_0x401ca0(void* c);
// 0x401d40 (flags): slot 3, the scalar deleting destructor: closed (0x402220),
// the critical sections deleted, the NetClient's vtable (0x401d80's body,
// inlined), freed with flag 1.
void* PUX_THISCALL ipxclient_delete_0x401d40(void* c, u32 flags);
// 0x401da0 (port): slot 6, the server query: a 9-byte 0x21 broadcast to every
// node of the local IPX network (network 0, node ff:ff:ff:ff:ff:ff) on socket
// `port`, with MSG_DONTROUTE. True if all 9 bytes went; false without socket.
bool PUX_THISCALL ipxclient_query_0x401da0(void* c, u32 port);
// 0x401e30: the socket opened: WSAStartup(2.0), socket(AF_IPX, SOCK_DGRAM,
// NSPROTO_IPX), SO_BROADCAST, bound to any socket number, the three buffers,
// the receive thread (0x401f30). False when any of the first steps fails
// (nothing undone).
bool PUX_THISCALL ipxclient_open_0x401e30(void* c);
// 0x401f30: the receive thread's entry (CreateThread): 0x402340, then 1.
u32 PUX_STDCALL ipxclient_thread_0x401f30(void* c);
// 0x401f50: slot 4: disconnected (0x402170), the socket opened first when
// neither disconnecting nor connected; if that fails, closed (slot 5) and
// false.
bool PUX_THISCALL ipxclient_open_disconnected_0x401f50(void* c);
// 0x401f80 (address, port): connect to the server at the address text
// "NNNNNNNN:NNNNNNNNNNNN" (exactly 21 characters, ':' at 8; hex pairs read
// with strtol) and IPX socket `port`: opened as slot 4 does, disconnected,
// the sequences reset (send 1 after this one, expect 1), and the connect
// (0x22) sent reliable with sequence 0. The game's menu calls it directly.
bool PUX_THISCALL ipxclient_connect_0x401f80(void* c, const char* addr, u32 port);
// 0x402170: disconnected: a disconnect (0x11) sent to the server if
// connected (and +0x1c set), the unacknowledged queue dropped, not
// connected.
void PUX_THISCALL ipxclient_disconnect_0x402170(void* c);
// 0x402220: slot 5, closed: the thread terminated, both queues and the
// buffers freed, a disconnect (0x11) sent if connected, the socket closed,
// not disconnecting nor connected.
void PUX_THISCALL ipxclient_close_0x402220(void* c);
// 0x402340: the receive thread's body: recvfrom until it fails; a datagram
// from the server refreshes +0x48; every reliable one is acknowledged first;
// then its messages: 0x11 (server only) "Server shutdown." and disconnected,
// 0x12 (server only) acknowledgements, 0x13 answered 0x14, 0x34 accepted
// (event 0x17), 0x31 (anyone) with the sender's address written as its text,
// anything else from the server queued for the game.
void PUX_THISCALL ipxclient_receive_0x402340(void* c);
// 0x402720 (message): slot 0: when connected, a server silent for more than
// 10,000 ms gives event 0x18 "Timeout" and a disconnect, then resends
// (0x402b40); the first deliverable packet handed to the game (reliable ones
// in sequence, older duplicates dropped; when not connected the head, whatever
// it is). False when there is none.
bool PUX_THISCALL ipxclient_receive_0x402720(void* c, void* msg);
// 0x4028c0 (message): slot 1: false when not connected; the timeout check
// and resends as slot 0; then the message to the server, reliable alone at
// once (and a copy on the unacknowledged queue), unreliable into the batch.
// False for a message too big.
bool PUX_THISCALL ipxclient_send_0x4028c0(void* c, void* msg);
// 0x402b40: every unacknowledged packet older than 1,000 ms sent again to the
// server, its time restarted.
void PUX_THISCALL ipxclient_resend_0x402b40(void* c);
// 0x402d10: slot 2: the batch sent to the server and emptied.
void PUX_THISCALL ipxclient_flush_0x402d10(void* c);

}  // namespace pux::pue1::game
