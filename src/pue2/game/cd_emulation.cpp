// The CD music's emulation (src/game/cd_emulation.h; docs/game/cd-music.md "The
// emulation"): MCI's "cdaudio" device and the mixer's CD line over the music
// folder's track files, or a reader's (the web page's: set_reader): TrackNN.wav
// (written from the player's image by pux-install --music=wav or tools/cdtracks.py:
// the disc's samples, 16-bit stereo 44,100 Hz, read whole), else TrackNN.flac
// (pux-install's default, ROADMAP 10.8: lossless, decoded with dr_flac where the
// build has it, PUX_FLAC), else TrackNN.ogg (Ogg Vorbis, the web page's, 10.7.5:
// stb_vorbis, PUX_OGG). A FLAC or Ogg track's length comes from its header (FLAC's
// STREAMINFO) or its last page (Ogg), and its samples are decoded as they play, a
// window at a time, seeking where a play starts (10.8.2). Built for the native game
// and our Windows exe (freestanding: no C++ library beyond src/pickup/std, so raw
// arrays and a lock of each platform's own; WAV only there).
//
// What the game uses is emulated as XP's MCI answered it on the VM (docs/game/cd-music.md,
// "Calls logged and replayed"):
//   - MCI_OPEN by type "cdaudio" (device 1), MCI_SET time format TMSF (10, the
//     only one), MCI_STATUS number of tracks (the highest track file's number:
//     7 with tracks 2-7, track 1 the data track), length of a track (MSF; the
//     last track one frame short, as XP's driver reports it), position (TMSF)
//     and mode (playing 0x20e, stopped 0x20d), MCI_PLAY from / to (TMSF, within
//     one track), MCI_STOP (the position kept), MCI_CLOSE
//   - MCI_NOTIFY: MM_MCINOTIFY (MCI_NOTIFY_SUCCESSFUL when the play reaches its
//     end, ABORTED when stopped, SUPERSEDED by another play), handed to the
//     platform's side (take_notify) to post
//   - the mixer: the CD line (component type SRC_COMPACTDISC, line 0x70000) and
//     its volume control (0x12); the control's value (0..65535, 0xffff at
//     start) is the music's linear gain (XP's curve not measured: inferred).
//     Its value is kept for any control id (a game whose CD failed to open
//     still keeps its music volume setting)
// The device exists only with an output (set_output) and a music folder
// holding at least one track; otherwise MCI_OPEN fails, as without a CD drive.
#ifndef PUX_SUBST
#include "game/cd_emulation.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "cc/ptr32.h"

#ifdef PUX_STANDALONE
extern "C" {
__declspec(dllimport) void __stdcall InitializeCriticalSection(void*);
__declspec(dllimport) void __stdcall EnterCriticalSection(void*);
__declspec(dllimport) void __stdcall LeaveCriticalSection(void*);
}
#else
#include <chrono>
#include <mutex>
#endif
#ifdef PUX_OGG
#define STB_VORBIS_HEADER_ONLY
#define STB_VORBIS_NO_PUSHDATA_API
#define STB_VORBIS_NO_STDIO
#include "stb_vorbis.c"  // its declarations only (cmake/vorbis.cmake builds it)
#endif
#ifdef PUX_FLAC
#include "dr_flac.h"  // (cmake/flac.cmake)
#endif

