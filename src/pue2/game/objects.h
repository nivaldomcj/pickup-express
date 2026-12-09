// The base classes of the game's objects.
//
// Object (ctor 0x432580, dtor 0x4325e0, vtable 0x43db9c; slot 1 pure): every
// game object, in the game's list at +0x123c.
//   +0x00 vtable  +0x04 next  +0x08 prev  +0x0c id (given, or the game's
//   counter +0x1268, counting down)  +0x10 the game
// Task (ctor 0x42cd90, dtor 0x42ce20, vtable 0x43db30; slots 1, 2 pure; slot 2
// = update): an Object the scheduler runs, also in the game's task list
// (+0x122c).
//   +0x14 next  +0x18 prev  +0x1c type (1 = fixed step)  +0x20 (byte) remove
//   after the update  +0x28 period (i64 ticks; 100,000 = 1 s)  +0x30 start
//   +0x38 next run  +0x40 last delta  (i64 game time in 10 µs ticks)
//   +0x48 seconds since start  +0x4c game time  +0x50 delta (floats)
#pragma once

#include "game/core.h"

namespace pux::pue2::game {

struct Game;  // the main game object (raw; docs/engine/engine-timing.md)

namespace task {
constexpr unsigned kNext = 0x14, kPrev = 0x18, kType = 0x1c, kRemove = 0x20, kPeriod = 0x28, kStart = 0x30, kNextRun = 0x38,
                   kLastDelta = 0x40, kSinceStart = 0x48, kGameTime = 0x4c, kDelta = 0x50;
constexpr unsigned kSlotDelete = 0, kSlotUpdate = 2;  // MSVC scalar deleting destructor (flag 1 frees)
}  // namespace task

namespace game {
constexpr unsigned kTasks = 0x122c, kObjects = 0x123c, kNextId = 0x1268;
}

}  // namespace pux::pue2::game
