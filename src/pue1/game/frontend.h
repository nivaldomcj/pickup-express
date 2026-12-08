// The frontend screens of Pickup.exe (docs/game/pickup-exe.md, "Frame rendering,
// HUD & frontend screens"), ported from the assembly: the state-1 render
// (0x416cc0), the state-2 screens (0x417960) and their drawing helpers
// (0x4272e0..0x428780). Definitions in frontend.cpp. Callees not ported yet:
// pending/menu.def.
//
// The game fields they use (the game object, 0x1688 bytes):
//   +0x25 (byte) the window is active   +0x27 (byte) set while the intro
//     video waits for its next frame
//   +0x54 (float) y of the header strip  +0x58 (float) the credits' scroll
//   +0x5c (float) the help text's scroll (15 per line)
//   +0x74 the settings (PickupExpress.cfg: 0x40ef50 locks, 0x40efc0 records)
//   +0x94 the menu shown  +0x98 the main menu
//   +0xd4..+0xe0 the menu's place (x, y, width, unused)
//   +0xe4..+0xf0 the panel (x, y, w, h) of the game-setup items (name,
//     character, vehicle, town, times, laps)
//   +0xf4..+0x100 the box of the town picture and time limit / laps
//   +0x104 + 0x30 i: player i's boxes: portrait (+0x0 x, y, w, h), name
//     (+0x10), character name (+0x20); each centred on its box's x
//   +0x10e0 (i64) the game time (10 us ticks)  +0x10f0 (float) seconds
//   +0x10f8 (i64) the connection's deadline  +0x1148 (i64) the results'
//     time  +0x116c the time-limit index (0x43c860: i64[5] ticks)
//   +0x1170 a number item's value  +0x1178 laps
//   +0x119c, +0x11a0, +0x11a4, +0x11ac, +0x11b0, +0x11b4, +0x11b8, +0x11bc
//     the backgrounds and the loading bar end (GtImage, WriteScreen)
//   +0x11c0, +0x11c4, +0x11c8 (locked), +0x11cc, +0x11d8 (credits grid),
//     +0x11dc (capacity), +0x11e0, +0x11fc / +0x1200 (handling bars), +0x1204
//     (no picture), +0x1208..+0x1224 the "new" marks (GtTextureReference)
//   +0x1184, +0x1188, +0x118c the header strip (256 + 256 + 128 x 215)
//   +0x1228 the championship's records name  +0x1230 the players
//   +0x1244 the characters (next +0x0, name +0xc, portrait +0x14)
//   +0x1254 the servers found  +0x1278, +0x127c, +0x1280, +0x1284 the
//     character / sponsor / vehicle / town panels' slide (x 300, 300, 2000,
//     300 pixels; the vehicle's and town's fade by it)
//   +0x128c the intro AVI (+0xc: at its end), +0x1290 its texture, +0x1294
//     its image, +0x1298 its sound, +0x12a0 (i64) its time (-1: start)
//   +0x12c4 the language  +0x12c8 the town  +0x12cc, +0x12d0, +0x12d4,
//     +0x12d8 the records screen's town, level, time-limit index, laps
//   +0x12dc the local player (its +0x20 loading percent; +0x3c character,
//     +0x40 vehicle type)  +0x12e4 the sponsor  +0x12e8 the device
//   +0x161f..+0x1622 (bytes) the "new" marks shown, +0x1628..+0x1640 (i64)
//     when each was set (shown for 5,000 ticks)
//   +0x1648, +0x164c, +0x1650, +0x1654 fonts (GtFont)
#pragma once

#include "game/menu.h"

namespace pux::pue1::game {

// 0x4272e0: the header strip: three textures side by side at y = +0x54
// (truncated), if all three are loaded.
template <class X>
void frontend_header_0x4272e0(Game* g);
// 0x427490: each player's box: its portrait centred (over a blend of the
// local player's or a computer driver's colour), a badge at the box's
// bottom right (+0x18: +0x11cc; else +0x1a: +0x11c0), its name and
// character name.
template <class X>
void frontend_players_0x427490(Game* g);
// 0x427800: "%s: %02d:%02d", the time limit (string 0x46, Thunder Race 0x47).
template <class X>
void frontend_time_limit_0x427800(Game* g);
// 0x427940: the local player's name being typed, with a blinking "_".
template <class X>
void frontend_name_entry_0x427940(Game* g);
// 0x427a90: the local player's character portrait (+0x3c, its +0x1c).
template <class X>
void frontend_character_panel_0x427a90(Game* g);
// 0x4273c0 (PUE1 only): the quit screen's backdrop, the screen filled in blue
// and the image +0x11b4 centred above the middle.
template <class X>
void frontend_backdrop_0x4273c0(Game* g);
// 0x427bd0: the vehicle: picture (faded by its slide, halved when locked
// or not loaded), logo, capacity icons, folder picture, the video text,
// four handling bars with their labels (0x3e..0x41), and the lock or
// "not available" (0x6e).
template <class X>
void frontend_vehicle_panel_0x427bd0(Game* g);
// 0x4283e0: the town: picture (grey when locked) or name, its logo, the lock.
template <class X>
void frontend_town_panel_0x4283e0(Game* g);
// 0x428780: the time limit "%02d:%02d", its colon blinking.
template <class X>
void frontend_times_0x428780(Game* g);
// 0x416cc0: state 1 (the main menus): the intro video while it plays, then
// the background, the sub-state's panels (1: the sponsor; 2: "searching"
// without servers; 3: game setup), the menu, the "new" marks, the header.
template <class X>
void frontend_render_state1_0x416cc0(Game* g);
// 0x417960: the screens of state 2 by sub-state +0x29c: 1, 3 loading bars;
// 2 the town picture; 4 connecting; 5, 6 results; 7 records; 8
// championship won; 9 credits; 10 help; 11-15 menus over a background.
template <class X>
void frontend_render_state2_0x417960(Game* g);

}  // namespace pux::pue1::game