namespace pux::pue2::game::cdemu {
namespace {

// The calls (the game's thread) against the mix (the audio thread).
#ifdef PUX_STANDALONE
struct Lock {
    u32 cs[6] = {};  // CRITICAL_SECTION
    bool ready = false;
    void lock() {
        if (!ready) InitializeCriticalSection(cs), ready = true;  // (first used on the game's thread, before the audio thread)
        EnterCriticalSection(cs);
    }
    void unlock() { LeaveCriticalSection(cs); }
};
#else
using Lock = std::mutex;
#endif
struct Guard {
    Lock& l;
    explicit Guard(Lock& lock) : l(lock) { l.lock(); }
    ~Guard() { l.unlock(); }
    Guard(const Guard&) = delete;
    Guard& operator=(const Guard&) = delete;
};

// mmsystem.h
constexpr u32 kOpen = 0x803, kClose = 0x804, kPlay = 0x806, kStop = 0x808, kSet = 0x80d, kStatus = 0x814;
constexpr u32 kNotify = 0x1, kFrom = 0x4, kTo = 0x8, kOpenType = 0x2000, kSetTimeFormat = 0x400, kStatusItem = 0x100,
              kTrackFlag = 0x10;
constexpr u32 kItemLength = 1, kItemPosition = 2, kItemTracks = 3, kItemMode = 4;
constexpr u32 kModeStop = 0x20d, kModePlay = 0x20e, kTmsf = 10, kAllDevices = 0xffffffffu;
constexpr u32 kErrInvalidDevice = 0x101, kErrUnrecognizedCommand = 0x105, kErrInvalidDeviceName = 0x107,
              kErrMissingParameter = 0x111, kErrUnsupported = 0x112, kErrOutOfRange = 0x11a, kErrBadTimeFormat = 0x125;
constexpr u32 kNotifySuccessful = 1, kNotifySuperseded = 2, kNotifyAborted = 4;
constexpr u32 kLine = 0x70000, kControl = 0x12, kComponentCd = 0x1005, kVolumeType = 0x50030001;
constexpr u32 kSectorFrames = 588;  // 1/75 s of 44,100 Hz

// A track: a WAV's samples all in memory, or a FLAC or Ogg stream decoded into a
// window of frames as it plays.
struct Track {
    u32 total = 0;               // its frames (the WAV's, STREAMINFO's, the last Ogg page's)
    int16_t* samples = nullptr;  // interleaved stereo: a WAV's all, a stream's window
    bool c_heap = false;         // samples from malloc, not operator new
    u32 first = 0, have = 0;     // a stream's window: frames first .. first + have
    u32 room = 0;                // and the frames its buffer holds
    u32 next = 0;                // the frame the decoder gives next
    u8* file = nullptr;          // a stream's file in memory (an Ogg file, the reader's data), malloc
    std::FILE* fp = nullptr;     // a FLAC stream's file
#ifdef PUX_FLAC
    drflac* flac = nullptr;
#endif
#ifdef PUX_OGG
    stb_vorbis* ogg = nullptr;
#endif
    bool stream() const { return file || fp; }
};
void free_track(Track* t) {
    if (!t) return;
#ifdef PUX_FLAC
    if (t->flac) drflac_close(t->flac);
#endif
#ifdef PUX_OGG
    if (t->ogg) stb_vorbis_close(t->ogg);
#endif
    if (t->fp) std::fclose(t->fp);
    std::free(t->file);
    if (t->c_heap) std::free(t->samples);
    else ::operator delete(t->samples);
    delete t;
}

Lock g_mutex;
char g_folder[260] = "";
int g_rate = 0;               // the output's rate (sound_open); 0: no output
bool g_open = false;
u32 g_format = 0;             // MCI's time format (TMSF only)
u32 g_tracks = 0;             // the highest track file's number
Track* g_track = nullptr;     // the track playing or stopped
Track* g_spare = nullptr;     // the one before (the menus' track 2, back from a race)
u32 g_track_number = 0, g_spare_number = 0;
double g_pos = 0;             // the play position in the track, in sample frames
u32 g_end = 0;                // the play's end, in sample frames
bool g_playing = false;
u32 g_notify_wnd = 0;         // the play's MCI_NOTIFY window word, 0: none
u32 g_notify_due = 0;         // a notification to post (its wParam), 0: none
u32 g_notify_due_wnd = 0;     // and its window
u32 g_volume = 0xffff;        // the mixer's CD volume control
TrackReader g_reader = nullptr;  // tracks not in the folder (set_reader)

// The track file's path (the folder at most 240 characters: set_folder), ext
// "wav", "flac" or "ogg".
void track_path(u32 n, char* out, const char* ext = "wav") {
    unsigned i = 0;
    for (; g_folder[i]; ++i) out[i] = g_folder[i];
    const char name[] = "/TrackNN.";
    for (unsigned k = 0; k < sizeof name - 1; ++k) out[i + k] = name[k];
    out[i + 6] = char('0' + n / 10 % 10), out[i + 7] = char('0' + n % 10);
    i += sizeof name - 1;
    for (unsigned k = 0; ext[k]; ++k) out[i++] = ext[k];
    out[i] = 0;
}
bool file_exists(const char* path) {
    if (std::FILE* f = std::fopen(path, "rb")) {
        std::fclose(f);
        return true;
    }
    return false;
}
bool exists(u32 n) {
    char path[260];
    track_path(n, path);
    if (file_exists(path)) return true;
#ifdef PUX_FLAC
    track_path(n, path, "flac");
    if (file_exists(path)) return true;
#endif
#ifdef PUX_OGG
    track_path(n, path, "ogg");
    if (file_exists(path)) return true;
#endif
    return g_reader && g_reader(n, nullptr, nullptr);
}
void format_error(const char* name) {
    std::fprintf(stderr, "music: %s: not a 16-bit stereo 44,100 Hz WAV, or a stereo 44,100 Hz FLAC or Ogg Vorbis file\n", name);
}
// A WAV's samples from a whole file in memory; null when it is not one.
Track* wav_from_memory(const u8* d, u32 size) {
    if (size < 12 || std::memcmp(d, "RIFF", 4) || std::memcmp(d + 8, "WAVE", 4)) return nullptr;
    bool fmt_ok = false;
    for (u32 at = 12; at + 8 <= size;) {
        const u8* ch = d + at;
        const u32 len = u32(ch[4]) | u32(ch[5]) << 8 | u32(ch[6]) << 16 | u32(ch[7]) << 24;
        if (!std::memcmp(ch, "fmt ", 4)) {
            if (len < 16 || at + 24 > size) break;
            const u8* fmt = ch + 8;
            fmt_ok = fmt[0] == 1 && fmt[1] == 0 && fmt[2] == 2 && fmt[3] == 0 &&
                     (u32(fmt[4]) | u32(fmt[5]) << 8 | u32(fmt[6]) << 16) == 44100 && fmt[14] == 16;
        } else if (!std::memcmp(ch, "data", 4)) {
            if (!fmt_ok || len > size - at - 8) break;
            Track* t = new Track;
            t->total = len / 4;
            t->samples = static_cast<int16_t*>(::operator new(t->total * 4u + 4u));
            std::memcpy(t->samples, ch + 8, t->total * 4u);
            return t;
        }
        at += 8 + len + (len & 1);
    }
    return nullptr;
}
#ifdef PUX_FLAC
// dr_flac's reading of a FLAC track's file.
size_t flac_read(void* f, void* out, size_t n) { return std::fread(out, 1, n, static_cast<std::FILE*>(f)); }
drflac_bool32 flac_seek(void* f, int offset, drflac_seek_origin origin) {
    const int how = origin == DRFLAC_SEEK_SET ? SEEK_SET : origin == DRFLAC_SEEK_CUR ? SEEK_CUR : SEEK_END;
    return std::fseek(static_cast<std::FILE*>(f), offset, how) == 0;
}
drflac_bool32 flac_tell(void* f, drflac_int64* at) {
    const long p = std::ftell(static_cast<std::FILE*>(f));
    if (p < 0) return DRFLAC_FALSE;
    *at = p;
    return DRFLAC_TRUE;
}
#endif
// A stream opened (fp or file set): its decoder, its length; false when it is not
// a stereo 44,100 Hz FLAC or Ogg Vorbis stream (the Track then freed by the caller).
bool open_stream(Track* t, u32 size) {
#ifdef PUX_FLAC
    if (t->fp) t->flac = drflac_open(flac_read, flac_seek, flac_tell, t->fp, nullptr);
    else if (size >= 4 && !std::memcmp(t->file, "fLaC", 4)) t->flac = drflac_open_memory(t->file, size, nullptr);
    if (t->flac) {
        if (t->flac->channels != 2 || t->flac->sampleRate != 44100 || t->flac->totalPCMFrameCount > 0xffffffffu / 4) return false;
        t->total = u32(t->flac->totalPCMFrameCount);
        return t->total > 0;
    }
#endif
#ifdef PUX_OGG
    if (t->file && size >= 4 && !std::memcmp(t->file, "OggS", 4)) {
        int error = 0;
        t->ogg = stb_vorbis_open_memory(t->file, int(size), &error, nullptr);
        if (!t->ogg) return false;
        const stb_vorbis_info info = stb_vorbis_get_info(t->ogg);
        t->total = stb_vorbis_stream_length_in_samples(t->ogg);  // from the last page's granule position
        return info.channels == 2 && info.sample_rate == 44100 && t->total > 0 && t->total <= 0xffffffffu / 4;
    }
#endif
    (void)t, (void)size;
    return false;
}
// The stream's next frames into the window's end: at most `want`, as many as the
// decoder gives (0 at the end or on an error).
u32 decode(Track* t, u32 want) {
    int16_t* to = t->samples + 2 * size_t(t->have);
#ifdef PUX_FLAC
    if (t->flac) return u32(drflac_read_pcm_frames_s16(t->flac, want, to));
#endif
#ifdef PUX_OGG
    if (t->ogg) return u32(stb_vorbis_get_samples_short_interleaved(t->ogg, 2, to, int(want * 2)));
#endif
    (void)to, (void)want;
    return 0;
}
bool seek(Track* t, u32 frame) {
#ifdef PUX_FLAC
    if (t->flac) return drflac_seek_to_pcm_frame(t->flac, frame);
#endif
#ifdef PUX_OGG
    if (t->ogg) return stb_vorbis_seek(t->ogg, frame) != 0;
#endif
    (void)t, (void)frame;
    return false;
}
// Frames from .. from + n of the track (n at least 1, from + n within its length):
// a WAV's in place; a stream's decoded into its window first, which keeps what it
// has from `from` on, decodes on from there (seeking when `from` is not where the
// decoder is) and grows to n frames when it must. Null when the stream fails.
const int16_t* frames_at(Track* t, u32 from, u32 n) {
    if (!t->stream()) return t->samples + 2 * size_t(from);
    const bool inside = t->have && from >= t->first && from < t->first + t->have;
    if (inside && from + n <= t->first + t->have) return t->samples + 2 * size_t(from - t->first);
    const u32 keep = inside ? t->first + t->have - from : 0;  // the window's frames from `from` on
    const int16_t* kept = t->samples + 2 * size_t(from - (inside ? t->first : from));
    if (n > t->room) {  // the first use, or a longer mix call: room for at least 16,384 frames
        const u32 room = n > 16384 ? n : 16384;
        auto* grown = static_cast<int16_t*>(std::malloc(size_t(room) * 4));
        if (!grown) return nullptr;
        if (keep) std::memcpy(grown, kept, size_t(keep) * 4);
        if (t->c_heap) std::free(t->samples);
        t->samples = grown, t->c_heap = true, t->room = room;
    } else if (keep) {
        std::memmove(t->samples, kept, size_t(keep) * 4);
    }
    t->first = from, t->have = keep;
    if (t->next != from + keep) {  // a play from elsewhere: the decoder seeks
        if (!seek(t, from + keep)) return nullptr;
        t->next = from + keep;
    }
    while (t->have < n) {
        const u32 want = t->room - t->have < t->total - t->next ? t->room - t->have : t->total - t->next;
        const u32 got = want ? decode(t, want) : 0;
        if (!got) {  // the stream ends early: silence for the rest
            std::memset(t->samples + 2 * size_t(t->have), 0, size_t(n - t->have) * 4);
            t->have = n, t->next = ~0u;
            break;
        }
        t->have += got, t->next += got;
    }
    return t->samples;
}
// A track from a whole file in memory (the reader's, malloc'd: kept by a stream,
// freed otherwise); null when it is none of the formats.
Track* from_memory(u8* d, u32 size, const char* name) {
    if (Track* t = wav_from_memory(d, size)) {
        std::free(d);
        return t;
    }
    Track* t = new Track;
    t->file = d;
    if (!open_stream(t, size)) {
        format_error(name);
        free_track(t);
        return nullptr;
    }
    return t;
}
// A whole file in memory (malloc), or null (the .ogg tracks).
[[maybe_unused]] u8* read_file(const char* path, u32* size) {
    std::FILE* f = std::fopen(path, "rb");
    if (!f) return nullptr;
    u8* d = nullptr;
    if (std::fseek(f, 0, SEEK_END) == 0) {
        const long n = std::ftell(f);
        if (n > 0 && std::fseek(f, 0, SEEK_SET) == 0 && (d = static_cast<u8*>(std::malloc(size_t(n))))) {
            if (std::fread(d, 1, size_t(n), f) == size_t(n)) *size = u32(n);
            else std::free(d), d = nullptr;
        }
    }
    std::fclose(f);
    return d;
}
// The track from TrackNN.flac (its file kept open, read as it plays), TrackNN.ogg
// (the file in memory: a few MB) or the reader, when there is no TrackNN.wav.
Track* load_other(u32 n) {
    char path[260];
#ifdef PUX_FLAC
    track_path(n, path, "flac");
    if (std::FILE* f = std::fopen(path, "rb")) {
        Track* t = new Track;
        t->fp = f;
        if (open_stream(t, 0)) return t;
        format_error(path);
        free_track(t);
        return nullptr;
    }
#endif
    u8* d = nullptr;
    u32 size = 0;
#ifdef PUX_OGG
    track_path(n, path, "ogg");
    d = read_file(path, &size);
#endif
    if (!d && g_reader) {
        track_path(n, path);
        if (!g_reader(n, &d, &size)) d = nullptr;
    }
    if (!d) return nullptr;
    return from_memory(d, size, path);
}
// A track file read whole (RIFF/WAVE, PCM 16-bit stereo 44,100 Hz); null when missing or another format.
Track* load(u32 n) {
    char path[260];
    track_path(n, path);
    std::FILE* f = std::fopen(path, "rb");
    if (!f) return load_other(n);
    Track* t = new Track;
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
                t->total = size / 4;
                t->samples = static_cast<int16_t*>(::operator new(t->total * 4u + 4u));
                ok = std::fread(t->samples, 4, t->total, f) == t->total;
                break;
            } else {
                std::fseek(f, long(size + (size & 1)), SEEK_CUR);
            }
        }
    }
    std::fclose(f);
    if (!ok) {
        std::fprintf(stderr, "music: %s: not a 16-bit stereo 44,100 Hz WAV\n", path);
        free_track(t);
        return nullptr;
    }
    return t;  // (the samples are little-endian, as on every target the port builds for)
}
// The track (loaded on first use: a WAV read whole, a stream opened; the two last
// used kept, plus one asked for its length only, freed when another is asked for).
Track* g_asked = nullptr;
u32 g_asked_number = 0;
Track* track(u32 n) {
    if (g_track && g_track_number == n) return g_track;
    if (g_spare && g_spare_number == n) return g_spare;
    if (g_asked && g_asked_number == n) return g_asked;
    free_track(g_asked);
    g_asked = load(n);
    g_asked_number = n;
    return g_asked;
}
// A track's length in sectors as MCI reports it: the last track one frame short (XP).
u32 length_sectors(const Track& t, u32 n) {
    const u32 s = t.total / kSectorFrames;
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
    const char* want = "cdaudio";
    bool same = type != nullptr;
    for (unsigned i = 0; same; ++i) {
        const char c = type[i] >= 'A' && type[i] <= 'Z' ? char(type[i] - 'A' + 'a') : type[i];
        if (c != want[i]) same = false;
        if (!want[i]) break;
    }
    if (!same || !g_rate || !g_folder[0]) return kErrInvalidDeviceName;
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
        Track* t = track(n);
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
    Track* t = track(n);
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
        if (t == g_spare) {  // the two kept swap
            g_spare = g_track;
            const u32 m = g_spare_number;
            g_spare_number = g_track_number, g_track_number = m;
        } else {  // the one asked for becomes the current, the current the spare
            if (t == g_asked) g_asked = nullptr, g_asked_number = 0;
            free_track(g_spare);
            g_spare = g_track, g_spare_number = g_track_number;
            g_track_number = n;
        }
        g_track = t;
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
// The device closed (the game's last call, at its exit): the tracks are let go, and
// with them the streamed tracks' open files (Windows cannot delete an open file).
u32 close() {
    stop();
    g_open = false;
    free_track(g_track), free_track(g_spare), free_track(g_asked);
    g_track = g_spare = g_asked = nullptr;
    g_track_number = g_spare_number = g_asked_number = 0;
    return 0;
}

#ifndef PUX_STANDALONE
// PUX_CDLOG=1 (ROADMAP 10.8.2): each MCI call on stderr with its arguments, its
// result and the time it took (a track's load among them), as "cd: <seconds since
// the first call> <call> ... = <result> [-> <value returned>] (<ms>)"; MCI_STATUS
// mode only when its answer changes (the game asks it every frame). The
// notifications too, when the game's thread takes them.
int g_log = -1;
std::chrono::steady_clock::time_point g_log_t0;
u32 g_log_mode = 0;
double log_seconds(std::chrono::steady_clock::time_point t) { return std::chrono::duration<double>(t - g_log_t0).count(); }
void log_call(std::chrono::steady_clock::time_point t0, u32 id, u32 msg, u32 flags, const u32* in, const u32* p, u32 r) {
    const auto t1 = std::chrono::steady_clock::now();
    const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    const char* what = msg == kOpen ? "open" : msg == kClose ? "close" : msg == kPlay ? "play" : msg == kStop ? "stop" : msg == kSet ? "set" : "status";
    char args[64] = "";
    if (msg == kStatus && in) {
        const char* item = in[2] == kItemLength ? "length" : in[2] == kItemPosition ? "position" : in[2] == kItemTracks ? "tracks" : in[2] == kItemMode ? "mode" : "?";
        if (in[2] == kItemMode) {
            if (r == 0 && p[1] == g_log_mode) return;
            if (r == 0) g_log_mode = p[1];
        }
        if (flags & kTrackFlag) std::snprintf(args, sizeof args, " %s of track %u", item, in[3]);
        else std::snprintf(args, sizeof args, " %s", item);
    } else if (msg == kPlay && in) {
        std::snprintf(args, sizeof args, "%s from %#x to %#x", (flags & kNotify) ? " notify" : "", (flags & kFrom) ? in[1] : 0,
                      (flags & kTo) ? in[2] : 0);
    } else if (msg == kSet && in) {
        std::snprintf(args, sizeof args, " time format %u", in[1]);
    }
    if (r == 0 && p && (msg == kStatus || msg == kOpen))
        std::fprintf(stderr, "cd: %9.3f %s %u%s = %#x -> %#x (%.2f ms)\n", log_seconds(t0), what, id, args, r, p[1], ms);
    else
        std::fprintf(stderr, "cd: %9.3f %s %u%s = %#x (%.2f ms)\n", log_seconds(t0), what, id, args, r, ms);
}
#endif

}  // namespace

