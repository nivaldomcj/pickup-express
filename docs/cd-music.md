# CD music in `Pickup.exe`

Static analysis (REA + Ghidra) of the PT-BR `Pickup.exe`, matched with the API
Monitor traces ([api-trace-menus.md](api-trace-menus.md), [api-trace-race.md](api-trace-race.md)).

## Device and volume — `FUN_00424fc0`

- `MCI_OPEN` with `lpstrDeviceType = "cdaudio"` and only `MCI_OPEN_TYPE`: the **default
  CD device, i.e. the first CD drive**. No drive letter is ever given — hence the
  VMware-drive problem in [vm-ground-truth.md](vm-ground-truth.md#cd-audio-game-music).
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
| In a town | **`town + 0x134`** | read from the town's `.tcfg` ([formats/tcfg.md](formats/tcfg.md)) |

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

## Track spans

MCI's track lengths on the XP VM ([vm-ground-truth.md](vm-ground-truth.md#cd-audio-game-music),
`mcicd.exe`) are the differences between the cue sheet's `INDEX 01` positions: track 2 runs
from 19:59:68 to track 3's 25:06:07, 05:06:14 (minutes, seconds, 1/75 s frames), as MCI
reports. `MCI_PLAY` from `track:00:00:00` to `track:<length>` therefore plays a track's
`INDEX 01` up to the next track's `INDEX 01`, the next track's pregap silence included.
Track files cut that way from the player's image play what the original plays.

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
