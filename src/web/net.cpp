#include "web/net.h"

#include <emscripten.h>
#include <emscripten/fiber.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "web/yield.h"

// ---- the WebSocket side (Module.puxWs: fd -> { ws, queue, pending }) ----

EM_JS(void, pux_ws_send, (int fd, const char* url, const void* buf, int len), {
    const all = Module.puxWs || (Module.puxWs = {});
    let k = all[fd];
    if (!k) {
        k = all[fd] = { queue: [], pending: [], closed: false, sent: 0, received: 0 };
        try {
            k.ws = new WebSocket(UTF8ToString(url));
            k.ws.binaryType = "arraybuffer";
            k.ws.onopen = () => {
                for (const p of k.pending) k.ws.send(p);
                k.pending = [];
            };
            k.ws.onmessage = (e) => {
                if (!(e.data instanceof ArrayBuffer)) return;
                k.queue.push(new Uint8Array(e.data));
                ++k.received;
            };
            k.ws.onclose = k.ws.onerror = () => {
                if (!k.closed) err(`net: the WebSocket to the relay ${UTF8ToString(url)} closed`);
                k.closed = true;
            };
        } catch (e) {
            err(`net: ${e}`);
            k.closed = true;
        }
    }
    if (k.closed) return;  // lost, as a datagram would be
    const data = HEAPU8.slice(buf, buf + len);
    ++k.sent;
    if (k.ws.readyState === 1) k.ws.send(data);
    else k.pending.push(data);
});
EM_JS(int, pux_ws_count, (int fd), {
    const k = Module.puxWs && Module.puxWs[fd];
    return k ? k.queue.length : 0;
});
// The next datagram into buf (at most len bytes): its whole length, or -1.
EM_JS(int, pux_ws_take, (int fd, void* buf, int len), {
    const k = Module.puxWs && Module.puxWs[fd];
    if (!k || !k.queue.length) return -1;
    const d = k.queue.shift();
    HEAPU8.set(d.subarray(0, Math.min(len, d.length)), buf);
    return d.length;
});
EM_JS(void, pux_ws_close, (int fd), {
    const k = Module.puxWs && Module.puxWs[fd];
    if (!k) return;
    k.closed = true;
    if (k.ws) k.ws.close();
    delete Module.puxWs[fd];
});

