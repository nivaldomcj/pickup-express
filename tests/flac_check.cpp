// pux-flac-check <track.flac> <track.wav>: decodes the FLAC file as the game does
// (dr_flac, cmake/flac.cmake) and compares it with the WAV pux-install --music=wav
// writes from the same image (ROADMAP 10.8.1): STREAMINFO's frame count, 16-bit
// stereo 44,100 Hz, and every sample, which must be equal (FLAC is lossless). The
// samples are decoded in pieces, as the game plays them, then once more after a
// seek to the middle.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "dr_flac.h"

namespace {

std::vector<unsigned char> read(const char* path) {
    std::vector<unsigned char> d;
    std::FILE* f = std::fopen(path, "rb");
    if (!f) return d;
    unsigned char b[65536];
    for (size_t n; (n = std::fread(b, 1, sizeof b, f)) > 0;) d.insert(d.end(), b, b + n);
    std::fclose(f);
    return d;
}

// The WAV's samples: its "data" chunk (any header length).
bool wav_samples(const std::vector<unsigned char>& w, const int16_t** s, size_t* frames) {
    if (w.size() < 12 || std::memcmp(w.data(), "RIFF", 4) || std::memcmp(w.data() + 8, "WAVE", 4)) return false;
    for (size_t at = 12; at + 8 <= w.size();) {
        const uint32_t len = uint32_t(w[at + 4]) | uint32_t(w[at + 5]) << 8 | uint32_t(w[at + 6]) << 16 | uint32_t(w[at + 7]) << 24;
        if (!std::memcmp(w.data() + at, "data", 4)) {
            if (len > w.size() - at - 8) return false;
            *s = reinterpret_cast<const int16_t*>(w.data() + at + 8);
            *frames = len / 4;
            return true;
        }
        at += 8 + size_t(len) + (len & 1);
    }
    return false;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: pux-flac-check <track.flac> <track.wav>\n");
        return 2;
    }
    const std::vector<unsigned char> flac = read(argv[1]), wav = read(argv[2]);
    const int16_t* w = nullptr;
    size_t wav_frames = 0;
    if (flac.empty() || !wav_samples(wav, &w, &wav_frames)) {
        std::fprintf(stderr, "pux-flac-check: cannot read the files\n");
        return 1;
    }
    drflac* d = drflac_open_memory(flac.data(), flac.size(), nullptr);
    if (!d) {
        std::fprintf(stderr, "pux-flac-check: %s: not a FLAC file\n", argv[1]);
        return 1;
    }
    const uint64_t frames = d->totalPCMFrameCount;
    bool ok = d->channels == 2 && d->sampleRate == 44100 && d->bitsPerSample == 16 && frames == wav_frames;
    // In pieces of 4,096 frames (about the game's mix calls, 10.8.2), then from the middle.
    std::vector<int16_t> buf(4096 * 2);
    uint64_t done = 0, first_diff = UINT64_MAX;
    while (ok) {
        const uint64_t n = drflac_read_pcm_frames_s16(d, 4096, buf.data());
        if (!n) break;
        if (done + n > wav_frames) {
            ok = false;
            break;
        }
        if (first_diff == UINT64_MAX && std::memcmp(buf.data(), w + 2 * done, size_t(n) * 4))
            for (uint64_t i = 0; i < n * 2 && first_diff == UINT64_MAX; ++i)
                if (buf[i] != w[2 * done + i]) first_diff = done + i / 2;
        done += n;
    }
    ok = ok && done == wav_frames && first_diff == UINT64_MAX;
    bool seek_ok = false;
    if (ok) {
        const uint64_t mid = frames / 2 + 12345 % (frames / 2 + 1);
        const uint64_t n = drflac_seek_to_pcm_frame(d, mid) ? drflac_read_pcm_frames_s16(d, 4096, buf.data()) : 0;
        seek_ok = n > 0 && !std::memcmp(buf.data(), w + 2 * mid, size_t(n) * 4);
        ok = seek_ok;
    }
    std::printf("%s: %llu frames (STREAMINFO), %u channels, %u Hz, %u bits; WAV %zu frames; decoded %llu frames, %s; seek: %s: %s\n",
                argv[1], static_cast<unsigned long long>(frames), unsigned(d->channels), unsigned(d->sampleRate), unsigned(d->bitsPerSample),
                wav_frames, static_cast<unsigned long long>(done),
                first_diff == UINT64_MAX ? "every sample equal" : "a sample differs", seek_ok ? "equal" : "not checked or different",
                ok ? "ok" : "DIFFERENT");
    if (first_diff != UINT64_MAX) std::printf("  first difference at frame %llu\n", static_cast<unsigned long long>(first_diff));
    drflac_close(d);
    return ok ? 0 : 1;
}
