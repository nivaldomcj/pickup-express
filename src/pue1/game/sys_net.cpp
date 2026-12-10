// The network section of the platform layer (src/game/sys.h) for the native
// game (milestone 7.5): Winsock 1.1 over BSD sockets (over Winsock 2 in the
// native Windows build, 8.1.5), the links' threads over pthreads, critical sections over recursive mutexes, UuidCreate over the
// system's random source. Our standalone exe calls the real Winsock (sys.h,
// 7.4); the substitution build the original's import slots.
//
// What the ported links (src/game/net*.h) hand over is the original's: a
// socket is a 32-bit word (INVALID_SOCKET 0xffffffff), a sockaddr is Winsock's
// bytes (sockaddr_in: family u16 little-endian, port and address in network
// order; IPX is not available here, its socket fails), options and flags are
// Winsock's numbers, a hostent is Winsock's 32-bit layout (in the arena, so
// the game reads its pointers as it reads its own), a critical section is the
// 0x18 bytes of a CRITICAL_SECTION inside the game object.
//
// TerminateThread: a link closing kills its threads before it frees what they
// use. Natively a thread cannot be killed at any point, so the kill is a flag
// that the thread's two blocking points check (recvfrom waits in 20 ms polls,
// a link thread's Sleep in 20 ms steps) and the killer waits for the thread to
// leave. Both points lie outside the links' critical sections, so a killed
// thread never holds one (the original's TerminateThread could leave one held).
// A link's new thread ends the one it replaces (create_thread, decided in 7.7).
//
// gethostbyaddr: when the address has no name (often, on a LAN without reverse
// DNS), the native lookup answers its dotted form instead of failing, so a
// client can still join (decided in 7.5; the original would join with the
// host's uninitialised address text: docs/game/network-protocol.md).
//
// PUX_NETLOG=1: every call into pux-net.log (the current folder), in pxrec's
// pxnet.log format (src/pxrec), so the same tools read the native captures.
//
// PUX_NET_DELAY / PUX_NET_LOSS: a simulated Internet on this game's datagrams,
// both ways (milestone 7.7; below, "the simulated Internet").
//
// The web build (10.7.6): a socket is a WebSocket to the relay and a link thread
// a fiber the game's thread runs when it yields (src/web/net.h); no simulated
// Internet there.
#include "game/sys.h"

#if !defined(PUX_SUBST) && !defined(PUX_STANDALONE)

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include <pthread.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <random>
#include <thread>
#include <vector>

#include "cc/ptr32.h"
#include "game/core.h"
#if defined(__EMSCRIPTEN__)
#include "web/net.h"
#endif

