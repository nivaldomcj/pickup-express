// The CD music natively (milestone 6.6; docs/cd-music.md "The native emulation"):
// MCI's "cdaudio" device and the mixer's CD line, emulated over the music
// folder's track files (TrackNN.wav, written from the player's image by
// tools/cdtracks.py: the disc's samples, 16-bit stereo 44,100 Hz). The music
// is added to the emulated DirectSound's mix (sys_sound.cpp) on the audio
// thread; the game's calls come on its own thread.
//
// What the game uses is emulated as XP's MCI answered it on the VM (docs/cd-music.md,
// "Calls logged and replayed"):
//   - MCI_OPEN by type "cdaudio" (device 1), MCI_SET time format TMSF (10, the
//     only one), MCI_STATUS number of tracks (the highest track file's number:
//     7 with tracks 2-7, track 1 the data track), length of a track (MSF; the
//     last track one frame short, as XP's driver reports it), position (TMSF)
//     and mode (playing 0x20e, stopped 0x20d), MCI_PLAY from / to (TMSF, within
//     one track), MCI_STOP (the position kept), MCI_CLOSE
//   - MCI_NOTIFY: MM_MCINOTIFY (MCI_NOTIFY_SUCCESSFUL when the play reaches its
//     end, ABORTED when stopped, SUPERSEDED by another play) posted to the
//     window, from the game's thread (peek_message)
//   - the mixer: the CD line (component type SRC_COMPACTDISC, line 0x70000) and
//     its volume control (0x12); the control's value (0..65535, 0xffff at
//     start) is the music's linear gain (XP's curve not measured: inferred).
//     Its value is kept for any control id, as the stand-in before it (a game
//     whose CD failed to open still keeps its music volume setting)
// The device exists only with an audio output (sound_open) and a music folder
// (cd_folder) holding at least one track; otherwise MCI_OPEN fails, as without
// a CD drive, and the game plays no music.
#if !defined(PUX_SUBST) && !defined(PUX_STANDALONE)
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "cc/ptr32.h"
#include "game/sys.h"

