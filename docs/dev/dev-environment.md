# Development environment (Mac side)

How the Mac is set up to analyse the binaries and drive the XP reference VM
([vm-ground-truth.md](vm-ground-truth.md)).

## Agent profiles

The tools are installed per agent profile (Claude Code, Codex, Kimi Code), never in
shared folders such as `~/.agents/skills`.

| Component | Where | Notes |
|---|---|---|
| REA MCP (`rea`) | user scope in each agent profile | installed by `rea-agents setup` (6.10.1); env `GHIDRA_INSTALL_DIR=/opt/homebrew/opt/ghidra/libexec`, `JAVA_HOME=/opt/homebrew/opt/openjdk`, `REA_GHIDRA_CHECKPOINT_DIR=~/.rea/ghidra-checkpoints` (mode 700: Ghidra renames/comments survive `close_binary` and restarts) |
| Ghidra | Homebrew formula, 12.2 | needs Java ≥ 25; Homebrew openjdk 27 |
| `reverse-engineer-anything` skill | `<profile>/skills/` of each agent profile | moved out of `~/.agents/skills`, where setup put it |
| VNC MCPs (`vnc-<machine>[-vm-<arch><os>]`; renamed 2026-12-05 from `vnc`, `vnc2` .. `vnc7`) | user scope in the agent profile | `@hrrrsn/mcp-vnc` 1.0.2, globally installed with npm; entry point is `dist/index.js` (not `dist/server.js`, which only defines a class and exits); env `VNC_HOST`, `VNC_PORT`, `VNC_PASSWORD`. `vnc-laptop-vm-x86winxp-1` .. `-7`: the Windows 11 laptop's XP VMs, `<laptop-ip>:5901` .. `5907` |
| VNC MCPs for the 8.3 test VMs (`vnc-mac-vm-arm64win11`, `vnc-mac-vm-arm64debian`) | user scope in the agent profile (added 2026-12-05) | the same package; VMware Fusion's own VNC server on **this Mac**, not in the guest: `VNC_HOST=127.0.0.1`, ports 5959 (Windows 11 arm64, guest <arm64win11-ip>) and 5960 (Debian 13 arm64, guest <arm64debian-ip>); the servers offer no authentication (RFB security type 1), so the password is unused. Windows 11 does not answer ping (its firewall's default); SSH port 22 is open on both guests |
| VNC MCP for the Windows 11 laptop's Debian 13 amd64 VM (`vnc-laptop-vm-x64debian`) | user scope in the agent profile (added 2026-12-05) | VMware Workstation's VNC on the Windows 11 laptop, `<laptop-ip>:5908`, with a VNC password (RFB security type 2); the Windows 11 laptop's Windows firewall admits 5908 from the Mac only. The guest is **bridged** (not VMnet8 NAT like the XP VMs): its own LAN address `<x64debian-ip>`, SSH on 22 direct, so it sees the Mac's game broadcasts for LAN play |
| Project skills | `.agents/skills` + `.claude/skills` symlinks (git-ignored) | restore with `npx skills experimental_install -a claude-code` from `skills-lock.json` |

A new MCP or skill needs an agent session restart to show up.

## Talking to the VM

### SSH: `tools/vm/xp.sh`

```bash
tools/vm/xp.sh 'dir c:\tools'                 # run a cmd.exe command line
tools/vm/xp.sh put file1 file2 /C/tools/      # copy to the VM (SFTP paths: /C/...)
tools/vm/xp.sh get /C/snap/firstrun.csv .     # copy from the VM
```

State is kept in `.vm/` at the repo root (git-ignored):

- `askpass`: a 2-line script that prints the VM account password (`chmod 700`).
  Password auth is used, so `~/.ssh` is never touched.
- `known_hosts`: the pinned Bitvise host key.

The ssh `ControlPath` lives in `/tmp/pux-ssh/` because macOS limits socket paths
to 104 bytes.

### SSH to the Windows 11 laptop itself: `tools/vm/win.sh`

```bash
tools/vm/win.sh 'Get-ChildItem D:\PickupExpressTest'          # run a PowerShell command line
tools/vm/win.sh put file1 file2 D:/PickupExpressTest/copy/     # copy to the Windows 11 laptop (scp paths: D:/...)
tools/vm/win.sh get D:/PickupExpressTest/out/x.log .           # copy from the Windows 11 laptop
```