namespace pux::pue1::game::sys {

namespace {

// ---- the host's sockets: BSD, or Winsock 2 natively on Windows (8.1.5) ----
//
// On Windows every socket is non-blocking (FIONBIO at its creation): a read
// waits in poll first, as everywhere, and then never blocks, as MSG_DONTWAIT
// gives elsewhere. A datagram larger than the buffer fails there by itself
// (WSAEMSGSIZE); elsewhere MSG_TRUNC tells.
namespace os {
#if defined(_WIN32)
using ssize = long long;
void start() {
    static const bool started = [] {
        WSADATA d;
        return WSAStartup(MAKEWORD(2, 2), &d) == 0;
    }();
    (void)started;
}
int socket_udp() {
    start();
    const SOCKET s = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return -1;
    u_long on = 1;
    ::ioctlsocket(s, FIONBIO, &on);
    return int(s);  // a small number in practice: the game keeps a 32-bit word
}
int close(int fd) { return ::closesocket(SOCKET(fd)); }
// A copy of the socket that stays open after the game closes it (sim_close).
int dup(int fd) {
    WSAPROTOCOL_INFOW info;
    if (WSADuplicateSocketW(SOCKET(fd), GetCurrentProcessId(), &info) != 0) return -1;
    const SOCKET s = WSASocketW(FROM_PROTOCOL_INFO, FROM_PROTOCOL_INFO, FROM_PROTOCOL_INFO, &info, 0, 0);
    return s == INVALID_SOCKET ? -1 : int(s);
}
int poll(int fd, int ms) {
    WSAPOLLFD p = {SOCKET(fd), POLLRDNORM, 0};
    return WSAPoll(&p, 1, ms);
}
bool interrupted() { return false; }
bool again() { return WSAGetLastError() == WSAEWOULDBLOCK; }
ssize sendto(int fd, const void* buf, size_t len, int flags, const sockaddr_in& to) {
    return ::sendto(SOCKET(fd), static_cast<const char*>(buf), int(len), flags, reinterpret_cast<const sockaddr*>(&to), sizeof to);
}
constexpr bool kNonBlocking = true;
// One datagram, never waiting; *trunc when it was larger than len.
ssize recv(int fd, void* buf, size_t len, sockaddr_in& from, bool* trunc, bool) {
    int fl = sizeof from;
    const int n = ::recvfrom(SOCKET(fd), static_cast<char*>(buf), int(len), 0, reinterpret_cast<sockaddr*>(&from), &fl);
    *trunc = n < 0 && WSAGetLastError() == WSAEMSGSIZE;
    return *trunc ? ssize(len) : n;
}
int set_broadcast(int fd, int on) { return ::setsockopt(SOCKET(fd), SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&on), sizeof on); }
int bind(int fd, const sockaddr_in& sa) { return ::bind(SOCKET(fd), reinterpret_cast<const sockaddr*>(&sa), sizeof sa); }
#elif defined(__EMSCRIPTEN__)
// WebSockets to the relay (src/web/net.h): never blocking, as on Windows.
using ssize = long long;
constexpr bool kNonBlocking = true;
int socket_udp() { return pux::web::ws_socket(); }
int close(int fd) { return pux::web::ws_close(fd); }
int dup(int) { return -1; }
int poll(int fd, int ms) { return pux::web::ws_poll(fd, ms); }
bool interrupted() { return false; }
bool again() { return true; }  // after a recv that found nothing
ssize sendto(int fd, const void* buf, size_t len, int, const sockaddr_in& to) { return pux::web::ws_sendto(fd, buf, len, &to, sizeof to); }
ssize recv(int fd, void* buf, size_t len, sockaddr_in& from, bool* trunc, bool) {
    return pux::web::ws_recv(fd, buf, len, &from, sizeof from, trunc);
}
int set_broadcast(int, int) { return 0; }
int bind(int, const sockaddr_in&) { return 0; }  // the relay gives the flows their addresses
#else
using ssize = ssize_t;
constexpr bool kNonBlocking = false;
int socket_udp() {
    const int fd = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (fd >= 0) ::fcntl(fd, F_SETFD, FD_CLOEXEC);
    return fd;
}
int close(int fd) { return ::close(fd); }
int dup(int fd) { return ::dup(fd); }
int poll(int fd, int ms) {
    pollfd p = {fd, POLLIN, 0};
    return ::poll(&p, 1, ms);
}
bool interrupted() { return errno == EINTR; }
bool again() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR; }
ssize sendto(int fd, const void* buf, size_t len, int flags, const sockaddr_in& to) {
    return ::sendto(fd, buf, len, flags, reinterpret_cast<const sockaddr*>(&to), sizeof to);
}
// One datagram (a link thread's without waiting: should another thread share
// the socket, as the original's lost one could, it may take it first);
// *trunc when it was larger than len.
ssize recv(int fd, void* buf, size_t len, sockaddr_in& from, bool* trunc, bool wait) {
    iovec iov = {buf, len};
    msghdr m = {};
    m.msg_name = &from;
    m.msg_namelen = sizeof from;
    m.msg_iov = &iov;
    m.msg_iovlen = 1;
    const ssize_t n = ::recvmsg(fd, &m, wait ? 0 : MSG_DONTWAIT);
    *trunc = n >= 0 && (m.msg_flags & MSG_TRUNC);
    return n;
}
int set_broadcast(int fd, int on) { return ::setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &on, sizeof on); }
int bind(int fd, const sockaddr_in& sa) { return ::bind(fd, reinterpret_cast<const sockaddr*>(&sa), sizeof sa); }
#endif
}  // namespace os

// ---- the call log (PUX_NETLOG=1) ----

std::mutex g_log_lock;
std::FILE* g_log;
bool g_log_checked;
std::chrono::steady_clock::time_point g_log_t0;
#if defined(__EMSCRIPTEN__)
#define t_self (pux::web::fiber_self())  // the running fiber (10.7.6)
#else
thread_local unsigned t_self;  // the link thread's handle (0: not a link thread, e.g. the game's)
#endif

bool log_on() {
    std::lock_guard<std::mutex> l(g_log_lock);
    if (!g_log_checked) {
        g_log_checked = true;
        const char* v = std::getenv("PUX_NETLOG");
        if (v && v[0] == '1') g_log = std::fopen("pux-net.log", "w");
        g_log_t0 = std::chrono::steady_clock::now();
    }
    return g_log != nullptr;
}
// One line: the time since the first call, the thread (main, t<handle>), the call and its text.
void log_line(const char* call, const char* fmt, ...) {
    if (!log_on()) return;
    char text[0x1000];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    const auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - g_log_t0).count();
    std::lock_guard<std::mutex> l(g_log_lock);
    const long long s = static_cast<long long>(us / 1000000), f = static_cast<long long>(us % 1000000);
    if (t_self) std::fprintf(g_log, "%lld.%06lld t%u %s%s\n", s, f, t_self, call, text);
    else std::fprintf(g_log, "%lld.%06lld main %s%s\n", s, f, call, text);
    std::fflush(g_log);
}
// " a.b.c.d:port" of Winsock sockaddr bytes.
void addr_text(char* out, size_t n, const u8* a) {
    if (!a) std::snprintf(out, n, " -");
    else if ((a[0] | a[1] << 8) == 2) std::snprintf(out, n, " %u.%u.%u.%u:%u", a[4], a[5], a[6], a[7], unsigned(a[2] << 8 | a[3]));
    else std::snprintf(out, n, " family%u", unsigned(a[0] | a[1] << 8));
}
// A datagram as pxrec writes it: its messages' headers (type, sequence or size, flag), then its bytes.
void datagram_text(char* out, size_t n, const u8* p, int32_t len) {
    size_t o = 0;
    out[0] = 0;
    if (!p || len <= 0) return;
    for (int32_t at = 0, k = 0; at + 9 <= len && k < 40 && o + 40 < n; ++k) {
        u32 type, field;
        std::memcpy(&type, p + at, 4);
        std::memcpy(&field, p + at + 4, 4);
        const u8 flag = p[at + 8];
        o += size_t(std::snprintf(out + o, n - o, flag ? " [%x seq %u r]" : " [%x %u]", type, field));
        if (flag || !field) break;
        at += 9 + int32_t(field);
    }
    if (o + 2 < n) out[o++] = ' ';
    for (int32_t i = 0; i < len && i < 0x400 && o + 3 < n; ++i) o += size_t(std::snprintf(out + o, n - o, "%02x", p[i]));
    out[o] = 0;
}