namespace pux::game::sys {
namespace {
namespace cdaudio {

// mmsystem.h
constexpr u32 kOpen = 0x803, kClose = 0x804, kPlay = 0x806, kStop = 0x808, kSet = 0x80d, kStatus = 0x814;
constexpr u32 kNotify = 0x1, kFrom = 0x4, kTo = 0x8, kOpenType = 0x2000, kSetTimeFormat = 0x400, kStatusItem = 0x100,
              kTrackFlag = 0x10;
constexpr u32 kItemLength = 1, kItemPosition = 2, kItemTracks = 3, kItemMode = 4;
constexpr u32 kModeStop = 0x20d, kModePlay = 0x20e, kTmsf = 10, kAllDevices = 0xffffffffu, kDevice = 1;
constexpr u32 kErrInvalidDevice = 0x101, kErrUnrecognizedCommand = 0x105, kErrInvalidDeviceName = 0x107,
              kErrMissingParameter = 0x111, kErrUnsupported = 0x112, kErrOutOfRange = 0x11a, kErrBadTimeFormat = 0x125;
constexpr u32 kMmMciNotify = 0x3b9, kNotifySuccessful = 1, kNotifySuperseded = 2, kNotifyAborted = 4;
constexpr u32 kLine = 0x70000, kControl = 0x12, kComponentCd = 0x1005, kVolumeType = 0x50030001;
constexpr u32 kSectorFrames = 588;  // 1/75 s of 44,100 Hz

struct Track {
    std::vector<int16_t> samples;  // interleaved stereo
    u32 frames() const { return u32(samples.size() / 2); }
};

std::mutex g_mutex;  // the game's thread (MCI, mixer) against the audio thread (mix)
std::string g_folder;
int g_rate = 0;               // the output's rate (sound_open); 0: no output
bool g_open = false;
u32 g_format = 0;             // MCI's time format (TMSF only)
u32 g_tracks = 0;             // the highest track file's number
std::shared_ptr<Track> g_track;  // the track playing or stopped
std::shared_ptr<Track> g_spare;  // the one before (the menus' track 2, back from a race)
u32 g_track_number = 0, g_spare_number = 0;
double g_pos = 0;             // the play position in the track, in sample frames
u32 g_end = 0;                // the play's end, in sample frames
bool g_playing = false;
u32 g_notify_wnd = 0;         // the play's MCI_NOTIFY window word, 0: none
u32 g_notify_due = 0;         // a notification to post (its wParam), 0: none
u32 g_notify_due_wnd = 0;     // and its window
u32 g_volume = 0xffff;        // the mixer's CD volume control

std::string track_path(u32 n) {
    char name[16];
    std::snprintf(name, sizeof name, "Track%02u.wav", n);
    return g_folder + "/" + name;
}
bool exists(u32 n) {
    if (std::FILE* f = std::fopen(track_path(n).c_str(), "rb")) {
        std::fclose(f);
        return true;
    }
    return false;
}
// A track file read whole (RIFF/WAVE, PCM 16-bit stereo 44,100 Hz); null when missing or another format.
std::shared_ptr<Track> load(u32 n) {
    std::FILE* f = std::fopen(track_path(n).c_str(), "rb");
    if (!f) return nullptr;
    auto t = std::make_shared<Track>();
    bool fmt_ok = false, ok = false;
    u8 head[12];
    if (std::fread(head, 1, 12, f) == 12 && !std::memcmp(head, "RIFF", 4) && !std::memcmp(head + 8, "WAVE", 4)) {
        u8 ch[8];
        while (std::fread(ch, 1, 8, f) == 8) {
            const u32 size = u32(ch[4]) | u32(ch[5]) << 8 | u32(ch[6]) << 16 | u32(ch[7]) << 24;
            if (!std::memcmp(ch, "fmt ", 4)) {
                u8 fmt[16] = {};
                if (size < 16 || std::fread(fmt, 1, 16, f) != 16) break;
                fmt_ok = fmt[0] == 1 && fmt[1] == 0 && fmt[2] == 2 && fmt[3] == 0 &&                   // PCM, stereo
                         (u32(fmt[4]) | u32(fmt[5]) << 8 | u32(fmt[6]) << 16) == 44100 && fmt[14] == 16;  // 44,100 Hz, 16-bit
                std::fseek(f, long(size - 16 + (size & 1)), SEEK_CUR);
            } else if (!std::memcmp(ch, "data", 4)) {
                if (!fmt_ok) break;
                t->samples.resize(size / 2);
                ok = std::fread(t->samples.data(), 2, t->samples.size(), f) == t->samples.size();
                break;
            } else {
                std::fseek(f, long(size + (size & 1)), SEEK_CUR);
            }
        }
    }
    std::fclose(f);
    if (!ok) {
        std::fprintf(stderr, "music: %s: not a 16-bit stereo 44,100 Hz WAV\n", track_path(n).c_str());
        return nullptr;
    }
    return t;  // (the samples are little-endian, as on every target the port builds for)
}
// The track's samples (loaded on first use; the two last used kept).
std::shared_ptr<Track> track(u32 n) {
    if (g_track && g_track_number == n) return g_track;
    if (g_spare && g_spare_number == n) return g_spare;
    return load(n);
}
// A track's length in sectors as MCI reports it: the last track one frame short (XP).
u32 length_sectors(const Track& t, u32 n) {
    const u32 s = t.frames() / kSectorFrames;
    return n == g_tracks && s ? s - 1 : s;
}
u32 tmsf(u32 n, u32 sectors) { return n | (sectors / 4500) << 8 | (sectors / 75 % 60) << 16 | (sectors % 75) << 24; }
u32 msf(u32 sectors) { return (sectors / 4500) | (sectors / 75 % 60) << 8 | (sectors % 75) << 16; }
// A TMSF position's track and sector.
void from_tmsf(u32 v, u32& n, u32& sector) {
    n = v & 0xff;
    sector = ((v >> 8 & 0xff) * 60 + (v >> 16 & 0xff)) * 75 + (v >> 24 & 0xff);
}
// The play's notification (once): posted later from the game's thread.
void notify(u32 reason) {
    if (!g_notify_wnd) return;
    g_notify_due = reason;
    g_notify_due_wnd = g_notify_wnd;
    g_notify_wnd = 0;
}

u32 open(u32 flags, u32* p) {
    if (!(flags & kOpenType) || !p) return kErrMissingParameter;
    const char* type = pux::cc::ptr_from_bits<const char>(p[2]);
    std::string t = type ? type : "";
    std::transform(t.begin(), t.end(), t.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    if (t != "cdaudio" || !g_rate || g_folder.empty()) return kErrInvalidDeviceName;
    g_tracks = 0;
    for (u32 n = 99; n >= 1 && !g_tracks; --n)
        if (exists(n)) g_tracks = n;
    if (!g_tracks) return kErrInvalidDeviceName;  // no track file: as no CD drive
    g_open = true;
    g_format = 0;  // MCI's default (milliseconds): the game sets TMSF
    p[1] = kDevice;
    return 0;
}
u32 status(u32 flags, u32* p) {
    if (!(flags & kStatusItem) || !p) return kErrMissingParameter;
    switch (p[2]) {
    case kItemTracks: p[1] = g_tracks; return 0;
    case kItemMode: p[1] = g_playing ? kModePlay : kModeStop; return 0;
    case kItemLength: {
        if (g_format != kTmsf) return kErrBadTimeFormat;
        if (!(flags & kTrackFlag)) return kErrUnsupported;  // (the disc's length: not used by the game)
        const u32 n = p[3];
        if (n < 1 || n > g_tracks) return kErrOutOfRange;
        std::shared_ptr<Track> t = track(n);
        if (!t) return kErrOutOfRange;  // the data track, or a missing file
        p[1] = msf(length_sectors(*t, n));
        return 0;
    }
    case kItemPosition:
        if (g_format != kTmsf) return kErrBadTimeFormat;
        p[1] = tmsf(g_track_number ? g_track_number : 1, u32(g_pos) / kSectorFrames);
        return 0;
    default: return kErrUnsupported;
    }
}
u32 play(u32 flags, u32* p) {
    if (g_format != kTmsf) return kErrBadTimeFormat;
    u32 n = g_track_number, from = u32(g_pos) / kSectorFrames;
    if ((flags & kFrom) && p) from_tmsf(p[1], n, from);
    if (n < 1 || n > g_tracks) return kErrOutOfRange;
    std::shared_ptr<Track> t = track(n);
    if (!t) return kErrOutOfRange;
    const u32 length = length_sectors(*t, n);
    u32 to = length;
    if ((flags & kTo) && p) {
        u32 to_n;
        from_tmsf(p[2], to_n, to);
        if (to_n != n) return kErrOutOfRange;  // (a play over several tracks: not used by the game)
    }
    if (from > to || to > length) return kErrOutOfRange;
    if (g_playing) notify(kNotifySuperseded);
    if (t != g_track) {
        g_spare = g_track, g_spare_number = g_track_number;
        g_track = t, g_track_number = n;
    }
    g_pos = double(from) * kSectorFrames;
    g_end = to * kSectorFrames;
    g_playing = g_end > u32(g_pos);
    g_notify_wnd = (flags & kNotify) && p ? p[0] : 0;
    if (!g_playing) notify(kNotifySuccessful);
    return 0;
}
u32 stop() {
    if (g_playing) notify(kNotifyAborted);
    g_playing = false;
    g_notify_wnd = 0;
    return 0;
}
u32 close() {
    stop();
    g_open = false;
    return 0;
}

}  // namespace cdaudio
}  // namespace

void cd_folder(const char* path) {
    std::lock_guard lock(cdaudio::g_mutex);
    cdaudio::g_folder = path ? path : "";
}
void cd_output(int rate) {
    std::lock_guard lock(cdaudio::g_mutex);
    cdaudio::g_rate = rate;
}
// The music added to the mix (the audio thread): the track at the CD volume,
// resampled linearly when the output is not 44,100 Hz.
void cd_mix(float* out, int frames) {
    using namespace cdaudio;
    std::lock_guard lock(g_mutex);
    if (!g_playing || !g_track || !g_rate) return;
    const float gain = float(g_volume) / 65535.0f;
    const double step = 44100.0 / double(g_rate);
    const std::vector<int16_t>& s = g_track->samples;
    for (int i = 0; i < frames; ++i) {
        const u32 f0 = u32(g_pos);
        if (f0 >= g_end) {
            g_playing = false;
            notify(kNotifySuccessful);
            break;
        }
        const u32 f1 = f0 + 1 < g_end ? f0 + 1 : f0;
        const float t = float(g_pos - double(f0));
        for (unsigned ch = 0; ch < 2; ++ch) {
            const float a = float(s[2 * f0 + ch]) / 32768.0f, b = float(s[2 * f1 + ch]) / 32768.0f;
            out[2 * i + ch] += (a + (b - a) * t) * gain;
        }
        g_pos += step;
    }
}
// MM_MCINOTIFY posted to the play's window, from the game's thread.
void cd_poll_notify() {
    u32 wnd = 0, reason = 0;
    {
        std::lock_guard lock(cdaudio::g_mutex);
        if (!cdaudio::g_notify_due) return;
        wnd = cdaudio::g_notify_due_wnd, reason = cdaudio::g_notify_due;
        cdaudio::g_notify_due = 0;
        cdaudio::g_notify_due_wnd = 0;
    }
    if (wnd) post_message(pux::cc::ptr_from_bits<void>(wnd), cdaudio::kMmMciNotify, reason, cdaudio::kDevice);
}

u32 mci_send_command(u32 id, u32 msg, u32 flags, void* params) {
    using namespace cdaudio;
    std::lock_guard lock(g_mutex);
    u32* p = static_cast<u32*>(params);
    if (msg == kOpen) return id == 0 ? open(flags, p) : kErrInvalidDevice;
    if (msg == kClose && id == kAllDevices) return g_open ? close() : 0;
    if (!g_open || id != kDevice) return kErrInvalidDevice;
    switch (msg) {
    case kClose: return close();
    case kSet:
        if (!(flags & kSetTimeFormat) || !p) return kErrUnsupported;
        if (p[1] != kTmsf) return kErrBadTimeFormat;  // (TMSF only: the game's)
        g_format = p[1];
        return 0;
    case kStatus: return status(flags, p);
    case kPlay: return play(flags, p);
    case kStop: return stop();
    default: return kErrUnrecognizedCommand;
    }
}
// The mixer: the CD line and its volume control (XP's ids), the value kept.
u32 mixer_get_line_info(u32, void* line, u32 flags) {
    u32* l = static_cast<u32*>(line);  // MIXERLINEA: +0xc the line, +0x18 the component type
    if (flags != 3 || l[0] != 0xa8 || l[6] != cdaudio::kComponentCd) return 0x400;  // MIXERR_INVALLINE
    l[3] = cdaudio::kLine;
    return 0;
}
u32 mixer_get_line_controls(u32, void* controls, u32 flags) {
    u32* c = static_cast<u32*>(controls);  // MIXERLINECONTROLSA: +4 line, +8 type, +0xc count, +0x10 size, +0x14 controls
    if (flags != 2 || c[1] != cdaudio::kLine || c[2] != cdaudio::kVolumeType || c[3] != 1 || c[4] != 0x94) return 0x401;
    u32* control = pux::cc::ptr_from_bits<u32>(c[5]);  // MIXERCONTROLA: +4 its id, +8 its type
    control[1] = cdaudio::kControl;
    control[2] = cdaudio::kVolumeType;
    return 0;
}
u32 mixer_set_details(u32, MixerDetails* d, u32) {
    std::lock_guard lock(cdaudio::g_mutex);
    cdaudio::g_volume = *d->value > 0xffff ? 0xffff : *d->value;
    return 0;
}
u32 mixer_get_details(u32, MixerDetails* d, u32) {
    std::lock_guard lock(cdaudio::g_mutex);
    *d->value = cdaudio::g_volume;
    return 0;
}

}  // namespace pux::game::sys
#endif