void set_folder(const char* path) {
    Guard lock(g_mutex);
    unsigned i = 0;
    for (; path && path[i] && i < 240; ++i) g_folder[i] = path[i];
    g_folder[i] = 0;
    // Another folder: the tracks loaded from the last one are let go (the checks').
    g_playing = false;
    free_track(g_track), free_track(g_spare), free_track(g_asked);
    g_track = g_spare = g_asked = nullptr;
    g_track_number = g_spare_number = g_asked_number = 0;
}
void set_output(int rate) {
    Guard lock(g_mutex);
    g_rate = rate;
}
void set_reader(TrackReader r) {
    Guard lock(g_mutex);
    g_reader = r;
}
bool has_tracks() {
    Guard lock(g_mutex);
    if (!g_folder[0] && !g_reader) return false;
    for (u32 n = 1; n <= 99; ++n)
        if (exists(n)) return true;
    return false;
}
// The music added to the mix (the audio thread): the track at the CD volume,
// resampled linearly when the output is not 44,100 Hz.
void mix(float* out, int frames) {
    Guard lock(g_mutex);
    if (!g_playing || !g_track || !g_rate) return;
    const float gain = float(g_volume) / 65535.0f;
    const double step = 44100.0 / double(g_rate);
    // The frames this call reads, lo .. hi (a stream's decoded now, 10.8.2).
    const u32 lo = u32(g_pos);
    const int16_t* s = nullptr;
    if (lo < g_end) {
        const double last = g_pos + double(frames - 1) * step;
        const u32 hi = last + 2 < double(g_end) ? u32(last) + 2 : g_end;
        s = frames_at(g_track, lo, hi - lo);
        if (!s) {
            std::fprintf(stderr, "music: track %u: its decoding failed at frame %u\n", g_track_number, lo);
            g_playing = false;
            notify(kNotifyAborted);
            return;
        }
    }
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
            const float a = float(s[2 * (f0 - lo) + ch]) / 32768.0f, b = float(s[2 * (f1 - lo) + ch]) / 32768.0f;
            out[2 * i + ch] += (a + (b - a) * t) * gain;
        }
        g_pos += step;
    }
}
bool take_notify(u32* wnd, u32* reason) {
    Guard lock(g_mutex);
    if (!g_notify_due) return false;
    *wnd = g_notify_due_wnd, *reason = g_notify_due;
#ifndef PUX_STANDALONE
    if (g_log > 0)
        std::fprintf(stderr, "cd: %9.3f notify %s\n", log_seconds(std::chrono::steady_clock::now()),
                     *reason == kNotifySuccessful ? "successful" : *reason == kNotifySuperseded ? "superseded" : "aborted");
#endif
    g_notify_due = 0;
    g_notify_due_wnd = 0;
    return *wnd != 0;
}