// ---- the simulated Internet (milestone 7.7) ----
//
// PUX_NET_DELAY=<ms> or <min>-<max>: every datagram this game sends, and every
// one it receives, is held that long (a range: each one its own time, uniform,
// but never before the one ahead of it on the same socket, so each direction
// keeps its order, as Internet paths mostly do). On one game, both directions
// of its links get it (a round trip of twice the delay); on both games, they
// add. PUX_NET_REORDER=1: with a range, datagrams may overtake each other.
// PUX_NET_LOSS=<percent>: that share of the datagrams sent, and of those
// received, is thrown away, logged as "sendto dropped" and "recvfrom dropped"
// (as pxrec's PXNETDROP). The choices come from pxrec's linear congruential
// generator, with its fixed seed 1 or PUX_NET_SEED=<number>. A test aid: the links' code is unchanged, and
// with neither variable set nothing here runs.
//
// Sends go into one queue in time order, which a thread of its own sends; the
// game's sendto returns the length at once (what a real send of a datagram
// does). Receives: the link thread reading a socket reads what arrives, drops
// or queues it (one queue per socket), and hands over the first whose time has
// come; the log shows it then, as the game gets it. When a socket is closed,
// what it had received but not handed over goes; what it had sent still goes
// out on time (sim_close).

using Clock = std::chrono::steady_clock;

struct Sim {
    bool on = false;
    bool reorder = false;
    u32 lo = 0, hi = 0;  // the delay, ms
    u32 loss = 0;        // hundredths of a percent
};
std::once_flag g_sim_once;
Sim g_sim;
std::mutex g_sim_lock;  // the generator
u32 g_sim_state = 1;

u32 sim_next() {
    std::lock_guard<std::mutex> l(g_sim_lock);
    g_sim_state = g_sim_state * 1103515245u + 12345u;
    return g_sim_state >> 16;
}
// "<ms>" or "<min>-<max>", each at most 60,000.
bool parse_delay(const char* v, u32& lo, u32& hi) {
    char* end = nullptr;
    const unsigned long a = std::strtoul(v, &end, 10);
    if (end == v) return false;
    unsigned long b = a;
    if (*end == '-') {
        const char* w = end + 1;
        b = std::strtoul(w, &end, 10);
        if (end == w) return false;
    }
    if (*end || a > 60000 || b > 60000 || b < a) return false;
    lo = u32(a), hi = u32(b);
    return true;
}
const Sim& sim() {
    std::call_once(g_sim_once, [] {
        const char* d = std::getenv("PUX_NET_DELAY");
        const char* p = std::getenv("PUX_NET_LOSS");
        if (d && *d && !parse_delay(d, g_sim.lo, g_sim.hi)) {
            std::fprintf(stderr, "PUX_NET_DELAY: not <ms> or <min>-<max> (at most 60000), ignored\n");
            g_sim.lo = g_sim.hi = 0;
        }
        if (p && *p) {
            char* end = nullptr;
            const double v = std::strtod(p, &end);
            if (*end || !(v >= 0.0 && v <= 100.0)) std::fprintf(stderr, "PUX_NET_LOSS: not a percent from 0 to 100, ignored\n");
            else g_sim.loss = u32(v * 100.0 + 0.5);
        }
        if (const char* n = std::getenv("PUX_NET_SEED"); n && *n) g_sim_state = u32(std::strtoul(n, nullptr, 10));
        if (const char* r = std::getenv("PUX_NET_REORDER"); r && r[0] == '1') g_sim.reorder = true;
        g_sim.on = g_sim.hi > 0 || g_sim.loss > 0;
#if defined(__EMSCRIPTEN__)
        g_sim.on = false;  // its sender is a thread of its own
#endif
        if (g_sim.on)
            log_line("netsim", " delay %u-%u ms%s, loss %u.%02u%%, seed %u", g_sim.lo, g_sim.hi, g_sim.reorder ? " (reordering)" : "",
                     g_sim.loss / 100, g_sim.loss % 100, g_sim_state);
    });
    return g_sim;
}
bool sim_drop() { return g_sim.loss && sim_next() % 10000 < g_sim.loss; }
Clock::time_point sim_due() {
    const u32 ms = g_sim.lo + (g_sim.hi > g_sim.lo ? sim_next() % (g_sim.hi - g_sim.lo + 1) : 0);
    return Clock::now() + std::chrono::milliseconds(ms);
}

struct Held {
    Clock::time_point due;
    int fd;
    int flags;  // native sendto flags
    sockaddr_in addr;  // the destination, or the sender
    std::vector<u8> data;
};
// Into a queue in time order, after those due at the same time.
void hold(std::deque<Held>& q, Held&& h) {
    auto at = q.end();
    while (at != q.begin() && std::prev(at)->due > h.due) --at;
    q.insert(at, std::move(h));
}

