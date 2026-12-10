// pux-exe-data-check: pux-exe.dat (ROADMAP 10.6.1, formats/exe_data.h,
// docs/formats/pux-exe-dat.md) on the player's discs. For each folder (a disc
// tree, or an installed copy that still has its exe): the exe's release by its
// SHA-256, its window, written as pux-exe.dat and read back the same, byte for
// byte; then the file refused when a byte of the window, the release, the window's
// bounds, the exe's SHA-256 or the version changes, when it is cut short or has a
// byte too many, and when the game code of another release asks for it. With
// --dat, a folder made by pux-install: its pux-exe.dat must be the one this
// check writes from <exe folder>'s exe, and its pux-icon.ico must give the
// window the exe's icon images (pux-game's set_icon), pixel for pixel.
//
//   pux-exe-data-check <disc folder>...
//   pux-exe-data-check --dat <game folder> <exe folder>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "formats/exe_data.h"
#include "formats/exe_icon.h"
#include "formats/files.h"

namespace xd = pux::exe_data;

namespace {

int g_bad = 0;
void check(bool ok, const std::string& what) {
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++g_bad;
}

bool refused(const std::vector<uint8_t>& dat, const std::string& what) {
    const xd::Release* r = nullptr;
    std::vector<uint8_t> w;
    std::string why;
    const bool no = !xd::window_of_dat(dat, r, w, why);
    check(no, what + (no ? ": refused (" + why + ")" : ": accepted"));
    return no;
}

// The window from the folder's exe, or null.
const xd::Release* exe_window(const std::string& dir, std::vector<uint8_t>& exe, std::vector<uint8_t>& w) {
    const xd::Source s = xd::read(xd::exe_in(dir));
    if (!s.found || s.dat) return check(false, s.path.string() + ": no exe"), nullptr;
    const xd::Release* r = xd::release_of(s);
    if (!r) return check(false, s.path.string() + ": an exe the port does not know"), nullptr;
    std::string why;
    check(xd::window(s, *r, w, why), s.path.string() + ": " + r->name + ", window " + std::to_string(w.size()) + " bytes");
    exe = s.bytes;
    return r;
}

void disc(const std::string& dir) {
    std::printf("%s\n", dir.c_str());
    std::vector<uint8_t> exe, w;
    const xd::Release* r = exe_window(dir, exe, w);
    if (!r) return;
    const std::string sha = xd::sha256_hex(exe.data(), exe.size());
    const std::vector<uint8_t> dat = xd::dat_file(*r, sha, w);
    check(dat.size() == xd::kHeader + (r->end - r->first), "pux-exe.dat " + std::to_string(dat.size()) + " bytes");
    {
        const xd::Release* back = nullptr;
        std::vector<uint8_t> w2;
        std::string why;
        check(xd::window_of_dat(dat, back, w2, why) && back == r && w2 == w, "read back: the same release and window" + (why.empty() ? "" : " (" + why + ")"));
    }
    // Every release's game code: only its own takes the file, and takes the exe the same way.
    xd::Source as_dat{"pux-exe.dat", true, true, dat}, as_exe{"exe", false, true, exe};
    for (const xd::Release& k : xd::releases()) {
        std::vector<uint8_t> a, b;
        std::string why_a, why_b;
        const bool from_dat = xd::window(as_dat, k, a, why_a), from_exe = xd::window(as_exe, k, b, why_b);
        if (&k == r) {
            check(from_dat && from_exe && a == b && a == w, std::string(k.key) + "'s code: the window from the file and from the exe the same");
        } else {
            check(!from_dat, std::string(k.key) + "'s code refuses the file (" + why_a + ")");
            check(!from_exe, std::string(k.key) + "'s code refuses the exe (" + why_b + ")");
        }
    }
    check(xd::release_of(as_dat) == r && xd::release_of(as_exe) == r, "release_of: the same for the file and the exe");
    // Changed files.
    std::vector<uint8_t> d = dat;
    d[xd::kHeader + w.size() / 2] ^= 1;
    refused(d, "a window byte changed");
    d = dat, d[xd::kHeader] ^= 0x80;
    refused(d, "the window's first byte changed");
    d = dat, d.pop_back();
    refused(d, "cut short by a byte");
    d = dat, d.push_back(0);
    refused(d, "a byte too many");
    d = dat, d.resize(xd::kHeader - 1);
    refused(d, "only part of the header");
    d = dat, d[0] = 'Q';
    refused(d, "another magic");
    d = dat, d[8] = 2;
    refused(d, "another format version");
    d = dat, d[12] = uint8_t(r->id == 1 ? 2 : 1);
    refused(d, "another release's id");
    d = dat, d[12] = 9;
    refused(d, "an unknown release");
    d = dat, d[17] ^= 0x10;
    refused(d, "another window start");
    d = dat, d[24] = d[24] == '0' ? '1' : '0';
    refused(d, "another exe's SHA-256");
    d = dat, d[88] = d[88] == '0' ? '1' : '0';
    refused(d, "another window SHA-256");
    // An exe with its time stamp changed: PUE2's is checked, so it is refused for PUE2.
    if (r->stamp) {
        std::vector<uint8_t> e = exe, x;
        const uint32_t pe = uint32_t(e[0x3c]) | uint32_t(e[0x3d]) << 8;
        e[pe + 8] ^= 1;
        check(!xd::window_of_exe(e, *r, x), "the exe with another PE time stamp refused");
    }
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 4 && std::strcmp(argv[1], "--dat") == 0) {
        std::printf("%s against %s\n", argv[2], argv[3]);
        std::vector<uint8_t> exe, w;
        const xd::Release* r = exe_window(argv[3], exe, w);
        if (r) {
            const xd::Source s = xd::read(argv[2]);
            check(s.found && s.dat, s.path.string() + ": a pux-exe.dat");
            check(s.bytes == xd::dat_file(*r, xd::sha256_hex(exe.data(), exe.size()), w), "byte for byte the one this check writes");
            const std::vector<pux::IconImage> want = pux::exe_icons(exe);
            std::vector<pux::IconImage> got;
            try {
                got = pux::ico_icons(pux::read_file(std::string(argv[2]) + "/pux-icon.ico"));
            } catch (...) {
            }
            bool same = !want.empty() && got.size() == want.size();
            for (size_t i = 0; same && i < got.size(); ++i) same = got[i].w == want[i].w && got[i].h == want[i].h && got[i].rgba == want[i].rgba;
            check(same, "pux-icon.ico: " + std::to_string(got.size()) + " images, the exe's " + std::to_string(want.size()) + ", pixel for pixel");
        }
    } else if (argc >= 2 && argv[1][0] != '-') {
        for (int i = 1; i < argc; ++i) disc(argv[i]);
    } else {
        std::fprintf(stderr, "usage: %s <disc folder>...\n       %s --dat <game folder> <exe folder>\n", argv[0], argv[0]);
        return 2;
    }
    std::printf("%s\n", g_bad ? "FAILED" : "all ok");
    return g_bad ? 1 : 0;
}
