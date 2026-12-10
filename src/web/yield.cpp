// yield.h (ROADMAP 10.7.2).
#include "web/yield.h"

#include <emscripten.h>

#include <cstdlib>

#include "web/net.h"

namespace {
double g_last = 0.0;  // when the page last had a turn (ms, emscripten_get_now)
unsigned g_idle = 0;  // sleeps and turns since the last frame

// PUX_WEB_NETTRACE=1: the game's thread looping without a frame (200 sleeps or
// turns in a row): its C call stack, once, on the console.
void idle_turn() {
    static const bool on = [] {
        const char* v = std::getenv("PUX_WEB_NETTRACE");
        return v && v[0] == '1';
    }();
    if (on && ++g_idle == 200) emscripten_log(EM_LOG_CONSOLE | EM_LOG_C_STACK, "webnet: the game's thread has not drawn for 200 turns");
}
}

// requestAnimationFrame, but a hidden page's never comes: then a timer (which a
// browser slows to about once a second in a hidden tab), so the game and a network
// session go on slowly rather than stop.
EM_ASYNC_JS(void, pux_web_next_frame, (), {
    await new Promise((resolve) => {
        if (typeof document !== "undefined" && document.visibilityState === "visible") {
            requestAnimationFrame(() => resolve());
        } else {
            setTimeout(resolve, 1000 / 60);
        }
    });
});

namespace pux::web {

// The link threads' fibers (net.h) run at each of these, after the page's turn.
void frame_yield() {
    pux_web_next_frame();
    g_last = emscripten_get_now();
    g_idle = 0;
    run_fibers();
}

void yield_if_due() {
    const double now = emscripten_get_now();
    if (now - g_last < 50.0) return;
    emscripten_sleep(0);
    g_last = emscripten_get_now();
    idle_turn();
    run_fibers();
}

void sleep(unsigned ms) {
    if (fiber_self()) {  // a link thread's Sleep (sys_net.cpp takes those first)
        fiber_wait(ms);
        return;
    }
    emscripten_sleep(ms);
    g_last = emscripten_get_now();
    idle_turn();
    run_fibers();
}

}  // namespace pux::web
