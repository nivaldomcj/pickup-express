# Porting the game logic (`Pickup.exe`)

How milestone 4 ports `Pickup.exe`'s game logic, following the decisions in
[stack-research.md](stack-research.md#decisions-for-milestone-4-2026-11-29): faithfully
from the assembly, drawn through the game's own path, and also built as a drop-in that is
checked inside the original game. The inventory of the executable is
[pickup-exe.md](pickup-exe.md).

## One source, two builds

| Build | Where it runs | Objects | Functions not ported yet |
|---|---|---|---|
| **substitution** (`PUX_SUBST`, `src/pxgame/build.sh` → `build-pxgame/pxgame.dll`) | inside the original `Pickup.exe` on the XP VM, 32-bit, x87 with 80-bit `long double` (as our `Cc.dll`) | the original's, at their own addresses | the original's, called at their fixed addresses (`orig<Fn>(addr)`) |
| **native** (`pux_game`, CMake) | the game itself: macOS, Linux, Windows, 64-bit, `float` arithmetic (decision B) | ours, in the `src/cc` arena | none: a function is used natively only once ported |

The code is in `src/game/`. Arithmetic is templated on the value type `X` where the
original computes in floating point, as in `src/cc` and the vehicle (`long double` for the
substitution build, `float` natively; `src/game/fpu.h`).

## Object model

Game objects keep the original's **32-bit layout as raw bytes** on every platform:

- fields by offset: `at<T>(obj, 0x10e0)`;
- pointers as 32-bit words: `ptr<T>(obj, off)`, `set_ptr` (the pointer itself on 32-bit,
  an arena offset natively; `src/cc/ptr32.h`);
- the vtable pointer as the word at +0, pointing to a table of slots: `vcall(obj, slot,
  ...)`. In the substitution build the tables are the original's MSVC vtables; natively
  they are our arrays of function pointers, which live in the image and so inside the
  arena window. Methods are `thiscall` in the 32-bit builds (`PUX_THISCALL`); slot 0 is
  MSVC's scalar deleting destructor (`vcall(obj, 0, 1)` deletes).

So an object has the same size and offsets in both builds, and the same code runs on the
original's objects in the game and on ours natively.

## Substitution

`PXGAME=all` (or a comma-separated list of hexadecimal addresses) in the environment of a
`pxrec` run (`c:\tools\pxrec.bat`, [replay.md](replay.md)) makes the dinput proxy load
`pxgame.dll` from the game folder and call `pxgame_install`, which writes a `jmp` to our
function at the entry of each chosen original function and logs it in `pxrec.log`
(`PXGAME: 0x41ceb0 clock tick -> ours`). Each substitute has the original's calling
convention. The list in `src/pxgame/pxgame.cpp` (`kTable`) grows with the port.

Details learnt setting it up:

- The proxy cannot load `pxgame.dll` from its `DllMain`. It puts a jump on the exe's
  entry point instead, and the stub restores the entry, installs the game code and goes
  on, so the substitution is in place before the game's first instruction.
- The compiler's 64-bit integer helpers (`_alldiv`, `_allmul`, …) come from `ntdll.dll`:
  XP's `msvcrt.dll` does not export them (`Pickup.exe` links its own copies, `0x43ca90`,
  `0x43cb40`). A missing import shows a system "Entry Point Not Found" box that blocks the
  game until it is dismissed (Enter, over VNC).
- Calls into `Cc.dll` and `msvcrt.dll` are plain C++ (`cam->Reset()`, `::operator
  delete`): in the substitution build they resolve to thunks generated from the player's
  `Pickup.exe` (`tools/re/exe_imports.py`), each a `jmp` through the exe's own import slot.
- System calls go through the original's import slots (`QueryPerformanceCounter` at
  `0x43d2c0`, `QueryPerformanceFrequency` at `0x43d2ac`; `src/game/sys.h`), so `pxrec`'s
  record and replay patches of those slots still apply to our code.

**The acceptance test** is a `pxrec` replay of `race6.pxr` with the substitution: with the
AI's controls written back, the original repeats all 19,032 body steps and 235,811 forces
of that race bit for bit; with our functions in place it must still. The number of AI
control blocks written back is *not* a measure: it varies between plain replays (1,503,
1,870) because of the AI's own nondeterminism; the first differing blocks (step, values)
are the same with and without our code.

The replay also compares every `rand` value and the AI's stray stack value (below); both
must show no differences. They catch what the steps cannot, since `pxrec` writes recorded
values back: the first substitution of the frame tick `0x419980` kept every step and force
identical but changed 1,775 of 3,550 AI stack values, because the AI think methods read
their caller's saved EDI (the main loop's, untouched by the original tick's tail jump into
the mode's frame function; [replay.md](replay.md#the-ais-stray-stack-read)). In the
substitution build the tick's entry thunk keeps the incoming EDI and the mode frame
functions are called with it (`PENDING_LOOP_EDI` in `src/game/pending.def`); the native
port will pass the value explicitly when the AI is ported.

## Ported so far

| Original | What | Ours | Checked |
|---|---|---|---|
| `0x41cdd0` | the game clock's reset | `clock_reset` (`src/game/clock.h`) | race6 replay: 19,032 / 19,032 steps, 235,811 / 235,811 forces |
| `0x41ceb0` | the clock's tick and the task scheduler | `clock_tick<X>` | race6 replay (same run); natively against the engine's earlier port (`pux-game-clock-check`) |
| `0x419980` | the per-frame tick and the state machine | `frame_tick<X>` (`src/game/frame.h`) | race6 replay with the three substituted: 19,032 / 19,032 steps, 235,811 forces, every `rand` and AI stack value |
| `0x429c00`, `0x4088a0`, `0x4296c0` | frontend object helpers (`src/game/modes.h`) | race6 replay, 9 functions substituted: identical |
| `0x406910`, `0x4052f0` | leaving Thunder Race and the attract demo | builds; not reached by race6 |
| `0x42c470` | a driver's restart | race6 replay (no restart in it; covered by the vehicle snapshots' forced restart only through the original) |

The tick also does what the earlier port in `src/engine/scheduler.cpp` left out: a value
at game `+0x78` decays at 5 per second and, during the first 5 s of frame time
(`+0x1118`), is set as the player's car's analog steering (`0x433c40`); a countdown at
`+0x1108` is lowered by every frame and kept at or above zero.
