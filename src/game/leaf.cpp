// The C runtime call of the leaf helpers (leaf.h) that src/game/crt.h does not
// have yet: vsprintf (0x40ef00). Through the exe's import slot in the
// substitution build (the _vsprintf thunk, tools/re/exe_imports.py), the host's
// natively.
#include "game/game.h"
#include "game/leaf.h"

#ifdef PUX_SUBST
extern "C" int __cdecl vsprintf(char*, const char*, __builtin_va_list);
#else
#include <cstdio>
#pragma clang diagnostic ignored "-Wdeprecated-declarations"  // msvcrt's unbounded vsprintf, as the original
#endif

namespace pux::game::leaf_detail {

int vsprintf(char* d, const char* fmt, __builtin_va_list ap) {
#ifdef PUX_SUBST
    return ::vsprintf(d, fmt, ap);
#else
    return std::vsprintf(d, fmt, ap);
#endif
}

}  // namespace pux::game::leaf_detail

#ifdef PUX_SUBST
// The compiler's stack probe for frames of 4 KB or more (the language
// loader's 0x1000-byte line buffer, as the original's): the exe's own
// _chkstk (0x43cb80; EAX = size, ECX kept), reached without touching a
// register. A pxgame-wide helper: move it to src/pxgame when another area
// needs it.
extern "C" __declspec(naked) void _chkstk() {  // the symbol __chkstk
    __asm {
        push 0x43cb80
        ret
    }
}
#endif
