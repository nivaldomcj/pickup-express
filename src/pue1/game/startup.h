// The game's start-up, window and shutdown, ported from the assembly
// (docs/game/pickup-exe.md, "Startup & window", "Startup path", "Main game
// object"): the Game constructor 0x411ec0 and destructor 0x412800, its init
// 0x412840 and shutdown 0x4134f0, the window-message handler 0x413fa0 with the
// typed passwords (docs/original/cheats.md) and the two text-entry helpers it calls
// (0x423ec0 the player's name, 0x423fe0 the chat line), the message
// pump 0x414630, the renderer dialog's procedure 0x42b950, the window
// procedure 0x42b9c0 and WinMain 0x42ba10. Windows calls go through sys::
// (sys.h, "startup & window"); callees not ported yet: pending/startup.def.
// Definitions in startup.cpp.
//
// The game's fields set here (the rest: docs/game/pickup-exe.md "Main game object"):
//   +0x00 vtable (0x43c8a4: the menu action 0x420010)  +0x04 the CcCallback
//   base (0x43c8a0: the loading progress 0x41fea0)  +0x08 MCI device  +0x0c
//   CD track  +0x18 (byte) CD playing  +0x1c mixer control  +0x20 (byte)
//   -cdrun  +0x21 -disablemusic  +0x22 -stdkeyboard  +0x23 1  +0x24 0
//   +0x25 active  +0x26 device ready  +0x28 instance  +0x2c window
//   +0x30 -driver  +0x34 -language (_strdup)  +0x38 (byte) fullscreen
//   +0x3c, +0x40 screen size (640 x 480)  +0x44, +0x48 as floats
//   +0x4c, +0x50 scales (1.0)  +0x60 help lines  +0x68 keyboard  +0x6c mouse
//   +0x70 joystick  +0x74 settings (settings.h)  +0x78..+0x90 input state
//   +0x94 active menu  +0x98..+0xcc menus  +0x2a8 (byte) the name entry starts
//   empty  +0x2a9..+0x2c8 the last 32 characters typed  +0x2c9 the password
//   message (64)  +0x108c the chat line (text entry)  +0x10b0 UdpHost
//   +0x10b4 UdpClient  +0x10b8 IpxHost?  +0x10bc IpxClient  +0x1108 (i64)
//   the message's countdown  +0x117c GtTextureGroup (Menu, ".")
//   +0x1180 a sound object  +0x1184..+0x1224 textures and images
//   +0x122c..+0x1254 the lists  +0x1274 per package type (4 bytes each)
//   +0x12ae (byte) aerial view (FILME)  +0x12c0 show points  +0x12c1 show AI
//   lines  +0x12c2 the bus (TURISMO)  +0x12c4 language table  +0x12dc local
//   player  +0x12e8 device  +0x12ec camera  +0x12f0 sound device
//   +0x161e (byte) init done  +0x1648..+0x1658 fonts (system8, fontdel,
//   minifont, font150, siffror)  +0x165c..+0x1690 sounds
// Globals: 0x442a54 the Game; 0x442654 the lines of Menu\Help.txt (char*[],
// 0-ended); 0x442654 the lines of UI string 0x75 (char*[256]).
#pragma once

#include "game/core.h"
#include "game/sys.h"  // PUX_STDCALL

namespace pux::pue1::game {

struct Game;

namespace startup {
constexpr unsigned kGameSize = 0x1688;  // PUE1 (0x42bb5c: push 0x1688; PT-BR 0x1698)
constexpr u32 kGlobalGame = 0x442a54, kHelpLines = 0x442654, kCreditLines = 0x442654;
}  // namespace startup

// 0x411ec0 (instance, window, command line): the fields' defaults, then the
// command line's "-name value" options: driver (+0x30), language (+0x34),
// fullscreen / windowed (+0x38), stdkeyboard (+0x22), cdrun (+0x20),
// disablemusic (+0x21).
Game* game_ctor_0x411ec0(Game* g, void* instance, void* wnd, const char* cmdline);
// 0x412800: the shutdown, then the -language and -driver strings freed.
void game_dtor_0x412800(Game* g);
// 0x412840: everything the game needs, in order (docs/game/pickup-exe.md "Startup
// path"); false when a part fails (the renderer, the keyboard, an empty
// content list).
bool game_init_0x412840(Game* g);
// 0x4134f0: the CD volume read back from the mixer and the MCI device closed,
// the settings saved (once init finished and with more than one character),
// everything freed, the renderer released.
void game_shutdown_0x4134f0(Game* g);
// 0x413fa0 (window, message, wparam, lparam): WM_ACTIVATE (the device and the
// input devices (de)activated, the keys cleared), WM_CHAR (the text entries,
// then the passwords), Alt+Enter (fullscreen toggled); any other message to
// the mouse, keyboard and joystick (slot 5).
void game_window_message_0x413fa0(Game* g, void* wnd, u32 msg, u32 wparam, u32 lparam);
// 0x414500 (game, format, ...): the game's log, which is the console's text
// (Ctrl+D shows it, render.cpp). The varargs are formatted by sys::log (into
// 0x100 bytes, as the original's vsprintf buffer; longer lines are cut
// here, they overran it there); this keeps the rest: the oldest of the 256
// lines (+0x708) freed, the others moved down one, and the new line at
// +0x30c, "%02d%:%02d:%02d:%02d %s" (0x441a08) with the game time +0x10e0 as
// hours % 24, minutes % 24 (sic: the original's modulus), seconds % 60 and
// hundredths, _strdup'ed. msvcrt prints the stray "%:" as ":" (seen on XP),
// so the line reads "00:00:33:23 text".
void game_log_line_0x414500(void* game, const char* text);
// 0x423ec0 (character): the local player's name typed (6 characters at most).
void game_name_entry_0x423ec0(Game* g, u32 ch);
// 0x423fe0 (character): the chat line typed (+0x108c, up to 150 pixels
// of font +0x164c).
void game_chat_entry_0x423fe0(Game* g, u32 ch);
// 0x414630: every waiting window message translated and dispatched; false
// once WM_QUIT was among them.
bool message_pump_0x414630();
// 0x42b950: the renderer dialog: its buttons post the choice as WM_QUIT's
// code (Cancel 0, Software 6, Direct3D 2, Direct3D2 3, 3DFX 1).
long PUX_STDCALL dialog_proc_0x42b950(void* wnd, u32 msg, u32 wparam, u32 lparam);
// 0x42b9c0: WM_CLOSE posts WM_QUIT (and returns 1); anything else to the game (0x413fa0)
// and DefWindowProcA.
long PUX_STDCALL window_proc_0x42b9c0(void* wnd, u32 msg, u32 wparam, u32 lparam);
// 0x42ba10: WinMain (stdcall): the renderer dialog unless the command line
// has -driver, the options for a CD drive and old Windows NT, the window
// class and window, the Game (new, 0x411ec0, init 0x412840), the main loop
// (pump 0x414630, tick 0x419630, render 0x4146a0), then the Game deleted and
// the window destroyed.
int PUX_STDCALL win_main_0x42ba10(void* instance, void* prev, const char* cmdline, int show);

#ifndef PUX_SUBST
// The native program's entry into the game: WinMain with an instance of its
// own. Pickup.exe's data must be loaded first (exe::load) and the renderer
// registered (pux::cc::native::add_device); the sys:: hooks (sys.h,
// "startup & window") connect the window and its events.
int game_main(const char* cmdline, int show);
#endif

}  // namespace pux::pue1::game
