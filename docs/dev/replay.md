# Recording and replaying sessions (`pxrec`)

Milestone 3's regression harness: record a session of the **original** game, replay it
exactly, and later replay it in our engine and compare. Decision of 2026-11-29
([stack-research.md](../project/stack-research.md#decisions-for-milestone-3-2026-11-29)).

## How it works

`src/pxrec/` builds a `DINPUT.dll` proxy (`src/pxrec/build.sh` → `build-pxrec/DINPUT.dll`;
no CRT, no Windows SDK, like gtModern). Placed beside `Pickup.exe`, it loads before the
system's `dinput.dll` (DirectInput is not a KnownDLL on XP) and forwards
`DirectInputCreateA`, the only DirectInput export the game imports, to the real one.
With `PXREC` set it then patches, in memory only:

| What | How | Why |
|---|---|---|
| `QueryPerformanceCounter`, `QueryPerformanceFrequency`, `GetTickCount` | `Pickup.exe`'s import table | the game clock: the number of 100 Hz physics steps per frame depends on it ([engine-timing.md](../engine/engine-timing.md)); QPC and GetTickCount with the caller's return address since 2026-12-02 |
| msvcrt `time`, `srand` | import table | the random seed (`rand` itself is deterministic) |
| `IDirectInputDevice::GetDeviceData` and `GetDeviceState` | the device vtable, after `CreateDevice` | input: the mouse (device 0) and the keyboard (device 1), both buffered |
| `CcODE::EulerODE` (`Cc.dll`) | import table | after each step, the body's state array (13 floats for a `CcRigidBody`: position, quaternion, momentum, angular momentum), plus `dt` |
| `CcRigidBody::ApplyForce`, `ApplyImpulse`, `StaticCollision` (`Cc.dll`) | import table | every force with its arguments: a replay finds the first force that differs, before it reaches a state |
| msvcrt `rand` | import table | the values (recorded, compared, and fed back), with each call's return address since 2026-12-02 (compared in the original's replays) |
| `IDirectSoundBuffer::GetStatus` (the original only, since 2026-12-02) | `DirectSoundCreate`'s IAT slot `0x43d2a4` (imported by ordinal), then `IDirectSound` slots 3 and 5 (`CreateSoundBuffer`, `DuplicateSoundBuffer`), then each buffer vtable's slot 9 | a sound buffer lives as long as its real playback, and a car calls `rand` only while its crash sound's buffer is gone: record 19 `DSSTATUS` (value the status, payload the HRESULT), fed back ([4.12](#why-the-package-choice-did-not-replay-412-2026-12-02)) |
| `mciSendCommandA` and the mixer (the original only, since 2026-12-03) | `Pickup.exe`'s WINMM import slots `0x43d424`–`0x43d434` | the CD music: the per-frame `MCI_STATUS` mode decides when a track restarts, the pause keeps the real disc position, the volume item reads the mixer: record 21 `MCI` (value the result, payload `MCI_STATUS`'s `dwReturn`) and 22 `MIXER` (dev the call, value the result, payload the control's value read), fed back after the real call (the music still plays) ([cd-music.md](../game/cd-music.md#calls-logged-and-replayed-63-2026-12-03)) |
| the network links' slot 0 and slot 1 (since 2026-12-03; our exe since 7.4, 2026-12-04, its own vtables from `pux_pxrec` version 2): vftables `0x43d4ec` UdpHost, `0x43d504` UdpClient, `0x43d4a0` IpxHost, `0x43d4b8` IpxClient | vftable | the game sees the network only through the message a link hands it each call of slot 0 ([network-protocol.md](../game/network-protocol.md#the-link-classes)): record 23 `NETRECV` (dev the link 0-3 in that order, value the result, payload the type, size, reliable flag and peer id (13 bytes) then the message's bytes). **Fed back instead of calling the real slot**, so one side of a network game replays without the other machine; the payload is made with the exe's `operator new` (`0x43c9b6`) after `0x401010` frees the previous one, as the real slot does (in our exe, the two functions `pux_pxrec` exports). Slot 1 (the game sending) is real in both modes; record 24 `NETSEND` (the same payload) is compared in a replay |
| `PeekMessageA` (since 2026-12-03): the original's import slot `0x43d414`, our exe's by name | import table | typed text (the player's name, the chat, the cheat words) arrives as `WM_CHAR` in the game's window procedure, not through DirectInput: record 25 `WMCHAR` (value the character, payload the keyboard poll it came in); a replay drops the live ones and hands each recorded one to the game's window, when the queue is empty, from its poll on |
| the vehicle update (vftable `0x43dbb0` slot 2, `0x435250`) | vftable | each car's control block `+0x104..+0x133` (throttle, brake, steering…) before its update; **written back in a replay** (below) |
| the AI think methods (vftables `0x43d650`, `0x43d6cc`, `0x43d6f8`, `0x43d76c`, slot 4) | vftable, naked thunks | the caller's stack dword the method reads by mistake (below); written back in a replay |

The vftable addresses are those of the PT-BR `Pickup.exe` (sha256 `d62ca4f0…`).
**Two releases (10.4.2, 2026-12-07):** pxrec also knows PUE1's `PickUp.exe` (the Swedish
release). It tells them apart by the PE header's time stamp (PT-BR `3dac4dcb`, PUE1
`38ec94f9`) and takes each one's import slots, vftables, the tick's QPC return, the game
pointer, the gear table and the game object's moved fields from a table (`kReleases` in
`src/pxrec/pxrec.cpp`; PUE1's values and how they were found:
[pue1-exe.md](../original/pue1-exe.md#what-pxrec-needs-1042)). Any other program gets
"unknown program" in `pxrec.log` and nothing hooked. Our own exe keeps PT-BR's values.
On the VM, PUE1 lives in `C:\PickupRecSv`. `refrec.bat` and `refrep.bat` take `REL=sv` for it:
its scripts, recordings and `ref.cfg` there, its settings file `C:\Pickup.cfg`, and replays
of the original only (PUE1 has no standalone exe of ours).
Checked on VM1 on 2026-12-07 with PT-BR `race7.pxr`. The new pxrec logs `release: PT-BR` and
replays exactly as the one before it, with the original alone and with all 555 functions
substituted by the new `pxgame.dll`: 16,848 of 16,848 steps, 206,106 forces, 16,848
controls and 5,632 `rand` values the same, and the same callers. The other lines differ
only as between any two replays: the first frame's sound-buffer status (fed back from the
recording) and the PXDBG lines' heap addresses. The logs from before and after are in
`captures/pxrec/logs/before-10.4.2/` and `after-10.4.2/` (local). The earlier DLLs stay on the VM as
`C:\PickupRec\DINPUT-pre1042.dll` and `pxgame-pre1042.dll`.

