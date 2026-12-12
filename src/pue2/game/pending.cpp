#include "game/game.h"
#include "game/pending.h"

#ifndef PUX_SUBST
#include <cstdio>
#include <cstdlib>
#ifndef PUX_STANDALONE
#include "cc/native/platform.h"
#endif
#endif

namespace pux::pue2::game {

#ifdef PUX_SUBST
// EDI as the main loop had it when it called the frame tick (stored by the
// tick's entry thunk in src/pxgame).
extern "C" u32 pux_loop_edi;
// fn(g), thiscall, with EDI = pux_loop_edi.
extern "C" __declspec(naked) void __cdecl pux_call_loop_edi(void*, void*) {
    __asm {
        push edi
        mov edi, dword ptr [pux_loop_edi]
        mov ecx, dword ptr [esp + 12]
        call dword ptr [esp + 8]
        pop edi
        ret
    }
}
#define PENDING_LOOP_EDI(name, addr, R, params, args) \
    R name params { pux_call_loop_edi(reinterpret_cast<void*>(addr), g); }
#define PENDING(name, addr, R, params, args)                                                  \
    R name params {                                                                          \
        using Fn = R(PUX_THISCALL*) params;                                                  \
        return orig<Fn>(addr) args;                                                          \
    }
#else
[[noreturn]] void not_ported(unsigned addr, const char* name) {
#ifdef PUX_STANDALONE  // our Pickup.exe (src/pickup): no native layer
    std::fprintf(stderr, "not ported yet: Pickup.exe 0x%x (%s)\n", addr, name);
    std::abort();
#else
    pux::cc::native::fail("not ported yet: Pickup.exe 0x%x (%s)", addr, name);  // the crash log's reason too
#endif
}
#pragma clang diagnostic ignored "-Wunused-parameter"
#define PENDING(name, addr, R, params, args) \
    R name params { not_ported(addr, #name); }
#endif
#ifndef PENDING_LOOP_EDI
#define PENDING_LOOP_EDI PENDING
#endif
#ifdef PUX_SUBST
#define PENDING_BOOL(name, addr, params, args)          \
    bool name params {                                 \
        using Fn = u8(PUX_THISCALL*) params;           \
        return orig<Fn>(addr) args != 0;               \
    }
#else
#define PENDING_BOOL(name, addr, params, args) \
    bool name params { not_ported(addr, #name); }
#endif
#include "game/pending.def"
#undef PENDING
#undef PENDING_LOOP_EDI
#undef PENDING_BOOL

}  // namespace pux::pue2::game
