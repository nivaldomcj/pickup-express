# 11 Improvements & refactors

Details of ROADMAP 11; the board with every step's status: [ROADMAP.md](../../../ROADMAP.md). Why each change, and its options: [improvements.md](../improvements.md).

Improvements & refactors (decided 2026-12-05): everything that makes the port behave differently from the original goes here, never into the milestones. All are optional, maybe never done; they ship from 1.0.0 (the optional work that keeps the game faithful moved to section 10 on 2026-12-06, the user). Until then the port stays the original (menus unchanged; new abilities only as environment variables). Versions (user 2026-12-06, docs/project/versioning.md): the first behaviour change ships as 1.0.0, and from there changes need not keep the original's behaviour, files or LAN play with it; 2.0.0 and later each break with the MAJOR before. The faithful port is tagged v0.1.0. 11.0, the code format and idiomatic C++ (was 10.12 and 10.13; moved by the user on 2026-12-11), has its own doc: [11.0-code-format-and-idiomatic-cpp.md](11.0-code-format-and-idiomatic-cpp.md)

## 11.1 More resolutions in Configurações

the original offers three, 320x240, 640x480 and 800x600 (the table at 0x43d8a8, `%dx%d` 0x442fb0; the resolution item is `menu.cpp` case 35, settings index 0-2 via config_get_24_0x40f330); let the player pick others (the display's modes, or common ones)

## 11.2 Widescreen

today the 4:3 picture is pillarboxed (gtgl's SetupViewport); a wider view (the camera's field of view, the HUD and menus laid out for 16:9 and wider); the menus widescreen-friendly (user 2026-12-06)

## 11.3 The window at 2x (1280 x 960) looks aliased

The window at 2x (1280 x 960) looks aliased (user 2026-12-05): the 640 x 480 picture scaled up (4x in pixels on a HiDPI display). Draw the 3D at the window's resolution (gtgl's hires path, `GTGL_HIRES`?) or change the scaling filter; until then the user's macOS app is windowed at 1x (`PUX_WINDOWED=1 GTGL_SCALE=1 ./install.sh`). (Was 8.11)

## 11.11 Mobile controls in the web version

Mobile controls in the web version (user 2026-12-06, 12.2; needs 10.7): on-screen touch controls (steering, throttle, brake, the menu keys), shown only when the page runs in a mobile browser (phone or tablet: a touch screen with no fine pointer, e.g. `matchMedia("(pointer: coarse)")`); desktop browsers keep the keyboard and gamepads, unchanged. → docs/project/improvements.md

## 11.12 The direction arrow by road

The direction arrow by road (user 2026-12-06): the green arrow above the car (Delivery Express) points in a straight line at the nearest target, so it can point through a wall or a building. Choose and point by the route instead (the AI's path finder over the town's AI graph, town +0x11c). Today: mode1_render_0x405e10 (src/game/render.h), straight-line distance, atan2(dx, dz). → docs/project/improvements.md

## 11.13 Developer controls hidden unless `developer` is typed

Developer controls hidden unless `developer` is typed (user 2026-12-06): the Ctrl keys (Ctrl+D console, Ctrl+F frame rate, Ctrl+B boxes, Ctrl+P players, Ctrl+L location, Ctrl+I items; Ctrl+D also starts the attract demo on the title screen) and the words `showpoints` / `showlines` do nothing until the player types `developer` (a message, as the cheats). Today all work for everyone (docs/original/cheats.md, input 0x41fa70, words 0x414090). → docs/project/improvements.md

## 11.14 Everything unlocked from the start

Everything unlocked from the start (user 2026-12-06; not decided: this, or keep the cheats as they are): every town, car, mode and championship level open; a cheat that unlocks something then says something like "Everything is already unlocked". Today the unlocks are settings entries ("Vehicle: Utility", "Town: …") written by config_unlockf, mostly by the nine cheats (docs/original/cheats.md). → docs/project/improvements.md

## 11.15 Dead links greyed out

Dead links greyed out (user 2026-12-06): the menu items that open web pages that no longer exist shown grey and not selectable. Today: the sponsors (Patrocinadores, URLs from Sponsors\*.spn, ShellExecute) and the championship result sent to gugugames.com.br (menu action 45, 0x42051b); list every such item first. → docs/project/improvements.md

## 11.16 A new relay with rooms