**Three releases (10.5.2, 2026-12-09):** pxrec also knows PUE2's `Pickup2.exe` (the
English/Swedish release, stamp `3bd68527`; its values: [pue2-exe.md](../original/pue2-exe.md#what-pxrec-needs-1052)).
A release is now picked by the PE time stamp and the image size (`SizeOfImage`), and the
game object's fields pxrec reads come from the table for all fifteen: PUE1 had kept ten of
them at PT-BR's offsets (the state, the game mode, the frame delta, the race clock, the
package timer, the race's laps and four PXDBG fields), PUE2 moves them all. On the VM, PUE2
gets `C:\PickupRecEn`: `refrec.bat` and `refrep.bat` take `REL=en` (`Pickup2.exe`, its
`Pickup.cfg` in Local Settings\Application Data, the original only) and `GAMELANG=<language>`
for `-language <language>`; `pxrec.bat` starts `Pickup2.exe` where the folder has one. The
scripts start the game without adding variables of their own to its environment or
characters to its command line (msvcrt copies both into the exe's heap).
Checked on VM1 the same day, with the new `DINPUT.dll` in both folders (the earlier one kept
as `DINPUT-pre1052.dll`) and the new scripts in `c:\tools`. `refrep.bat race7` (PT-BR,
`ORIGONLY=1`): 16,848 of 16,848 steps, 206,106 forces, 16,848 controls, 5,632 `rand` values
and 3,550 AI stack values the same. `REL=sv refrep.bat race1` (PUE1): 24,548 steps, 296,655
forces, 35,268 controls, 57,776 `rand` values and 42,208 AI stack values the same. Both are as
before 10.5.2 but for the first frames' sound status, fed back from the recording. `refrep.bat`
sets `PXGAME` (10.4.5), and with it set pxrec compares no callers, so both were replayed again
without it. race7: 5,632 `rand` and 4,881 clock callers the same. race1: 57,776 and 22,303 the
same, and one control, the car's first update at +0x130, the padding 10.4.3 saw (the same value as
before 10.5.2). The logs: `captures/pxrec/logs/before-10.5.2/` and `after-10.5.2/` (local).

**PUE1's first recording (10.4.3, VM1, 2026-12-07).** `C:\PickupRecSv` holds the
Swedish game ([game-install-and-first-run.md](../original/game-install-and-first-run.md#pue1-the-swedish-release-vm1-2026-12-07-roadmap-1043)),
the 10.4.2 `DINPUT.dll` and `ref.cfg` (everything unlocked by the cheats). `REL=sv` with
`refrec.bat race1` recorded `tools/xp/scripts/sv/race1.txt` (PT-BR's race1 in the Swedish
menus). pxrec logged `release: PUE1, Swedish (PickUp.exe, 2000-04-06)` and every hook in
place, and the recording has the script's 30 key events at their frames. `refrep.bat race1`
(`REL=sv`, the original only) replayed it with **24,548 of 24,548 steps, 296,655 forces,
57,776 `rand` values and callers and 22,303 clock callers the same**. One control block of
35,268 differed: the car's first update at +0x130, the padding after a byte field that
PT-BR's own replays show too (ROADMAP 4.6.3). So pxrec replays PUE1 as exactly as PT-BR.
The race began 58 polls after "Starta spelet" (the first vehicle update at poll 1,218). The
drive worked: the player's car went about 16 m forward under the throttle, then the Down
key, held after it stopped, reversed it back to almost where it started (its body's states,
`tools/pxr.py`). So it looked as if it had not moved; its body then slept (1,036 steps against
the AI cars' 11,756). The recording ended with the window closed (Alt+F4: no way out in the script).

**PUE1's menus and timing, for its scripts (VM1 and VM2, 2026-12-07; mapped by hand with
`-driver gtSoftware`).** Scripts in `tools/xp/scripts/sv/`, generated from this map.

| Screen | Items (Down from the first) | Notes |
|---|---|---|
| Main menu | En spelare, Nätverksspel, Poänglista, Inställningar, Credits, Avsluta spelet | |
| En spelare | Expresstävling, Bombrace, Tävlingsrace, Tillbaka | Bombrace = Thunder Race, Tävlingsrace = Formula Express (unlocked in `ref.cfg`) |
| Expresstävling | Mästerskap, En spelomgång, Tillbaka | championship or a single race |
| A race's setup | Namn, Förare, Bilmodell, Bana, (time), Motståndare, Starta spelet, Tillbaka | the fifth item: Speltid 03:00 (Right ×3 → 10:00), Bombtid 01:00 (00:30-03:00, Right ×3 → 03:00), Antal varv 3 |
| Bana | Suburb, Downtown, Chinatown, Docks (Right cycles) | Suburb first (PT-BR: Country first) |
| Pause (Esc in a race) | Fortsätt spela, Ljudvolym, Musikvolym, Styrsätt, Avbryt spelomgång | Avbryt asks "Är du säker": Ja/Nej, Ja selected; back on the setup |
| Mästerskap | Nytt mästerskap, Ladda mästerskap, Tillbaka | Nytt: Lätt / Normal / Svår nivå; Lätt is Suburb (1 opponent) then Downtown (2), 03:00 each |
| Championship setup | Namn, Förare, Bilmodell, Starta spelet, Tillbaka | its loading screen waits for "Tryck (mellanslag)": **Space**, not Enter |
| After a championship race | Miljöbonus (counts up, then "Tryck (mellanslag)"), Slutresultat, "Du kom med i poänglistan!" (when the score enters the list) | Space on each; then a menu: Spara mästerskap, Fortsätt spela, Avbryt spelomgång (Space ignored there); Fortsätt spela → the next race's loading screen (Space) |
| After the last race (Lätt) | "Du är mästaren!" (the trophy), the championship's poänglistan, "Vill du fortsätta till nästa svårighetsgrad?": Fortsätt spela, Avbryt spelomgång | Avbryt spelomgång → the main menu |
| Inställningar | Upplösning, Styrsätt, Ljudvolym, Musikvolym, Handledning, Tillbaka | |
| Nätverksspel | Anslut spel, Starta spel, Tillbaka | Starta spel → the three modes → a lobby: Namn, Förare, Bilmodell, Bana, Speltid, Motståndare, Chat, Starta spelet (greyed until all are ready), Tillbaka |
| Avsluta spelet | "Är du säker": Ja, Nej | then an AddGames "Internetjakten" screen: Avsluta spelet (selected), "Koppla upp mig till Internetjakten!" (would open a web page) |

Escape goes back one menu level everywhere. The poll rate depends on the driver: with
`gtSoftware` (VM2) every screen polls a steady 60 times a second; with `gtDirect3D` the result
screens poll 340-1,000 times a second. `win` (pxrec) ends a PUE1 Expresstävling race as in
PT-BR (pxrec logs "1000 points, 1 s left"). The results show the player's 300 and not the
1,000, **as PT-BR's do** (its `champ2`: Resultados 300, 150, 100): in both releases a
Delivery Express's Slutresultat/Resultados ranks and prints the money, the float +0x4c
(PUE1 `0x41bda0`, PT-BR `0x41c4b0`), which after the bonus screen holds the bonus too; the
environment bonus is +0x54, 300/150/100/0 by fuel burnt over distance (PUE1 `0x405b70`,
PT-BR `0x405ac0`); `win`'s +0x48 appears on neither screen. What wins is `win`'s fuel-burnt
hold (+0x112c at 0: the best efficiency, 300), and the race had no deliveries. One
difference found in that ranking: PT-BR tests `fcom` with `test ah, 0x41; jp`, which skips a
player whose +0x4c is NaN, PUE1 with `test ah, 0x41; je`, which takes one (the older
compiler's idiom, [pue1-exe.md](../original/pue1-exe.md); for 10.4.5).
`tools/xp/scripts/sv/champ1.txt` plays Lätt nivå to the trophy with it. The opponents' cars change between runs (picked
at random). **PUE1 does not cap its frame rate the way PT-BR does:** the keyboard is polled
about 700 times a second in the main menus, 230-380 on a setup screen, 180-190 while a race
loads and in Suburb with gtDirect3D on VM1 (`race1.pxr`, the clock values of its
keyboard records), 100-140 in another run of the same race (`race2.pxr`), against PT-BR's
about 36. So PT-BR's scripts' frame counts do not carry over: the PUE1 scripts keep PT-BR's
menu spacing (the menus take a key every few polls) and stretch the drives 4 times. The
first `race2` (drive at PT-BR's spacing) worked to the end and quit by itself, but its race
lasted only about 15 s (1,484 steps); it was redone with the stretched drive.

**PUE1's reference recordings (VM1, 2026-12-07).** One `refrec.bat` batch (`REL=sv`), each
from `ref.cfg`; every one ran its script to the end and the game quit by itself (the last
poll 3 after the script's last key), with pxrec reporting no errors. Kept in
`C:\PickupRecSv` and `captures/pxrec/sv/` (local). Bodies: the three cars (the player and
the two computer drivers); "steps" is the most any car took (100 a second).

| Recording | What | Race starts (poll) | Polls | Steps |
|---|---|---|---|---|
| `race2` | Expresstävling, saved setup (Suburb, 03:00), race1's drive, the way out; DirectSound status recorded (the `race7` of PT-BR) | 1,218 | 7,133 | 3,031 |
| `express-suburb` / `-downtown` / `-chinatown` / `-docks` | Expresstävling in each town, 10:00, the town drive | 1,308 / 1,358 / 1,387 / 1,427 | 9,283-9,373 | 5,174 / 3,391 / 4,678 / 4,729 |
| `thunder-suburb` / `-downtown` / `-chinatown` / `-docks` | Bombrace in each town, bomb time 03:00, the town drive | 1,188 / 1,236 / 1,265 / 1,307 | 9,103-9,193 | 5,227 / 3,928 / 3,815 / 4,293 |
| `formula1` | Tävlingsrace, saved setup (3 laps), the town drive | 1,150 | 9,043 | 4,521 |
| `music1` | Musikvolym Left, Left, Right in Inställningar, then race2 | 1,948 | 7,863 | 1,925 |
| `volume1` | Ljudvolym Left ×4 in Inställningar, then race2 | 1,978 | 7,893 | 2,293 |
| `champ1` | Mästerskap, Lätt nivå to the trophy with `win` (Suburb, then Downtown), the next level refused | 1,403 and 23,463 | 52,763 | 1,171 and 1,431 polls of race |
| `snap1` | `race2` with `PXSNAP=6000` (`pxrec.bat record`, not refrec): 6,000 VEHPRE/VEHPOST, 199,604 MEM, the rooms (16); 195 MB | 1,218 | 7,133 | 2,326 |

The towns' start positions differ, and are the same in Expresstävling and Bombrace for one
town; every car moved (its farthest point 6-327 m from its start).

Replayed by the original (`refrep.bat`, `REL=sv`), all 12 match their recordings in every
physics step and force, every `rand` value, the AI's stack values and the clock's callers.
Eight are as exact as PT-BR's replays (at most one control block, the +0x130 padding
of ROADMAP 4.6.3). Four were not: `express-chinatown` (1,833 of 14,034 control blocks written
back, 78 `rand` callers swapped), `express-docks` (2,537; 50), `thunder-docks` (412; 2) and
`formula1` (46; 12). The swaps pair the car's slot 4 (`0x434b40`, the crash sound's `rand` at
`0x435564`, called only while `0x4088e0` finds no sample with the car's sound id) with the
AI's and the modes' callers (`0x40c860`, `0x4066a0`, `0x405c70`, `0x40af80`, `0x4076a0`):
the DirectSound status weakness below ("feeding them per buffer ... not yet decided"); these
four also had 11,000-12,800 statuses fed back that differed from the real playback, against
800-1,300 in the other eight. Recorded again, `express-chinatown`, `express-docks` and
`thunder-docks` replay exactly (0 control blocks, 0 callers); the first takes are kept as
`*-take1.pxr` (local). PUE1 polls about four times as often as PT-BR, so it calls `GetStatus`
four times as often, which may be why it shows the weakness more often (inferred).

The second `formula1`'s replay crashed in `user32.dll` (`wsprintfA`), in pxrec's `PXDBG`
dump of the town's bodies: it printed a prop's type name through +0x114 → +0x14, which in
PUE1 is not a name (every line read "type -"), with only the first byte checked; a string
running into an unreadable page faulted. Fixed (2026-12-07): the name is copied a byte at a
time, printable characters only, at most 31.

`champ1` (second recording) replays exactly: 2,478 steps, 28,203 forces, 6,320 `rand` values
and callers, 0 differing; both wins at the same vehicle updates; 2 control blocks, the
+0x130 padding at each race's start.

`champ1`'s first recording on VM1 lost both `win`s ("win: not in a race (dropped)"): pxrec
took a script's `win` only when a vehicle update had come since the previous keyboard poll.
At PT-BR's 36 polls a second every race poll follows a physics step; PUE1 polls 186 times a
second in a race on VM1 (438 on VM2, where the exploration's `win` happened to land), so
about half its race polls follow none. The race then ran its three minutes, the Spaces fell
elsewhere, and the championship went round for 20 races until the window was closed (200
MB, deleted). Fixed (2026-12-07): racing means a vehicle update within the last 64 polls.
Only the recording side changed; a replay applies a recorded win by its vehicle update.

**PUE2's reference recordings (10.5.3, VM1, one on VM2, 2026-12-09).** `C:\PickupRecEn` holds the
English/Swedish game ([game-install-and-first-run.md](../original/game-install-and-first-run.md#pue2-the-englishswedish-release-vm1-and-vm2-2026-12-09-roadmap-1053)),
the 10.5.2 `DINPUT.dll` and `ref.cfg` (the four unlock cheats). The menus are PUE1's, so
`tools/xp/scripts/en/` is `sv/` carried over: the same keys at the same polls, the header
naming PUE2, and each script's way out ending on PUE2's Tele2 screen (Down to "Nej tack,
avsluta spelet", Enter); `express-upndown` and `thunder-upndown` are the Docks scripts with
one more Right on Bana (the fifth town) and the later keys 30 polls on. `champ1` answers
Nej to "Vill du skicka ditt resultat till GlobalFun?", asked twice (its first take answered
with the default Ja, which opened Internet Explorer; kept as `champ1-take1.pxr`).
`english1` is `race2` started with `GAMELANG=english` (`-language english`; the English
menus). PUE2 polls about as often as PUE1 (500 a second in the main menus, 115-145 in a
race), so PUE1's stretched drives fit. Every script ran to its end and the game quit by
itself. Recorded with `refrec.bat` (`REL=en`), replayed with the new `tools/xp/callers.bat`
(the original alone, `PXGAME` unset so the `rand` and clock callers are compared too);
kept in `captures/pxrec/en/` (local).

| Recording | What | Race starts (poll) | Polls | Steps | Replay |
|---|---|---|---|---|---|
| `race1` | PT-BR's race1 in PUE2's menus (Suburb, 03:00) | 1,218 | 6,488 | 9,944 | exact: 119,669 forces, 13,095 controls, 14,948 `rand` values and callers, 10,524 AI stack values, 6,461 clock callers |
| `race2` | race1's setup, the stretched drive, the way out; DirectSound status recorded | 1,218 | 7,193 | 11,088 | exact |
| `english1` | `race2` in English | 1,218 | 7,193 | 10,400 | exact |
| `express-suburb` / `-downtown` / `-chinatown` / `-docks` / `-upndown` | Expresstävling in each of the five towns, 10:00, the town drive | 1,308 / 1,358 / 1,387 / 1,427 / 1,454 | 9,343-9,463 | 13,720 / 16,675 / 19,555 / 21,899 / 12,572 | all exact |
| `thunder-suburb` / `-docks` / `-upndown` | Bombrace, bomb time 03:00, the town drive | 1,188 / 1,307 / 1,328 | 9,163-9,283 | 20,274 / 9,108 / 11,589 | exact (the +0x130 padding at the cars' first updates); `thunder-suburb` the second take |
| `thunder-downtown` / `-chinatown` | the same | 1,236 / 1,265 | 9,193 / 9,223 | 9,398 / 17,388 | exact (0 controls, 0 callers differing); `thunder-chinatown` the fourth take on VM1, `thunder-downtown` the sixth, **recorded and replayed on VM2** (below) |
| `formula1` | Tävlingsrace, 3 laps, the town drive | 1,150 | 9,103 | 18,715 | exact |
| `music1` / `volume1` | Musikvolym Left, Left, Right / Ljudvolym Left ×4 in Inställningar, then `race2` | 1,948 / 1,978 | 7,923 / 7,953 | 8,990 / 9,837 | exact |
| `champ1` | Mästerskap, Lätt nivå to the trophy with `win`, Nej to GlobalFun, the next level refused | 1,403 and 23,463 | 58,943 | 3,408 | exact: both wins at the same vehicle updates, 6,024 controls, 58,876 clock callers |
| `snap1` | `race2` with `PXSNAP=6000` (`tools/xp/snap.bat snap1 race2`): 6,000 VEHPRE/VEHPOST, 201,325 MEM, the rooms; 198 MB | 1,218 | as `race2` | — | not replayed (a snapshot for the offline checks) |

"Steps" here counts every body's physics steps in the replay (the replay line's own count,
not the most one car took as in PUE1's table). The towns' start positions match between
Expresstävling and Bombrace for one town and differ between towns; every car moved.

The first takes of three Bombrace recordings did not replay exactly: the DirectSound status
weakness again ("feeding them per buffer ... not yet decided", below), more often than in
PUE1. Those replays had 9,800-14,100 statuses fed back that differed from the real playback
(the exact ones 500-1,700), written-back controls on one car (+0x10c, +0x110) and `rand`
callers swapped between the crash sound's `0x435241` and the game's `0x406b43` and
`0x40b606`; steps, forces, `rand` values and AI stack values stayed exact. The original's own
replay of such a take repeats itself (the third takes replayed twice: the same 3,804 and
4,652 written-back blocks, the same swaps). `thunder-suburb`'s second take replays exactly.
`thunder-chinatown` failed three takes on VM1, then its fourth and fifth on VM1 and two on VM2
replayed exactly (the fourth is the reference). **`thunder-downtown` failed all five takes
recorded on VM1** and replayed exactly in both taken on VM2 (the sixth is the reference,
kept in VM2's `C:\PickupRecEn`). Replayed on VM1, that VM2 recording matches in every step,
force, `rand` value and caller and clock caller, but VM1's game asks for more statuses than
VM2's did and runs out of the recorded statuses and buffer creations near the end ("going on
live"): VM1 and VM2 differ in some DirectSound behaviour that this town's Bombrace meets
(*what, not known*). So `thunder-downtown` is recorded and replayed on VM2 (`XP_PORT=2223`,
the same `DINPUT.dll` and `callers.bat`), the others on VM1. The failed takes are kept as
`*-take1`, `-take2`, `-take3.pxr` and `captures/pxrec/en/takes/` (local; `-t4` to `-t7`,
recorded under their own script names, `tools/xp/scripts/en/<town>.txt` copied).

**The original PUE2 on our `Cc.dll` (10.5.3).** `C:\PickupEnOur` (980 files: PUE2's
folder with our `Cc.dll`, the original as `CcOrig.dll`; a folder name as long as
`C:\PickupRecEn`, so the heap is laid out alike) replays `race1` and `race2` with
`DIR=C:\PickupEnOur callers.bat` exactly as the original's `Cc.dll` does: `race1` 9,944 steps,
119,669 forces, 13,095 controls, 14,948 `rand` values and callers, 10,524 AI stack values,
6,461 clock callers, 0 differing; `race2` 11,088 steps, 129,074 forces, 11,313 controls,
12,927 `rand`, 0 differing; and every MCI and mixer result as recorded. With `ccdiff`
bit-identical against PUE2's own `Cc.dll`
([cc-replacement.md](../port/cc-replacement.md#differential-test-ccdiffexe)), **10.5.5 has nothing
to do**. 10.5.5 checked it again on its own build: `race1`, `race2`, `formula1` and
`express-upndown` exact on our `Cc.dll` ([pue2.md](../port/pue2.md#the-engine-1055-2026-12-09)).

Only calls from the game's main thread are recorded or replayed; other threads get the
real values, so a sound thread reading the clock cannot shift the order. Clock reads inside a network link's
slot 0 or 1 get the real clock unrecorded as well (since 2026-12-03): they time the link's
resends and timeouts, a replay does not call slot 0, and a replayed client is not connected,
so slot 1 returns before reading the clock. A recording is
`PXR1` and then records `{type u8, device u8, payload size u16, value u32, payload}`
in call order. In replay mode each kind of call takes the next record of its kind;
`EulerODE` compares the state it computed with the recorded one and logs the first
differences in `pxrec.log`. When a kind runs out, the game goes on live.

`PXSCRIPT=<file>` (record mode) also injects scripted keyboard input: lines
`<frame> down|up|tap <DIK code in hex>`, where a frame is one keyboard `GetDeviceData`
call (the game polls once per frame). The injected events are recorded like real ones,
so a replay does not need the script. For races without a person at the VM, since VNC
can only tap keys.

`PXSNAP=<n>` (record mode) snapshots the first n vehicle updates, for the offline
verification of the vehicle port ([vehicle.md](../game/vehicle.md)): around each update the car
(record 14 `VEHPRE`, 15 `VEHPOST`: the whole 0x1250-byte object, value = its address)
and, as 16 `MEM` records (value = the address, device = what it is, `| 0x80` after the
update), its wheel nodes (1), every other collidable object of the level's list (2: 0x1250
bytes for a car, 0x100 for an animated prop, 0x120 for the third body class), the driver
(3, 0x90 bytes), game +0x2a0 / +0x12b0 / +0x12e0 (4), level +0x140 (5), the vehicle record
the first time it is seen (6, 0xe8 bytes), the fuel pumps (8: node; 7: its `CcSrtNode`).
Once: 17 `ROOMS` (each `CcRoom*` of the world, the world first, with its file reference)
and the gear table (9, `0x443a20`, 16 bytes). Set it like `PXZERO`:
`cmd /c set PXSNAP=6000&& c:\tools\pxrec.bat record …`. About 30-40 KB per update with
three cars.
`PXSNAP=events:<n>` keeps only the updates with an event (the car touched an object,
refuelled, or jumped: a restart's teleport), staging each update's records until it is
known; for long runs such as `tools/xp/scripts/idle1.txt` (the player waits at the start
while the AI cars drive).
`PXDSLOG=1` (since 2026-12-02; MCI and mixer calls since 2026-12-03) logs every
DirectSound call of the main thread into `pxds.log`: the keyboard poll it came in, the object (`ds`, `p` the primary buffer, `b<n>`
the n-th other buffer, `3b<n>` its 3D interface, `l` the listener), the method, its
arguments (floats as hex, pointers by their contents) and its result. Two replays of one
recording, the original alone and with our sound engine substituted, must log the same
lines ([sound.md](../game/sound.md#4-the-port-52-2026-12-02)); `refrep.bat` keeps it as
`<name>-ds-orig[-game].log`.
`PXNETLOG=1` (the original, either mode; since 2026-12-03) writes two logs.
`pxnet.log`: every Winsock call of `Pickup.exe` (its WSOCK32 import slots `0x43d440`-`0x43d46c`,
by ordinal) from any thread, one line each with the seconds since the first call, the
thread (`main(<poll>)` or `t<id>`: the links' receive and ping threads), the call, the
addresses (`a.b.c.d:port`), the result and, for `sendto` / `recvfrom`, the datagram's
message headers (`[type size]`, `[type seq n r]` for a reliable one) and its bytes in hex.
Lines from several threads are whole (one append each). `pxlink.log`: every message a link
hands the game (`recv`) or takes from it (`send`), by poll: link, type, size, flag, peer,
result and the bytes; a recording's and its replay's can be diffed, and so can the
original's and ours (7.3).
`PXNETDROP=<percent>` (with `PXNETLOG=1`; since 2026-12-03, 7.2.6) throws away that share of
the datagrams this machine receives: the `recvfrom` hook reads the next one instead, logs the
dropped one as `recvfrom dropped`, and the recording's summary counts them ("net: 171 of 1842
received datagrams dropped"). The choice is a linear congruential generator with a fixed
seed, so the sequence of choices repeats; which datagrams it hits follows the timing. Nothing
else changes: the recording keeps what the links handed the game, so a lossy session replays
like any other (net7's VM6, [network-protocol.md](../game/network-protocol.md#six-humans-a-seventh-and-packet-loss-net7-726-2026-12-03)).
Set it only when recording.
A replay's compared sends report how many bytes differ and where the first is: some
messages carry stack leftovers (the player info's name tails hold heap pointers, which
move between runs), so a few bytes in those tails are not a replay failure
([network-protocol.md](../game/network-protocol.md#first-capture-discovery-and-a-join-that-fails-net1-2026-12-03)).
`PXFRAMES=1` (the original, either mode) logs a line per frame at the clock tick (the QPC
call returning to `0x41cec4`): the physics steps and `rand` calls so far, and the game's
frame delta `+0x10e8`, package timer `+0x1140` and race clock `+0x1110` (as the previous
frame left them); a recording's log and its replay's can be diffed line by line. Set it
like `PXZERO`: `cmd /c "set PXFRAMES=1&& c:\tools\refrec.bat <name> & c:\tools\refrep.bat <name>"`.
`PXRESTART=<n>` (record mode) sets the n-th vehicle update's no-contact timer (+0x124) to
499,500, just under its limit, so that update restarts its car on the game's own path.

## On the XP VM

`C:\PickupRec` is a fresh copy of the installed game (original `cc.dll`, untouched)
plus `DINPUT.dll`. `c:\tools\pxrec.bat` (`tools/xp/pxrec.bat`):

```bat
c:\tools\pxrec.bat record C:\PickupRec\<name>.pxr [script|-] [driver|-] [folder|-] [option]
c:\tools\pxrec.bat replay C:\PickupRec\<name>.pxr
```

For a batch of references, `c:\tools\refrec.bat <name>...` (`tools/xp/refrec.bat`)
records each `C:\PickupRec\<name>.txt` into `<name>.pxr` with the original, one after the
other, and `c:\tools\refrep.bat <name>...` (`tools/xp/refrep.bat`) replays each with the
original and then with our `Pickup.exe` (`C:\PickupStandalone`), keeping the logs as
`<name>-rec.log`, `<name>-orig.log` and `<name>-ours.log`. `RECDIR=C:\PickupStandalone`
records our exe instead (7.4); `ORIGONLY=1` and `OURSONLY=1` replay with one exe only;
`RECGAME`/`REPGAME` substitute our functions in the original. Both copy
`C:\PickupRec\ref.cfg` (a copy of the settings with everything unlocked) over the
settings file before each run: the game rewrites its settings on exit, reversing its
lists ([pickupexpress-cfg.md](../formats/pickupexpress-cfg.md)), so each run must start from
the same file. The replays set `PXDBG=1` and `PUX_LOG=1`, which puts our exe's game log
(the town's rooms, `PathFinder: m_nPositions`) in its log; the original's log does not
reach `pxrec` (it has no `OutputDebugStringA`). Restore the real settings file afterwards.

**The environment is part of the replay (10.4.5, 2026-12-07).** The exe's MSVCRT copies the
environment into its heap at start-up (one block per variable), so the environment's
contents decide where later heap blocks land and what they hold before the game writes
them. The original reads some of that: a car's block is not cleared, and its skid sum
+0x14c is read by the car's sounds before the first wheel pass
([pickup-exe.md](../game/pickup-exe.md), "Memory the original reads without setting";
[sound.md](../game/sound.md), step 5). `refrep.bat` used to pass the list of substituted
functions as `PXGAME=<list>`, so the original's own replay (no `PXGAME`) and a substituted
one ran on different heaps. In PUE1's `express-downtown` the third car's +0x14c was
`f0c08000` (a negative float) in the original's replay and `00f0f0f0` (positive) with
`PXGAME=all`: a skid sound (`General\skidhard.wav`) started at the race's first frame, 5 of
111 sound buffers were never created, the fed sound statuses went out of line and 2,187 AI
controls were written back. One trivial substitute (`PXGAME=0x42d200`) did the same, since
its text makes a block of the same size as "all"; the 17-address town list made another
heap and replayed clean, which sent a bisection after a function that was not there. Now
`refrep.bat` writes the list to `pxgame.txt` in the game folder and sets `PXGAME=@pxgame.txt`
in every replay (pxrec reads the file; none, nothing loaded), and clears `REPGAME` and its
own variables before the game starts. With that, Downtown's two replays hold the same
leftovers (the cars' blocks 0x10000 higher with `pxgame.dll` loaded, the heap moved whole):
111 buffers each, and 0 controls differ in both: the "+0x130 padding" difference ("What
replays and what does not", item 5) is gone in this recording too, the same kind of
leftover. PT-BR's `race7` stays exact with it, alone and with all 555 substituted (0 of
16,848 controls, 95 buffers each). PXDBG also logs each car's first
update with the fields the original never writes (`car <address> first update`).
`REPFILE=<file>` (10.5.6) takes the list from a file instead, copied as `pxgame.txt`: a
batch's list of addresses is longer than the Run box takes.

`[folder]` (default `C:\PickupRec`) runs another copy: `C:\PickupStandalone` or
`C:\PickupAll` hold our own `Pickup.exe` ([pickup-standalone.md](../port/pickup-standalone.md#the-whole-path-on-windows-xp-2026-12-01)),
with which pxrec works too (it finds our exe's car vtable through the exported `pux_pxrec`);
`[option]` goes to the game (`-windowed`). Scripts may also have `<frame> win` (record
mode, a test aid as pux-game's: the race in progress won, Delivery or Formula Express).
Since 2026-12-02 a win is recorded as record 18 `WIN` (value: the count of main-thread
vehicle updates at which it was applied), and a replay applies it at the same update;
before, a replay of a recording with wins diverged at the first one. In Delivery Express a win
also holds the player's car's fuel burnt at 0 until the race ends, since the race's
places rank fuel efficiency ([game-port.md](../port/game-port.md), corrected 2026-12-02). A
`win` while no race runs (no vehicle update since the previous keyboard poll) is
dropped, as pux-game does: kept pending, it landed on the next race's first frame,
where no car has moved yet, every car scored the best efficiency and the tie went to an
AI car (two championships recorded on the original lost that way).
`PXDBG=1` copies the exe's `OutputDebugStringA` lines into `pxrec.log` and, every 500th
vehicle update, the car's scoring fields, the game's package limits and the town's bodies
(position, carrier, package type): for setting two runs side by side
(`c:\tools\dbgrep.bat <recording> <folder>`). A recording replays only with its renderer (the
x87 precision control differs between gtDirect3D, gtModern and gtSoftware).

**Start it from the desktop session** (Win+R, the Run box, over VNC), **not over SSH**:
Bitvise SSH Server puts an SSH command's child processes in a job and terminates the job
when the command returns, so a game started through SSH dies within seconds with no
window and no error (the Application event log then shows Bitvise's
`W_CHILD_PROCESS_MANAGER_PROCESS_TIMED_OUT`). Copying files and reading logs over SSH is
fine. (Learnt the hard way on 2026-11-29: it looked like a broken VM and cost a reboot.)

The driver defaults to gtDirect3D, the reference precision (24-bit). Recordings are
derived from the game: copy them to `captures/pxrec/` (git-ignored), never into the repo.

`tools/pxr.py summary|keys|bodies|diff` reads recordings (standard library only).
`tools/pxlink.py sends <recorded> <replay>` compares two `pxlink.log`s (`PXNETLOG=1`) frame by
frame: pxrec's send count compares in order, so one missing send makes every later one
differ; paired per frame, a missing message shows as a frame and leftovers as a few offsets
(it found 7.4's two missing kinds of send: [network-protocol.md](../game/network-protocol.md#our-exe-against-the-original-net10-net11-74-2026-12-04)).

**The end of a replay** (2026-12-01): when the recording's input runs out, the replay ends:
`pxrec` sends `WM_CLOSE` to the game's windows (the game quits as when closed, 0x42c8f0)
and writes the summary. Before, it went on with live input, and a replay whose race went
another way (the AI's decisions are not replayed exactly) never ended: the recording's
way-out keys arrive at other screens. `PXLIVE=1` keeps going on live. Checked with
`formula1.pxr` cut at physics step 4,000 (a record boundary): the replay ended by itself
in about 50 s, mid-race.

## What replays and what does not (2026-11-29)

| Recording | What | Replay |
|---|---|---|
| `menu1.pxr` | menus, a 20 s race standing still, exit (VNC) | **identical**: 9,390 of 9,390 steps |
| `race1`…`race5` | scripted race (`tools/xp/scripts/race1.txt`, `race2.txt`: menus, about 22 s of throttle with a left and a right turn, brake, and the way out) | diverged after 1,770–3,600 steps per car, always in an **AI car**, never the player's |
| `race6.pxr` | the same script, with the AI's controls written back | **identical**: 19,032 of 19,032 steps and 235,811 of 235,811 forces; 1,503 of 19,032 AI control blocks differed and were written back |
| `race6.pxr` in **our engine** (2026-11-29) | the player's car replayed through the vehicle port with the recorded controls (`pux-vehicle-replay-check`) | **identical** for 2,773 updates (27.7 s): every force and state; then float-against-x87 drift ([vehicle.md](../game/vehicle.md)) |
| `thunder1.pxr`, `formula1.pxr` (2026-11-29/30) | references for the other two modes (`tools/xp/scripts/thunder1.txt`, `formula1.txt`; the modes unlocked with `tools/pucfg.py --unlock` on a copy of the settings, the original restored afterwards): about 45 s of hard driving each; three bodies, 9,796 / 12,549 steps | references for porting the modes (step 8) |
| `thunder1.pxr` replayed by the original code alone (2026-12-01) | the baseline for the substituted replays | 26,090 steps, 6,596 differ; 321,672 forces, 79,919 differ; 2,958 of 26,090 control blocks differ (the first at step 2,614); `rand` 0 of 5,310 |
| `thunder1.pxr` with all 442 of our functions substituted (2026-12-01) | the port inside the original | the **same** step and force counts as the original alone (26,090 / 6,596; 321,672 / 79,919), `rand` 0 of 5,310; 2,989 control blocks differ, the first at step 10,629: the port's physics and calls match, only the AI's decisions vary, as they do for the original |
| `formula1.pxr` cut at step 4,000, all substituted (2026-12-01) | the end-of-input check | 3,999 steps, 49,586 forces, 4,000 control blocks, 558 `rand`: **none differ** |

**The physics is deterministic given the controls**: once the cars' control blocks are
the recorded ones, every force and every step repeats bit for bit. **The AI's decisions
do not repeat** from the recorded input, clock and seed. (Since 2026-12-02 they do, in the
original, once the sound buffers' status is recorded too:
[4.12](#why-the-package-choice-did-not-replay-412-2026-12-02).) How that was narrowed down, one
cause at a time (each experiment a new recording and its replay):

1. *Heap layout.* The bodies' heap addresses differ between recording and replay (the
   replay buffer, 11-13 MB, was first allocated where the heap would grow; now top-down),
   and between runs by tens of bytes to 64 KB (other threads' allocations: DirectSound,
   Direct3D, CD audio). With `PXZERO=1` (every `operator new`/`malloc` zeroed, in both
   modes) the addresses came out identical in one pair of runs and the AI still diverged:
   not the cause.
2. *Stack leftovers of the proxy.* Every hook clears 24 KB of stack below itself in both
   modes (`scrub`): the AI still diverged.
3. *`rand`.* Recorded and compared: 5,376-5,889 values, none differ (and now fed back).
4. *The AI's stray stack read* (below): constant, 4, in every call: not the cause.
5. *Padding.* The first control block of a Thunder Race differs at +0x130 (+0x131..+0x133:
   ours `faddf800`, recorded `fffffe00`/`ffffff00`): the vehicle constructor (0x432d10)
   writes only the byte +0x130 (`mov byte ptr [esi+0x130], bl`), so the three bytes
   after it are the heap's leftovers. The original code alone shows it too (2026-12-01):
   not the cause, and not a port difference.
6. What is left (not found yet; milestone 4, AI): the first differing values are AI
   outputs (throttle against brake, a steering of 0.8 against 1.0) after identical
   physics. Two replays of one recording diverge at the same step with the same values,
   so it is systematic between recording and replay, as if the AI read something that
   the proxy's recording itself changes (timing, or memory it does not cover).
7. *Packages* (2026-12-02, a lead). A championship recorded by our own `Pickup.exe` and
   replayed by the original (`PXDBG=1` samples every 500 vehicle updates): the physics and
   all 21,479 `rand` values match, but from about update 2,500 the town's packages do not:
   the original creates one where ours created two, at other pickup points, and two
   replays of the same recording by the original differ from each other there as well.
   The AI drives to packages, so a package choice that does not replay would also explain
   its decisions. Not found yet: what the package choice (0x405bd0 → 0x406600, its free
   pickup and drop points 0x42aa20..0x42ad30) reads that the recording does not cover.
   A candidate from the port (2026-12-02, not tested yet): the car's per-frame pass,
   slot 4 `0x435ee0`, calls `rand()` once per frame whenever the car's crash sound is not
   playing (`src/game/vehicle.h`, step 6), and whether a DirectSound buffer is still
   playing depends on real audio time, not on anything recorded. Since the replay feeds
   back the recorded `rand` values in order, a different number of these calls would hand
   the package and AI code other values while the `rand` comparison still finds no
   difference. Every random choice of a package (its type from the bag, `rand() % count`
   for the points, the next timer) would then shift. **Confirmed (4.12, 2026-12-02)**:
   [below](#why-the-package-choice-did-not-replay-412-2026-12-02).

### The AI's stray stack read (corrected 2026-11-30: there is none)

An earlier reading said the AI think methods (`0x40ae60`, `0x40bf40`, `0x40cc80`,
`0x40d660`) add `[esp+0x18c]`, the dword above their only argument, to their timers. That
missed a `push ebp` at `0x40afe1`: at `0x40b003` the stack holds the locals (`0x178`),
three saved registers and EBP, so `[esp+0x18c]` is the frame-time argument itself. The
same holds in the other three think methods (checked when the AI was ported, step 7 of
[pickup-exe.md](../game/pickup-exe.md)). **The AI reads only its argument.** What `pxrec` records
as the "AI stack value" (`AIEXTRA`) is the caller's saved EDI, a word the AI never reads:
it was the constant 4 because the main loop's EDI is. It stays in the replay comparison
as a harmless measurement; the substitution build still passes the main loop's EDI to
the mode frame functions, which keeps that measurement at 0 differences.

The AI's nondeterminism therefore comes from outside the AI code: the port of the AI
(`src/game/ai.h`) found no uninitialised read in DeliveryAI, the kind race6 uses. Its
inputs are the physics state, the race time left (`game+0x1110`, counted down by the
frame ticks in `0x405bd0`), vehicle-type constants, line checks against static geometry
and `rand`. (DemoAI and ThunderRaceAI do read a few fields before writing them:
`+0xac..+0xb4` at `0x40c088`, `+0xb8` at `0x40b0c6`.)

That outside cause was found in 4.12: the AI got `rand` values meant for other callers
([below](#why-the-package-choice-did-not-replay-412-2026-12-02)).

## Reference recordings of the other towns (2026-12-02)

Delivery Express and Thunder Race in the four towns besides Country (race6 and
thunder1 are Country; Formula Express has only Downtown's stunt track, which formula1
covers). Scripts: `tools/xp/scripts/express-<town>.txt` and `thunder-<town>.txt`, recorded
with `refrec.bat`, replayed with `refrep.bat`, all with gtDirect3D from `ref.cfg`. The
setup's Cenário list starts at Country; Right gives Downtown, Chinatown, Docks, Up'n
DownTown, in both modes. The race time is set to 10:00 (Right ×3 on "Duração do Game" or
"Tempo"; in Thunder Race each bomb then lasts 3 minutes): in a race the keyboard polls,
which are the script's frames, run at about 11 a second on the VM against 36 in the menus,
and a first attempt at 3:00 nearly timed out before its way out. The drive (about 1,300
polls): reverse with the wheel turned (one spawn point faced a wall), throttle with turns,
reverse again, throttle with turns; then race2's way out. Each replay's town was checked
in our exe's log: rooms `Downtown`, `check1`..`check4`; `China`, `1_Torg`; `dock`,
`tunnel`; `a`..`dd` for Up'n DownTown (Country has `Suburb`).

**Recorded again on 2026-12-02** with the sound buffers' status and creation (4.12) and
`PXFRAMES=1`; the first set (made before 4.12, without them) is kept in
`captures/pxrec/v1/` and described after the table. Replayed by the original and by our
exe:

| Recording | Steps | Forces | `rand` | Original: AI blocks written back; statuses overridden; buffers | Our exe: AI blocks written back |
|---|---|---|---|---|---|
| `express-downtown` | 26,556 | 313,829 | 6,956 | 0; 54 of 9,436; 125 | 2,493 |
| `express-chinatown` | 28,818 | 350,873 | 6,869 | 0; 38 of 9,648; 124 | 2,716 |
| `express-docks` | 24,720 | 311,138 | 6,027 | 0; 44 of 9,647; 120 | 1,239 |
| `express-upndown` | 23,349 | 289,893 | 7,112 | 0; 45 of 9,475; 117 | 2,896 |
| `thunder-downtown` | 24,639 | 294,793 | 6,000 | 0; 47 of 9,766; 159 | 1,675 |
| `thunder-chinatown` | 24,801 | 290,725 | 6,177 | 0; 46 of 9,209; 160 | 1,852 |
| `thunder-docks` | 19,530 | 233,474 | 6,675 | 0; 31 of 8,976; 122 | 1,114 |
| `thunder-upndown` | 25,077 | 299,714 | 6,153 | 0; 27 of 8,424; 116 | 1,403 |
| `champ2` (below) | 5,862 | 72,782 | 1,437 | 0; 16 of 1,614; 85 | 0 |

**In all eighteen replays no step and no force differs, and the original repeats its
recordings completely**: no AI control block written back, every `rand` value and caller
and every clock caller as recorded, no buffer created otherwise, and its per-frame log
(`PXFRAMES`) the recording's line for line (`champ2`'s replay logs one frame more, after
the input ended). Our exe matches the physics but, silent, calls `rand` in frames where
the original skipped a call for a playing crash sound, so its AI still needs the
recorded controls (champ2's races, each won within seconds, needed none).

The first set (before 4.12), for the record:

| Recording | Steps | Forces | `rand` in the recording | Original: `rand` compared, AI control blocks written back | Our exe: `rand` compared, AI control blocks written back |
|---|---|---|---|---|---|
| `express-downtown` | 25,452 | 307,275 | 7,003 | 7,003; 2,520 | 7,003; 2,559 |
| `express-chinatown` | 32,289 | 391,645 | 7,107 | 7,083; 3,021 | 7,107; 3,012 |
| `express-docks` | 25,110 | 304,533 | 7,200 | 7,182; 1,822 | 7,200; 1,905 |
| `express-upndown` | 19,650 | 228,304 | 7,061 | 7,043; 1,232 | 7,061; 2,184 |
| `thunder-downtown` | 25,416 | 307,449 | 6,387 | 6,387; 0 | 6,387; 2 |
| `thunder-chinatown` | 27,516 | 328,792 | 6,195 | 6,195; 255 | 6,195; 1,812 |
| `thunder-docks` | 26,943 | 318,405 | 6,417 | 6,416; 0 | 6,417; 1,684 |
| `thunder-upndown` | 24,057 | 268,591 | 6,338 | 6,337; 116 | 6,338; 1,784 |

In those sixteen replays no step and no force differed either, and every `rand` value
compared matched (the comparison cannot see a value going to another consumer: item 7
above); the AI's controls had to be written back. Two things to note:

- **The original called `rand` fewer times replaying its own recording than it did
  while recording** in five of the eight (24, 18, 18, 1 and 1 fewer), each replay ending
  at the same step. Our exe reached the recorded number in all eight; "compared" stops
  there (calls beyond the recording go live), so it may call more often, and being
  silent it calls in every frame where the original skips a call for a playing crash
  sound. (Corrected 2026-12-02: this first read "uses exactly the recorded number".)
  The cause was found in 4.12: [below](#why-the-package-choice-did-not-replay-412-2026-12-02).
- The AI's path differs between the modes: `PathFinder: m_nPositions` is 115 in Thunder
  Race against 198 in Delivery Express for Downtown, 99/193 for Chinatown, 243/308 for
  Docks, 132/280 for Up'n DownTown (Country: 194 in Delivery Express). Each mode loads its
  own files of the town (`Towns/<town>/<town>-bomb.*` and `-express.*` on the disc);
  which of them holds the path was not checked.

**The championship** (`champ2.pxr`, `tools/xp/scripts/champ2.txt`: Delivery Express,
Campeonato, Novo, Iniciante, with `win` in each race), recorded with the original. Its two
races (Country, then Downtown with Diana and Biker) were won (Bonus Nivald 300, Novo
recorde; the trophy screen went by between screenshots), then "Quer registrar seus
pontos?" Sim, which opened
`www.gugugames.com` in Internet Explorer (the site is dead: "cannot display the
webpage"; the game was clicked back to the front), "Seguir para o próximo nível?"
Continuar; Intermediário's loading screen was closed by hand (Alt+F4). Both replays
(each opening IE too, handled the same way) apply the two recorded wins and pass the
same screens. Getting there took a correction of `win` itself (2026-12-02): the race's
places rank fuel efficiency, not the points `win` raised, and a `win` scripted in the
menus was kept for the next race's first frame, where every car ties at the best
efficiency and an AI car places first. Three recordings lost that way: the first of the
morning (`champ2-nowin.pxr`, before wins were recorded at all; its replays diverged from
step 4,174 on) and two of the afternoon (`champ2-lost.pxr`, `champ2-lost2.pxr`, whose
per-frame logs show the wins landing on the races' first frames), all kept on the VM
only. A morning recording that won (by chance: the standing car's odometer stayed 0)
replayed with no difference in both executables too; it is in `captures/pxrec/v1/`.

## Why the package choice did not replay (4.12, 2026-12-02)

**Cause: a crash sound's real playback time decides how many `rand` calls a frame
makes.** Found with the callers of `rand` and of the clock, which `pxrec` now records
(the return address; the replay of the original compares them and logs the first 30
that differ; `tools/pxr.py callers rand|qpc|tick` lists them per caller):

1. `c412.pxr` (the Chinatown script recorded again): the original's replay matched
   every caller up to call 401, then ran the package block (`0x406670` ×n in
   `0x406600`'s search for a free point, `0x4066c6`, `0x4066e8`, then `0x405d6b`, the
   next package's timer in `0x405bd0`) three calls earlier than the recording, before
   a frame's three crash-sound calls (`0x436823`, `0x435ee0` step 6) instead of after.
   93 of 6,934 callers differed; the replay made 6,934 calls against 6,947 recorded.
2. `c412b.pxr`, with the clock's callers recorded: **all 5,569 QPC callers matched**
   (5,565 of them the frame's tick, return address `0x41cec4`), so every frame's delta
   was the recorded one. The first caller to differ (call 2,090) was a crash-sound call
   where the recording had the package block.
3. The recording itself: of 5,565 frames, 1,995 have three crash-sound calls (one per
   car), 428 two, 129 one, 3,013 none (menus): a car skips its call while its crash
   sound is still playing.

The mechanism, in the original's code:

- The main loop runs, per iteration, the message pump, the tick (the clock, the 100 Hz
  physics steps, the mode's frame: `0x405bd0` with the package timer `+0x1140`), then the
  render (`0x414960`), whose step 4 calls every body's slot 4. The car's slot 4
  (`0x435ee0`, step 6) calls `rand()` for a crash sound's pitch **only when
  `0x408850` finds no buffer with the car's crash-sound id** (`+0x1114`) in the sound
  device's list.
- Every frame the sound device's update (`0x4088e0`, first part of `0x40a540`)
  **deletes each buffer that `IDirectSoundBuffer::GetStatus` no longer reports
  playing** (unless its flags `+0x58`/`+0x59` keep it). So a crash sound's buffer stays
  in the list for as many frames as its real playback lasts, which depends on the
  sound hardware's timing, not on anything recorded.
- A replay feeds the recorded `rand` values back in call order. One crash-sound call
  more or less in a frame hands every later value to another caller: the package timer
  (`0x405d6b`) gets another value, the next package comes a frame earlier or later, and
  its type, points and pickup and drop points (`0x406600`) change. The `rand` value
  comparison sees nothing, since `rand` itself still returns the recorded sequence.

**The fix** (`pxrec`, 2026-12-02): `IDirectSoundBuffer::GetStatus` is recorded and fed
back (the table at the top), so in a replay every buffer lives exactly as many frames as
in the recording; so is each buffer's creation (`CreateSoundBuffer`,
`DuplicateSoundBuffer`: record 20 `DSCREATE`, the HRESULT; where the recording failed,
the replay fails too). A replay logs the first ten statuses and creations that differ
from the real ones, with `PXFRAMES`' frame number. `c412c.pxr` (the Chinatown script, recorded with the statuses, before the creations were
recorded, and with `PXFRAMES=1`), replayed by the original:

| | Compared | Differ |
|---|---|---|
| physics steps | 32,415 | 0 |
| forces | 401,596 | 0 |
| **AI control blocks** | 32,415 | **0** (none written back; 1,461 to 3,021 before, for the same script) |
| `rand` values and their callers | 7,214 | 0 |
| clock callers | 5,569 | 0 |
| per-frame log (`rand` calls, frame delta, package timer, race clock) | 5,565 frames | 0 |

38 of the 8,899 `GetStatus` results fed back differed from the real playback in that
run: each of them would have moved a crash-sound `rand` call. With them replayed the
original repeats itself completely, **the AI's decisions included**, so this is also
the likely answer to 4.13 (the AI's nondeterminism); the AI read `rand` values meant for
other callers.

Thunder Race in Docks (`tools/xp/scripts/thunder-docks.txt`):

| Recording | Replay by the original | AI control blocks differing | `rand` callers differing | Per-frame log | Statuses overridden |
|---|---|---|---|---|---|
| `t412b.pxr` (statuses and creations recorded) | first | 0 of 18,303 | 0 of 6,494 | identical | 25 of 8,996 |
| `t412b.pxr` | second | 0 | 0 | identical | 29 |
| `t412.pxr` (statuses only: recorded before creations were) | first and second | 351 of 26,526, both times | 5 of 5,757, the same 5 | differs from frame 1,555 | 3,897 of 8,947 |

Steps, forces and clock callers matched in all of them; 125 buffers were created in
`t412b`'s recording and in both replays, none differently. `t412`'s statuses lose step
at frame 1,446: a looping buffer (status `0x15`) sits elsewhere in the sequence, so the
buffer list itself differed from the recording; from there the fed-back statuses go to
the wrong buffers. Its two replays agree with each other exactly, so the difference lies
between that recording and its replays. That a buffer's creation went otherwise while
recording is the likely reason (inferred: `t412` has no `DSCREATE` records to show it).

It happened once more with the creations recorded (2026-12-03): the host's side of a network
Thunder Race (`net5host.pxr`, milestone 7.2.4) replays with 850 AI control blocks written
back, the same way three times, while the same session recorded again (`net5b`) replays
exactly. `PXDSLOG=1` shows the replay duplicating two engine voices before the race's first
sound update where the recording had one; from there the list's order differs and the fed
statuses go to other buffers ([network-protocol.md](../game/network-protocol.md#thunder-race-and-formula-express-net5-net5b-net6-724-2026-12-03)).
What delayed that engine voice in the recording is not known.
And again in 7.3 (2026-12-04): the host's side of a Delivery Express session (`net9host.pxr`,
the original against our client) replays with 98 `rand` callers swapped (crash sound against
the package block) and 1,569 control blocks written back, the same way twice. There the
replay had one buffer fewer than the recording at the race's first sound update
([network-protocol.md](../game/network-protocol.md#the-port-against-the-original-net8-net9-73-2026-12-03)).
Statuses fed by list position are fragile when the list differs at all; feeding them per buffer
(by creation order) is a possible fix, *not yet decided*.

Older recordings have no `DSSTATUS` records: their replays go live for it (the log says
"recording ended for record type 19") and behave as before. Our exe makes no
DirectSound calls (it is silent until Milestone 5): its car calls `rand` in every frame,
so its replays of the original's recordings still hand values to other callers and
still need the AI's controls written back (c412c: 2,447 blocks). For our exe to replay
them exactly, its sound layer will have to take a crash sound's lifetime from the
recording the same way (Milestone 5). **Done for our standalone exe (5.3, 2026-12-02)**:
with real DirectSound and `pxrec` hooking its `DirectSoundCreate` (imported by name),
`race7.pxr` replays in it with no AI control block written back
([sound.md](../game/sound.md#4-the-port-52-2026-12-02)).

## The AI's decisions (4.13, 2026-12-02)

4.12's cause explains the AI's nondeterminism too: with the sound buffers' status
recorded, the AI's control blocks no longer differ in any replay of the original. The
check on race6's own script (`tools/xp/scripts/race2.txt`, recorded again as
`race7.pxr` with `PXFRAMES=1`; Country, three cars): `refrec.bat race7`, then
`refrep.bat race7` with `ORIGONLY=1`, and again with `REPGAME=all` as well:

| Replay | Steps | Forces | AI control blocks differing | `rand` values | Clock calls | Buffers created |
|---|---|---|---|---|---|---|
| the original | 16,848, 0 differ | 206,106, 0 differ | **0** | 5,632, callers all as recorded | 4,881, callers all as recorded | 95, as recorded |
| the original with all 442 of our functions substituted (`PXGAME=all`, `REPGAME=all` in `refrep.bat`) | 16,848, 0 differ | 206,106, 0 differ | **0** | 5,632 | 4,881 | 95, as recorded |
| the same, again (callers no longer compared) | 16,848, 0 differ | 206,106, 0 differ | **0** | 5,632 | 4,881 | 95, as recorded |

Before 4.12 the same script needed 1,503 control blocks written back (race6), and with
the port substituted the first one differed later (step 9,864 against the original's
6,268), which looked like a lead to the uninitialised reads the port zeroes. It was the
sound timing: those differences moved with each run. In the substituted replays the
callers of `rand` and of the clock are our functions in `pxgame.dll`, so `pxrec` does not
compare callers (or log `PXFRAMES`) when `PXGAME` is set, nor with our exe; the counts
match.

Our own `Pickup.exe` needed the AI's controls written back while it was silent (the
reference table above): it called `rand` in every frame where the original skips a call
for a playing crash sound. Since 5.3 (2026-12-02) it plays through DirectSound with our
port of the sound engine, `pxrec` feeds it the recorded buffer status as it does the
original, and `race7.pxr` replays in it with **no AI control block written back** and the
original's DirectSound calls ([sound.md](../game/sound.md#4-the-port-52-2026-12-02)). The native
game has no replays of recordings to feed (its physics is float and its runs follow the
real clock), so this ends with our exe (5.5;
[sound.md](../game/sound.md#5-the-native-backend-54-2026-12-02)).

## First result (2026-11-29)

`menu1.pxr`: menus → Um Jogador → Delivery Express → Corrida Express (Country, 3 min,
2 CPU opponents) → a race of about 20 s with the player's car standing → pause →
abort → back through the menus → Finalizar → Sair. 945 KB: 10,691 clock reads, 21,471
`GetDeviceData` results, 9,390 body steps (three cars × 3,130), one `time` and one
`srand`.

**The replay reproduced the whole session by itself**: it walked the same menus, ran
the race, and quit; **all 9,390 physics steps were bit-identical** to the recording
("replay: 9390 steps compared, 0 differ"). Once its input, clock and seed are fixed,
the original game is deterministic, physics included.

Notes from the session:

- Menu keys: arrows (`DIK_UP` 0xc8, `DIK_DOWN` 0xd0, `DIK_LEFT` 0xcb), Enter (0x1c), Esc
  (0x01). "Voltar" asks for confirmation (Sim / Não); the main menu does not wrap.
- The pause menu (Esc) has **Controles: "Mouse / Teclado"**, the control scheme.
- Driving keys (the input handler `0x41fa70`, DirectInput codes): Up or A throttle, Down
  or Z brake, Left / Right steer, Space horn, Shift rear-view mirror, C camera, P pause;
  mouse buttons throttle / brake and the mouse's x axis steering. VNC taps are too short
  to drive; the scripts hold the keys.
