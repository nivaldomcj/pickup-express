#include "game/sys.h"

#include <stdarg.h>
#include "game/game.h"

#ifdef PUX_SUBST
namespace pux::game::sys {
void log(void* game, const char* fmt, ...) {
    // The original's log reads its varargs from the stack: forward the frame.
    va_list ap;
    va_start(ap, fmt);
    using Fn = void(PUX_CDECL*)(void*, const char*, void*, void*, void*, void*);
    void** a = reinterpret_cast<void**>(ap);
    orig<Fn>(0x4147e0)(game, fmt, a[0], a[1], a[2], a[3]);
    va_end(ap);
}
}  // namespace pux::game::sys
#else
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

namespace pux::game::sys {
namespace {
void steady_qpc(i64* v) {
    *v = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
void steady_qpf(i64* v) { *v = 1000000000; }
}  // namespace
void (*qpc_hook)(i64*) = steady_qpc;
void (*qpf_hook)(i64*) = steady_qpf;

bool quit_posted = false;
int quit_code = 0;
void post_quit(int code) { quit_posted = true, quit_code = code; }
void sleep(u32 ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

void log(void*, const char* fmt, ...) {
    static const bool on = std::getenv("PUX_LOG") != nullptr;
    if (!on) return;
    va_list ap;
    va_start(ap, fmt);
    std::vfprintf(stderr, fmt, ap);
    std::fputc('\n', stderr);
    va_end(ap);
}
}  // namespace pux::game::sys
#endif