namespace pux::web {

namespace {

// PUX_WEB_NETTRACE=1: the fibers' and sockets' events on stderr.
bool trace_on() {
    static const bool on = [] {
        const char* v = std::getenv("PUX_WEB_NETTRACE");
        return v && v[0] == '1';
    }();
    return on;
}
// Also kept in the page (Module.puxNetTrace, the last 400 lines), which a run can
// read after a hang: the console's lines are lost while the thread loops.
EM_JS(void, pux_net_trace, (const char* line), {
    const t = Module.puxNetTrace || (Module.puxNetTrace = []);
    t.push(UTF8ToString(line));
    if (t.length > 400) t.shift();
});
#define TRACE(...) \
    do { \
        if (trace_on()) { \
            char trace_line[200]; \
            std::snprintf(trace_line, sizeof trace_line, __VA_ARGS__); \
            pux_net_trace(trace_line); \
            std::fprintf(stderr, "webnet: %s", trace_line); \
        } \
    } while (0)

// ---- fibers ----

constexpr unsigned kFibers = 64;
constexpr size_t kCStack = size_t(1) << 20;      // 1 MB, Windows' default for the original's CreateThread
constexpr size_t kAsyncStack = size_t(1) << 20;  // what Asyncify saves of a waiting fiber's calls

struct Fiber {
    emscripten_fiber_t ctx;
    void* c_stack;
    void* async_stack;
    FiberEntry entry;
    bool ended;
    double wake;  // emscripten_get_now() ms
    int fd;       // waits for a datagram on it too (-1: no)
    emscripten_fiber_t* back;  // who resumed it: the game's thread, or a fiber ending it (fiber_join)
};
Fiber* g_fibers[kFibers + 1];
emscripten_fiber_t g_main;
void* g_main_async;
unsigned g_self;  // the running fiber, 0: the game's thread
bool g_running;   // run_fibers is on the stack

void entry_of(void* arg) {
    const unsigned id = unsigned(reinterpret_cast<uintptr_t>(arg));
    g_fibers[id]->entry(id);
    fiber_exit();
}

// Runs fiber id until it waits or ends, from the game's thread or from another
// fiber (a link thread ending another: TerminateThread); it comes back to the caller.
void resume(unsigned id) {
    Fiber* f = g_fibers[id];
    if (!f || f->ended || id == g_self) return;
    if (!g_main_async) {
        g_main_async = std::aligned_alloc(16, kAsyncStack);
        emscripten_fiber_init_from_current_context(&g_main, g_main_async, kAsyncStack);
    }
    const unsigned caller = g_self;
    f->back = caller ? &g_fibers[caller]->ctx : &g_main;
    g_self = id;
    emscripten_fiber_swap(f->back, &f->ctx);
    g_self = caller;
}

void free_fiber(unsigned id) {
    Fiber* f = g_fibers[id];
    if (!f) return;
    std::free(f->c_stack);
    std::free(f->async_stack);
    delete f;
    g_fibers[id] = nullptr;
}

const char* relay_url() {
    static char url[300];
    static bool read;
    if (!read) {
        read = true;
        if (const char* u = std::getenv("PUX_RELAY_URL"); u && *u) std::snprintf(url, sizeof url, "%s", u);
        else if (const char* r = std::getenv("PUX_RELAY"); r && *r) std::snprintf(url, sizeof url, "ws://%s/", r);
    }
    return url[0] ? url : nullptr;
}

struct Sock {
    bool used;
    uint8_t to[16];  // the last address sent to: the sender of what comes back
    bool sent;
};
constexpr int kSockets = 64;
constexpr int kFirstFd = 3;
Sock g_socks[kSockets];
Sock* sock(int fd) { return fd >= kFirstFd && fd < kFirstFd + kSockets && g_socks[fd - kFirstFd].used ? &g_socks[fd - kFirstFd] : nullptr; }

}  // namespace

bool fiber_start(unsigned id, FiberEntry entry) {
    if (!id || id > kFibers) return false;
    free_fiber(id);
    auto* f = new Fiber{};
    // 16-byte aligned: Emscripten's malloc gives 8, and a C stack whose top is
    // not on 16 bytes breaks the C library (musl's stdio loops for ever in a
    // fiber; found 2026-12-10, ROADMAP 10.7.6).
    f->c_stack = std::aligned_alloc(16, kCStack);
    f->async_stack = std::aligned_alloc(16, kAsyncStack);
    if (!f->c_stack || !f->async_stack) {
        std::free(f->c_stack);
        std::free(f->async_stack);
        delete f;
        return false;
    }
    f->entry = entry;
    f->fd = -1;
    emscripten_fiber_init(&f->ctx, &entry_of, reinterpret_cast<void*>(uintptr_t(id)), f->c_stack, kCStack, f->async_stack, kAsyncStack);
    g_fibers[id] = f;
    TRACE("fiber %u started by %u\n", id, g_self);
    return true;
}

unsigned& fiber_self() { return g_self; }

void fiber_wait(unsigned ms, int fd) {
    Fiber* f = g_self ? g_fibers[g_self] : nullptr;
    if (!f) {
        sleep(ms);
        return;
    }
    f->wake = emscripten_get_now() + ms;
    f->fd = fd;
    emscripten_fiber_swap(&f->ctx, f->back);
}

void fiber_exit() {
    Fiber* f = g_fibers[g_self];
    TRACE("fiber %u ends\n", g_self);
    f->ended = true;
    emscripten_fiber_swap(&f->ctx, f->back);
    std::abort();  // never resumed
}

void fiber_join(unsigned id) {
    if (!id || id > kFibers) return;
    TRACE("fiber %u joined by %u%s\n", id, g_self, g_fibers[id] && !g_fibers[id]->ended ? "" : " (ended)");
    while (g_fibers[id] && !g_fibers[id]->ended) resume(id);
    free_fiber(id);
}

void run_fibers() {
    if (g_self || g_running) return;
    g_running = true;
    const double now = emscripten_get_now();
    for (unsigned id = 1; id <= kFibers; ++id) {
        Fiber* f = g_fibers[id];
        if (f && !f->ended && (now >= f->wake || (f->fd >= 0 && pux_ws_count(f->fd) > 0))) resume(id);
    }
    g_running = false;
}

int ws_socket() {
    for (int i = 0; i < kSockets; ++i)
        if (!g_socks[i].used) {
            g_socks[i] = Sock{true, {}, false};
            TRACE("socket %d by %u\n", kFirstFd + i, g_self);
            return kFirstFd + i;
        }
    return -1;
}

int ws_close(int fd) {
    Sock* k = sock(fd);
    if (!k) return -1;
    TRACE("close %d by %u\n", fd, g_self);
    pux_ws_close(fd);
    k->used = false;
    return 0;
}

long long ws_sendto(int fd, const void* buf, std::size_t len, const void* to, std::size_t tolen) {
    Sock* k = sock(fd);
    const char* url = relay_url();
    if (!k || !url) return -1;
    std::memcpy(k->to, to, tolen < 16 ? tolen : 16);
    k->sent = true;
    TRACE("%u: send %d: %d bytes%s%c\n", g_self, fd, int(len), len > 4 ? ", type " : "", len > 4 ? static_cast<const char*>(buf)[4] : ' ');
    pux_ws_send(fd, url, buf, int(len));
    return static_cast<long long>(len);
}

long long ws_recv(int fd, void* buf, std::size_t len, void* from, std::size_t fromlen, bool* trunc) {
    Sock* k = sock(fd);
    *trunc = false;
    if (!k) return -1;
    const int n = pux_ws_take(fd, buf, int(len));
    TRACE("%u: recv %d: %d bytes%s%c\n", g_self, fd, n, n > 4 ? ", type " : "", n > 4 ? static_cast<const char*>(buf)[4] : ' ');
    if (n < 0) return -1;
    std::memcpy(from, k->to, fromlen < 16 ? fromlen : 16);
    if (std::size_t(n) > len) {
        *trunc = true;
        return static_cast<long long>(len);
    }
    return n;
}

int ws_poll(int fd, int ms) {
    if (pux_ws_count(fd) > 0) return 1;
    if (ms == 0) return 0;
    if (g_self) {
        fiber_wait(ms < 0 ? 1000 : unsigned(ms), fd);
        TRACE("%u: poll %d woke, %d queued\n", g_self, fd, pux_ws_count(fd));
        return pux_ws_count(fd) > 0 ? 1 : 0;
    }
    // the game's thread: the page and the fibers run meanwhile
    TRACE("the game's thread waits on %d for %d ms\n", fd, ms);
    const double end = emscripten_get_now() + ms;
    while (pux_ws_count(fd) == 0) {
        if (ms >= 0 && emscripten_get_now() >= end) return 0;
        sleep(1);
    }
    return 1;
}

}  // namespace pux::web
