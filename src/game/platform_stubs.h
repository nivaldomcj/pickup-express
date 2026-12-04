// The platform layer's game-facing functions for the native game (inventory
// step 11; docs/stack-research.md "Decisions for milestone 4": silent and
// single-player). Their callers name them as listed in
// src/game/pending/platform.def; the substitution build calls the original's
// (or our ported ones, when substituted), the native build platform_stubs.cpp's,
// which give the original's observable behaviour on a machine with no AVI
// decoder and no network. Sound (milestone 5) and the CD music (milestone 6)
// are ported instead (the rows pointing to their files):
//
// | Original | What | Native | Replaced by |
// |---|---|---|---|
// | 0x408590..0x40a610 | the sound engine | ported (src/game/sound.h, milestone 5): natively DirectSoundCreate fails ("Sound - Off") until its emulation (5.4) | |
// | 0x424fc0, 0x425150, 0x425270 | CD music: open, play a track, resume | ported (src/game/cdaudio.h, milestone 6): natively MCI fails until its emulation (6.6) | |
// | 0x43b1c0, 0x43b1f0 | an AVI object (0x1c) made / closed | ported without AVIFileInit / AVIFileExit (no handles to release) | a video decoder (not scheduled) |
// | 0x43b240 | open an AVI | the fields reset as the original, then false (AVIFileOpen fails) | a video decoder |
// | 0x43b340 | an AVI frame into a GtImage | false, +0x0c (ended) = 1, as the original without a stream | a video decoder |
// | 0x401000..0x405280, 0x41e030 | the network links and the game's network input | ported (src/game/net*.h, milestone 7.3): natively WSAStartup fails (sys_net.cpp), as on a PC without TCP/IP, until 7.5 | |
#pragma once

#include "game/core.h"

namespace pux::game {

#ifndef PUX_SUBST
// 0x408c90 (sound object, format, ...): cdecl, called by content.h and the
// menus (sound_load_0x408c90); sound.cpp's.
void* sound_load_0x408c90(void* snd, const char* fmt, const char* a, const char* b);
#endif

}  // namespace pux::game
