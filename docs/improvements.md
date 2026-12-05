# Improvements and refactors after the port

Decided 2026-12-05: anything that would make the port behave differently from the original
game is listed here, not done in the port's milestones, and so is the optional work that
does not (11.4, 11.5), to keep every optional item together. They are for after the port,
all optional, and some may never be done. Until then the port is the original: the menus are
unchanged, and new abilities come only as environment variables (`PUX_CONNECT`,
`PUX_RELAY`, `PUX_WINDOWED` and the others in [game-port.md](game-port.md)).

| # | Improvement | What is there today |
|---|---|---|
| 11.1 | **More resolutions in Configurações**: let the player pick others than the original's (the display's modes, or common ones) | The original offers three: 320 x 240, 640 x 480 and 800 x 600. The table is at `0x43d8a8` in `Pickup.exe` (three `int` pairs), shown as `%dx%d` (`0x442fb0`) by the resolution item, `src/game/menu.cpp` case 35, its index 0-2 kept in the settings (`config_get_24_0x40f330`) |
| 11.2 | **Widescreen**: a wider view (the camera's field of view, the HUD and the menus laid out for 16:9 and wider) | The 4:3 picture is pillarboxed on a wide window or screen (`src/render/gtgl.cpp`, `SetupViewport`) |
| 11.3 | **A sharp picture in a larger window**: draw the 3D at the window's resolution, or scale the picture with another filter | Windowed, the 640 x 480 picture is scaled to 2x where it fits (`GTGL_SCALE`); the user found 2x aliased (2026-12-05: 4x in real pixels on a HiDPI screen) and plays at 1x (`PUX_WINDOWED=1 GTGL_SCALE=1 ./install.sh` on macOS) |
| 11.4 | **The CD music in the packages**, maybe as OGG at 256-320 kbps instead of WAV (the user, 2026-12-05: later, other priorities first) | The packages that carry the game (milestone 8.4) carry no music. The install scripts write the CD audio as `Music/Track02.wav` ... `Track07.wav`, about 300 MB, from an image with audio tracks ([install.md](install.md), [cd-music.md](cd-music.md)) |
| 11.5 | **A GCC build** | GCC 14 compiles the tree, but its `pux-game` crashes at start in the chunk reader (`CcChunkReadStream::ChunksLeft`, loading `bus.ccf`), with or without strict aliasing, lifetime DSE and null-pointer-check deletion; the Linux builds use clang ([install.md](install.md#checked-2026-12-04), [native-builds.md](native-builds.md)) |
| 11.6 | **Faithful ports of the other releases**: PUE1 (Swedish, 2000) and PUE2 (English/Swedish, 2001), each with its own program's behaviour (the user, 2026-12-05; was milestone 8.4) | The port's code already plays both discs' data, given the PT-BR program's data area, but their programs share only 9-23 % of the PT-BR code byte for byte: about 190-285 functions each to re-derive, and the port's `exe::` addresses per release ([variants.md](variants.md)). Playing their data on the PT-BR engine was the smaller option, declined |
| 11.7 | **A web build** (Emscripten), its network through the relay over WebSocket or WebRTC (the user, 2026-12-05: was milestone 8.3) | The engine's sources compile for wasm32 (`src/cc/portable-check.sh`); `pux-relay` is plain UDP, built to take a WebSocket front later ([relay.md](relay.md)) |
