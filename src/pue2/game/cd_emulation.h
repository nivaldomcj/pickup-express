// The CD music's emulation (milestone 6; docs/game/cd-music.md "The emulation"):
// MCI's "cdaudio" device and the mixer's CD line over the music folder's
// track files (TrackNN.wav from tools/cdtracks.py), for the native game
// (src/game/sys_cd.cpp: SDL's mix) and our Windows exe (src/pickup/cd.cpp:
// waveOut). The calls come on the game's thread, mix on the audio thread.
#pragma once

#include "game/core.h"
#include "game/sys.h"

namespace pux::pue2::game::cdemu {

void set_folder(const char* path);  // the folder of TrackNN.wav or .ogg ("": none)
// Tracks that are not in the folder: n's whole file (a WAV or an Ogg Vorbis file),
// malloc'd, into *data and *size; with data null only whether it has track n. The
// web page's, which plays the dropped image's tracks (src/web/music.cpp).
using TrackReader = bool (*)(u32 n, u8** data, u32* size);
void set_reader(TrackReader r);
void set_output(int rate);          // the output's rate (0: none, no CD device)
bool has_tracks();                  // the folder holds at least one track file
u32 mci(u32 id, u32 msg, u32 flags, void* params);  // mciSendCommandA
u32 line_info(void* line, u32 flags);               // mixerGetLineInfoA
u32 line_controls(void* controls, u32 flags);       // mixerGetLineControlsA
u32 set_details(sys::MixerDetails* d);              // mixerSetControlDetails
u32 get_details(sys::MixerDetails* d);              // mixerGetControlDetailsA
void mix(float* out, int frames);   // the music added (interleaved stereo float)
// A notification due (MM_MCINOTIFY's window word and wParam), taken once.
bool take_notify(u32* wnd, u32* reason);
constexpr u32 kMmMciNotify = 0x3b9, kDevice = 1;

}  // namespace pux::pue2::game::cdemu
