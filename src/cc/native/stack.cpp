// The game's stack inside the arena (milestone 8.1.3). The original's code
// keeps pointers to its stack objects in its own (a list on the stack handed
// to the scene, a message built in a local), and natively those pointers are
// 32-bit offsets from the arena's base (ptr32.h). On macOS arm64 the stacks
// lie within 4 GB above the image, so that held by chance; on Linux (the stack
// near the top of the address space) and macOS x86_64 (above 128 TB) it does
// not. There the game runs on a stack taken from the arena: run_on_stack
// switches the calling thread to it (ucontext), so the thread stays the same
// one (SDL's main thread) and only its stack moves. The link threads get
// arena stacks where they are created (src/game/sys_net.cpp). On Windows the
// program loads low instead, and every stack Windows gives lies above it.
#if defined(__APPLE__)
#define _XOPEN_SOURCE 600  // ucontext: deprecated on macOS, still there
#endif
#include "platform.h"

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
#include <ucontext.h>
#endif

#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "cc/ptr32.h"

#if defined(__clang__)
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif

namespace pux::cc::native {

#if __SIZEOF_POINTER__ == 4

// A 32-bit target (wasm32, 10.7.2): every address fits a 32-bit field, the
// stack's too; there is no arena to switch to.
bool in_arena(const void*) { return true; }
void run_on_stack(void (*fn)(void*), void* arg, unsigned long) { fn(arg); }

#else

bool in_arena(const void* p) {
    const auto a = reinterpret_cast<uintptr_t>(p), b = reinterpret_cast<uintptr_t>(arena::g_base);
    return a >= b && a - b < (uintptr_t(1) << 32);
}

#if defined(_WIN32)

// Windows: the program loads low (arena.cpp), so its threads' stacks are inside.
void run_on_stack(void (*fn)(void*), void* arg, unsigned long) {
    char here;
    if (!in_arena(&here)) {
        std::fprintf(stderr, "run_on_stack: the stack (%p) is outside the arena (base %p)\n", static_cast<void*>(&here),
                     static_cast<void*>(arena::g_base));
        std::abort();
    }
    fn(arg);
}

#else

namespace {
struct Call {
    void (*fn)(void*);
    void* arg;
    ucontext_t back, game;
};
Call* g_call;

void entry() {
    g_call->fn(g_call->arg);
    // returning resumes uc_link: the caller's context
}
}  // namespace

void run_on_stack(void (*fn)(void*), void* arg, unsigned long size) {
    char here;
    if (in_arena(&here)) {  // the stack is inside already (macOS arm64)
        fn(arg);
        return;
    }
    const unsigned long page = 0x4000;
    char* mem = static_cast<char*>(arena::alloc(size + page));
    char* stack = reinterpret_cast<char*>((reinterpret_cast<uintptr_t>(mem) + page - 1) & ~uintptr_t(page - 1));
    static Call call;
    call.fn = fn, call.arg = arg;
    g_call = &call;
    if (getcontext(&call.game) != 0) {
        std::perror("run_on_stack: getcontext");
        std::abort();
    }
    call.game.uc_stack.ss_sp = stack;
    call.game.uc_stack.ss_size = size;
    call.game.uc_link = &call.back;
    makecontext(&call.game, entry, 0);
    if (swapcontext(&call.back, &call.game) != 0) {
        std::perror("run_on_stack: swapcontext");
        std::abort();
    }
    arena::free(mem);
}

#endif

#endif  // __SIZEOF_POINTER__ == 4

}  // namespace pux::cc::native
