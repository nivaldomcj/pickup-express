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
message stored just before its code word. `showpoints` appears just before the
block and is not one of the published passwords, so it may be a debug command.
Nearby debug strings ("Console Active", "FPS: %.3f", "Player %d - Id: …") suggest
a hidden developer console.

## Other versions

- Cheatbook lists `toyota` (unlock all cars and towns) for the international release.
  Not checked against the SV/PUE2 executables yet.
