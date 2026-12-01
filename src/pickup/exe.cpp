// exe::load for the standalone Pickup.exe (PUX_STANDALONE): the original's
// initialized data (.rdata 0x43d000, .data 0x441000 up to 0x44e000 with its
// zero-filled tail; src/game/exe.h) read from the copy of the original
// executable kept beside ours, PickupOriginal.exe. The same checks as the
// native build's (src/game/exe.cpp), plus the PT-BR build's size and link
// time stamp, through msvcrt's stdio.
#include "game/exe.h"

#include "game/crt.h"
#include "game/game.h"

extern "C" {
int __cdecl fseek(FILE*, long, int);
long __cdecl ftell(FILE*);
}

namespace pux::game::exe {

u8* g_copy = nullptr;

namespace {
// The PT-BR disc's Pickup.exe (Gugu Games, built 2002-10-15 14:18:03 UTC).
constexpr u32 kSize = 286720, kTimeStamp = 0x3dac4dcb;
u32 rd32(const u8* p) { return u32(p[0]) | u32(p[1]) << 8 | u32(p[2]) << 16 | u32(p[3]) << 24; }
}  // namespace

bool load(const char* path) {
    crt::File* f = crt::fopen(path, "rb");
    if (!f) return false;
    ::fseek(f, 0, 2);  // SEEK_END
    const long size = ::ftell(f);
    ::fseek(f, 0, 0);
    if (size != long(kSize)) {
        crt::fclose(f);
        return false;
    }
    u8* d = static_cast<u8*>(::operator new(kSize));
    const bool read = d && crt::fread(d, 1, kSize, f) == kSize;
    crt::fclose(f);
    bool ok = false;
    if (read && d[0] == 'M' && d[1] == 'Z') {
        const u32 pe = rd32(d + 0x3c);
        if (pe + 0x200 <= kSize && rd32(d + pe) == 0x4550 && rd32(d + pe + 8) == kTimeStamp && rd32(d + pe + 0x34) == 0x400000) {
            const unsigned nsec = d[pe + 6] | d[pe + 7] << 8, opt = d[pe + 20] | d[pe + 21] << 8;
            u8* copy = static_cast<u8*>(::operator new(kEnd - kFirst));
            if (copy) {
                crt::memset(copy, 0, kEnd - kFirst);
                bool rdata = false, data = false, bad = false;
                for (unsigned i = 0; i < nsec && !bad; ++i) {
                    const u8* s = d + pe + 24 + opt + 40 * i;
                    const u32 vsize = rd32(s + 8), va = 0x400000 + rd32(s + 12), rsize = rd32(s + 16), raw = rd32(s + 20);
                    const u32 n = rsize < vsize ? rsize : vsize;  // the bytes in the file
                    const u32 from = va > kFirst ? va : kFirst, to = va + n < kEnd ? va + n : kEnd;
                    if (from >= to) continue;
                    if (raw + n > kSize) {
                        bad = true;
                        break;
                    }
                    crt::memcpy(copy + (from - kFirst), d + raw + (from - va), to - from);
                    rdata |= va == 0x43d000, data |= va == 0x441000;
                }
                ok = rdata && data && !bad;
                if (ok)
                    g_copy = copy;
                else
                    ::operator delete(copy);
            }
        }
    }
    ::operator delete(d);
    return ok;
}

}  // namespace pux::game::exe
