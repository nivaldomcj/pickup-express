# Driving in our engine (`pux-drive`)

Milestone 3's goal: drive a car around a town in our engine. `src/drive/main.cpp`
(2026-11-29).

```sh
cmake --build build --target pux-drive
build/pux-drive <disc> [town, e.g. country, downtown-stunt] [vehicle folder/stem, default Cars/City]
```

| Key | Does (as the game's input handler `0x41fa70`) |
|---|---|
| Up or A | throttle |
| Down or Z | brake (reverses when stopped) |
| Left / Right | steering |
| Space | horn flag |
| keypad − / + | camera distance (the car's zoom inputs +0x11c / +0x120) |
| R | back to the start (our key) |
| Esc | quit |

How it is put together:

| Part | Source | Status |
|---|---|---|
| Town physics and collision | `src/cc`, loaded natively (`CcRoom::LoadScene`) | the original's code, ported; checked against the original ([cc-replacement.md](cc-replacement.md#64-bit-native-build-2026-11-29)) |
| The car | `src/vehicle`: built from the `.vcfg` and model (`build.h`), stepped by the ported vehicle code (`update.h`, `collide.h`, `wheels.h`) | ported from the assembly; replaying the original's `race6`, bit-identical to it for 27.7 s ([vehicle.md](../game/vehicle.md#checked-against-the-original-race6-replayed-in-our-engine-2026-11-29)) |
| The clock | `src/engine/scheduler.cpp`, fed by the performance counter | ported; 100 Hz fixed steps as the game |
| Spawn | the town's first `SPWN` marker; the game's restart (no contact for 5 s) and R go back to it | the game picks among the spawn points (`0x41d470`); not ported |
| Drawing | the viewer's renderer (`src/viewer/scene_gpu.cpp`) for the town and the car's model; the model is placed relative to its `root` node, the body's axes being R's rows | ours |
| Camera | a chase camera behind the car's forward axis | ours; the game's camera (`0x43a2b0`) is not ported |
| HUD | model, speed, gear, fuel in the game's font | ours |

Not there yet: other cars, packages and the game modes (milestone 4); the wheels'
visual spin and suspension; sounds; the game's own camera. `--shot <out.ppm> <seconds>`
drives a scripted run (throttle, then left) and writes a frame, for checking without a
person at the keyboard.
