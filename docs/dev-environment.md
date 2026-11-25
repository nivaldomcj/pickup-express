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
| VNC MCP (`vnc`) | user scope in the agent profile | `@hrrrsn/mcp-vnc` 1.0.2, globally installed with npm; entry point is `dist/index.js` (not `dist/server.js`, which only defines a class and exits); env `VNC_HOST=<laptop-ip>`, `VNC_PORT=5901`, `VNC_PASSWORD` |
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

### VNC

Through the `vnc` MCP (screenshot, click, key, type). See the typing quirks in
[vm-ground-truth.md](vm-ground-truth.md#access-from-the-mac).

### File transfer before SSH existed

XP can't do modern HTTPS, so the first files went over plain HTTP on the LAN:

1. Mac: `python3 -I -m http.server 8000 --bind <mac-ip>` in a folder holding only the files to serve.
2. XP: `cscript //nologo get.vbs http://<mac-ip>:8000/<file> <file>` ([`tools/vm/get.vbs`](../tools/vm/get.vbs)).

Python's HTTP server rejects a lowercase `get` method (501), which is why the
script must send `GET` (the VNC typing quirk lowercases capitals).

### Downloading tools for XP

XP-compatible versions were downloaded on the Mac with curl (vendor sites or
Wayback copies of them), never run on the Mac, then copied over. Versions,
sources, SHA-256 and signature status: [sources/xp-tools-manifest.txt](sources/xp-tools-manifest.txt).

## Building small XP helpers

`tools/xp/` has tiny Win32 programs for the VM, built on the Mac with
Homebrew's mingw-w64 (`brew install mingw-w64`) by `tools/xp/build.sh <outdir>`.

Homebrew's mingw-w64 targets the UCRT (`api-ms-win-crt-*.dll`), which XP doesn't
have. The helpers therefore use **no C runtime**: `-nostdlib -fno-builtin`, entry
point `entry@0`, only `kernel32`/`user32`/`winmm`. `build.sh` prints the imports
of each binary to confirm.

This is only for throwaway helpers. The Windows drop-in DLLs (`gtModern.dll`) use
clang-cl + lld-link with no SDK or CRT: see [gtmodern.md](gtmodern.md#build).

## Static analysis workflow

- **Persisted names.** With `REA_GHIDRA_CHECKPOINT_DIR` set (all four agent configs; backups `*.bak-rea-checkpoint-*`), renames and comments
  made through REA are kept between sessions. Restart the agent after changing it.
- **Our function names** live in `tools/re/ghidra-names.json` (per binary, keyed by sha256; 91 so far:
  Pickup.exe 60, gtDirect3D.dll 28, Cc.dll 3). They are applied in the checkpoints; to restore them
  elsewhere, open the binary in REA and pass a binary's `names` map to `set_addresses_names`.
  Add new names to the file whenever a function is identified. Functions whose role is only half
  known keep their `FUN_` name.
- **REA + Ghidra** for decompiling: `open_binary` → `decompile_all` into
  `analysis/<binary>/functions/<addr>.c` (git-ignored, never commit), then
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
  `.def` files. Details: [gtmodern.md](gtmodern.md#build).
- **Wine**: Homebrew cask `wine-stable` 11.0 (WoW64 mode; 32-bit code runs through
  Rosetta 2). Project prefix `.wine/` (git-ignored) with a game copy in
  `C:\PickupExpress`. Set `WINEDEBUG=-all MVK_CONFIG_LOG_LEVEL=0` (MoltenVK prints its
  extension list otherwise) and `HKCU\Software\Wine\WineDbg\ShowCrashDialog = 0`.
  `winedbg` cannot attach to the 32-bit game (its helper thread faults under WoW64);
  use the plugin's `GTMODERN_CRASHLOG=1` instead. The original game currently crashes
  during loading in this setup: [gtmodern.md](gtmodern.md#wine-on-macos-apple-silicon).
- Don't screenshot the whole desktop to look at a game window: the plugin writes its
  own frames (`GTMODERN_SHOT`).

## Shell quirks on this Mac

- The `rtk` command-rewriting hook mangles shell variables in compound one-liners
  (`D=...; cmd $D/x` loses `$D`). Put multi-step logic in a script file.
- `ffmpeg`, `7z`, `python3 -I` and `i686-w64-mingw32-*` are on the PATH.
- `rtk` also shortens long `grep`/`cat` output (it prints "+N more … see remaining").
  Use `rtk proxy <cmd>` to get the full output, e.g. when reading decompiled files.
- zsh does not word-split unquoted variables: `D="objdump -d"; $D file` fails. Use a
  small script (`tools/re/…`) instead.
