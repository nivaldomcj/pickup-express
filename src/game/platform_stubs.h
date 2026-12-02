// The platform layer's game-facing functions for the native game (inventory
// step 11; docs/stack-research.md "Decisions for milestone 4": silent and
// single-player). Their callers name them as listed in
// src/game/pending/platform.def; the substitution build calls the original's
// (never substituted), the native build platform_stubs.cpp's, which give the
// original's observable behaviour on a machine with no sound device, no CD
// audio, no AVI decoder and no network:
//
// | Original | What | Native | Replaced by |
// |---|---|---|---|
// | 0x408590..0x40a610 | the sound engine | ported (src/game/sound.h, milestone 5): natively DirectSoundCreate fails ("Sound - Off") until its emulation (5.4) | |
// | 0x424fc0 | the CD device and the mixer's CD line opened | with +0x21 nothing; else +0x08 and +0x1c cleared and the open fails | milestone 6 |
// | 0x425150, 0x425270 | play a CD track; resume it | nothing (the MCI CD device +0x08 is never open natively: the original then returns false, or true with +0x21 "no CD audio", and changes nothing) | milestone 6 |
// | 0x43b1c0, 0x43b1f0 | an AVI object (0x1c) made / closed | ported without AVIFileInit / AVIFileExit (no handles to release) | a video decoder (not scheduled) |
// | 0x43b240 | open an AVI | the fields reset as the original, then false (AVIFileOpen fails) | a video decoder |
// | 0x43b340 | an AVI frame into a GtImage | false, +0x0c (ended) = 1, as the original without a stream | a video decoder |
// | 0x41e030 | the network links' messages read | nothing (no link ever has a message) | milestone 7 |
// | 0x401000, 0x401030 | a message buffer cleared / its no-op destructor | ported | milestone 7 |
// | 0x401060 | the server info copied into a link | ported | milestone 7 |
// | 0x402f50 | the UDP host's socket opened (port) | nothing: WSAStartup fails (the original's false, no field changed) | milestone 7 |
#pragma once

#include "game/core.h"

namespace pux::game {

#ifndef PUX_SUBST
// 0x408c90 (sound object, format, ...): cdecl, called by content.h and the
// menus (sound_load_0x408c90); sound.cpp's.
void* sound_load_0x408c90(void* snd, const char* fmt, const char* a, const char* b);
#endif

}  // namespace pux::game
