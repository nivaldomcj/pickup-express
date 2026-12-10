// The network of the web build (ROADMAP 10.7.6, docs/port/web.md): what
// src/game/sys_net.cpp's sockets and link threads stand on in a browser.
//
// A page has no threads to spare (GitHub Pages cannot send the headers that
// shared memory needs) and no UDP. So:
//   - a link thread is a fiber (Emscripten's, over Asyncify), run by the game's
//     thread whenever it yields to the browser (src/web/yield.cpp): it runs until it
//     waits (for a datagram, or in Sleep) and the game's thread goes on.
//   - a socket is a WebSocket to pux-relay's TCP port (PUX_RELAY_URL, else
//     ws://<PUX_RELAY>/): the relay client (src/game/sys_relay.cpp) sends every
//     datagram to the relay anyway, one WebSocket message each. Without a relay a
//     send fails, as on a computer with no network.
#pragma once

#include <cstddef>

namespace pux::web {

// ---- fibers ----
using FiberEntry = void (*)(unsigned id);
// Fiber id (1..64) to run entry(id), the next time the game's thread runs them.
bool fiber_start(unsigned id, FiberEntry entry);
// The running fiber's id; 0 on the game's thread. A reference, so that
// sys_net.cpp's t_self (a thread_local natively) reads and writes it.
unsigned& fiber_self();
// In a fiber: back to the game's thread until ms have passed or socket fd (when
// not -1) has a datagram. May return earlier (fiber_join): the caller looks again.
void fiber_wait(unsigned ms, int fd = -1);
// In a fiber: it ends here.
[[noreturn]] void fiber_exit();
// On the game's thread: runs fiber id until it has ended (it was told to: its
// killed flag) and frees it.
void fiber_join(unsigned id);
// On the game's thread: each fiber whose wait is over runs until it waits again.
void run_fibers();

// ---- sockets ----
int ws_socket();
int ws_close(int fd);
// sendto: the datagram on fd's WebSocket (opened on the first send); to is kept as
// the sender of what comes back. -1 without a relay.
long long ws_sendto(int fd, const void* buf, std::size_t len, const void* to, std::size_t tolen);
// One datagram, never waiting: its length (*trunc when larger than len, the rest
// lost), from into *from; -1 when there is none.
long long ws_recv(int fd, void* buf, std::size_t len, void* from, std::size_t fromlen, bool* trunc);
// poll: 1 when fd has a datagram, else waits up to ms (-1: for ever) and tells.
int ws_poll(int fd, int ms);

}  // namespace pux::web
