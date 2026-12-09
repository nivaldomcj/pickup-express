// Calls into functions of the original not ported yet (pending.def).
#pragma once

#include "game/objects.h"

namespace pux::pue2::game {

#define PENDING(name, addr, R, params, args) R name params;
#define PENDING_LOOP_EDI PENDING
#define PENDING_BOOL(name, addr, params, args) bool name params;
#include "game/pending.def"
#undef PENDING
#undef PENDING_LOOP_EDI
#undef PENDING_BOOL

}  // namespace pux::pue2::game
