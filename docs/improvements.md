# Improvements and refactors after the port

Decided 2026-12-05: anything that would make the port behave differently from the original
game is listed here, not done in the port's milestones. They are for after the port, all
optional, and some may never be done. Until then the port is the original: the menus are
unchanged, and new abilities come only as environment variables (`PUX_CONNECT`,
`PUX_RELAY`, `PUX_WINDOWED` and the others in [game-port.md](game-port.md)).

| # | Improvement | What is there today |
|---|---|---|
| 11.1 | **More resolutions in Configurações**: let the player pick others than the original's (the display's modes, or common ones) | The original offers three: 320 x 240, 640 x 480 and 800 x 600. The table is at `0x43d8a8` in `Pickup.exe` (three `int` pairs), shown as `%dx%d` (`0x442fb0`) by the resolution item, `src/game/menu.cpp` case 35, its index 0-2 kept in the settings (`config_get_24_0x40f330`) |
| 11.2 | **Widescreen**: a wider view (the camera's field of view, the HUD and the menus laid out for 16:9 and wider) | The 4:3 picture is pillarboxed on a wide window or screen (`src/render/gtgl.cpp`, `SetupViewport`) |
| 11.3 | **A sharp picture in a larger window**: draw the 3D at the window's resolution, or scale the picture with another filter | Windowed, the 640 x 480 picture is scaled to 2x where it fits (`GTGL_SCALE`); the user found 2x aliased (2026-12-05: 4x in real pixels on a HiDPI screen) and plays at 1x (`PUX_WINDOWED=1 GTGL_SCALE=1 ./install.sh` on macOS) |

Other optional work that does not change the game's behaviour stays in the milestone it
belongs to: the CD music in the packages, maybe as OGG ([install.md](install.md)), and the
GCC build ([native-builds.md](native-builds.md)).
