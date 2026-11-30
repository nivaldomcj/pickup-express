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
// | 0x409350, 0x409390, 0x409440 | play a sample (one-shot; volume and pitch; at a position) | nothing (the original gets no buffer for a sample without a DirectSound buffer and returns 0) | milestone 5 |
// | 0x408880 | the sound device's next buffer (list +0x78) | ported (no buffers natively: none) | milestone 5 |
// | 0x408ae0 | a sound object's names and samples freed, itself unlinked | ported (DirectSound calls only on buffers, which never exist natively) | milestone 5 |
// | 0x408d80 | a sample's buffers, DirectSound buffer and name freed | ported (as above) | milestone 5 |
// | 0x408e40, 0x408e50 | a sample's name, its +0x1c | ported | milestone 5 |
// | 0x409880 | a sound buffer unlinked and its DirectSound buffers released | ported (as above) | milestone 5 |
// | 0x409f70, 0x409fc0, 0x409ff0 | a buffer playing, its play cursor, its sample | ported; without a DirectSound buffer false / 0 | milestone 5 |
// | 0x409320, 0x409710 | a sample played (its buffer's id); a sample's buffer by id | 0; ported (no buffers natively: null) | milestone 5 |
// | 0x4094c0, 0x409590 | a sample played at a position (with its levels): the buffer's id | 0 (no sample natively; one without a DirectSound buffer gets no buffer) | milestone 5 |
// | 0x409df0 | a buffer's volume | nothing (as the original without the buffer's DirectSound buffer) | milestone 5 |
// | 0x408850 | the device's buffer by id (list +0x78) | ported (no buffers natively: null) | milestone 5 |
// | 0x409d90, 0x409dc0, 0x409e50, 0x409e80, 0x409ec0, 0x409f20 | a buffer's looping, play / stop, levels, position, velocity, distances | nothing (the original does nothing without the buffer's DirectSound buffer +0x20) | milestone 5 |
// | 0x408c90 | load a sound into a sample (cdecl, vsprintf path) | sound_load_0x408c90: null (the original returns a sample with no DirectSound buffer, which every caller only plays or frees: no difference) | milestone 5 |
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
// menus (sound_load_0x408c90). Natively null: see above.
void* sound_load_0x408c90(void* snd, const char* fmt, const char* a, const char* b);
#endif

}  // namespace pux::game