std::mutex g_out_lock;  // the send queue; also held while it sends, and by closesocket
std::condition_variable g_out_cv;
std::deque<Held> g_out;
bool g_out_thread;
std::map<int, unsigned> g_closed;  // a closed socket's copy (dup) -> its datagrams still to send
std::map<int, Clock::time_point> g_last_out;  // per socket: the time of its last datagram held

void sender() {
    std::unique_lock<std::mutex> l(g_out_lock);
    for (;;) {
        if (g_out.empty()) {
            g_out_cv.wait(l);
            continue;
        }
        if (Clock::now() < g_out.front().due) {
            g_out_cv.wait_until(l, g_out.front().due);
            continue;
        }
        const Held& h = g_out.front();
        os::sendto(h.fd, h.data.data(), h.data.size(), h.flags, h.addr);
        const int fd = h.fd;
        g_out.pop_front();
        if (auto it = g_closed.find(fd); it != g_closed.end() && --it->second == 0) {
            os::close(fd);
            g_closed.erase(it);
        }
    }
}
void sim_send(int fd, const void* buf, int32_t len, int flags, const sockaddr_in& to) {
    Held h{sim_due(), fd, flags, to, std::vector<u8>(static_cast<const u8*>(buf), static_cast<const u8*>(buf) + len)};
    std::lock_guard<std::mutex> l(g_out_lock);
    if (!g_sim.reorder) {
        Clock::time_point& last = g_last_out[fd];
        if (h.due < last) h.due = last;
        last = h.due;
    }
    if (!g_out_thread) {
        g_out_thread = true;
        std::thread(sender).detach();
    }
    hold(g_out, std::move(h));
    g_out_cv.notify_one();
}

std::mutex g_in_lock;
std::map<int, std::deque<Held>> g_in;  // per socket

// A socket closed: what it still had to hand over goes with it; what it still
// had to send goes out on time, as from a real network, through a copy of the
// socket (dup) that the sender closes after the last one. Under the send
// queue's lock, so the sender never sends on a number reused.
int sim_close(int fd) {
    int r;
    {
        std::lock_guard<std::mutex> l(g_out_lock);
        unsigned left = 0;
        for (const Held& h : g_out) left += h.fd == fd;
        const int copy = left ? os::dup(fd) : -1;
        for (auto it = g_out.begin(); it != g_out.end();) {
            if (it->fd != fd) ++it;
            else if (copy >= 0) (it++)->fd = copy;
            else it = g_out.erase(it);
        }
        if (copy >= 0) g_closed[copy] = left;
        g_last_out.erase(fd);
        r = os::close(fd);
    }
    std::lock_guard<std::mutex> l(g_in_lock);
    g_in.erase(fd);
    return r;
}

// ---- Winsock's bytes and the native ones ----

bool to_native(const void* wa, int32_t len, sockaddr_in& sa) {
    const u8* a = static_cast<const u8*>(wa);
    if (!a || len < 16 || (a[0] | a[1] << 8) != 2) return false;
    std::memset(&sa, 0, sizeof sa);
#if defined(__APPLE__)
    sa.sin_len = sizeof sa;
#endif
    sa.sin_family = AF_INET;
    std::memcpy(&sa.sin_port, a + 2, 2);
    std::memcpy(&sa.sin_addr, a + 4, 4);
    return true;
}
void to_winsock(const sockaddr_in& sa, u8* a) {
    std::memset(a, 0, 16);
    a[0] = 2;
    std::memcpy(a + 2, &sa.sin_port, 2);
    std::memcpy(a + 4, &sa.sin_addr, 4);
}

// The hostent the lookups answer, Winsock's layout in the arena, one per thread
// (Winsock's is per thread too): +0 the name, +4 the aliases (an empty list),
// +8 AF_INET, +0xa 4, +0xc the address list (one address, then 0).
u8* hostent_of(u32 addr, const char* name) {
    thread_local u8* h = nullptr;
    if (!h) h = static_cast<u8*>(::operator new(0x140));  // the arena (natively the global operator new)
    std::memset(h, 0, 0x140);
    char* text = reinterpret_cast<char*>(h + 0x20);
    std::snprintf(text, 0x120, "%s", name);
    set_ptr(h, 0x0, text);
    set_ptr(h, 0x4, h + 0x18);  // aliases: the word at +0x18, 0
    at<u16>(h, 0x8) = 2;
    at<u16>(h, 0xa) = 4;
    set_ptr(h, 0xc, h + 0x10);  // the list: +0x10 the first, +0x14 0
    set_ptr(h, 0x10, h + 0x1c);
    std::memcpy(h + 0x1c, &addr, 4);
    return h;
}
void hostent_text(char* out, size_t n, const u8* h) {
    if (!h) {
        std::snprintf(out, n, " = null");
        return;
    }
    const u8* a = h + 0x1c;
    std::snprintf(out, n, " = %s %u.%u.%u.%u", reinterpret_cast<const char*>(h + 0x20), a[0], a[1], a[2], a[3]);
}

// ---- the link threads ----