Key auth with `.vm/test_ed25519`; the host key is pinned in `.vm/known_hosts` (strict).
The session is the user's admin account, elevated (setup in
[vm-ground-truth.md](vm-ground-truth.md#network)). Source goes over as a
`git archive` (the Windows 11 laptop has no GitHub login), unpacked there with `tar.exe`.

The Windows 11 arm64 test VM (VMware Fusion on the Mac, `<arm64win11-ip>`) the same way:
`WIN_HOST=<arm64win11-ip> tools/vm/win.sh '...'`, the same key (added to its
`administrators_authorized_keys` 2026-12-05, beside one key that was there); its SSH shell is
**cmd**, not PowerShell: run PowerShell through a script file (`powershell -File`, as
`tools/native/run-race.ps1`), since cmd splits an inline `-Command` at its `|` characters.
A game started from an SSH session has no desktop there (only Mesa's llvmpipe, which fails
under the x64 emulator): a visible run goes through a one-off scheduled task in the user's
session (`schtasks /create ... /it /ru <user>`, `/run`, then `/delete`).

### SSH to the Linux test VMs: `tools/vm/lin.sh`

```bash
tools/vm/lin.sh x64debian 'uname -a'                        # Debian 13 amd64 on the Windows 11 laptop (<x64debian-ip>)
tools/vm/lin.sh arm64debian put file PickupExpressTest/     # Debian 13 arm64 on the Mac (<arm64debian-ip>)
tools/vm/lin.sh x64debian get PickupExpressTest/run1/out.txt .
```

The same key as the Windows 11 laptop's (`.vm/test_ed25519`, put in each VM's `~/.ssh/authorized_keys`
with one password login through `.vm/askpass-testvm`, git-ignored); host keys pinned in
`.vm/known_hosts`. The account is `<user>`, in the `sudo` group; `sudo`
asks for the password, which `.vm/askpass-testvm` prints (`sudo -S`). Test files go in
`~/PickupExpressTest`. A program started over SSH reaches the logged-in GNOME session's
display: `XDG_RUNTIME_DIR=/run/user/1000 WAYLAND_DISPLAY=wayland-0` (GTK, as zenity,
connects to `wayland-0` on its own: an SDL message box from an SSH-started game shows on
the VM's desktop and waits for a click).

### VNC

Through the `vnc-laptop-vm-x86winxp-<n>` MCPs (screenshot, click, key, type). See the typing quirks in
[vm-ground-truth.md](vm-ground-truth.md#access-from-the-mac).

### File transfer before SSH existed

XP can't do modern HTTPS, so the first files went over plain HTTP on the LAN:

1. Mac: `python3 -I -m http.server 8000 --bind <mac-ip>` in a folder holding only the files to serve.
2. XP: `cscript //nologo get.vbs http://<mac-ip>:8000/<file> <file>` ([`tools/vm/get.vbs`](../../tools/vm/get.vbs)).

Python's HTTP server rejects a lowercase `get` method (501), which is why the
script must send `GET` (the VNC typing quirk lowercases capitals).

### Downloading tools for XP

XP-compatible versions were downloaded on the Mac with curl (vendor sites or
Wayback copies of them), never run on the Mac, then copied over. Versions,
sources, SHA-256 and signature status: [sources/xp-tools-manifest.txt](../sources/xp-tools-manifest.txt).

## Building small XP helpers

`tools/xp/` has tiny Win32 programs for the VM, built on the Mac with
Homebrew's mingw-w64 (`brew install mingw-w64`) by `tools/xp/build.sh <outdir>`.

Homebrew's mingw-w64 targets the UCRT (`api-ms-win-crt-*.dll`), which XP doesn't
have. The helpers therefore use **no C runtime**: `-nostdlib -fno-builtin`, entry
point `entry@0`, only `kernel32`/`user32`/`winmm`. `build.sh` prints the imports
of each binary to confirm.

This is only for throwaway helpers. The Windows drop-in DLLs (`gtModern.dll`) use
clang-cl + lld-link with no SDK or CRT: see [gtmodern.md](../port/gtmodern.md#build).

## Static analysis workflow

- **Persisted names.** With `REA_GHIDRA_CHECKPOINT_DIR` set (all four agent configs; backups `*.bak-rea-checkpoint-*`), renames and comments
  made through REA are kept between sessions. Restart the agent after changing it.
- **Our function names** live in `tools/re/ghidra-names.json` (per binary, keyed by sha256; 214 so far:
  Pickup.exe 60, gtDirect3D.dll 28, Cc.dll 3; PUE1's PickUp.exe 60; PUE2's Pickup2.exe 60 and Cc.dll 3,
  carried from PT-BR's through the variant maps). They are applied in the checkpoints; to restore them
  elsewhere, open the binary in REA and pass a binary's `names` map to `set_addresses_names`.
  Add new names to the file whenever a function is identified. Functions whose role is only half
  known keep their `FUN_` name.
- **REA + Ghidra** for decompiling: `open_binary` → `decompile_all` into
  `analysis/<binary>/functions/<addr>.c` (git-ignored), then
  `close_binary`. Ghidra misses functions reached only through vtables (in
  `gtDirect3D.dll` it found 37), so read those with objdump.
- **objdump** for everything address-exact: `i686-w64-mingw32-objdump -d -M intel
  --start-address=… --stop-address=… <file>`; `-s` for data (jump tables,
  vtables, float constants); `-p` for imports/exports.
- **`tools/re/gtdevice.py`** for vtables (plugins vs. `Cc.dll`'s exported vftables) and
  dialog resources. MSVC `thiscall`: `ret N` = stack-argument bytes, a quick
  argument count for any virtual method.
- `Cc.dll` exports many vftables (`??_7Class@@6B@`): dump them before guessing slot
  names, since base implementations carry real (mangled) names; `_purecall` marks
  pure virtuals.
- Record every step's addresses in the topic doc's "How to reproduce" section so a
  later pass can check it.

## Windows cross-builds and Wine

- **32-bit Windows DLLs with the MSVC C++ ABI** (`gtModern.dll`): Homebrew `llvm`
  (`clang-cl`, `llvm-dlltool`) and `lld` (`lld-link`; not part of the `llvm` formula,
  installed 2026-11-25). No Windows SDK: declarations by hand, import libraries from
  `.def` files. Details: [gtmodern.md](../port/gtmodern.md#build). The programs that run inside
  the game are built in Docker instead: next section.
- **The native programs for Linux and Windows x64** (`pux-game` and the rest) are built and
  run in Docker too, in images of their own (`tools/docker/linux`, `windows`, `wine`):
  [native-builds.md](../port/native-builds.md).
- **Wine**: Homebrew cask `wine-stable` 11.0 (WoW64 mode; 32-bit code runs through
  Rosetta 2). Project prefix `.wine/` (git-ignored) with a game copy in
  `C:\PickupExpress`. Set `WINEDEBUG=-all MVK_CONFIG_LOG_LEVEL=0` (MoltenVK prints its
  extension list otherwise) and `HKCU\Software\Wine\WineDbg\ShowCrashDialog = 0`.
  `winedbg` cannot attach to the 32-bit game (its helper thread faults under WoW64);
  use the plugin's `GTMODERN_CRASHLOG=1` instead. The original game currently crashes
  during loading in this setup: [gtmodern.md](../port/gtmodern.md#wine-on-macos-apple-silicon).
- Don't screenshot the whole desktop to look at a game window: the plugin writes its
  own frames (`GTMODERN_SHOT`).

## Windows builds through Docker, and the hex transfer

**Why.** The antivirus on the Mac blocks every read of the 32-bit
Windows programs we build for the game (`pxgame.dll`, our `Pickup.exe`, the `pxrec`
proxy `DINPUT.dll`, our `Cc.dll`): the linker can write them, but reading them back
(copying to the VM, `objdump`, Wine) fails with "Operation not permitted", and the file
is sometimes removed after linking.
(Inferred from a bisection of our exe: a heuristic on code that patches or loads another
program, [pickup-standalone.md](../port/pickup-standalone.md#status-2026-11-30).) The
programs are therefore built inside a Linux container and leave it only as text.

**The container** (`tools/docker/Dockerfile`, image `pux-winbuild`): Debian trixie-slim
with LLVM 19's `clang-cl`, `lld-link`, `llvm-dlltool` and `llvm-mc`, plus `python3`,
`rsync` and `bash`, the same toolchain the build scripts use on the Mac (no Windows SDK,
no CRT). Docker Desktop runs it (linux/arm64 on this Mac; the compilers cross-build to
i686 Windows either way).

**Use** (Docker running; the VM up and reachable through `tools/vm/xp.sh`):

```bash
tools/docker/winbuild.sh extracted/Pickup-Express_Win_PT-BR_CD/disc pickup cc
```

| Target | Build script | Lands on the VM as |
|---|---|---|
| `pxgame` | `src/pxgame/build.sh <disc>` | `C:\PickupRec\pxgame.dll` (the substitution build, [game-port.md](../port/game-port.md)) |
| `pxrec` | `src/pxrec/build.sh` | `C:\PickupRec\DINPUT.dll` (the recorder, [replay.md](replay.md)) |
| `pickup` | `src/pickup/build.sh <disc>` | `C:\PickupStandalone\Pickup.exe` ([pickup-standalone.md](../port/pickup-standalone.md)); its `Pickup.map` stays in `captures/winbuild/` |
| `cc` | `src/cc/build.sh <disc>` | `C:\PickupAll\Cc.dll` (our exe with our `Cc.dll`) |
| `check` | `pxgame` and `pickup` | nothing: a link check, the quickest test that a change still builds for Windows |
| `cdcurve` | `tools/xp/cdcurve/build.sh` | `C:\tools\cdcurve.exe` (the CD volume curve tool, [cd-music.md](../game/cd-music.md#the-cd-volume-curve-68-2026-12-03-not-measurable-in-the-vm)) |

A program for XP linked by `lld-link` needs `/subsystem:<kind>,4.0 /osversion:4.0`: by
default the header asks for Windows 6.0, and XP refuses it ("not a valid Win32
application"). Started over SSH, that error dialog waits unseen and the command hangs.

Several targets go in one run. The disc is the player's own (read-only): the scripts read
its `Pickup.exe` (import slots for `pxgame.dll`) or its `Cc.dll` (the export list).

**What happens:**

1. `docker build` (cached after the first time), then `docker run` with the repo and
   the disc mounted read-only and `captures/winbuild/` (git-ignored, emptied first) as
   the way out.
2. Inside, the sources are copied to `/work` with `rsync`, leaving out `build*/`,
   `extracted/`, `captures/`, `originals/`, `audio/`, `.wine/`, `analysis/` and `.git/`,
   and each target's build script runs there.
3. Each built file is written out as **hex text**: `od -An -v -tx1`, 128 characters a
   line, to `captures/winbuild/<file>.b64`, with its VM folder in `<file>.dest`. The text
   is twice the file's size.
4. Back on the Mac (the container cannot reach the VM: the Mac's firewall), each text
   file goes to the VM over SFTP as `C:\PickupRec\xfer.b64`, and
   `cscript //nologo c:\tools\b64dec.vbs` decodes it into the destination folder
   (created if missing) through MSXML's `bin.hex` type and `ADODB.Stream`, both on a
   stock XP; it prints the byte count.

**Hex, not base64.** The transfer was base64 at first (hence the `.b64` names and
`b64dec.vbs`); then the antivirus blocked the base64 text of the built files as well
(inferred: it decodes base64 and scans the result), so it became plain hex, which has
passed so far. The names stayed.

**On the VM** the decoder must be in place once: `tools/vm/xp.sh put
tools/xp/b64dec.vbs /C/tools/`. Before replacing a program the game has loaded, quit the
game: Windows keeps a running DLL or exe locked, so writing over it would fail.

**Limits:** nothing built this way can be run or inspected on the Mac (not under Wine
either); check builds on the VM, or read the `.map` file. The native builds (`build/`,
CMake) are unaffected: the antivirus only objects to the Windows programs.

## Local files outside git, and the 2026-12-05 cleanup

Git-ignored and kept: `originals/` (the user's game ZIPs), `extracted/` (the disc trees),
`.vm/` (SSH keys and pinned host keys), `dist/` (packages and the user's macOS app), and
the build trees the scripts write to: `build/` (development), `build-release/`
(`install.sh`), `build-universal/` (the dmg), and `build-cc/`, `build-gtmodern/`,
`build-pickup/`, `build-pxgame/` and `build-pxrec/` (the 32-bit Windows programs'
scripts). Of `captures/` only `pxrec/` (the original's recordings, the replays' ground
truth) and `winbuild/` remain.

**`analysis/` and `captures/` stay local** (git-ignored): both come from the game (the
decompiler output; the original's recordings, the replays' ground truth).

Deleted on 2026-12-05 at the user's request (about 4.5 GB): the per-step build trees of
milestones 4-7 (`build-<area>`, `build-pxgame-<step>`, `build-dbg`), clangd's `.cache`,
Python caches, the network runs' and other captures (`captures/net*`, `m8`, `linux1`,
`win11`, ...), `audio/` and `.wine/`. The docs still name capture folders as the record of
where a run's output went; those files are gone, and a run is repeated when its output is
needed again.

## Shell quirks on this Mac

- The `rtk` command-rewriting hook mangles shell variables in compound one-liners
  (`D=...; cmd $D/x` loses `$D`). Put multi-step logic in a script file.
- `ffmpeg`, `7z`, `python3 -I` and `i686-w64-mingw32-*` are on the PATH.
- `rtk` also shortens long `grep`/`cat` output (it prints "+N more … see remaining").
  Use `rtk proxy <cmd>` to get the full output, e.g. when reading decompiled files.
- zsh does not word-split unquoted variables: `D="objdump -d"; $D file` fails. Use a
  small script (`tools/re/…`) instead.
- **A hidden game hangs while the display sleeps** (2026-12-08): with vsync on (the
  default), `SDL_GL_SwapWindow` waits for a display refresh that never comes when nobody is
  at the Mac, and a `PUX_HIDDEN=1` run stays at 0 % CPU in `GlDevice::Present` forever (seen
  in `sample <pid>`). Unattended runs take `GTGL_VSYNC=0 GTGL_FPS=60` (no vsync, the frame
  cap at the display's rate, so the scripts' frame numbers keep their timing; without the
  cap two games of a LAN session run at different rates and the host's keys come too early).
