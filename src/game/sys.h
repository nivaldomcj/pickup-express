// What the game takes from the system: the performance counter and the debug
// log. In the substitution build through the original's import slots, so the
// pxrec proxy's record/replay patches of those slots keep working; natively
// through replaceable hooks (a live clock, or a recording's values).
#pragma once

#include "game/core.h"

namespace pux::game::sys {

#ifdef PUX_SUBST
// Pickup.exe's IAT: QueryPerformanceCounter 0x43d2c0, QueryPerformanceFrequency 0x43d2ac.
inline void qpc(i64* v) { (**reinterpret_cast<int(__stdcall**)(i64*)>(0x43d2c0))(v); }
inline void qpf(i64* v) { (**reinterpret_cast<int(__stdcall**)(i64*)>(0x43d2ac))(v); }
inline void post_quit(int code) { (**reinterpret_cast<void(__stdcall**)(int)>(0x43d41c))(code); }  // PostQuitMessage
inline void sleep(u32 ms) { (**reinterpret_cast<void(__stdcall**)(u32)>(0x43d2bc))(ms); }  // Sleep
#else
void sleep(u32 ms);
void post_quit(int code);  // the native main loop ends
extern bool quit_posted;
extern int quit_code;
extern void (*qpc_hook)(i64*);
extern void (*qpf_hook)(i64*);
inline void qpc(i64* v) { qpc_hook(v); }
inline void qpf(i64* v) { qpf_hook(v); }
#endif

// 0x4147e0: the game's debug log, printf-like, cdecl (game object, format, ...).
// Not ported yet: the original's in the substitution build; natively stderr
// when PUX_LOG is set.
void log(void* game, const char* fmt, ...);

}  // namespace pux::game::sys
