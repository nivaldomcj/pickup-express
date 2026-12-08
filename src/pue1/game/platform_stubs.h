// The platform layer's game-facing functions for the native game (inventory
// step 11; docs/project/stack-research.md "Decisions for milestone 4": silent and
// single-player). Their callers name them as listed in
// src/game/pending/platform.def; the substitution build calls the original's
// (or our ported ones, when substituted), the native build platform_stubs.cpp's,
// which give the original's observable behaviour on a machine with no AVI
// decoder. Sound (milestone 5), the CD music (milestone 6) and the network
// (milestone 7) are ported instead (the rows pointing to their files):
//
// | Original | What | Native | Replaced by |
// |---|---|---|---|
// | 0x408620..0x40a6c0 | the sound engine | ported (src/game/sound.h, milestone 5): natively over DirectSound's emulation (5.4; off with PUX_SOUND=0) | |
// | 0x4244e0, 0x424670, 0x424790 | CD music: open, play a track, resume | ported (src/game/cdaudio.h, milestone 6): natively over MCI's emulation and the track files (6.6) | |
// | 0x43a150, 0x43a180 | an AVI object (0x1c) made / closed | ported without AVIFileInit / AVIFileExit (no handles to release) | a video decoder (not scheduled) |
// | 0x43a1d0 | open an AVI | the fields reset as the original, then false (AVIFileOpen fails) | a video decoder |
// | 0x43a2d0 | an AVI frame into a GtImage | false, +0x0c (ended) = 1, as the original without a stream | a video decoder |
// | 0x401000..0x405330, 0x41d9e0 | the network links and the game's network input | ported (src/game/net*.h, milestone 7.3): natively over BSD sockets and pthreads (sys_net.cpp, 7.5), IPX unavailable as on a PC without it; PUX_CONNECT (7.6), the simulated Internet (7.7), pux-relay (sys_relay.cpp, 7.8) | |
#pragma once

#include "game/core.h"

namespace pux::pue1::game {

#ifndef PUX_SUBST
// 0x408d30 (sound object, format, ...): cdecl, called by content.h and the
// menus (sound_load_0x408d30); sound.cpp's.
void* sound_load_0x408d30(void* snd, const char* fmt, const char* a, const char* b);
#endif

}  // namespace pux::pue1::game
