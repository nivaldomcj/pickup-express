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
- System calls go through the original's import slots (`QueryPerformanceCounter` at
  `0x43d2c0`, `QueryPerformanceFrequency` at `0x43d2ac`; `src/game/sys.h`), so `pxrec`'s
  record and replay patches of those slots still apply to our code.

**The acceptance test** is a `pxrec` replay of `race6.pxr` with the substitution: with the
AI's controls written back, the original repeats all 19,032 body steps and 235,811 forces
of that race bit for bit; with our functions in place it must still.

## Ported so far

| Original | What | Ours | Checked |
|---|---|---|---|
| `0x41cdd0` | the game clock's reset | `clock_reset` (`src/game/clock.h`) | race6 replay (below) |
| `0x41ceb0` | the clock's tick and the task scheduler | `clock_tick<X>` | race6 replay (below); natively against the engine's earlier port (`pux-game-clock-check`) |

The tick also does what the earlier port in `src/engine/scheduler.cpp` left out: a value
at game `+0x78` decays at 5 per second and, during the first 5 s of frame time
(`+0x1118`), is set as the player's car's analog steering (`0x433c40`); a countdown at
`+0x1108` is lowered by every frame and kept at or above zero.