struct Thread {
    pthread_t t;
    ThreadProc proc;
    void* param;
    bool used, joined, closed, done;
    std::atomic<bool> killed;
    char* stack;  // in the arena (8.1.3), the slot's for good
};
// A link thread's stack: inside the arena, as the game thread's
// (src/cc/native/stack.cpp), for the pointers the links keep to their stack
// objects. 1 MB, Windows' default for the original's CreateThread. (Windows
// itself: the OS's stacks, already inside: create_thread.)
#if !defined(_WIN32)
constexpr size_t kThreadStack = size_t(1) << 20;
constexpr size_t kPage = 0x4000;
#endif
constexpr unsigned kThreads = 64;
Thread g_threads[kThreads];
std::mutex g_threads_lock;

// The calling link thread ends (killed, or its procedure returned): its slot is
// free once its handle is closed too.
void leave(unsigned self) {
    std::lock_guard<std::mutex> l(g_threads_lock);
    g_threads[self - 1].done = true;  // its slot is taken again once its handle is closed (create_thread joins it)
}
[[noreturn]] void exit_killed() {
    leave(t_self);
#if defined(__EMSCRIPTEN__)
    pux::web::fiber_exit();
#else
    pthread_exit(nullptr);
    __builtin_unreachable();  // winpthreads does not declare pthread_exit noreturn
#endif
}
bool killed() { return t_self && g_threads[t_self - 1].killed.load(); }

void* trampoline(void* arg) {
    const unsigned self = static_cast<unsigned>(reinterpret_cast<uintptr_t>(arg));
    t_self = self;
    Thread& th = g_threads[self - 1];
    th.proc(th.param);
    leave(self);
    return nullptr;
}
#if defined(__EMSCRIPTEN__)
void fiber_entry(unsigned self) { trampoline(reinterpret_cast<void*>(uintptr_t(self))); }
#endif
// Waits for link thread self to end (it was told to, or has).
void join_thread(unsigned self) {
#if defined(__EMSCRIPTEN__)
    pux::web::fiber_join(self);
#else
    pthread_join(g_threads[self - 1].t, nullptr);
#endif
}

std::recursive_mutex* cs_mutex(void* cs) {
    std::recursive_mutex* m;
    std::memcpy(&m, cs, sizeof(std::recursive_mutex*));
    return m;
}

}  // namespace

int32_t wsa_startup(u32 version, void* data) {
    if (data) {
        std::memset(data, 0, 0x190);
        at<u16>(data, 0) = u16(version);  // wVersion
        at<u16>(data, 2) = 0x0202;        // wHighVersion
        std::snprintf(static_cast<char*>(data) + 4, 257, "pux BSD sockets");
    }
    log_line("WSAStartup", " %x = 0", version);
    return 0;
}

u32 net_socket(int32_t af, int32_t type, int32_t proto) {
    int fd = -1;
    if (af == 2 && type == 2 && (proto == 17 || proto == 0)) fd = os::socket_udp();
    const u32 r = fd >= 0 ? u32(fd) : kInvalidSocket;
    log_line("socket", " %d %d %d = %x", af, type, proto, r);
    return r;
}

int32_t net_bind(u32 s, const void* addr, int32_t len) {
    sockaddr_in sa;
    const int32_t r = to_native(addr, len, sa) && os::bind(int(s), sa) == 0 ? 0 : kSocketError;
    char a[64];
    addr_text(a, sizeof a, static_cast<const u8*>(addr));
    log_line("bind", " %x%s = %d", s, a, r);
    if (r == 0) relay::bound(s, addr, len);
    return r;
}

int32_t net_setsockopt(u32 s, int32_t level, int32_t name, const void* v, int32_t len) {
    int32_t r = kSocketError;
    if (level == 0xffff && name == 0x20 && v && len >= 4) {  // SOL_SOCKET, SO_BROADCAST
        int on;
        std::memcpy(&on, v, 4);
        r = os::set_broadcast(int(s), on) == 0 ? 0 : kSocketError;
    }
    char hex[40] = {};
    for (int32_t i = 0; v && i < len && i < 16; ++i) std::snprintf(hex + 2 * i, 3, "%02x", static_cast<const u8*>(v)[i]);
    log_line("setsockopt", " %x %x %x %s = %d", s, level, name, hex, r);
    return r;
}

namespace {
// A datagram onto the wire: through the simulated Internet when it is on
// (dropped: *dropped), else sendto.
int32_t send_wire(u32 s, const void* buf, int32_t len, int native, const sockaddr_in& sa, bool* dropped) {
    if (sim().on) {
        *dropped = sim_drop();
        if (!*dropped) sim_send(int(s), buf, len, native, sa);
        return len;
    }
    const os::ssize n = os::sendto(int(s), buf, size_t(len), native, sa);
    return n >= 0 ? int32_t(n) : kSocketError;
}
}  // namespace

