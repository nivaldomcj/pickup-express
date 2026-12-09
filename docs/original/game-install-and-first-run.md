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

## PUE1, the Swedish release (VM1, 2026-12-07; ROADMAP 10.4.3)

Its image (BIN/CUE, converted to CloneCD by `tools/cue2ccd.py`: [vm-ground-truth.md](../dev/vm-ground-truth.md#cd-audio-game-music))
mounted as `D:` on VM1, beside the PT-BR install.

| | PUE1 | PT-BR |
|---|---|---|
| Launcher | the same AddGames launcher in Swedish (Avbryt, "Spela från Hårdisken.", "Avinstallera >>"; "Är du säker på att du vill avbryta installationen?") | above |
| Installed? | it **said installed** at once: it reads the same `HKLM\Software\Addgames\Pickup Express` key the PT-BR install wrote, so "Avinstallera" would have removed the PT-BR game. Not clicked | — |
| What the installer copies | `setup.lst` (836 entries: `u32` length + name, `u32` length + folder, `u32` size; a zero length ends it): every file of the disc but `directx7\` (7 files) and `autorun.inf`, 228,661,463 bytes as listed (`setup.lst` lists itself at 38,806 bytes, its real size is 34,728) | 1,004 files |
| Registry | neither program reads it (no `Reg*` imports in either exe), so a copy of those files plays as an install does | — |
| Renderer dialog | two buttons, "Vanligt grafikkort" (gtSoftware) and "3D grafikkort med hårdvaruacceleration" (gtDirect3D), and Avbryt: no gtDirect3D2 (not on the disc) | three |
| Settings | **`C:\Pickup.cfg`**, written at the first exit (644 bytes; 132 after the four unlock cheats, the lock list emptied), scrambled like PT-BR's | the user's folder |

So on VM1 PUE1 was put in place without its installer: the files of `setup.lst` copied
from `D:` to `C:\PickupRecSv` (xcopy excluding `\directx7\` and `autorun.inf`; 836
files, 228,657,385 bytes, the list's total with `setup.lst` at its real size), read-only
attributes cleared.

**First run** (`PickUp.exe` in `C:\PickupRecSv`, gtDirect3D): the menus' backdrop
appears, but **the main menu's text and picture are not drawn** with gtDirect3D on this
VM; its items work (Enter opened En spelare, Down moved the selection, the arrows lit), and
every other menu draws. With gtSoftware the main menu reads PICKUP EXPRESS: En spelare,
Nätverksspel, Poänglista, Inställningar, Credits, Avsluta spelet. Not looked into (the
recordings do not depend on it); PT-BR's gtDirect3D draws its main menu on the same VM.
Idle on the main menu, the attract demo starts within about 35 s.
En spelare: Expresstävling, Bombrace, Tävlingsrace (the last two locked on a new
install), Tillbaka; Expresstävling: Mästerskap, En spelomgång, Tillbaka; the setup:
Namn, Förare, Bilmodell, Bana, Speltid (03:00), Motståndare, Starta spelet, Tillbaka. The
same items in the same places as PT-BR's, so PT-BR's key scripts reach a race.
The cheats typed on the main menu showed "All Vehicles Unlocked" (`toyota`), "All
Towns Unlocked" (`norrkoping`), "All Championships Unlocked" (`champion`) and "All
Gamemodes Unlocked" (`globalfun`), as [cheats.md](cheats.md) has them from the code; that
settings file is `C:\PickupRecSv\ref.cfg`, the recordings' starting point.

## PUE2, the English/Swedish release (VM1 and VM2, 2026-12-09; ROADMAP 10.5.3)

Its image (`PUE2.cue`, one BIN per track) converted by `tools/cue2ccd.py <PUE2.cue> <out>
pue2` (297,693 sectors, 6 tracks) and mounted as `D:` (volume `PUE2`; `mcicd.exe` lists 6
tracks: data, then five audio tracks of 05:06:14, 04:59:48, 04:51:12, 05:12:45 and 04:29:25).
Put in place without its installer, as PUE1: the files `setup.lst` lists (960 entries,
253,029,215 bytes as listed) copied from `D:` to `C:\PickupRecEn` with `xcopy /e` and an
exclude list (`\Internet Explorer 5.5 SP2\`, `\NT4 Service Pack 6\`, `\directx\`,
`autorun.inf`, `english.lang`, `english.lst`, `swedish.lst`: the disc's files the list does
not name), read-only attributes cleared: 960 files, 253,029,236 bytes (`setup.lst` lists
itself at 40,485 bytes, its real size is 40,506). The 13 town textures with å/ä/ö in their
names that a Mac-side comparison of the list with the extracted tree reports missing are a
Unicode normalisation difference on the Mac only; the VM's copy has them.

| | PUE2 | PUE1 |
|---|---|---|
| Installer's language | Swedish; `Setup.exe` copies `swedish.lang` only, and no string in it holds `-language`, so its shortcut `Pickup Express 2.lnk` starts the game in Swedish (inferred from its strings: the installer was not run) | Swedish |
| Renderer dialog | titled "Pickup Express 2": "Vanligt grafikkort" (gtSoftware), "3D grafikkort med hårdvaruacceleration" (gtDirect3D), Avbryt | the same, titled otherwise |
| Main menu under gtDirect3D | **its text and picture not drawn** on this VM, as PUE1's; the items work | the same |
| Language at the first run | **Swedish** (no `-language`): EN SPELARE, Expresstävling, Bombrace, Tävlingsrace | Swedish |
| Frame rate | **not capped**: about 500 keyboard polls a second in the main menus, 230 on a setup screen, 115-145 in a race in Suburb (`race1.pxr`, the clock values of its keyboard records) | 700, 230-380, 100-190 (PT-BR about 36) |
| Settings | **`%USERPROFILE%\Local Settings\Application Data\Pickup.cfg`**, written at the first exit (152 bytes after the four unlock cheats: the header alone, no records, no locks; [pickupexpress-cfg.md](../formats/pickupexpress-cfg.md#pue2s-pickupcfg-1053)) | `C:\Pickup.cfg` |
| Quitting | Avsluta spelet, Ja, then a **Tele2 screen** ("Free2Connect", "Vill Du ha skönt Internet utan abonnemangsavgift från Tele2?"): "Ja tack! Hjälp mig installera det!" is selected and would start the disc's `TELE2.EXE` installer (not tried); Down to "Nej tack, avsluta spelet." quits | an AddGames "Internetjakten" screen, Avsluta spelet selected |
| After a championship | "Vill du skicka ditt resultat till GlobalFun?" Ja/Nej, **Ja selected**: Ja opens `http://www.globalfun.com/addgames/pue2/?data=…` in Internet Explorer (seen: the site is dead, and IE takes the focus from the game). Asked after the championship's poänglistan and again after "Avbryt spelomgång" on "Vill du fortsätta till nästa svårighetsgrad?" | not asked |

The menus are PUE1's (the same Swedish strings, the same items in the same places): En
spelare (Expresstävling, Bombrace, Tävlingsrace, Tillbaka); Expresstävling (Mästerskap, En
spelomgång, Tillbaka); a race's setup (Namn, Förare, Bilmodell, Bana, Speltid, Motståndare,
Starta spelet, Tillbaka); Inställningar (Upplösning, Styrsätt, Ljudvolym, Musikvolym,
Handledning, Tillbaka); the pause (Fortsätt spela, Ljudvolym, Musikvolym, Styrsätt, Avbryt
spelomgång; Avbryt asks "Är du säker?" and lands on the setup); Nytt mästerskap (Lätt, Normal,
Svår nivå; Lätt is Suburb with one opponent, then Downtown with two, 03:00 each). Bana lists
**five** towns from the default: Suburb, Downtown, Chinatown, Docks, Up'n DownTown. The cars
are Toyotas (YarisVerso, Avensis, Corolla, Yaris, Hiace, Prius…); the player starts as Biker
in a YarisVerso. A Delivery Express race shows the tutorial's hints at first ("Följ pilen
till närmaste karta!"; the tutorial flag is 1 in the first settings).

The unlock cheats, typed on the main menu: `toyota` ("All Vehicles Unlocked"), `norrkoping`
("All Towns Unlocked"), `champion` ("All Championships Unlocked"), `globalfun` ("All
Gamemodes Unlocked": Bombrace and Tävlingsrace then open), as [cheats.md](cheats.md) has them
from the code. The settings written after them are `C:\PickupRecEn\ref.cfg`, the
recordings' starting point (the same file on VM2).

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
