// pux-oggenc: one CD-audio track of the player's image to Ogg Vorbis (ROADMAP
// 10.7.5, docs/game/cd-music.md). The web page runs it in a worker on the dropped
// image's files, with the track's spans as `pux-install --music-spans` prints them;
// the game plays the result as Music/TrackNN.ogg (stb_vorbis).
//
//   pux-oggenc <out.ogg> <quality> (<file> <offset> <bytes> <big-endian 0|1>)...
//
// quality: libvorbis's VBR quality, -0.1 .. 1 (0.6: about 192 kbps for CD audio).
// A span's file "-": that many bytes of silence. The samples: 16-bit stereo 44,100 Hz,
// little-endian unless big-endian is 1. Prints "progress <percent>" as it goes.
#include <vorbis/vorbisenc.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace {

[[noreturn]] void fail(const std::string& why) {
    std::fprintf(stderr, "pux-oggenc: %s\n", why.c_str());
    std::exit(1);
}

struct Span {
    std::string file;
    unsigned long long offset, bytes;
    bool big_endian;
};

struct Out {
    std::FILE* f;
    void page(const ogg_page& og) {
        if (std::fwrite(og.header, 1, size_t(og.header_len), f) != size_t(og.header_len) ||
            std::fwrite(og.body, 1, size_t(og.body_len), f) != size_t(og.body_len))
            fail("write failed (disk full?)");
    }
};

}  // namespace

int main(int argc, char** argv) {
    if (argc < 7 || (argc - 3) % 4 != 0) {
        std::fprintf(stderr,
                     "usage: pux-oggenc <out.ogg> <quality> (<file> <offset> <bytes> <big-endian 0|1>)...\n"
                     "  a span's file \"-\": silence\n");
        return 2;
    }
    const float quality = float(std::atof(argv[2]));
    std::vector<Span> spans;
    unsigned long long total = 0;
    for (int i = 3; i + 3 < argc; i += 4) {
        Span s{argv[i], std::strtoull(argv[i + 1], nullptr, 10), std::strtoull(argv[i + 2], nullptr, 10),
               std::strcmp(argv[i + 3], "1") == 0};
        if (s.bytes % 4) fail("a span's bytes are not whole stereo 16-bit frames");
        total += s.bytes;
        spans.push_back(s);
    }

    vorbis_info vi;
    vorbis_info_init(&vi);
    if (vorbis_encode_init_vbr(&vi, 2, 44100, quality)) fail("libvorbis refuses quality " + std::string(argv[2]));
    vorbis_comment vc;
    vorbis_comment_init(&vc);
    vorbis_comment_add_tag(&vc, "ENCODER", "pux-oggenc");
    vorbis_dsp_state vd;
    vorbis_block vb;
    vorbis_analysis_init(&vd, &vi);
    vorbis_block_init(&vd, &vb);
    ogg_stream_state os;
    ogg_stream_init(&os, 0x50555800);  // a fixed serial: the same input, the same file

    Out out{std::fopen(argv[1], "wb")};
    if (!out.f) fail(std::string(argv[1]) + ": cannot be written");
    {
        ogg_packet h, hc, hcode;
        vorbis_analysis_headerout(&vd, &vc, &h, &hc, &hcode);
        ogg_stream_packetin(&os, &h);
        ogg_stream_packetin(&os, &hc);
        ogg_stream_packetin(&os, &hcode);
        ogg_page og;
        while (ogg_stream_flush(&os, &og)) out.page(og);
    }
    auto drain = [&] {
        ogg_packet op;
        ogg_page og;
        while (vorbis_analysis_blockout(&vd, &vb) == 1) {
            vorbis_analysis(&vb, nullptr);
            vorbis_bitrate_addblock(&vb);
            while (vorbis_bitrate_flushpacket(&vd, &op)) {
                ogg_stream_packetin(&os, &op);
                while (ogg_stream_pageout(&os, &og)) out.page(og);
            }
        }
    };

    constexpr unsigned kFrames = 8192;
    std::vector<uint8_t> buf(kFrames * 4);
    unsigned long long done = 0;
    int shown = -1;
    for (const Span& s : spans) {
        std::FILE* in = nullptr;
        if (s.file != "-") {
            in = std::fopen(s.file.c_str(), "rb");
            if (!in) fail(s.file + ": cannot be read");
            if (std::fseek(in, long(s.offset), SEEK_SET) != 0) fail(s.file + ": cannot seek");
        }
        for (unsigned long long left = s.bytes; left;) {
            const unsigned n = unsigned(left < buf.size() ? left : buf.size());
            if (in) {
                if (std::fread(buf.data(), 1, n, in) != n) fail(s.file + ": ends early");
                if (s.big_endian)
                    for (unsigned i = 0; i + 1 < n; i += 2) std::swap(buf[i], buf[i + 1]);
            } else {
                std::memset(buf.data(), 0, n);
            }
            const unsigned frames = n / 4;
            float** pcm = vorbis_analysis_buffer(&vd, int(frames));
            for (unsigned i = 0; i < frames; ++i) {
                const uint8_t* p = buf.data() + 4 * i;
                pcm[0][i] = float(int16_t(uint16_t(p[0] | p[1] << 8))) / 32768.0f;
                pcm[1][i] = float(int16_t(uint16_t(p[2] | p[3] << 8))) / 32768.0f;
            }
            vorbis_analysis_wrote(&vd, int(frames));
            drain();
            left -= n;
            done += n;
            const int pct = int(done * 100 / (total ? total : 1));
            if (pct / 5 != shown / 5) {
                std::printf("progress %d\n", pct);
                std::fflush(stdout);
                shown = pct;
            }
        }
        if (in) std::fclose(in);
    }
    vorbis_analysis_wrote(&vd, 0);
    drain();
    {
        ogg_page og;
        while (ogg_stream_flush(&os, &og)) out.page(og);
    }
    if (std::fclose(out.f) != 0) fail(std::string(argv[1]) + ": write failed");
    ogg_stream_clear(&os);
    vorbis_block_clear(&vb);
    vorbis_dsp_clear(&vd);
    vorbis_comment_clear(&vc);
    vorbis_info_clear(&vi);
    std::printf("done %llu frames\n", total / 4);
    return 0;
}