A new relay with rooms (user 2026-12-06): everyone on one virtual LAN; anyone (the user, friends, strangers) creates a room, everyone sees the rooms and joins any. Maybe in Go, or on Cloudflare (Workers take HTTP and WebSocket, not raw UDP: the native game would talk WebSocket too, which the web build needs anyway, 10.7). With it, the relay protocol's version checked on join (10.3: the frames' PXR1), a mismatch saying "update your game". Today: pux-relay (src/relay/main.cpp, C++, one UDP socket), a host registers a code and clients join by that code (PUX_RELAY_CODE); docs/port/relay.md. → docs/project/improvements.md

## 11.18 Ping and frame rate as a setting

Ping and frame rate as a setting (user 2026-12-06): shown on screen when the player turns it on, without the developer controls (11.13). Today the frame rate is the Ctrl+F graph; no ping is shown (the links measure it: docs/game/network-protocol.md). → docs/project/improvements.md

## 11.19 The game's language as a setting

The game's language as a setting (user 2026-12-06): English as the fallback; the game starts in the language chosen, also asked as the first step of the player selection and saved. Today the game reads the disc's .lang (PT-BR: portuguese.lang only). Any other language is our own translation file (the game's text is never public; docs/project/distribution.md). → docs/project/improvements.md

## 11.20 Settings that persist

Settings that persist (user 2026-12-06). Today the original saves PickupExpress.cfg (config_save_0x40eae0: at exit and from the menus); first find which settings are lost between runs; the port's own options (PUX_WINDOWED, GTGL_SCALE, PUX_RELAY…) are environment variables, never saved. A changed file gets a new magic after the original's PCF3, an older file converted (10.3, docs/project/versioning.md). → docs/project/improvements.md

## 11.21 Fullscreen / windowed as a setting

Fullscreen / windowed as a setting (user 2026-12-06; native only, not the web build). Today: Alt+Enter toggles (0x414090) and PUX_WINDOWED / GTGL_SCALE choose at start. → docs/project/improvements.md

## 11.23 A score server

A score server (user 2026-12-06): with the player's consent, the game sends the name and the score by itself (in 2003 the player sent the championship result by hand: an obfuscated URL to gugugames.com.br, 0x42051b); no accounts; maybe the country from the IP (and nothing else kept); maybe an ID made at install or on the first visit to the web page. To keep simple; to think through (privacy, cheating). → docs/project/improvements.md

## 11.24 Names longer than 6 letters

Names longer than 6 letters (user 2026-12-06: "Nivald"). Today the name entry stops at 6 (game_name_entry_0x424840, src/game/startup.cpp). Check the fields the name is copied into (settings, network messages: the original on a LAN expects them; the result's 16 bytes) before raising it. → docs/project/improvements.md

## 11.25 Controllers and W/A/S/D

Controllers and W/A/S/D (user 2026-12-06): gamepads and joysticks for driving and the menus (sticks, triggers for throttle and brake, buttons for menu choices), and W/A/S/D as well as the arrows. Today: SDL gamepads feed the original's DirectInput joystick (src/game_main/main.cpp, sys::input_joystick_*): six axes, steering only with the setting "the joystick steers" (menu item 36), the original's handling (0x41fa70); not tried with a real controller. Keys: Up or A throttle, Down or Z brake, Left/Right steer (docs/port/drive.md), so A has to move, and letters typed in a race also press keys (docs/original/cheats.md). → docs/project/improvements.md

## 11.27 Anti-aliasing

Anti-aliasing (user 2026-12-06): smooth the polygons' edges, as a setting (off, 2x, 4x…). MSAA (a multisampled framebuffer, which WebGL2 also has for the web build) or a post-process pass (FXAA/SMAA); most useful with 11.3 (the 3D drawn at the window's resolution). Today: none; gtgl draws at the game's resolution and scales it up (src/render/gtgl.cpp, SetupViewport; GTGL_HIRES draws at the window's), and gtModern neither. The original's gtDirect3D8 asks for D3DRS_ANTIALIAS = SORTINDEPENDENT, which most drivers ignore (docs/engine/renderer-plugin.md). → docs/project/improvements.md

## 11.28 Remappable keys and controller buttons

