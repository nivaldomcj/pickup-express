# Game install and first run (PT-BR, XP VM)

Observed on the ground-truth VM ([vm-ground-truth.md](../dev/vm-ground-truth.md)) on
2026-11-25, from the PT-BR disc image (Internet Archive CloneCD dump).

## Launcher (`Setup.exe`, autorun)

Mounting the disc opens the launcher (title "Pickup Express", box art + buttons):

| State | Buttons |
|---|---|
| Not installed | Cancelar · Jogar a partir do CD · Instalar >> |
| Installed | Cancelar · Jogar a partir do disco rígido (HD) · Desinstalar >> |

Cancelar asks "Você está certo que deseja cancelar a instalação?" even when only
closing the launcher.

## Installer

| Screen | Content |
|---|---|
| 1 | Welcome; needs 150 MB free |
| 2 | Install folder, default `C:\Program Files\Addgames\Pickup Express` — AddGames, not Gugu Games |
| 3 | Options: add Start menu icons ✓, add desktop shortcut ✓, "Instalar atualização DirectX (Recomendado)" ✓ — we **unticked DirectX** (XP has 9.0c; the FAQ says the disc's 8.1 only installs on Portuguese Windows) |
| 4 | Copy progress ("Copiando o game no seu disco rígido (HD)") |
| 5 | Success; "Jogar a partir do disco rígido (HD)" or "Sair" |

### Footprint

Measured by diffing `reg export` of `HKLM\Software` / `HKCU\Software` and a full
`dir C:\ /s` before and after:

- **Files:** 1,004 files, 151,054,033 bytes in the install folder (the disc has 1,009 files).
  Nothing in `system32`.
- **Shortcuts:** desktop "Pickup Express"; Start menu folder "Pickup Express" with
  "Pickup Express", "Leia" (readme) and "Desinstalar PickUp Express".
- **Registry:** only
  - `HKLM\Software\Addgames\Pickup Express`: `Installed` = dword 1, `Install Path` = install folder
  - `HKLM\Software\Microsoft\Windows\CurrentVersion\Uninstall\Pickup Express`:
    `DisplayName`, `UninstallString` = `…\setup.exe uninstall`
- Nothing in HKCU.

## First run

Recorded with Process Monitor 3.20 (34,614 events from `Pickup.exe`, ~98 s):
launch → renderer choice → main menu → Finalizar Game → exit screen → Sair.

### Renderer choice

A dialog appears on **every** launch (not remembered):

| Button | Plugin loaded |
|---|---|
| Placa Normal | `gtSoftware.dll` (from the code; not run yet) |
| **Placa 3D aceleradora** | `gtDirect3D.dll` → DirectX 7 Direct3D (`d3dim700.dll`) (observed) |
| Placa 3D (com problema de velocidade) | `gtDirect3D2.dll` (from the code; same renderer without a vertex buffer) |
| Cancelar | — |

On Windows NT 4 a different dialog offers "Placa 3DFX compatível" (`gt3DFX.dll`)
instead of the two Direct3D buttons. The command-line switch `-driver <name>` skips
the dialog. Details: [renderer-plugin.md](../engine/renderer-plugin.md#loading-and-choosing-a-plugin).

The game then switches to fullscreen **640×480**.

### Menus

Main menu: PickUp Express · Um Jogador · Multiplayer · Recordes · Configurações ·
Ajuda · Créditos · Patrocinadores · Finalizar Game.

- Keyboard only (arrows + Enter; DirectInput). Mouse clicks are ignored.
- Finalizar Game → "Você está certo ?" Sim / Não.
- Exit screen: Gugu Games logo with **Conectar Agora** (presumably opens
  www.gugugames.com.br via `ShellExecute`; not tested) / **Sair**.

### Files and registry

- **Settings file:** created `%USERPROFILE%\Local Settings\Application Data\PickupExpress.cfg`
  (916 bytes; folder resolved with `shfolder.dll`). Content is **obfuscated**, not text:
  high-entropy bytes with repeated 12-byte blocks (`36 d5 a3 36 d8 70 a7 da de c8 d3 18 e4 a3 50 a2 05 ea d0 b7 3d 77 1c de` appears twice),
  which suggests a simple XOR-style scheme, plus what looks like stack data
  (`…7c 90 …` / `…7c 91 …` pointers into ntdll). To decode from the code.
- **Registry:** the game reads **none** of its own keys (not even `Install Path`);
  it finds its data relative to the executable.
- **Data loaded** (successful `CreateFile` in the install folder): 1,129 `.gti`,
  84 `.wav`, 40 `.ccf`, 20 `.fnt`, 12 `.spn`, 11 `.tcfg`, 10 `.vcfg`, 1 `.lang`, 1 `.txt`.
- **Texture search path:** several textures are looked up in more than one folder
  before being found, e.g. `Vehicles\Cars\Textures\…`, `Vehicles\Cars\…`, `General\Textures\…`
  for `Cars.gti`, `Blink16.gti`, `Shadow.gti`.
- **CD:** no files read from the disc. Only `DeviceIoControl` calls on the first CD drive
  (MCI/CD audio). See the music issue below.

### Music

On the first run no music played: MCI's default `cdaudio` device was VMware's CD
drive (`D:`, VMware Tools ISO), not the game disc. After moving the game disc to
`D:` ([vm-ground-truth.md](../dev/vm-ground-truth.md#cd-audio-game-music)) the menu music plays.

Implication for the port: the original assumes the game CD is the **first** CD
drive. Our version reads the rips from the user's disc instead.

## Open questions

- ~~Which plugins the other two renderer buttons load~~ → answered from the code in
  [renderer-plugin.md](../engine/renderer-plugin.md#loading-and-choosing-a-plugin).
- `PickupExpress.cfg` format and obfuscation. Answered so far: read at startup,
  rewritten in full on exit (916 bytes after the first run, 1,984 after the
  second; see [api-trace-menus.md](api-trace-menus.md)).
- Where records (Recordes) and championship progress are saved (likely the same `.cfg`).
- Whether the game checks for the CD at all (no file reads seen on the first run).
- What "Conectar Agora" opens.

The second session (menus, under API Monitor) is in [api-trace-menus.md](api-trace-menus.md).
