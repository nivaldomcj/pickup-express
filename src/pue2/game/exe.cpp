#include "game/game.h"
#include "game/exe.h"

#if !defined(PUX_SUBST) && !defined(PUX_STANDALONE)  // the standalone exe: src/pickup/exe.cpp
#include <cstdio>
#include <cstring>
#include <vector>

namespace pux::pue2::game::exe {

u8* g_copy = nullptr;

bool load(const char* path) {
    std::FILE* f = std::fopen(path, "rb");
    if (!f) return false;
    std::vector<u8> d;
    u8 buf[65536];
    for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) d.insert(d.end(), buf, buf + n);
    std::fclose(f);
    auto rd32 = [&](size_t o) { u32 v; std::memcpy(&v, &d[o], 4); return v; };
    if (d.size() < 0x400 || d[0] != 'M' || d[1] != 'Z') return false;
    const u32 pe = rd32(0x3c);
    if (pe + 0x200 > d.size() || rd32(pe + 0x34) != 0x400000) return false;
    if (rd32(pe + 8) != 0x3bd68527) return false;  // PUE2's PE time stamp (PUE1 has the same sections)
    const unsigned nsec = d[pe + 6] | d[pe + 7] << 8, opt = d[pe + 20] | d[pe + 21] << 8;
    g_copy = static_cast<u8*>(::operator new(kEnd - kFirst));  // the arena
    std::memset(g_copy, 0, kEnd - kFirst);
    bool rdata = false, data = false;
    for (unsigned i = 0; i < nsec; ++i) {
        const size_t s = pe + 24 + opt + 40 * i;
        const u32 vsize = rd32(s + 8), va = 0x400000 + rd32(s + 12), rsize = rd32(s + 16), raw = rd32(s + 20);
        const u32 n = rsize < vsize ? rsize : vsize;  // the bytes in the file
        const u32 from = va > kFirst ? va : kFirst, to = va + n < kEnd ? va + n : kEnd;  // their part in kFirst..kEnd
        if (from >= to) continue;
        if (raw + n > d.size()) return false;
        std::memcpy(g_copy + (from - kFirst), &d[raw + (from - va)], to - from);
        rdata |= va == 0x43c000, data |= va == 0x440000;  // PUE2's, as PUE1's (PT-BR: 0x43d000, 0x441000)
    }
    return rdata && data;
}

}  // namespace pux::pue2::game::exe
#endif