namespace {
u32 mci_call(u32 id, u32 msg, u32 flags, u32* p) {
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


}  // namespace

u32 mci(u32 id, u32 msg, u32 flags, void* params) {
    Guard lock(g_mutex);
    u32* p = static_cast<u32*>(params);
#ifdef PUX_STANDALONE
    return mci_call(id, msg, flags, p);
#else
    if (g_log < 0) {
        const char* e = std::getenv("PUX_CDLOG");
        g_log = e && e[0] == '1';
        g_log_t0 = std::chrono::steady_clock::now();
    }
    if (!g_log) return mci_call(id, msg, flags, p);
    u32 in[4] = {};
    if (p) std::memcpy(in, p, sizeof in);
    const auto t0 = std::chrono::steady_clock::now();
    const u32 r = mci_call(id, msg, flags, p);
    log_call(t0, id, msg, flags, p ? in : nullptr, p, r);
    return r;
#endif
}
// The mixer: the CD line and its volume control (XP's ids), the value kept.
u32 line_info(void* line, u32 flags) {
    u32* l = static_cast<u32*>(line);  // MIXERLINEA: +0xc the line, +0x18 the component type
    if (flags != 3 || l[0] != 0xa8 || l[6] != kComponentCd) return 0x400;  // MIXERR_INVALLINE
    l[3] = kLine;
    return 0;
}
u32 line_controls(void* controls, u32 flags) {
    u32* c = static_cast<u32*>(controls);  // MIXERLINECONTROLSA: +4 line, +8 type, +0xc count, +0x10 size, +0x14 controls
    if (flags != 2 || c[1] != kLine || c[2] != kVolumeType || c[3] != 1 || c[4] != 0x94) return 0x401;  // MIXERR_INVALCONTROL
    u32* control = pux::cc::ptr_from_bits<u32>(c[5]);  // MIXERCONTROLA: +4 its id, +8 its type
    control[1] = kControl;
    control[2] = kVolumeType;
    return 0;
}
u32 set_details(sys::MixerDetails* d) {
    Guard lock(g_mutex);
    g_volume = *d->value > 0xffff ? 0xffff : *d->value;
    return 0;
}
u32 get_details(sys::MixerDetails* d) {
    Guard lock(g_mutex);
    *d->value = g_volume;
    return 0;
}

}  // namespace pux::pue2::game::cdemu
#endif