// On a relayed socket the datagram goes to the relay in its frame
// (relay::wrap); the log shows the game's datagram and where the game sent it.
int32_t net_sendto(u32 s, const void* buf, int32_t len, int32_t flags, const void* to, int32_t tolen) {
    sockaddr_in sa;
    int32_t r = kSocketError;
    bool dropped = false;
    static thread_local std::vector<u8> frame(relay::kFrameMax);
    int32_t flen = 0;
    u8 server[16];
    const bool relayed = buf && relay::wrap(s, buf, len, to, frame.data(), &flen, server);
    if (relayed ? to_native(server, 16, sa) : (to_native(to, tolen, sa) && buf && len >= 0)) {
        const int native = (flags & 4) ? MSG_DONTROUTE : 0;  // Winsock's MSG_DONTROUTE
        r = relayed ? send_wire(s, frame.data(), flen, native, sa, &dropped) : send_wire(s, buf, len, native, sa, &dropped);
        if (relayed && r == flen) r = len;
    }
    if (log_on()) {
        char a[64];
        addr_text(a, sizeof a, static_cast<const u8*>(to));
        static thread_local char d[0xb00];
        datagram_text(d, sizeof d, static_cast<const u8*>(buf), len);
        log_line(dropped ? "sendto dropped" : "sendto", " %x%s %d = %d%s", s, a, len, r, d);
    }
    return r;
}

// The relay client's own frames (sys.h): no relay, no log line.
int32_t net_raw_sendto(u32 s, const void* buf, int32_t len, const u8* to) {
    sockaddr_in sa;
    bool dropped = false;
    if (!to_native(to, 16, sa)) return kSocketError;
    return send_wire(s, buf, len, 0, sa, &dropped);
}

