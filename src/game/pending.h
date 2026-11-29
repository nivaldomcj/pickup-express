// Calls into functions of the original not ported yet (pending.def).
#pragma once

#include "game/objects.h"

namespace pux::game {

#define PENDING(name, addr, R, params, args) R name params;
#include "game/pending.def"
#undef PENDING

}  // namespace pux::game
