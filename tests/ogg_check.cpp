// pux-ogg-check <track.ogg> <track.wav>: decodes the Ogg Vorbis file as the game
// does (stb_vorbis_decode_memory, cmake/vorbis.cmake) and compares it with the WAV
// pux-install writes from the same image: the length in frames (equal: ok) and the
// signal-to-noise ratio of the decoded samples (ROADMAP 10.7.5). And as the game
// streams it (10.8.2): the length from the last page equal to the decoded length,
// and the frames after a seek to the middle equal to the whole decode's.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#define STB_VORBIS_HEADER_ONLY
#define STB_VORBIS_NO_PUSHDATA_API
#define STB_VORBIS_NO_STDIO
#include "stb_vorbis.c"  // its declarations only (cmake/vorbis.cmake)

static std::vector<unsigned char> read(const char* path) {
    std::vector<unsigned char> d;
    std::FILE* f = std::fopen(path, "rb");
    if (!f) return d;
    unsigned char b[65536];
    for (size_t n; (n = std::fread(b, 1, sizeof b, f)) > 0;) d.insert(d.end(), b, b + n);
    std::fclose(f);
    return d;
}

int main(int argc, char** argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: pux-ogg-check <track.ogg> <track.wav>\n");
        return 2;
    }
    const std::vector<unsigned char> ogg = read(argv[1]), wav = read(argv[2]);
    if (ogg.empty() || wav.size() < 44) {
        std::fprintf(stderr, "pux-ogg-check: cannot read the files\n");
        return 1;
    }
    int channels = 0, rate = 0;
    short* out = nullptr;
    const int frames = stb_vorbis_decode_memory(ogg.data(), int(ogg.size()), &channels, &rate, &out);
    // pux-install's WAVs: a 44-byte header, then the samples
    const size_t wav_frames = (wav.size() - 44) / 4;
    const int16_t* w = reinterpret_cast<const int16_t*>(wav.data() + 44);
    double signal = 0, noise = 0;
    const size_t n = frames > 0 ? std::min(size_t(frames), wav_frames) * 2 : 0;
    for (size_t i = 0; i < n; ++i) {
        const double a = w[i], d = double(out[i]) - a;
        signal += a * a;
        noise += d * d;
    }
    // Streamed: the length without decoding, then a seek.
    bool stream_ok = false;
    unsigned stream_length = 0;
    int error = 0;
    if (stb_vorbis* v = stb_vorbis_open_memory(ogg.data(), int(ogg.size()), &error, nullptr)) {
        stream_length = stb_vorbis_stream_length_in_samples(v);
        const unsigned mid = unsigned(frames / 2 + 1234);
        short buf[4096 * 2];
        const int got = stb_vorbis_seek(v, mid) ? stb_vorbis_get_samples_short_interleaved(v, 2, buf, 4096 * 2) : 0;
        stream_ok = frames > 0 && stream_length == unsigned(frames) && got == 4096 && !std::memcmp(buf, out + 2 * size_t(mid), sizeof buf);
        stb_vorbis_close(v);
    }
    std::free(out);
    const double snr = noise > 0 ? 10 * std::log10(signal / noise) : 999;
    const bool ok = frames > 0 && channels == 2 && rate == 44100 && size_t(frames) == wav_frames && stream_ok;
    std::printf("%s: %d frames, %d channels, %d Hz; WAV %zu frames; SNR %.1f dB; streamed: length %u, seek %s: %s\n", argv[1], frames,
                channels, rate, wav_frames, snr, stream_length, stream_ok ? "equal" : "DIFFERENT", ok ? "ok" : "DIFFERENT");
    return ok ? 0 : 1;
}
