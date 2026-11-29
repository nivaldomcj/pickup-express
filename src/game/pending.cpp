#include "game/pending.h"

#ifndef PUX_SUBST
#include <cstdio>
#include <cstdlib>
#endif

namespace pux::game {

#ifdef PUX_SUBST
#define PENDING(name, addr, R, params, args)                                                  \
    R name params {                                                                          \
        using Fn = R(PUX_THISCALL*) params;                                                  \
        return orig<Fn>(addr) args;                                                          \
    }
#else
[[noreturn]] void not_ported(unsigned addr, const char* name) {
    std::fprintf(stderr, "not ported yet: Pickup.exe 0x%x (%s)\n", addr, name);
    std::abort();
}
#pragma clang diagnostic ignored "-Wunused-parameter"
#define PENDING(name, addr, R, params, args) \
    R name params { not_ported(addr, #name); }
#endif
#include "game/pending.def"
#undef PENDING

}  // namespace pux::game