u32 net_clock_ms() {
    return u32(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}

void net_note(const char* text) {
    size_t n = std::strlen(text);
    while (n && text[n - 1] == '\n') --n;
    log_line("note", " %.*s", int(n), text);
}

namespace {

// The log line of a datagram received (r: its length, or kSocketError).
void log_received(const char* call, u32 s, const u8* wa, const void* buf, int32_t r) {
    if (!log_on()) return;
    char a[64];
    addr_text(a, sizeof a, wa);
    static thread_local char d[0xb00];
    datagram_text(d, sizeof d, static_cast<const u8*>(buf), r);
    log_line(call, " %x%s = %d%s", s, a, r, d);
}

// With the simulated Internet on, in a link thread: what arrives is read at
// once, dropped or held (this socket's queue, in time order); the first held
// datagram whose time has come is handed over. Polls of at most 20 ms, so a
// killed thread still leaves and the relay's keepalives go out.
int32_t sim_receive(u32 s, void* buf, int32_t len, u8* wa, bool* got) {
    static thread_local std::vector<u8> in(0x10000);
    const int fd = int(s);
    for (;;) {
        if (killed()) exit_killed();
        relay::tick(s);
        int wait = 20;
        Held h{};
        bool ready = false;
        {
            std::lock_guard<std::mutex> l(g_in_lock);
            auto& q = g_in[fd];
            if (!q.empty()) {
                const auto now = Clock::now();
                if (q.front().due <= now) {
                    h = std::move(q.front());
                    q.pop_front();
                    ready = true;
                } else {
                    const auto ms = std::chrono::ceil<std::chrono::milliseconds>(q.front().due - now).count();
                    wait = ms < 1 ? 1 : ms < 20 ? int(ms) : 20;
                }
            }
        }
        if (ready) {
            to_winsock(h.addr, wa);
            *got = true;
            const int32_t n = int32_t(h.data.size());
            std::memcpy(buf, h.data.data(), size_t(n <= len ? n : len));
            return n <= len ? n : kSocketError;  // larger than the buffer: WSAEMSGSIZE
        }
        const int k = os::poll(fd, wait);
        if (killed()) exit_killed();
        if (k == 0 || (k < 0 && os::interrupted())) continue;
        sockaddr_in sa = {};
        bool trunc;
        // Without waiting, as below (receive).
        const os::ssize n = os::recv(fd, in.data(), in.size(), sa, &trunc, false);
        if (n < 0 && os::again()) continue;
        if (n < 0) return kSocketError;
        if (sim_drop()) {
            u8 da[16];
            to_winsock(sa, da);
            log_received("recvfrom dropped", s, da, in.data(), int32_t(n));
            continue;
        }
        Held held{sim_due(), fd, 0, sa, std::vector<u8>(in.begin(), in.begin() + n)};
        std::lock_guard<std::mutex> l(g_in_lock);
        std::deque<Held>& q = g_in[fd];
        if (!g_sim.reorder && !q.empty() && held.due < q.back().due) held.due = q.back().due;  // in order
        hold(q, std::move(held));
    }
}

// One datagram off the socket (or the simulator), its sender into wa (when it
// returns one): a link thread waits in 20 ms polls and leaves when killed. A
// datagram larger than the buffer fails, as Winsock's WSAEMSGSIZE (the game
// sends none).
int32_t receive(u32 s, void* buf, int32_t len, u8* wa, bool* got) {
    *got = false;
    if (t_self && sim().on) return sim_receive(s, buf, len, wa, got);
    sockaddr_in sa = {};
    bool trunc = false;
    os::ssize n;
    for (;;) {
        if (t_self) {
            if (killed()) exit_killed();
            relay::tick(s);
            const int k = os::poll(int(s), 20);
            if (killed()) exit_killed();
            if (k == 0 || (k < 0 && os::interrupted())) continue;
#if defined(_WIN32) || defined(__EMSCRIPTEN__)
        } else {
            os::poll(int(s), -1);  // the socket never blocks here (os)
#endif
        }
        // A link thread reads without waiting, after its poll: should another
        // thread share the socket (as the original's lost one could,
        // create_thread), it may take the datagram first.
        n = os::recv(int(s), buf, size_t(len), sa, &trunc, !t_self);
        if (!((t_self || os::kNonBlocking) && n < 0 && os::again())) break;
    }
    if (n >= 0 || trunc) to_winsock(sa, wa), *got = true;
    return n >= 0 && !trunc ? int32_t(n) : kSocketError;
}

}  // namespace

// What the game gets, and the log line of it. On a relayed socket the relay's
// frames are read into a buffer of their own and unwrapped (relay::unwrap):
// the log shows the game's datagram and its virtual sender.
int32_t net_recvfrom(u32 s, void* buf, int32_t len, int32_t, void* from, int32_t* fromlen) {
    u8 wa[16];
    bool got;
    int32_t r;
    if (!relay::relayed(s)) {
        r = receive(s, buf, len, wa, &got);
    } else {
        static thread_local std::vector<u8> frame(relay::kFrameMax);
        for (;;) {
            const int32_t n = receive(s, frame.data(), relay::kFrameMax, wa, &got);
            if (n < 0) {
                r = n;
                break;
            }
            u8 v[16];
            r = relay::unwrap(s, frame.data(), n, wa, buf, len, v);
            if (r == relay::kConsumed) continue;
            if (r < 0) r = kSocketError;  // larger than the game's buffer
            std::memcpy(wa, v, 16);
            break;
        }
    }
    if (got && from && fromlen && *fromlen >= 16) std::memcpy(from, wa, 16), *fromlen = 16;
    log_received("recvfrom", s, got ? wa : nullptr, buf, r);
    return r;
}

int32_t net_closesocket(u32 s) {
    relay::closed(s);
    const int32_t r = (sim().on ? sim_close(int(s)) : os::close(int(s))) == 0 ? 0 : kSocketError;
    log_line("closesocket", " %x = %d", s, r);
    return r;
}

u8* net_gethostbyname(const char* name) {
    u8* h = nullptr;
    addrinfo hints = {};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_flags = AI_CANONNAME;
    addrinfo* res = nullptr;
    if (name && ::getaddrinfo(name, nullptr, &hints, &res) == 0 && res) {
        const auto* sa = reinterpret_cast<const sockaddr_in*>(res->ai_addr);
        u32 addr;
        std::memcpy(&addr, &sa->sin_addr, 4);
        h = hostent_of(addr, res->ai_canonname ? res->ai_canonname : name);
        ::freeaddrinfo(res);
    }
    char t[300];
    hostent_text(t, sizeof t, h);
    log_line("gethostbyname", " \"%s\"%s", name ? name : "", t);
    return h;
}

u8* net_gethostbyaddr(const void* addr, int32_t len, int32_t type) {
    u8* h = nullptr;
    const u8* b = static_cast<const u8*>(addr);
    if (b && len == 4 && type == 2) {
        sockaddr_in sa = {};
#if defined(__APPLE__)
        sa.sin_len = sizeof sa;
#endif
        sa.sin_family = AF_INET;
        std::memcpy(&sa.sin_addr, b, 4);
        char name[NI_MAXHOST];
        // NI_NAMEREQD: a name or an error; on an error, the dotted form (above).
        if (::getnameinfo(reinterpret_cast<sockaddr*>(&sa), sizeof sa, name, sizeof name, nullptr, 0, NI_NAMEREQD) != 0)
            std::snprintf(name, sizeof name, "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
        u32 a;
        std::memcpy(&a, b, 4);
        h = hostent_of(a, name);
    }
    char t[300];
    hostent_text(t, sizeof t, h);
    if (b && len == 4) log_line("gethostbyaddr", " %u.%u.%u.%u%s", b[0], b[1], b[2], b[3], t);
    return h;
}

u32 net_inet_addr(const char* s) {
    const u32 r = s ? u32(::inet_addr(s)) : 0xffffffffu;
    log_line("inet_addr", " \"%s\" = %x", s ? s : "", r);
    return r;
}

char* net_inet_ntoa(u32 in) {
    thread_local char text[16];
    const u8* b = reinterpret_cast<const u8*>(&in);
    std::snprintf(text, sizeof text, "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
    log_line("inet_ntoa", " %x = %s", in, text);
    return text;
}

// A link's lost thread (decided in 7.7): when the server list's join opens a
// second socket and receive thread for the same link (0x4042c0 from 0x404490),
// the link keeps only the new handle, and the first thread lives on, blocked on
// the first socket. On XP it stays there (net9, net11: a handful of reads on
// the old socket, the rest on the new one by the new thread). But a datagram
// still reaching the old socket, such as a server list answer in flight, sends
// it round its loop onto the new socket (it reads the link's socket field each
// time). Two threads then receive into the link's one receive buffer, and two
// datagrams arriving together mix: natively, under 50-250 ms of jitter, the
// join's accept (9 bytes) overwrote the head of reliable message 1, which was
// acked but never handed over, and the in-order queue held every later one
// (net14 j50-250l3, 2026-12-04). On the Internet the original would do the
// same whenever an answer is in flight at the join. Natively the older thread
// ends here, as soon as the link starts a new one for the same procedure and
// object: what XP shows on a LAN. Its slot is freed: no one holds its handle.
static void end_lost_threads(ThreadProc proc, void* param) {
    for (unsigned i = 0; i < kThreads; ++i) {
        Thread& o = g_threads[i];
        if (i + 1 == t_self || !o.used || o.closed || o.joined || o.proc != proc || o.param != param) continue;
        o.killed = true;
        join_thread(i + 1);
        {
            std::lock_guard<std::mutex> l(g_threads_lock);
            o.joined = o.closed = true;
            o.used = false;
        }
        log_line("thread", " t%u ended: a new thread for its link", i + 1);
    }
}

u32 create_thread(ThreadProc proc, void* param, u32* tid) {
    end_lost_threads(proc, param);
    unsigned self = 0;
    {
        std::lock_guard<std::mutex> l(g_threads_lock);
        for (unsigned i = 0; i < kThreads && !self; ++i) {
            Thread& th = g_threads[i];
            if (th.used && th.closed && th.done && !th.joined) {
                // ended and its handle closed: joined (at once: it is past its
                // last use of the slot), so its stack is free for the next one
                join_thread(i + 1);
                th.joined = true;
                th.used = false;
            }
            if (!th.used) {
                th.used = true;
                th.joined = th.closed = th.done = false;
                th.killed = false;
                th.proc = proc;
                th.param = param;
                self = i + 1;
            }
        }
    }
    if (!self) return 0;
#if defined(__EMSCRIPTEN__)
    const int created = pux::web::fiber_start(self, &fiber_entry) ? 0 : 1;
#else
    Thread& th = g_threads[self - 1];
    pthread_attr_t attr;
    pthread_attr_init(&attr);
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)  // Windows: the image sits low, its threads' stacks above it (src/cc/native/arena.cpp)
    if (!th.stack) th.stack = static_cast<char*>(pux::cc::arena::alloc(kThreadStack + kPage));
    pthread_attr_setstack(&attr, reinterpret_cast<char*>((reinterpret_cast<uintptr_t>(th.stack) + kPage - 1) & ~uintptr_t(kPage - 1)),
                          kThreadStack);
#endif
    const int created = pthread_create(&th.t, &attr, &trampoline, reinterpret_cast<void*>(uintptr_t(self)));
    pthread_attr_destroy(&attr);
#endif
    if (created != 0) {
        std::lock_guard<std::mutex> l(g_threads_lock);
        g_threads[self - 1].used = false;
        return 0;
    }
    if (tid) *tid = self;
    return self;
}

int32_t terminate_thread(u32 h, u32) {
    if (!h || h > kThreads) return 0;
    Thread& th = g_threads[h - 1];
    if (!th.used || th.closed) return 0;
    if (h == t_self) exit_killed();
    th.killed = true;
    if (!th.joined) {
        join_thread(h);
        th.joined = true;
    }
    return 1;
}

int32_t close_handle(u32 h) {
    if (!h || h > kThreads) return 0;
    Thread& th = g_threads[h - 1];
    std::lock_guard<std::mutex> l(g_threads_lock);
    if (!th.used || th.closed) return 0;
    th.closed = true;
    if (th.joined) th.used = false;  // joined: gone; else create_thread joins it once it has ended
    return 1;
}

// A critical section: a recursive mutex (Win32's are recursive), its address
// kept in the CRITICAL_SECTION's first bytes.
void cs_init(void* cs) {
    auto* m = new std::recursive_mutex;  // only its address is kept: a native pointer, not a 32-bit word
    std::memset(cs, 0, 0x18);
    std::memcpy(cs, &m, sizeof(std::recursive_mutex*));
}
void cs_delete(void* cs) {
    delete cs_mutex(cs);
    std::memset(cs, 0, 0x18);
}
void cs_enter(void* cs) { cs_mutex(cs)->lock(); }
void cs_leave(void* cs) { cs_mutex(cs)->unlock(); }

// sys::sleep in a link thread (the ping thread's 5 s): steps of at most 20 ms,
// leaving when killed; the last step ends on the time, as Win32's Sleep (XP's
// pings are 4,998-5,001 ms apart, net7). Whole 20 ms steps overshot by up to
// 20 ms, and one lost ping then left more than the links' 10,000 ms of
// silence (7.7).
bool net_thread_sleep(u32 ms) {
    if (!t_self) return false;
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    for (auto now = std::chrono::steady_clock::now(); now < end; now = std::chrono::steady_clock::now()) {
        if (killed()) exit_killed();
#if defined(__EMSCRIPTEN__)
        pux::web::fiber_wait(unsigned(std::chrono::ceil<std::chrono::milliseconds>(end - now).count()));
#else
        std::this_thread::sleep_for(std::min<std::chrono::steady_clock::duration>(end - now, std::chrono::milliseconds(20)));
#endif
    }
    if (killed()) exit_killed();
    return true;
}

// UuidCreate: a random (version 4) UUID.
void uuid_create(void* out) {
    std::random_device rd;
    u8* b = static_cast<u8*>(out);
    for (unsigned i = 0; i < 16; i += 4) {
        const u32 v = rd();
        std::memcpy(b + i, &v, 4);
    }
    b[7] = u8((b[7] & 0x0f) | 0x40);  // Data3's high nibble (Data3 is little-endian at +6): version 4
    b[8] = u8((b[8] & 0x3f) | 0x80);  // the variant
}

}  // namespace pux::pue1::game::sys

#endif
