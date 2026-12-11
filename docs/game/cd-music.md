# CD music in `Pickup.exe`

Static analysis (REA + Ghidra) of the PT-BR `Pickup.exe`, matched with the API
Monitor traces ([api-trace-menus.md](../original/api-trace-menus.md), [api-trace-race.md](../original/api-trace-race.md)).

## Device and volume — `FUN_00424fc0`

- `MCI_OPEN` with `lpstrDeviceType = "cdaudio"` and only `MCI_OPEN_TYPE`: the **default
  CD device, i.e. the first CD drive**. No drive letter is ever given — hence the
  VMware-drive problem in [vm-ground-truth.md](../dev/vm-ground-truth.md#cd-audio-game-music).
- `MCI_SET` time format **TMSF** (10).
- Volume: `mixerGetLineInfo(MIXERLINE_COMPONENTTYPE_SRC_COMPACTDISC)` +
  `mixerGetLineControls(MIXERCONTROL_CONTROLTYPE_VOLUME)` → the control ID is kept, and
  "Volume da Música" sets **Windows' CD Audio line volume** (confirmed).
- A flag at `+0x21` disables all CD audio (checked by every routine).

## Play a track — `FUN_00425150(track)`

`MCI_STOP` → `MCI_STATUS(MCI_STATUS_NUMBER_OF_TRACKS)` → `MCI_STATUS(MCI_STATUS_LENGTH, track)`
→ `MCI_PLAY(MCI_FROM | MCI_TO)` from `track:00:00:00` to `track:<length>`. The track
is remembered at `+0xc`.

## Looping

Every frame (`FUN_00414960`): `MCI_STATUS(MCI_STATUS_MODE)`; if the mode is
`MCI_MODE_STOP` (0x20D) and a track is set, play it again. This is the
one-`mciSendCommand`-per-frame seen in the traces. `FUN_00425270` is a second replay
path with `MCI_NOTIFY` to the game window.

## Which track

| When | Track | Source |
|---|---|---|
| Menus, and several state changes (`FUN_00412490` init, mode end screens `0x405bd0`/`0x406960`/`0x407610`, `0x417060`, `0x41d470`, `0x41e680`) | **2** | constant in code |
| In a town | **`town + 0x134`** | read from the town's `.tcfg` ([formats/tcfg.md](../formats/tcfg.md)) |

From the disc's `.tcfg` files: Country (Delivery) **3**, Downtown and UpnDownTown
(Delivery) **4**, Chinatown (Delivery) **5**, Docks (Delivery) **6**, every Thunder Race
variant and Formula Express (Downtown) **7**. Track 1 is the data track.

## For the port

Play the ripped tracks (from the user's disc) by the same table; loop on end; keep
a separate music volume instead of touching the OS mixer.

## The port's MCI and mixer layer (6.1, 2026-12-03)

Every MCI and mixer call of the port goes through `sys::` (`src/game/sys.h`):
`mci_send_command`, `mixer_get_details`, `mixer_set_details`, `mixer_get_line_info`,
`mixer_get_line_controls`. Callers: the frame's per-frame `MCI_STATUS` (render.cpp), the
pause and the music volume item (menu.cpp), `cd_stop` and the volume bar's value
(states.cpp), start-up and quit (startup.cpp), and 0x424fc0 once ported (6.2). Until 6.1
render, menu and states had their own wrappers, and natively they disagreed (the menu's
"no mixer" against start-up's mixer that remembers).

| Build | MCI | Mixer |
|---|---|---|
| substitution (`pxgame.dll`) | the exe's import slot, `mciSendCommandA` 0x43d424 | `mixerGetControlDetailsA` 0x43d428, `mixerGetLineControlsA` 0x43d42c, `mixerGetLineInfoA` 0x43d430, `mixerSetControlDetails` 0x43d434 |
| our standalone exe, native (until 6.4 / 6.6) | no CD device: every command fails (`MCIERR_INVALID_DEVICE_ID`), so the game's CD device (+0x08) is never open | no CD line (`MMSYSERR_NODRIVER` for the line lookups); the control's value is kept: the value last set is read back |

So natively the music volume item now changes a kept value, saved at quit as the
original does (`PickupExpress.cfg` +0x8c): three Lefts from 1.0 save 0.69998
(`_ftol(0.7 × 65535)` = 45874, / 65535). It is not heard until 6.6.

Checked: in the substitution build the calls are unchanged (the same imports, the same
arguments); `race7.pxr` replayed on XP with all 493 functions substituted (the menu
handler, the frame render with its per-frame `MCI_STATUS`, states and start-up among them)
is exact: 16,848 steps, 206,106 forces, 5,632 `rand` values, no AI control block differing.

## The three CD functions ported (6.2, 2026-12-03)

`src/game/cdaudio.h` ports 0x424fc0 (open), 0x425150 (play a track) and 0x425270
(resume) from the decompilation, every call through the layer above; `cdaudio.cpp` gives
the native names, `src/pxgame/subst/cdaudio.inc` the substitutes. What they do, exactly:

| Function | Calls, in order | Fields |
|---|---|---|
| 0x424fc0 open | (without CD audio, +0x21: nothing, true) a device left open: `MCI_STOP`, then `MCI_CLOSE` of all devices with `MCI_WAIT`; `MCI_OPEN` `MCI_OPEN_TYPE` "cdaudio"; `MCI_SET` time format TMSF (10) (failing: `MCI_CLOSE` of the device, false); `mixerGetLineInfoA(0, COMPONENTTYPE_SRC_COMPACTDISC 0x1005, flags 3)`; `mixerGetLineControlsA(0, the line, CONTROLTYPE_VOLUME 0x50030001, one, flags 2)` | +0x08 the device, +0x0c / +0x10 / +0x18 cleared, +0x1c the volume control; false at the first failing call (the device stays open after a mixer failure) |
| 0x425150 play (track) | `MCI_STOP`; `MCI_STATUS` number of tracks (3); `MCI_STATUS` length (1) of the track; `MCI_PLAY` `MCI_FROM` the track's start to its end | +0x0c cleared then the track, +0x18 cleared, +0x10 the disc's tracks; false when the device is not open or a call fails |
| 0x425270 resume | (only when paused, +0x18) `MCI_STATUS` length of the paused track (the low byte of +0x14); `MCI_PLAY` `MCI_NOTIFY` (to the window +0x2c) from the saved position +0x14 to the track's end | +0x18 cleared first; +0x0c the track when the play worked |

TMSF positions are packed `track | min << 8 | sec << 16 | frame << 24`. A track's length
comes back as MSF (`min | sec << 8 | frame << 16`), so the end of track `t` is
`(length & 0xffffff) << 8 | t`. The structures are filled only where the flags read them
(the original leaves the rest of its stack buffers as they are; ours are zero).
Natively and in our exe `MCI_OPEN` fails until 6.4 / 6.6, so the game behaves as
before: no device, no music.

Checked: `race7.pxr` replayed on XP (the disc image mounted at `D:`, 7 tracks) with all
496 functions substituted, these three included: exact (16,848 steps, 206,106 forces,
5,632 `rand` values, no AI control block differing). That their MCI calls are the
original's is 6.3's check.

## Calls logged and replayed (6.3, 2026-12-03)

`pxrec` hooks the original's WINMM import slots (`0x43d424`–`0x43d434`). Recording, it
keeps each MCI and mixer call's result and the value the game reads back (`MCI_STATUS`'s
`dwReturn`, the mixer control's value). Replaying, it makes the real call (the music still
plays) and hands the game the recorded result and value, so a track restarted when MCI
reports it stopped, the position the pause keeps and the volume bar follow the recording
rather than the real disc. With `PXDSLOG=1` every call is a line of `pxds.log`:
`<poll> mci <device> <message> <flags> <arguments> = <result>` and `<poll> mixer <call> …`.

`music1.pxr` (`tools/xp/scripts/music1.txt`):
1. Configurações → Volume da Música: Left, Left, Right.
2. Um Jogador → Delivery Express → Corrida Express, Enter on Carro: the CD paused for the
   car's `.avi`, none on the disc, so resumed by 0x425270.
3. race2's race, with its pause, abort and way out.

The original's calls, from its replay (5,747 per-frame `MCI_STATUS` mode polls and the
volume bar's per-frame reads left out):

| Poll | Calls |
|---|---|
| 0 | `OPEN` "cdaudio" → device 1; `SET` format 10 (TMSF); `GetLineInfo` (CD) → line 0x70000; `GetLineControls` (volume) → control 0x12; `SetControlDetails` 0xffff (the saved music volume 1.0); `STOP`; `STATUS` tracks → 7; `STATUS` length of track 2 → 0x0e0605 (05:06:14); `PLAY` from 2 to 0x0e060502 |
| 1021, 1081, 1141 | `SetControlDetails` 0xe665 (0.9), 0xcccb (0.8), 0xe664 (0.9 again: one less, from the float round trip through 0.8) |
| 2041 | `STATUS` position → 0x29350002 (track 2 at 0:53 + 41 frames); `STOP`; `STATUS` length of track 2; `PLAY` `MCI_NOTIFY` from 0x29350002 to the track's end |
| 2327 | the race: `STOP`; `STATUS` tracks, length of track 3 → 0x303b04; `PLAY` from 3 to 0x303b0403 (the town's track) |
| 4371 | the race aborted: track 2 again, as at start-up |
| 5873 | quit: `STOP`; `CLOSE` of all devices, `MCI_WAIT` |

Replayed on XP by the original alone and with all 496 functions substituted (the three CD
functions, the menu, the frame, states and start-up among them):

| | Original alone | All 496 substituted |
|---|---|---|
| steps, forces, AI control blocks | 15,744 / 195,499 / 15,744, none differ | the same, none differ |
| `rand` values | 5,770, none differ | 5,770, none differ |
| MCI / mixer results replayed | 5,767 / 704 | 5,767 / 704 |
| replies the real calls gave differently | 1: the pause's position (real 0x09350002, recorded 0x29350002) | 1: the same call (real 0x3f330002, at 0:51) |
| `pxds.log` (DirectSound, MCI and mixer calls) | 38,592 lines, 6,471 of them MCI and mixer | **identical** |

So the ported CD functions make the original's MCI and mixer calls, with the same
arguments, in the same order. The one reply that differed shows why the replies are
recorded: where the real disc is when the player pauses depends on real time.

## Our standalone exe on real MCI (6.4, 2026-12-03)

Our `Pickup.exe` imports winmm.dll's `mciSendCommandA` and the four mixer calls by name
(`src/pickup/defs/winmm.def`), and `sys::` calls them: the CD music as the original
plays it, from the disc in the first CD drive, with Windows' CD volume. `pxrec` hooks
those imports by name, so the recorded results reach our exe too. `music1.pxr` replayed
on XP by the original and by our exe (`refrep.bat`, `PXDSLOG=1`):

| | Original | Our exe |
|---|---|---|
| steps, forces, AI control blocks | 15,744 / 195,499, none differ | the same, none differ (no write-back) |
| `rand` values | 5,770, none differ | 5,770, none differ |
| MCI / mixer results replayed | 5,767 / 704 | 5,767 / 704 |
| `pxds.log` | 38,592 lines | **identical** |

The track files (6.5) and their emulation (6.6) become our exe's default in 6.7, with
real MCI behind an option.

## The emulation (6.6 natively, 6.7 in our Windows exe)

Since 6.7 the emulation is one core, `src/game/cd_emulation.cpp`, built for both the
native game and our Windows exe. The Windows build is freestanding (no C++ library), so
the core uses raw arrays, fixed paths, and a lock of each platform's own: `std::mutex`
natively, a `CRITICAL_SECTION` on Windows. Natively `src/game/sys_cd.cpp` binds it to
`sys::` and SDL's mix (below).

### Our Windows exe (6.7, 2026-12-03)

`src/pickup/cd.cpp` chooses at the first MCI or mixer call:

| | When | Output |
|---|---|---|
| the track files | the default when `PUX_MUSIC` (default `Music`, beside the game) holds track files; `PUX_CD=files` | the emulation, mixed into a `waveOut` stream of its own (4 buffers of 2,048 frames, a thread refilled on the buffer-done event, `MM_MCINOTIFY` posted from it); the game's DirectSound untouched, as the original's MCI left it |
| real MCI | the default without track files; `PUX_CD=real` | winmm.dll's MCI and mixer, as the original (6.4) |

`PUX_MUSIC_WAV=<path>` writes what goes to `waveOut` (16-bit, rounded as the native tap).
`refrep.bat` runs our exe with `PUX_CD=real`, so its replays still compare real MCI calls
with the original's (`pxrec` sees winmm's imports, not the emulation).

Checked on XP, `music1.pxr` replayed by our exe with `PUX_CD=files` and tracks 2 and 3
in `C:\PickupStandalone\Music` (the PT-BR files of 6.5):
- The replay is exact: 15,744 steps, 195,499 forces, 5,770 `rand` values, no AI
  write-back. No MCI or mixer results were replayed: our exe called no winmm MCI.
- The `waveOut` tap (166 s) traced block by block (2,048 frames) against the track files
  at each of the game's four volume values: **every block is the tracks' samples**,
  within one unit of rounding (434,970 samples one unit off: x87 against the float64
  model). The only events are the game's:

| Tap | Event | The original's calls (6.3) |
|---|---|---|
| 0.28 s | track 2 (its first 2,048 frames are digital silence) | start-up `PLAY` 2 |
| 27.21, 28.61, 29.95 s | gains 0.9, 0.8, 0.9 (0.89998 = `e664`, measured per second) | `SetControlDetails` `e665`, `cccb`, `e664` |
| 53.78 s | back 524 frames to the paused position's sector boundary | the pause's `STATUS` position, `STOP`, `PLAY` from it |
| 63.58 s | track 3 | the race's `PLAY` 3 |
| 126.32 s | track 2 | `PLAY` 2 after the abort |

Checked again with 10.8's exe (v0.6.0, the emulation rewritten to stream FLAC and Ogg and
to keep WAV whole, 2026-12-11): the same `music1.pxr` replay exact, and its tap (146.8 s)
traced the same way: all 3,150 non-silent blocks the tracks' samples within one unit, with
the same events in the same order and the same gains. The events come about 11% sooner
in the tap: the replayed game clock against `waveOut`'s real time, so the pause fell
elsewhere in the track and its rewind was 100 frames, again to a sector boundary
([10.8's checks](../project/roadmap/10.8-music-in-packages.md#1088-docs-and-the-tag-v060)).

And with `PUX_CD=real` (`refrep.bat`), the dispatch in `cd.cpp` keeps our exe on real MCI:
`music1.pxr` replayed by the original and by our exe again gives the same 38,592
`pxds.log` lines (`diff`: none) and exact replays, as in 6.4.

### The native game (6.6, 2026-12-03)

Natively, `src/game/sys_cd.cpp` emulates MCI's `cdaudio` device and the mixer's CD line
over the music folder's `TrackNN.wav` files (6.5), and adds the music to the sound mix
(`sys::sound_mix`, after the effects; `src/game/sys_sound.cpp`). `pux-game` plays it with
the sound (`PUX_SOUND`): `PUX_MUSIC=<folder>`, by default `<game folder>/Music`. Without
an audio output or a track file, `MCI_OPEN` fails as without a CD drive: no music,
the game as before (so hidden runs are unchanged).

**Listened to (2026-12-05):** in the user's first play of the Windows build (the Windows 11 laptop, the music made by `pux-install` from the `.cue`): the music and its balance
with the effects right ([sound.md](sound.md#5-the-native-backend-54-2026-12-02)).

| What | How (as XP's MCI answered on the VM, "Calls logged and replayed") |
|---|---|
| `MCI_OPEN` by type "cdaudio" | device 1 |
| `MCI_SET` time format | TMSF (10) only, the game's |
| `MCI_STATUS` number of tracks | the highest track file's number (7 with tracks 2–7; track 1 is the data track) |
| `MCI_STATUS` length of a track | its sectors (588 frames) as MSF; **the last track one sector short**, as XP's driver reports it (6.5); the data track: an error |
| `MCI_STATUS` position, mode | TMSF of the play position; playing 0x20e, stopped 0x20d |
| `MCI_PLAY` from / to | within one track (the game's), from a sector to a sector; `MCI_STOP` keeps the position |
| `MCI_NOTIFY` | `MM_MCINOTIFY` to the window when the play ends (successful), is stopped (aborted) or replaced (superseded), posted from the game's thread |
| the mixer | the CD line 0x70000 and its volume control 0x12 (XP's ids); the control's value (0–65535) is the music's **linear** gain (XP's curve not measured: 6.8). The value is kept for any control id, so a game whose CD did not open keeps its music volume setting |
| the samples | a WAV read whole when first used, a FLAC or Ogg track decoded as it plays (10.8.2, below); the last two tracks kept; mixed at 44,100 Hz (linear resampling for another output rate) |

**Checked** (2026-12-03, macOS):
- `pux-game-cd-check` (`tests/game_cd_check.cpp`): 32 checks on synthetic track files
  (no game data, no audio device), all passing. It covers the open (and its failure without
  a folder), TMSF, the number of tracks, the lengths with the short last track, the mix
  equal to the samples at gain 1 and at 0x8000 / 65535, the position, `MCI_STOP` and the
  resume from the saved position at its sector, the end of the last track one sector
  early, the three notifications, and the close.
- The game natively (`race2.txt`, `PUX_SOUND=1`, `SDL_AUDIO_DRIVER=dummy`,
  `PUX_SOUND_WAV`), each second of the output matched against the track files:
  - **track 2** in the menus, **track 3** in the race (the town's, as on XP), track 2 again
    after the abort
  - each continuous, advancing exactly one second per second
  - wherever no effect plays, **every frame of the second equals the track's sample**
    (seconds 3, 5, 24, 25, 27–29, …)
- The music volume (`menus1.txt` with three Lefts on Volume da Música): the music comes
  out at gain 1.00003, then 0.69998: 45,874 / 65,535 (0.69999) times the WAV tap's
  32,767 / 32,768.
- The restart at a track's end (5-second track files): track 2 starts at 0.44, 5.44 and
  10.47 s in the menus and at 26.50, 31.53, 36.53 and 41.56 s after the race, every 5.03 s:
  the game's per-frame `MCI_STATUS` sees it stopped and plays it again.
- Not measured then: the time to read a whole track (about 50 MB) when a play starts.
  Measured at 10.8.2 (below): 6-12 ms for a WAV from the disk cache.

## The CD volume curve (6.8, 2026-12-03): not measurable in the VM

The game's music volume is the CD line's mixer control (0–65,535). How XP turns that
value into loudness for digital CD audio is not documented, and the emulation (6.6, 6.7)
takes it as **linear amplitude** (value / 65,535). Other mappings are possible: a value
linear in decibels, as ReactOS's reimplementation of the mixer does (from memory, not
checked), would make 0.9 several dB quieter than linear's −0.9 dB.

`tools/xp/cdcurve` was written to measure it: per CD volume value it plays the same
stretch of track 2 through MCI and records the card's output. On the VM:
- `cdcurve list` shows the mixer (vm-ground-truth.md, "CD audio"): the CD line and its
  volume control are the game's (0x70000, 0x12), and the recording selector offers
  "Stereo Mix".
- With Stereo Mix selected, from the SSH session and from the desktop alike, the
  recordings at full and at zero CD volume have about the same level and correlate about
  0 with the track: VMware's emulated card does not loop its output back to the recording
  side. The selector was set back to Mic, the CD volume to its value before.

Decided 2026-12-03: the curve stays linear, as inferred. `cdcurve measure` would measure it
as is on an XP machine whose card records its own output, or with the VM's audio recorded
on the host.

## Track spans

MCI's track lengths on the XP VM ([vm-ground-truth.md](../dev/vm-ground-truth.md#cd-audio-game-music),
`mcicd.exe`) are the differences between the cue sheet's `INDEX 01` positions: track 2 runs
from 19:59:68 to track 3's 25:06:07, 05:06:14 (minutes, seconds, 1/75 s frames), as MCI
reports. `MCI_PLAY` from `track:00:00:00` to `track:<length>` therefore plays a track's
`INDEX 01` up to the next track's `INDEX 01`, the next track's pregap silence included.
Track files cut that way from the player's image play what the original plays.

## The track files: `tools/cdtracks.py` (6.5, 2026-12-03)

`python3 -I tools/cdtracks.py <image.cue | image.ccd> <out folder>` writes
`TrackNN.wav` for every audio track of the player's image (16-bit stereo 44,100 Hz, the
image's samples unchanged; standard library only, no ffmpeg), each spanning its
`INDEX 01` to the next track's (the last to the disc's end); `--check` only prints the
lengths. It reads cue sheets (one or several files, `BINARY` / `MOTOROLA` / `WAVE`, data
tracks of any sector size, `PREGAP` / `POSTGAP` silence) and CloneCD `.ccd` + `.img` (the
TOC's track starts and lead-out).

| Check | Result |
|---|---|
| lengths of the PT-BR BIN/CUE and of the Internet Archive CloneCD image (the VM's) vs MCI on the VM | tracks 1–6 equal; track 7 05:22:62 (24,212 sectors) in both images, **05:22:61 by MCI**: XP's CD driver reports the last track one frame short (cause not verified), so the original plays it to one frame before the disc's end. The files keep every sector; the emulation (6.6) reports MCI's length |
| PT-BR files vs the earlier ffmpeg rip (`tools/rip.py`, `audio/`) | identical samples, all six tracks |
| PT-BR vs Internet Archive image | the same music read **661 frames (15 ms) earlier** by the IA dump: aligned, 79,456,955 frames compared over the six tracks joined, none differ. A read offset between the two dumps; each file copies its own dump as a drive plays it |

Writing the six PT-BR tracks takes 0.3 s; they are 302 MB.

## Track file format (decided 2026-12-03)

The port plays **WAV** files (16-bit stereo 44,100 Hz, the CD's samples unchanged): 1:1
with the disc and the original. If another format is ever needed, its output is compared
with the WAV implementation.

Measured before deciding (PT-BR track 2, 306.2 s; the real encoders `flac` 1.5.0,
`oggenc` 1.4.3, `opusenc` 0.2 with libopus 1.5.2, in a Debian container; each file decoded
and compared sample by sample with the CD audio):

| Format | Size (track 2) | Identical to the CD | Signal-to-error | Energy above 16 / 19 kHz vs the CD |
|---|---|---|---|---|
| WAV | 54.0 MB | yes | — | unchanged |
| FLAC `-8` | 29.1 MB | yes (bit-exact) | — | unchanged |
| Vorbis q3 (105 kbps) | 4.0 MB | no | 20.8 dB | −2.6 / −6.6 dB |
| Vorbis q5 (148 kbps) | 5.7 MB | no | 22.9 dB | −0.1 / −1.7 dB |
| Vorbis q7 (213 kbps) | 8.1 MB | no | 27.3 dB | −0.5 / −1.5 dB |
| Opus 128 kbps | 5.1 MB | no | 22.8 dB | +0.3 / −0.9 dB |

The track has little energy at the top (−44 dB of the total above 16 kHz, −51 dB above
19 kHz). Signal-to-error does not measure audibility for perceptual codecs (they place
their error under louder sound); none of these was listened to. The six tracks as WAV
take about 300 MB (`audio/`).

### Ogg Vorbis too (10.7.5, 2026-12-10)

The web version keeps the music in the browser as Ogg Vorbis (quality 0.6, about
190 kbps: 44 MB for PT-BR's six tracks, against about 300 MB as WAV), so the game also
plays `Music/TrackNN.ogg` where there is no `TrackNN.wav`, natively too
(`src/game/cd_emulation.cpp`, stb_vorbis; 44.1 kHz stereo only). A track decodes to the
WAV's exact length (checked for PT-BR's six and PUE2's five, signal-to-error 21.1-27.5 dB;
not listened to). The encoder is libvorbis (`src/oggenc`, `pux-oggenc` with
`-DPUX_OGGENC=ON`); `pux-install --music-spans <copy>` lists where each track's samples are
in the image, for the page to read. The native install still writes WAVs. See
[web.md](../port/web.md#the-cd-music).

### FLAC, and the tracks decoded as they play (10.8, 2026-12-10)

`pux-install` writes the CD music as **`Music/TrackNN.flac`** by default (ROADMAP 10.8;
`--music=wav` gives the WAVs, `--music=none` none): lossless, so the game plays the disc's
samples exactly, at 59-62% of the WAVs' size. The game reads `TrackNN.wav`, else `.flac`
(dr_flac), else `.ogg` (stb_vorbis), natively and in the web build (where the page still
stores Ogg Vorbis, [web.md](../port/web.md#the-cd-music)); our Windows exe (6.7) plays WAVs
only.

**The encoder.** libFLAC 1.5.0 (`cmake/flac.cmake`), level 5, one track per thread, with
libFLAC's verify mode (each frame decoded again as it is made and compared with the
samples). Sizes, all exact (`pux-flac-check`: STREAMINFO's frame count and every sample
equal to the WAV's, and the frames after a seek to the middle):

| Image | Tracks | WAV | FLAC level 5 | level 8 | Encoding (the Mac, 6 threads) |
|---|---|---|---|---|---|
| PT-BR `.cue` | 2-7 | 317.8 MB | 196.9 MB (62%) | 195.0 MB | 0.8-0.9 s (level 8: 1.4 s) |
| PT-BR, the Internet Archive's CloneCD | 2-7 | 317.8 MB | 196.9 MB | 195.0 MB | 0.9 s |
| Swedish `.cue` (PUE1) | 2-7 | 316.1 MB | 196.9 MB | 195.0 MB | 0.9 s |
| PUE2 `.cue` (one `.bin` per track) | 2-6 | 260.9 MB | 156.6 MB (60%) | 155.2 MB | 0.7 s |

Level 8 saves 1% for 50% more time: level 5 kept (`--flac-level=0..8` to change it). The
whole install from the PT-BR `.cue` takes 1.3 s with FLAC, 0.6-0.9 s with WAV (the
Mac's SSD). A game folder with WAVs (an earlier install) as the copy gives the same
`.flac` files byte for byte; `--music=wav` and `--music=none` give the same folders as
v0.5.0's `pux-install` and `pux-install --no-music`. A track that cannot be read (a WAV cut
short, tried) fails the install and removes the half-made folder.

**The same bytes everywhere.** libFLAC is built in plain C (no SIMD, no assembly, no
threads of its own) and without fused multiply-adds, and still the Windows build encoded
2 of PT-BR's 6 tracks (04 and 05) into other bytes than macOS and Linux did (the samples
decoding equal). libFLAC chooses each frame's predictor with floating point, through
`log`, `exp` and `cosf` (its apodization windows, its estimates of a residual's bits), and
the C libraries' functions differ in their last bits (Windows': the UCRT's, a system DLL
that may change with Windows itself). So `cmake/flac.cmake` compiles `window.c`, `fixed.c`
and `lpc.c` from copies with those calls renamed to `src/flac/math.c`'s, made of `+`, `-`,
`*`, `/` and `frexp`/`ldexp` only: within 2 ulp of the C library's
(`pux-flac-math-check`). Since then the six tracks have the same SHA-256 on macOS (arm64),
Linux (arm64 and amd64, in Docker) and Windows x64 (the Windows 11 laptop), and
`pux-flac-math-check` prints the same hash of its results on all four.

**The game: lengths from the header, the samples as they play** (10.8.2). Before, MCI's
length query loaded the whole track it asked about (the game asks a track's length before
each play), and an Ogg track was decoded whole there, on the game's thread. Now a WAV is
still read whole, but a FLAC track's length comes from its STREAMINFO and an Ogg track's
from its last page (`stb_vorbis_stream_length_in_samples`), and their samples are decoded
by the mix (the audio thread) into a window of at least 16,384 frames, which moves on as
the play goes and seeks where a play starts (a resume from the pause's position). The
FLAC file stays open and is read as it plays (until MCI_CLOSE, the game's last call at
its exit, lets every track go: before 2026-12-11 the files stayed open to the end, and on
Windows `pux-game-cd-check` could not delete its folder); an Ogg file is held in memory (a few MB:
stb_vorbis reads from memory here). Measured with `PUX_CDLOG=1` (each MCI call on stderr
with its result and its time), hidden `express-end.txt` races of the three releases, three
at a time, on the Mac:

| The track's first length query (the menus' track, then the town's) | Before | After |
|---|---|---|
| WAV (read whole, from the disk cache) | 5.8-9.0 ms | 6.9-12.2 ms (the same code) |
| Ogg Vorbis q0.6 | **223-228 ms** (decoded whole: a pause of about 13 frames when a town's music starts) | 2.1-2.3 ms |
| FLAC | - | 0.35-0.73 ms |

Decoding is far quicker than playing: a whole 5-minute track takes 0.12 s as FLAC and
0.23 s as Ogg Vorbis (`pux-flac-check`, `pux-ogg-check` on the Mac), so a window costs the
mix a fraction of a millisecond.

**Checked** (2026-12-10, the Mac):
- `pux-game-cd-check` runs its 32 checks on WAV tracks, then on FLAC tracks (encoded by
  libFLAC in the check), all passing: the mix equal to the samples (in calls of 1,000 and
  70,000 frames: the window grows), the resume from a saved position (a seek), the short
  last track, the end of a play and its notification.
- `pux-ogg-check` on PT-BR's, the Swedish disc's and PUE2's 17 Ogg tracks: the length
  from the last page equal to the decoded length (and to the WAV's), and 4,096 frames
  after a seek to the middle equal to the whole decode's.
- Hidden races of each release (`express-end.txt`, 15 races: before with WAV and Ogg
  folders, after with WAV, FLAC and Ogg): the same MCI calls and results in every one
  (track count, each length, the plays, the stops, the close). The same on the Windows 11
  laptop (FLAC, WAV, Ogg), in Linux containers, from the macOS disk image natively and
  under Rosetta, and in headless Chrome (the stored `.ogg` and a FLAC folder). The Carro pause
  (`Corrida Express`, Enter on Carro: position, stop, length, a play with `MCI_NOTIFY`
  from the position) on full tracks and on 5-second tracks, each format: the same calls
  and results, the positions a few sectors apart from run to run (real time, as on XP),
  and on the 5-second tracks the restarts and the resumed play's
  `MCI_NOTIFY_SUCCESSFUL` in all three.
- Not listened to by the user yet with the FLAC tracks (10.8.2 asks for it).
