# Cheat codes (PT-BR release)

All 9 "Senhas Secretas" are confirmed by the strings in the PT-BR `Pickup.exe` and by the game's
official site.

## How to enter

Type the word on the keyboard. `GUGUGAMES` is typed on the main screen. The
others work **while playing**, in any mode (Delivery Express / Thunder Race /
Formula Express). A confirmation message appears.

In the code (0x414090) every code is checked on every typed character (`WM_CHAR`), in
any screen, against the end of the last 32 characters, ignoring case; the message shows
for 3 s. Typing a code in a race also presses its keys: the P of `COPA` pauses the game
and the C of `CINEMA` changes the camera (0x41fa70). All nine, and the debug words
`showpoints` / `showlines`, were run in the native port (`tools/native/setup1.txt`,
`thunder1.txt`; [game-port.md](game-port.md)).

| # | Code | Effect | In-game message |
|---|---|---|---|
| 1 | `GUGUGAMES` | Unlocks Thunder Race and Formula Express | "Todas as modalidades de Games foram desbloqueadas!" |
| 2 | `CINEMA` | Unlocks the Chinatown town | "Chinatown está desbloqueada!" |
| 3 | `VIAGEM` | Unlocks the **Utility** car | "Utility está desbloqueado!" |
| 4 | `FUTEBOL` | Unlocks the **Sport** car | "Sport está desbloqueado!" |
| 5 | `FILME` | Toggles **aerial view** ("helicopter" camera); type again to turn off | "Visão Aerea desbloqueada!" |
| 6 | `INTERNET` | Unlocks the **Up'n Downtown** town | "Up'nDownTown está desbloqueada!" |
| 7 | `COPA` | Unlocks all championship levels (Intermediário, Profissional) | "Todos os níveis do Campeonato foram desbloqueados!" |
| 8 | `GAIVOTA` | Unlocks the Docks town | "Docks está desbloqueada!" |
| 9 | `TURISMO` | Unlocks the **"Super Ônibus PickUp Express"** (bus) | "Agora você vai pilotar um ônibus!" |

## In the executable

In `Pickup.exe` (PT-BR), the table sits near file offset `0x42a18`, with each
message stored just before its code word. `showpoints` and `showlines`, just before the
block, are the developers' debug words (below).

## Debug words, keys and the console

None of these was published; they are the developers' own. All were tried on the
original on Windows XP (gtModern, 2026-12-02) and behave as the port reads them
([pickup-exe.md](pickup-exe.md#input-events-and-keys)); our `Pickup.exe` does the same.

| Input | Where | Effect |
|---|---|---|
| `showpoints` (typed) | anywhere | "Points will be shown at next load" / "... hidden ...": the next town loaded shows grey pyramids at the marker points ([formats/markers.md](formats/markers.md)) |
| `showlines` (typed) | anywhere | "AI Lines are shown" / "... hidden": green lines and bands along each computer car's path |
| Ctrl+D | anywhere | the **console**: "Console Active" and the game's log, newest line at the bottom |
| Ctrl+D | title screen | also starts the attract demo at once; with Shift held, a demo that never ends |
| Ctrl+F | anywhere | the frame-rate graph: green bars and "FPS: 59.988" at the bottom left |
| Ctrl+B | in a race | boxes: every body's box in green (cars, packages, props), each car's mass block in blue, a line per wheel (red on the ground, blue in the air) and a red line per package |
| Ctrl+P | in a race | one line per player: "Player 0 - Id: 00000001, Name: Nivald - VehicleType: Family" |
| Ctrl+L | in a race | "Current Location - Pos: -76.613 1.167 -0.574, Room: …" for the followed car |
| Ctrl+S | in a race | one line per sound: "Vehicles\Cars\Company.wav (920/39940) Playing" (position / length, state) |
| Ctrl+I | in a race | one line per body: "Item fffffff6 - Pos: …" (the negative ids the game gives its own objects) |

Each key toggles. The texts are drawn in the small system font at the top left, on top
of each other and of the HUD, so one at a time is readable. Any key, Ctrl+F included,
ends the attract demo.

**The console** shows the game's log (`0x4147e0`), the last 256 lines, each stamped
with the game time as `hh:mm:ss:cc` (the minutes wrap at 24, a slip in the original):
the content found at start-up ("Added Package: …", "Added Town: Country(express)", the
vehicles and sponsors), "Sound - Using 3D", "PathFinder: m_nPositions: 194" when a town's
AI graph is built, "EVENT_PLAYER_RESTART", "Player = 1 - Nivald", "Creating Vehicle
Family, Success" for each car, and timing notes from the clock ("DeltaTime = 0,
DeltaCounter = …", whose number the original never passes: it prints stack leftovers;
"More then 1 second, overrun, compensating..."). There is no command line: the console only shows.

## Other versions

- Cheatbook lists `toyota` (unlock all cars and towns) for the international release.
  Not checked against the SV/PUE2 executables yet.
