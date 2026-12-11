// pux-game-cd-check: the native CD music emulation (src/game/sys_cd.cpp) driven
// as the game drives it (docs/game/cd-music.md, "Calls logged and replayed"), on
// synthetic track files written to a temporary folder (no game data, no audio
// device): MCI's open, TMSF, status (tracks, lengths with the last track one
// frame short, position, mode), play from / to, stop and resume from the
// saved position, the end of a play, MM_MCINOTIFY, close; the mixer's CD line,
// its volume control and the gain, heard without the window's focus too. The mix (sys::sound_mix) is compared with
// the tracks' samples. Run twice: on WAV track files, then on FLAC ones (libFLAC,
// cmake/flac.cmake), which the emulation decodes as they play (ROADMAP 10.8.2).
#include <FLAC/stream_encoder.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "game/sys.h"

using namespace pux::game;

namespace {

int g_failures = 0;
void expect(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++g_failures;
}

// Track n's sample (frame f, channel ch): a pattern that differs per track and channel.
int16_t pattern(u32 n, u32 f, unsigned ch) {
    const int32_t v = int32_t((f * (7 + n) + ch * 12345u + n * 1000u) % 60000u) - 30000;
    return int16_t(ch ? -v : v);
}
void write_track(const std::string& path, u32 n, u32 frames) {
    if (path.size() > 5 && path.compare(path.size() - 5, 5, ".flac") == 0) {  // lossless: the same samples
        FLAC__StreamEncoder* e = FLAC__stream_encoder_new();
        FLAC__stream_encoder_set_channels(e, 2);
        FLAC__stream_encoder_set_bits_per_sample(e, 16);
        FLAC__stream_encoder_set_sample_rate(e, 44100);
        FLAC__stream_encoder_set_total_samples_estimate(e, frames);
        FLAC__stream_encoder_init_file(e, path.c_str(), nullptr, nullptr);
        std::vector<FLAC__int32> s(size_t(frames) * 2);
        for (u32 i = 0; i < frames; ++i)
            for (unsigned ch = 0; ch < 2; ++ch) s[2 * i + ch] = pattern(n, i, ch);
        FLAC__stream_encoder_process_interleaved(e, s.data(), frames);
        FLAC__stream_encoder_finish(e);
        FLAC__stream_encoder_delete(e);
        return;
    }
    std::FILE* f = std::fopen(path.c_str(), "wb");
    auto u32le = [f](u32 v) { for (int i = 0; i < 4; ++i) std::fputc(int(v >> (8 * i) & 0xff), f); };
    auto u16le = [f](u32 v) { std::fputc(int(v & 0xff), f), std::fputc(int(v >> 8 & 0xff), f); };
    std::fputs("RIFF", f), u32le(36 + frames * 4), std::fputs("WAVEfmt ", f), u32le(16);
    u16le(1), u16le(2), u32le(44100), u32le(44100 * 4), u16le(4), u16le(16);
    std::fputs("data", f), u32le(frames * 4);
    for (u32 i = 0; i < frames; ++i)
        for (unsigned ch = 0; ch < 2; ++ch) u16le(uint16_t(pattern(n, i, ch)));
    std::fclose(f);
}

// The mix of the next `frames` frames (the effects silent: no DirectSound made).
std::vector<float> pull(int frames) {
    std::vector<float> out(size_t(frames) * 2);
    sys::sound_mix(out.data(), frames);
    return out;
}
// The mix equals track n's frames from `first` at `gain` (within float rounding).
bool matches(const std::vector<float>& out, u32 n, u32 first, float gain) {
    for (size_t i = 0; i < out.size() / 2; ++i)
        for (unsigned ch = 0; ch < 2; ++ch) {
            const float want = float(pattern(n, first + u32(i), ch)) / 32768.0f * gain;
            if (std::fabs(out[2 * i + ch] - want) > 1e-6f) {
                std::printf("     frame %zu ch %u: %.7f, expected %.7f\n", i, ch, double(out[2 * i + ch]), double(want));
                return false;
            }
        }
    return true;
}
bool silent(const std::vector<float>& out, size_t from = 0) {
    for (size_t i = 2 * from; i < out.size(); ++i)
        if (out[i] != 0.0f) return false;
    return true;
}

constexpr u32 kOpen = 0x803, kClose = 0x804, kPlay = 0x806, kStop = 0x808, kSet = 0x80d, kStatus = 0x814;
u32 mci(u32 dev, u32 msg, u32 flags, u32* p) { return sys::mci_send_command(dev, msg, flags, p); }
u32 status(u32 item, u32 track = 0, u32* ret = nullptr) {
    u32 p[4] = {0, 0, item, track};
    const u32 r = mci(1, kStatus, track ? 0x110 : 0x100, p);
    if (ret) *ret = p[1];
    return r;
}
u32 tmsf(u32 n, u32 sector) { return n | (sector / 4500) << 8 | (sector / 75 % 60) << 16 | (sector % 75) << 24; }

const char kType[] = "cdaudio";  // in the image: the arena (MCI_OPEN_PARMS keeps a 32-bit word)
u32 g_control[0x25];             // MIXERCONTROLA, likewise
u8 g_window[16];                 // a window handle's stand-in for MCI_NOTIFY

void run(const char* ext) {
    namespace fs = std::filesystem;
    std::printf("---- %s track files\n", ext);
    const fs::path dir = fs::temp_directory_path() / "pux-cd-check";
    fs::remove_all(dir);
    fs::create_directories(dir);
    write_track((dir / (std::string("Track02.") + ext)).string(), 2, 225 * 588);  // 3 s: 225 sectors exactly
    write_track((dir / (std::string("Track03.") + ext)).string(), 3, 66150);      // 1.5 s: 112 whole sectors and a half

    // No folder: no CD device.
    sys::sound_open(44100);
    sys::cd_folder("");
    u32 open[5] = {0, 0, pux::cc::ptr_bits(const_cast<char*>(kType)), 0, 0};
    expect(mci(0, kOpen, 0x2000, open) == 0x107, "without a music folder, MCI_OPEN fails (no CD drive)");

    sys::cd_folder(dir.string().c_str());
    expect(mci(0, kOpen, 0x2000, open) == 0 && open[1] == 1, "MCI_OPEN \"cdaudio\" -> device 1");
    u32 set[3] = {0, 10, 0};
    expect(mci(1, kSet, 0x400, set) == 0, "MCI_SET time format TMSF");
    u32 v = 0;
    expect(status(3, 0, &v) == 0 && v == 3, "MCI_STATUS number of tracks: 3 (the highest track file)");
    expect(status(1, 2, &v) == 0 && v == (3u << 8), "length of track 2: 00:03:00 (MSF)");
    expect(status(1, 3, &v) == 0 && v == (1u << 8 | 36u << 16), "length of the last track: 111 sectors (one short), 00:01:36");
    expect(status(1, 1, &v) != 0, "length of track 1 (data, no file): an error");

    // The mixer's CD line and volume control.
    u32 line[0x2a] = {};
    line[0] = 0xa8, line[6] = 0x1005;
    expect(sys::mixer_get_line_info(0, line, 3) == 0 && line[3] == 0x70000, "mixerGetLineInfoA (CD) -> line 0x70000");
    g_control[0] = 0x94;
    u32 controls[6] = {0x18, line[3], 0x50030001, 1, 0x94, pux::cc::ptr_bits(g_control)};
    expect(sys::mixer_get_line_controls(0, controls, 2) == 0 && g_control[1] == 0x12, "mixerGetLineControlsA (volume) -> control 0x12");
    u32 value = 0xffff;
    sys::MixerDetails d = {0x18, 0x12, 1, 0, 4, &value};
    expect(sys::mixer_set_details(0, &d, 0) == 0, "mixerSetControlDetails 0xffff");

    // Track 2 played (0x425150's calls), its samples at gain 1.
    u32 play[3] = {0, 2, 2 | (3u << 8) << 8};
    expect(mci(1, kStop, 0, play) == 0 && mci(1, kPlay, 0xc, play) == 0, "MCI_STOP, MCI_PLAY track 2 from its start to its end");
    expect(status(4, 0, &v) == 0 && v == 0x20e, "mode: playing");
    expect(matches(pull(1000), 2, 0, 1.0f), "the mix: track 2's first 1,000 frames");
    expect(status(2, 0, &v) == 0 && v == tmsf(2, 1), "position after 1,000 frames: track 2, sector 1");
    value = 0x8000;
    sys::mixer_set_details(0, &d, 0);
    value = 0;
    expect(sys::mixer_get_details(0, &d, 0) == 0 && value == 0x8000, "mixerGetControlDetailsA -> 0x8000");
    expect(matches(pull(1000), 2, 1000, float(0x8000) / 65535.0f), "the next 1,000 frames at 0x8000 / 65535");

    // The pause (menu.cpp cd_pause) and the resume (0x425270).
    u32 saved = 0;
    expect(status(2, 0, &saved) == 0 && saved == tmsf(2, 3), "the pause: position track 2, sector 3 (2,000 frames)");
    expect(mci(1, kStop, 0, play) == 0 && status(4, 0, &v) == 0 && v == 0x20d, "MCI_STOP: mode stopped");
    expect(silent(pull(500)), "stopped: silence");
    expect(status(2, 0, &v) == 0 && v == saved, "the position kept while stopped");
    u32 resume[3] = {0, saved, 2 | (3u << 8) << 8};
    expect(mci(1, kPlay, 0xc, resume) == 0, "MCI_PLAY from the saved position");
    expect(matches(pull(800), 2, 3 * 588, float(0x8000) / 65535.0f), "resumed at sector 3 (frame 1,764)");
    // The window's focus lost (10.9): DirectSound's buffers are muted, MCI's music is not.
    sys::sound_focus(false);
    expect(matches(pull(800), 2, 3 * 588 + 800, float(0x8000) / 65535.0f), "without the window's focus: the music still heard");
    sys::sound_focus(true);

    // The last track to its end: one frame (sector) short, then stopped.
    value = 0xffff;
    sys::mixer_set_details(0, &d, 0);
    u32 last[3] = {0, 3, 3 | (1u << 8 | 36u << 16) << 8};
    expect(mci(1, kPlay, 0xc, last) == 0, "MCI_PLAY track 3 to its MCI length");
    const std::vector<float> all = pull(70000);
    std::vector<float> head(all.begin(), all.begin() + 2 * 111 * 588);
    expect(matches(head, 3, 0, 1.0f), "track 3's first 111 sectors (65,268 frames) played");
    expect(silent(all, 111 * 588), "then silence: its last sector and a half are not played");
    expect(status(4, 0, &v) == 0 && v == 0x20d, "mode: stopped at the end (the frame's restart test)");

    // MCI_NOTIFY.
    u32 notify[3] = {pux::cc::ptr_bits(g_window), 2, tmsf(2, 1)};
    expect(mci(1, kPlay, 0xd, notify) == 0, "MCI_PLAY one sector of track 2 with MCI_NOTIFY");
    pull(1000);
    sys::Msg m{};
    expect(sys::peek_message(&m) && m.message == 0x3b9 && m.wparam == 1 && m.lparam == 1 && m.wnd == g_window,
           "MM_MCINOTIFY, MCI_NOTIFY_SUCCESSFUL, to the window");
    u32 whole[3] = {pux::cc::ptr_bits(g_window), 2, 2 | (3u << 8) << 8};  // the window in dwCallback
    mci(1, kPlay, 0xd, whole);
    mci(1, kPlay, 0xc, play);
    expect(sys::peek_message(&m) && m.message == 0x3b9 && m.wparam == 2, "a play superseded: MCI_NOTIFY_SUPERSEDED");
    mci(1, kPlay, 0xd, whole);
    mci(1, kStop, 0, play);
    expect(sys::peek_message(&m) && m.message == 0x3b9 && m.wparam == 4, "a play stopped: MCI_NOTIFY_ABORTED");

    expect(mci(0xffffffffu, kClose, 2, nullptr) == 0, "MCI_CLOSE of all devices");
    expect(status(4, 0, &v) == 0x101, "closed: the device id is invalid");
    std::error_code e;
    fs::remove_all(dir, e);  // on Windows a file still open is not deleted
    expect(!e && !fs::exists(dir), "closed: the track files let go (their folder deleted)");
}

}  // namespace

int main() {
    run("wav");
    run("flac");
    std::printf(g_failures ? "%d FAILED\n" : "all passed\n", g_failures);
    return g_failures ? 1 : 0;
}
