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
