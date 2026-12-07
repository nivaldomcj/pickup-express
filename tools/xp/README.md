# XP VM helpers

Small Win32 programs for the Windows XP ground-truth VM. They use no C runtime
(Homebrew's mingw-w64 links against the UCRT, which XP doesn't have), only
`kernel32`/`user32`/`winmm`, so the binaries run on XP SP3.

| Program | What it does | Status |
|---|---|---|
| `mcicd.exe` | MCI CD check, the same API the game uses for music. `mcicd [X:]` lists tracks (type, length); `mcicd [X:] play N S` plays track N for S seconds and reports the position. Without `X:` it uses MCI's default CD device (the first CD drive), like the game. | in use (`c:\tools\mcicd.exe`) |
| `clipsave.exe` | `clipsave <file>` writes the clipboard's text as UTF-8 (GUI subsystem; run from the desktop session, not SSH). Used to export API Monitor's Summary rows. | in use (`c:\tools\clipsave.exe`) |
| `printkey.exe` | `printkey <seconds>` waits, then presses Print Screen (scan code E0 37 through `SendInput`). Start it, then the game: it triggers the game's own screenshot (`ScreenShots\imageNNN.tga` via the renderer's `ReadScreen`). | in use (`c:\tools\printkey.exe`) |
| `timerres.exe` | Prints the timer resolution (`NtQueryTimerResolution`); `timerres set` requests 1 ms in-process first. | diagnostics |
| `cdcurve.exe` | The CD volume curve (milestone 6.8): `cdcurve list` (mixer 0's lines, controls, the recording selector), `cdcurve select <name\|number>`, `cdcurve measure <folder> <v,...>` (per CD volume value: track 2 from 01:00 through MCI, 3 s recorded). Built by `tools/xp/cdcurve/build.sh` (clang-cl, no SDK) through `tools/docker/winbuild.sh <disc> cdcurve` | needs a sound card that records its own output: VMware's does not (docs/game/cd-music.md) |
| `timer1ms.exe` | Holds the system timer at 1 ms while running. | **not used**: did not fix the VM audio (the cause was Hyper-V on the host) and would change the game's timing |

Build on the Mac (`brew install mingw-w64`):

```bash
tools/xp/build.sh <outdir>
```

Copy to the VM with `tools/vm/xp.sh put <outdir>/mcicd.exe /C/tools/`.
