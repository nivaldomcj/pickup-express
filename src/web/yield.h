// The web build's main loop (ROADMAP 10.7.2, docs/port/web.md): the game runs the
// original's own loop, which never returns to the browser; Emscripten's Asyncify
// unwinds it at these calls, lets the page run (draw, events, sound, the network)
// and winds it back.
#pragma once

namespace pux::web {

// After each presented frame (gtgl.cpp's Pace): until the browser's next
// animation frame, which is when the canvas is shown.
void frame_yield();
// Where the game polls without presenting (its message pump, sys.cpp's peek):
// gives the page a turn if it has had none for 50 ms (a loading screen, a busy
// wait on the clock), so it never looks hung.
void yield_if_due();
// Sleep(ms) of the game's thread.
void sleep(unsigned ms);

}  // namespace pux::web