Remappable keys and controller buttons (user 2026-12-06, from Claude's suggestions): the player chooses every control, for any keyboard layout or controller (covers 11.25's W/A/S/D for everyone). Today: The keys are fixed: Up or A throttle, Down or Z brake, Left / Right steer, Space horn (docs/port/drive.md, handler `0x41fa70`); the original's only choice is mouse and keyboard or "the joystick steers" (menu item 36). → docs/project/improvements.md

## 11.29 Cheat words that don't press keys

Cheat words that don't press keys (user 2026-12-06, from Claude's suggestions): typing a word in a race no longer acts on its letters: either a small box to type a code in, or letters ignored while they spell the start of a word (with 11.13). Today: Every typed character is checked against the words (`0x414090`) and also handled as a key: `COPA`'s P pauses the race, `CINEMA`'s C changes the camera (docs/original/cheats.md). → docs/project/improvements.md

## 11.30 A "reset car" key

A "reset car" key (user 2026-12-06, from Claude's suggestions): puts a stuck car back on the road at once, maybe with a small time penalty. Today: The game restarts a car only after 5 s with no contact (`0x42c470`, docs/game/vehicle.md); `pux-drive`'s R key (ours) shows how it feels. → docs/project/improvements.md

## 11.31 Screenshots on every platform

Screenshots on every platform (user 2026-12-06, from Claude's suggestions): PNG files in the system's pictures folder, from a key every keyboard has (Macs have no Print Screen). Today: Print Screen saves `ScreenShots\image%03d.tga` in the game's folder (`0x41f536`, docs/game/pickup-exe.md); not with `-cdrun`. → docs/project/improvements.md

## 11.32 Pause when the window loses focus

Pause when the window loses focus (user 2026-12-06, from Claude's suggestions): a race pauses on Alt+Tab or another window, single player only. Today: To check first: on losing the focus the game releases its input devices (`WM_ACTIVATE`, `0x414090`) and the port gives the pointer back (docs/port/game-port.md); whether the race keeps running is not known. → docs/project/improvements.md

## 11.33 A Video settings page

A Video settings page (user 2026-12-06, from Claude's suggestions): every display option in the menus: resolution (11.1), scale and sharp picture (11.3), filter, vsync, frame cap, fullscreen (11.21), anti-aliasing (11.27), field of view (11.2). Today: Environment variables only: `GTGL_SCALE`, `GTGL_HIRES`, `GTGL_FILTER`, `GTGL_VSYNC`, `GTGL_FPS`, `PUX_WINDOWED` (`src/render/gtgl.cpp`, docs/port/game-port.md). → docs/project/improvements.md

## 11.34 Smooth motion on fast screens

Smooth motion on fast screens (user 2026-12-06, from Claude's suggestions): on 120, 144 or 165 Hz screens, draw the cars between two physics steps (interpolation) instead of at the last one. Today: The physics runs at a fixed 100 Hz (docs/engine/engine-timing.md); drawn faster than that, positions repeat and motion judders (inferred, to measure first, e.g. on the Windows 11 laptop's 165 Hz screen). → docs/project/improvements.md

## 11.35 Anisotropic filtering

Anisotropic filtering (user 2026-12-06, from Claude's suggestions): sharper textures on surfaces seen at a low angle (the road ahead). Today: Trilinear filtering (`GL_LINEAR_MIPMAP_LINEAR` in `src/render/gtgl.cpp`, as the original's D3D8 stage 0, docs/engine/renderer-plugin.md); anisotropic filtering is one more texture parameter on today's GPUs. → docs/project/improvements.md

## 11.36 HUD and menu scaling

HUD and menu scaling (user 2026-12-06, from Claude's suggestions): a size setting for the HUD, the mini-map and the menus once the picture is wider or sharper (11.2, 11.3). Today: Drawn at 640 x 480 sizes and scaled with the whole picture; drawn at the window's resolution they would become small. → docs/project/improvements.md

## 11.37 Replays and a ghost car

Replays and a ghost car (user 2026-12-06, from Claude's suggestions): watch the last race again; a ghost of the best lap in Formula Express. Today: `pxrec` records sessions and the native game replays them exactly (docs/dev/replay.md); the game keeps the best lap (player +0x64, docs/game/pickup-exe.md). → docs/project/improvements.md

## 11.38 Local records

Local records (user 2026-12-06, from Claude's suggestions): the best score and time per town, car and mode, kept on the computer; later sent to the score server (11.23). Today: None kept: only the championship's progress is saved (docs/game/pickup-exe.md, the settings' +0x18). → docs/project/improvements.md

## 11.39 Any town in any mode

Any town in any mode (user 2026-12-06, from Claude's suggestions): a setting that allows every town in every game mode. Today: Each town's `.tcfg` lists the modes it allows; Formula Express is Downtown only (docs/formats/tcfg.md); fans copied `downtown-express.ccf` over `downtown-bomb.ccf` for Thunder Race in the whole city. → docs/project/improvements.md

## 11.40 Add-ons from a folder

Add-ons from a folder (user 2026-12-06, from Claude's suggestions): cars, towns and packages added from a separate folder, without touching the game's files: the 2000 extras (Celica, Landcruiser, Up'nDowntown) and fan cars. Today: The game finds its content by scanning its folders (`Towns\*\*.tcfg`, `Vehicles`, `Packages\*`, docs/original/disc-inventory.md); fans modded by replacing files. → docs/project/improvements.md

## 11.41 More forgiving network timeouts

More forgiving network timeouts (user 2026-12-06, from Claude's suggestions): for the Internet: longer silence before a player is dropped, and no timeout from one lost ping. Today: The original drops a silent peer after 10 s; one lost ping in a lobby leaves 10 s of silence and can time a player out (docs/game/network-protocol.md); with the new relay (11.16). → docs/project/improvements.md

## 11.42 Join a race in progress, or watch it

Join a race in progress, or watch it (user 2026-12-06, from Claude's suggestions): a late player watches the race and joins the next one, or joins at once. Today: Players join only in the lobby (docs/game/network-protocol.md). → docs/project/improvements.md

## 11.43 An update check

An update check (user 2026-12-06, from Claude's suggestions): opt-in: compare the build with the latest release and say so on the main menu (needs 10.3). Today: None. → docs/project/improvements.md

## 11.44 A free drive mode

A free drive mode (user 2026-12-06, from Claude's suggestions): drive around a town with no timer, rivals or packages, to learn the streets. Today: Not in the game; `pux-drive` (ours, a dev tool) does it outside the game's menus (docs/port/drive.md). → docs/project/improvements.md

## 11.45 AI difficulty

AI difficulty (user 2026-12-06, from Claude's suggestions): easy, normal and hard computer drivers, for new and expert players. Today: The drivers' speed comes from fixed constants of their speed controller (`0x43d6a0`, `0x43d698`, docs/port/game-port.md) and the AI code (`0x40a610`-`0x40e3e0`, docs/game/pickup-exe.md). → docs/project/improvements.md

## 11.46 Camera settings

Camera settings (user 2026-12-06, from Claude's suggestions): the zoom kept between races, a field-of-view setting, the aerial view as a camera to pick. Today: The C key changes the camera, keypad − / + zoom (game +0x12b0, `src/game/camera.h`), the aerial view only through the `FILME` cheat (docs/original/cheats.md); whether the zoom survives a race is to be checked. → docs/project/improvements.md

## 11.47 A controls screen

A controls screen (user 2026-12-06, from Claude's suggestions): a menu page (and a key in the race) showing the current controls; needed once keys can be remapped (11.28). Today: The controls are only in the game's help text (`Menu\Help.txt`) and our docs (docs/port/drive.md). → docs/project/improvements.md

## 11.48 A photo mode

A photo mode (user 2026-12-06, from Claude's suggestions): pause and fly a free camera to take screenshots (with 11.31). Today: Not in the game; the town viewer has a free camera (`src/viewer`, docs/port/viewer.md). → docs/project/improvements.md

## 11.49 Colour-blind-friendly colours

Colour-blind-friendly colours (user 2026-12-06, from Claude's suggestions): an alternative palette, or shapes, where colour carries meaning. Today: The direction arrow is green, and the mini-map tells packages, drop points and cars apart by their pictures and colours (`0x42e5f0`, `src/game/hud.h`); which pairs are hard to tell apart is to be checked. → docs/project/improvements.md

## 11.50 Lap and split times

Lap and split times (user 2026-12-06, from Claude's suggestions): in Formula Express, the current lap against the best, with the difference. Today: The game keeps the lap time (player +0x60) and the best lap (+0x64) (docs/game/pickup-exe.md, `src/game/render.h`). → docs/project/improvements.md

## 11.51 Steam Deck-friendly defaults

Steam Deck-friendly defaults (user 2026-12-06, from Claude's suggestions): controllers (11.25) and 16:10 at 1280 x 800 (11.2) as the defaults on a Steam Deck; mostly testing once those two are done. Today: The Linux x86_64 build and packages exist (docs/port/install.md); not tried on a Deck. → docs/project/improvements.md

## 11.52 Rich presence

Rich presence (user 2026-12-06, from Claude's suggestions): "Playing Delivery Express in Docks" on Discord, and an invite to the relay room (11.16); niche. Today: None. → docs/project/improvements.md

## 11.53 Controller rumble

Controller rumble (user 2026-12-06, from Claude's suggestions): the original's force feedback on any gamepad that can rumble (with 11.25). Today: The original drives a racing wheel's force feedback from the car's side and forward speeds (`0x4110d0`, docs/game/pickup-exe.md); natively nothing (`E_NOTIMPL`, `src/game/sys.cpp`); SDL can rumble gamepads. → docs/project/improvements.md

## 11.54 Join by address in the menus

Join by address in the menus (user 2026-12-06, from Claude's suggestions): a field for a friend's address (LAN, Tailscale, a VPN), beside the relay's rooms (11.16). Today: Only the environment variable `PUX_CONNECT` (docs/port/game-port.md); the menus list the servers found by the LAN broadcast. → docs/project/improvements.md

## 11.55 Moderation for public rooms

Moderation for public rooms (user 2026-12-06, from Claude's suggestions): once strangers can make and join rooms (11.16): the room's host can kick a player; names filtered; a way to report abuse. Today: Rooms don't exist yet: the relay joins by code only (docs/port/relay.md). → docs/project/improvements.md

## 11.56 Chat safe with strangers

Chat safe with strangers (user 2026-12-06): **not decided**: a profanity filter on the chat, or only predefined messages (no free text). Covers the lobby chat and 11.57's quick messages. Today: Free text in the lobby: the chat line (game +0x108c, entry `0x424940`), sent as message 2 (0x54 bytes) to the host, which relays it to everyone (docs/game/network-protocol.md). → docs/project/improvements.md

## 11.57 In-race quick messages

In-race quick messages (user 2026-12-06, from Claude's suggestions): short preset messages during a race ("GG", "wait"). Today: Chat only in the lobby (`0x424940`). → docs/project/improvements.md

## 11.58 A full-screen map

A full-screen map (user 2026-12-06, from Claude's suggestions): a key that shows the whole town's map, with packages, drop points and cars; in Delivery Express kept to the mini-map's rule (the Aftonbladet package) or not. Today: Only the corner mini-map (`0x42e5f0`, `src/game/hud.h`), in Delivery Express only after the Aftonbladet package is picked up (docs/game/pickup-exe.md). → docs/project/improvements.md

## 11.59 Driving assists

Driving assists (user 2026-12-06, from Claude's suggestions): automatic throttle, steering help, for children or new players. Today: None; the controls are the original's (docs/port/drive.md). → docs/project/improvements.md

## 11.60 Evening versions of the towns

Evening versions of the towns (user 2026-12-06, from Claude's suggestions): a time-of-day option, if the evening material is usable. Today: Most towns have a `bak_evening.gti` on the PT-BR and PUE2 discs (PT-BR: Country, Docks, Downtown, UpnDownTown), and their `.ccm` / `backdrop.ccf` files name it (docs/formats/gti.md notes Docks' copy has a stale checksum); whether the game ever shows a town in the evening is not known: to check before building on it. → docs/project/improvements.md

## 11.61 Revisit and improve the computer drivers

Revisit and improve the computer drivers (user 2026-12-08): first, bots that stay stuck pushing into a wall (a stuck check: little progress in some seconds, then a new target, backing away or a restart); then a wider review of the AI's driving (with 11.45's difficulty). Today: The original's only recovery is the wall-hit slot `0x40ab20` (nearly stopped and hit at the nose or tail: back away 1 s, brake 0.8 s, drive again); the node it heads for is the nearest to its ahead point with no line test (`0x40e360`), so a node behind a wall keeps it there; side scrapes never trigger it; no progress timer outside DemoAI; the game's restart needs 5 s with no contact or 3 s upside down (docs/game/pickup-exe.md, "The AI drivers' behaviour"; read from the code, to confirm on the XP VM). → docs/project/improvements.md
