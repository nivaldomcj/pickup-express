// The CD music of our standalone Pickup.exe (milestone 6.7; docs/game/cd-music.md
// "Our Windows exe"): sys::'s MCI and mixer calls go to one of
//   - the emulation over the track files (src/game/cd_emulation.cpp), played
//     through a waveOut stream of its own (the game's DirectSound untouched,
//     as the original's MCI left it): the default when the music folder holds
//     track files; no disc needed
//   - winmm.dll's MCI and mixer, as the original: the disc in the first CD
//     drive, Windows' CD volume; the default without track files
// chosen at the first call:
//   PUX_CD=files | real   forces one (files without track files: no CD music)
//   PUX_MUSIC=<folder>    the track files' folder (default Music, beside the game)
//   PUX_MUSIC_WAV=<path>  what goes to waveOut also written there (16-bit stereo
//                         44,100 Hz WAV): the check that it is the track files'
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "game/cd_emulation.h"
#include "game/sys.h"

namespace pux::game::sys {
namespace {

enum Mode { kUnset, kReal, kFiles } g_mode = kUnset;

// ---- the emulation's output: waveOut, a thread refilling its buffers ----
constexpr int kBuffers = 4, kFrames = 2048;  // 4 x 46 ms
struct WaveHeader {  // WAVEHDR
    int16_t* data;
    u32 length, recorded, user, flags, loops;
    WaveHeader* next;
    u32 reserved;
};
constexpr u32 kDone = 1;  // WHDR_DONE
WaveHeader g_headers[kBuffers];
int16_t g_pcm[kBuffers][kFrames * 2];
float g_mixed[kFrames * 2];
void* g_wave = nullptr;
void* g_event = nullptr;
std::FILE* g_tap = nullptr;  // PUX_MUSIC_WAV
u32 g_tap_bytes = 0;

void tap_header() {
    const u32 h[11] = {0x46464952u, 36 + g_tap_bytes, 0x45564157u, 0x20746d66u, 16, 0x00020001u, 44100, 44100 * 4,
                       0x00100004u, 0x61746164u, g_tap_bytes};  // RIFF, WAVE, fmt: PCM stereo 44,100 16-bit, data
    std::fseek(g_tap, 0, SEEK_SET);
    std::fwrite(h, 4, 11, g_tap);
    std::fseek(g_tap, 0, SEEK_END);
}
// The next block: the music mixed, rounded to 16 bits as the native tap.
void fill(int i) {
    std::memset(g_mixed, 0, sizeof g_mixed);
    cdemu::mix(g_mixed, kFrames);
    for (int k = 0; k < kFrames * 2; ++k) {
        float x = g_mixed[k];
        x = x > 1.0f ? 1.0f : x < -1.0f ? -1.0f : x;
        const float y = x * 32767.0f;
        g_pcm[i][k] = int16_t(y >= 0 ? int(y + 0.5f) : -int(-y + 0.5f));
    }
    if (g_tap) {
        g_tap_bytes += std::fwrite(g_pcm[i], 4, kFrames, g_tap) * 4;
        tap_header();
    }
}
unsigned long __attribute__((stdcall)) output_thread(void*) {
    for (;;) {
        WaitForSingleObject(g_event, 0xffffffffu);
        for (int i = 0; i < kBuffers; ++i) {
            if (!(g_headers[i].flags & kDone)) continue;
            fill(i);
            waveOutWrite(g_wave, &g_headers[i], sizeof(WaveHeader));
        }
        u32 wnd = 0, reason = 0;
        while (cdemu::take_notify(&wnd, &reason))  // PostMessage is thread-safe
            PostMessageA(reinterpret_cast<void*>(static_cast<decltype(sizeof 0)>(wnd)), cdemu::kMmMciNotify, reason, cdemu::kDevice);
    }
}
// waveOut opened (CALLBACK_EVENT), its buffers queued, the thread started:
// true when the music has an output.
bool start_output() {
    const uint16_t fmt[9] = {1, 2, 44100 & 0xffff, 0, (44100 * 4) & 0xffff, (44100 * 4) >> 16, 4, 16, 0};  // WAVEFORMATEX
    g_event = CreateEventA(nullptr, 0, 0, nullptr);
    if (!g_event || waveOutOpen(&g_wave, 0xffffffffu, fmt, reinterpret_cast<unsigned long>(g_event), 0, 0x50000)) return false;
    if (const char* p = std::getenv("PUX_MUSIC_WAV")) {
        if ((g_tap = std::fopen(p, "wb"))) tap_header();
    }
    for (int i = 0; i < kBuffers; ++i) {
        g_headers[i] = WaveHeader{g_pcm[i], kFrames * 4, 0, 0, 0, 0, nullptr, 0};
        waveOutPrepareHeader(g_wave, &g_headers[i], sizeof(WaveHeader));
        fill(i);
        waveOutWrite(g_wave, &g_headers[i], sizeof(WaveHeader));
    }
    return CreateThread(nullptr, 0, output_thread, nullptr, 0, nullptr) != nullptr;
}

void choose() {
    if (g_mode != kUnset) return;
    const char* folder = std::getenv("PUX_MUSIC");
    cdemu::set_folder(folder ? folder : "Music");
    const char* m = std::getenv("PUX_CD");
    if (m && !std::strcmp(m, "real")) g_mode = kReal;
    else if (m && !std::strcmp(m, "files")) g_mode = kFiles;
    else g_mode = cdemu::has_tracks() ? kFiles : kReal;
    if (g_mode == kFiles) {
        cdemu::set_output(44100);
        if (!start_output()) cdemu::set_output(0);  // no output: no CD device
    }
    OutputDebugStringA(g_mode == kReal ? "CD music: the CD drive (MCI)\n" : "CD music: the track files\n");
}
void* mixer_handle(u32 m) { return reinterpret_cast<void*>(static_cast<decltype(sizeof 0)>(m)); }

}  // namespace

u32 mci_send_command(u32 id, u32 msg, u32 flags, void* params) {
    choose();
    return g_mode == kReal ? u32(mciSendCommandA(id, msg, flags, params)) : cdemu::mci(id, msg, flags, params);
}
u32 mixer_set_details(u32 m, MixerDetails* d, u32 flags) {
    choose();
    return g_mode == kReal ? mixerSetControlDetails(mixer_handle(m), d, flags) : cdemu::set_details(d);
}
u32 mixer_get_details(u32 m, MixerDetails* d, u32 flags) {
    choose();
    return g_mode == kReal ? mixerGetControlDetailsA(mixer_handle(m), d, flags) : cdemu::get_details(d);
}
u32 mixer_get_line_info(u32 m, void* line, u32 flags) {
    choose();
    return g_mode == kReal ? mixerGetLineInfoA(mixer_handle(m), line, flags) : cdemu::line_info(line, flags);
}
u32 mixer_get_line_controls(u32 m, void* c, u32 flags) {
    choose();
    return g_mode == kReal ? mixerGetLineControlsA(mixer_handle(m), c, flags) : cdemu::line_controls(c, flags);
}

}  // namespace pux::game::sys
