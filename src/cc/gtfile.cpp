// Cc.dll's image files (gtimage.h): GtImage's .gti load and save, its file
// helpers, GtTga and GtPict, following the original's code (addresses below;
// docs/port/cc-replacement.md, "Step 4.6.2.2"; docs/engine/engine-cc.md, "Image files").
#include "gtimage.h"

#include "ccstream.h"
#include "probe.h"
#include "runtime.h"

extern "C" {
FILE* __cdecl fopen(const char* path, const char* mode);
int __cdecl fclose(FILE* f);
unsigned __cdecl fread(void* dst, unsigned size, unsigned n, FILE* f);
unsigned __cdecl fwrite(const void* src, unsigned size, unsigned n, FILE* f);
int __cdecl fseek(FILE* f, long off, int origin);
long __cdecl ftell(FILE* f);
int __cdecl remove(const char* path);
int __cdecl rename(const char* from, const char* to);
int __cdecl sprintf(char* buf, const char* fmt, ...);
CC_IMPORT void __stdcall OutputDebugStringA(const char* s);
}

namespace {
using u8 = unsigned char;
constexpr unsigned kMagic = 0x6d497447;  // "GtIm"
constexpr unsigned kVersion = 4;
constexpr unsigned kCrc = 0x30435243;    // "CRC0"
constexpr unsigned kImage = 0x67616d49;  // "Imag"

inline u8* alloc(unsigned n) { return static_cast<u8*>(::operator new(n)); }
inline void release(void* p) { ::operator delete(p); }
inline void destroy(GtImage* d) {
    d->GtImage::~GtImage();
    ::operator delete(d);
}
// The original's inlined helpers: 0 without a file.
inline unsigned rd(FILE* f) {
    unsigned v = 0;
    if (!f) return 0;
    fread(&v, 4, 1, f);
    return v;
}
inline void wr(FILE* f, unsigned v) {
    if (f) fwrite(&v, 4, 1, f);
}
inline int tell(FILE* f) { return f ? int(ftell(f)) : 0; }
inline int size_of(FILE* f) {
    if (!f) return 0;
    const long at = ftell(f);
    fseek(f, 0, 2);
    const long n = ftell(f);
    fseek(f, at, 0);
    return int(n);
}
inline void copy_bytes(FILE* in, FILE* out, int n) {
    if (!in || !out) return;
    void* const b = ::operator new(unsigned(n));
    if (!b) return;
    fread(b, 1, unsigned(n), in);
    fwrite(b, 1, unsigned(n), out);
    ::operator delete(b);
}
// Opens a .gti file for rewriting: a valid one is read and a temporary
// (its name + ".$$$") written, anything else is overwritten.
bool open_rewrite(Ptr32<FILE>& in, Ptr32<FILE>& out, char* file, char* tmp) {
    in = fopen(file, "rb");
    FILE* o;
    if (!in) {
        o = fopen(file, "wb");
    } else {
        unsigned m = 0;
        fread(&m, 4, 1, in);
        if (m == kMagic && in && (fread(&m, 4, 1, in), m == kVersion)) {
            int i = 0;
            do tmp[i] = file[i];
            while (file[i++]);
            const char ext[5] = {'.', '$', '$', '$', 0};
            for (int k = 0; k < 5; ++k) tmp[i - 1 + k] = ext[k];
            o = fopen(tmp, "wb");
        } else {
            fclose(in);
            in = nullptr;
            o = fopen(file, "wb");
        }
    }
    out = o;
    if (!o) {
        if (in) {
            fclose(in);
            in = nullptr;
        }
        return false;
    }
    return true;
}
void close_rewrite(Ptr32<FILE>& in, Ptr32<FILE>& out, char* file, char* tmp) {
    if (!in) {
        fclose(out);
        out = nullptr;
        return;
    }
    fclose(in);
    in = nullptr;
    fclose(out);
    out = nullptr;
    remove(file);
    rename(tmp, file);
}
// Checks the header of the file just opened; closes it if wrong.
bool header_ok(Ptr32<FILE>& in) {
    unsigned m = 0;
    fread(&m, 4, 1, in);
    if (m == kMagic && in && (fread(&m, 4, 1, in), m == kVersion)) return true;
    return false;
}
}  // namespace

// ---- the file helpers (in: +0x48, out: +0x4c) -----------------------------------------
//
// The value read goes into a slot that holds this (the original's push ecx),
// so a read past the end gives this's bytes.

int GtImage::ReadInt() {  // 0x10044dc0
    if (!in) return 0;
    unsigned v = unsigned(reinterpret_cast<__UINTPTR_TYPE__>(this));
    fread(&v, 4, 1, in);
    return int(v);
}
short GtImage::ReadShort() {  // 0x10044df0
    if (!in) return 0;
    unsigned v = unsigned(reinterpret_cast<__UINTPTR_TYPE__>(this));
    fread(reinterpret_cast<u8*>(&v) + 2, 2, 1, in);
    return short(v >> 16);
}
char GtImage::ReadChar() {  // 0x10044e20
    if (!in) return 0;
    unsigned v = unsigned(reinterpret_cast<__UINTPTR_TYPE__>(this));
    fread(reinterpret_cast<u8*>(&v) + 3, 1, 1, in);
    return char(v >> 24);
}
void GtImage::ReadBlock(void* dst, int n) {  // 0x10044e50
    if (in) fread(dst, 1, unsigned(n), in);
}
int GtImage::GetPos() { return in ? int(ftell(in)) : 0; }  // 0x10044e70
void GtImage::SetPos(int p) {                               // 0x10044e90
    if (in) fseek(in, p, 0);
}
int GtImage::GetSize() { return size_of(in); }  // 0x10044eb0
void GtImage::WriteInt(int v) {                // 0x10044f00
    if (out) fwrite(&v, 4, 1, out);
}
void GtImage::WriteShort(short v) {  // 0x10044f20
    if (out) fwrite(&v, 2, 1, out);
}
void GtImage::WriteChar(char v) {  // 0x10044f40
    if (out) fwrite(&v, 1, 1, out);
}
void GtImage::WriteBlock(void* src, int n) {  // 0x10044f60
    if (out) fwrite(src, 1, unsigned(n), out);
}
void GtImage::CopyInt() {  // 0x10044f80
    if (!in || !out) return;
    unsigned v = unsigned(reinterpret_cast<__UINTPTR_TYPE__>(this));
    fread(&v, 4, 1, in);
    fwrite(&v, 4, 1, out);
}
void GtImage::CopyShort() {  // 0x10044fc0
    if (!in || !out) return;
    unsigned v = unsigned(reinterpret_cast<__UINTPTR_TYPE__>(this));
    fread(reinterpret_cast<u8*>(&v) + 2, 2, 1, in);
    fwrite(reinterpret_cast<u8*>(&v) + 2, 2, 1, out);
}
void GtImage::CopyChar() {  // 0x10045000
    if (!in || !out) return;
    unsigned v = unsigned(reinterpret_cast<__UINTPTR_TYPE__>(this));
    fread(reinterpret_cast<u8*>(&v) + 3, 1, 1, in);
    fwrite(reinterpret_cast<u8*>(&v) + 3, 1, 1, out);
}
void GtImage::CopyBlock(int n) { copy_bytes(in, out, n); }  // 0x10045040

// ---- .gti files ---------------------------------------------------------------------
//
// "GtIm", 4, then chunks {id, length, data}: "CRC0" (the checksum) and "Imag"
// (format, width, height, palette entries, levels, the palette, the levels'
// pixels), one per format.

bool GtImage::IsValid(char* file) {  // 0x10040b70
    in = fopen(file, "rb");
    if (!in) return false;
    const bool ok = header_ok(in);
    fclose(in);
    in = nullptr;
    return ok;
}
bool GtImage::FormatAvailable(char* file, GT_FMT f) {  // 0x100409c0
    bool found = false;
    in = fopen(file, "rb");
    if (!in) return found;
    if (header_ok(in)) {
        const int size = size_of(in);
        for (;;) {
            if (size <= tell(in)) break;
            const unsigned id = rd(in);
            const int len = int(rd(in));
            const int here = tell(in);
            if (id == kImage && GT_FMT(rd(in)) == f) {
                found = true;
                break;
            }
            if (in) fseek(in, here + len, 0);
        }
    }
    fclose(in);
    in = nullptr;
    return found;
}
// 0x10040790: the saved checksum, or (none, or 0) that of the image loaded
// as ARGB8888.
unsigned GtImage::LoadChecksum(char* file) {
    in = fopen(file, "rb");
    if (!in) return 0;
    if (!header_ok(in)) {
        fclose(in);
        in = nullptr;
        return 0;
    }
    const int size = size_of(in);
    unsigned crc = 0;
    bool saved = false;
    while (tell(in) < size) {
        const unsigned id = rd(in);
        const int len = int(rd(in));
        const int here = tell(in);
        if (id == kCrc) {
            saved = true;
            break;
        }
        if (in) fseek(in, here + len, 0);
    }
    if (saved) crc = rd(in);
    if (!crc) {
        GtImage img;
        img.LoadAs(file, GT_FMT_ARGB8888, false, true);
        if (!img.checksum) img.checksum = img.GetCRC();
        crc = img.checksum;
    }
    fclose(in);
    in = nullptr;
    return crc;
}
// 0x10040c00: the chunk in format f; else (any) the ARGB8888 or RGB888 one
// converted. A missing checksum is then generated (check), with a debug
// message.
bool GtImage::LoadAs(char* file, GT_FMT f, bool check, bool any) {
    CC_PROBE(GtImageLoadAs);
    in = fopen(file, "rb");
    if (!in) return false;
    if (!header_ok(in)) {
        fclose(in);
        in = nullptr;
        return false;
    }
    const int size = size_of(in);
    unsigned crc = 0;
    int at = 0;
    while (tell(in) < size) {
        const unsigned id = rd(in);
        const int len = int(rd(in));
        const int here = tell(in);
        if (id == kCrc) crc = rd(in);
        else if (id == kImage && GT_FMT(rd(in)) == f) at = here;
        if (in) fseek(in, here + len, 0);
    }
    if (at) {
        Free();
        if (in) fseek(in, at, 0);
        format = GT_FMT(rd(in));
        width = int(rd(in));
        height = int(rd(in));
        palette_size = int(rd(in));
        levels = int(rd(in));
        checksum = crc;
        if (palette_size) {
            palette = reinterpret_cast<CcColorInt*>(alloc(unsigned(palette_size) << 2));
            for (int i = 0; i < palette_size; ++i) palette[i].value = rd(in);
        }
        merged = 1;
        level[0] = alloc(unsigned(GetImageSize(-0x100)));
        int offset = 0;
        for (int k = 0; k < levels; ++k) {
            const int n = GetImageSize(k);
            if (n) {
                u8* const p = level[0] + offset;
                level[k] = p;
                if (in) fread(p, 1, unsigned(n), in);
                offset += n;
            }
        }
        fclose(in);
        in = nullptr;
        if (check && !checksum) {
            char text[256];
            sprintf(text, "Performance: %s doesn't contain a saved checksum, generating.\n", file);
            OutputDebugStringA(text);
            checksum = LoadChecksum(file);
        }
        return true;
    }
    fclose(in);
    in = nullptr;
    if (!any) return false;
    if (!LoadAs(file, GT_FMT_ARGB8888, check, false) && !LoadAs(file, GT_FMT_RGB888, check, false)) return false;
    return Convert(f, true);
}
// 0x10041050: the file with its "CRC0" chunk first (computed if not kept),
// its other chunks after.
bool GtImage::SaveChecksum(char* file) {
    if (!checksum) {
        if (format == GT_FMT_ARGB8888) {
            checksum = GetCRC();
        } else {
            GtImage* const d = Duplicate();
            d->Convert(GT_FMT_ARGB8888, true);
            checksum = d->GetCRC();
            if (d) destroy(d);
        }
    }
    char tmp[256];
    if (!open_rewrite(in, out, file, tmp)) return false;
    wr(out, kMagic);
    wr(out, kVersion);
    wr(out, kCrc);
    wr(out, 4);
    wr(out, checksum);
    if (in) {
        for (;;) {
            if (tell(in) >= size_of(in)) break;
            const unsigned id = rd(in);
            const int len = int(rd(in));
            const int here = tell(in);
            if (id != kCrc) {
                if (in) fseek(in, here, 0);
                wr(out, id);
                wr(out, unsigned(len));
                if (!in) continue;
                copy_bytes(in, out, len);
            }
            if (in) fseek(in, here + len, 0);
        }
    }
    close_rewrite(in, out, file, tmp);
    return true;
}
// 0x10041420: the file with this image's chunk last; the file's chunks in
// other formats kept, its "CRC0" and other chunks dropped.
bool GtImage::Save(char* file) {
    if (!format) return false;
    char tmp[256];
    if (!open_rewrite(in, out, file, tmp)) return false;
    wr(out, kMagic);
    wr(out, kVersion);
    if (in) {
        for (;;) {
            if (size_of(in) <= tell(in)) break;
            const unsigned id = rd(in);
            const int len = int(rd(in));
            const int here = tell(in);
            if (id == kImage && GT_FMT(rd(in)) != format) {
                if (in) fseek(in, here, 0);
                wr(out, kImage);
                wr(out, unsigned(len));
                copy_bytes(in, out, len);
            }
            if (in) fseek(in, here + len, 0);
        }
    }
    wr(out, kImage);
    wr(out, unsigned(GetImageSize(-0x100) + 0x14 + palette_size * 4));
    wr(out, unsigned(format));
    wr(out, unsigned(width));
    wr(out, unsigned(height));
    wr(out, unsigned(palette_size));
    wr(out, unsigned(levels));
    if (out) fwrite(palette, 1, unsigned(palette_size) << 2, out);
    for (int k = 0; k < levels; ++k) {
        const int n = GetImageSize(k);
        if (out) fwrite(level[k], 1, unsigned(n), out);
    }
    close_rewrite(in, out, file, tmp);
    return true;
}

// ---- GtTga ----------------------------------------------------------------------------

GtTga::GtTga() {}                                 // 0x10006880
GtTga::GtTga(const GtTga& b) : GtImage(b) {}      // 0x10006d20
GtTga::~GtTga() {}                                // 0x10006e00: GtImage's
GtTga& GtTga::operator=(const GtTga& b) {         // 0x10006d90: GtImage's
    GtImage::operator=(b);
    return *this;
}
// 0x10045c90: run-length packets of single bytes; a raw packet's pixels
// are read as GetPixelSize() >> 8 bytes each, that is none (the original's
// slip: only runs come through).
void GtTga::ReadPacked() {
    int left = height * width;
    u8* p = level[0];
    const int bytes = GetPixelSize() >> 8;
    if (left <= 0) return;
    u8 b = 0;
    do {
        fread(&b, 1, 1, in);
        const int run = (b & 0x7f) + 1;
        left -= run;
        if (b & 0x80) {
            fread(&b, 1, 1, in);
            for (int i = 0; i < run; ++i) p[i] = b;
        } else {
            fread(p, 1, unsigned(run * bytes), in);
        }
        p += run;
    } while (left > 0);
}
// 0x10045d60: 24- and 32-bit pixels as TGA run-length packets (runs from 3
// equal pixels, at most 127; raw packets up to 127).
void GtTga::WritePacked() {
    const int bits = GetPixelSize();
    if (bits != 24 && bits != 32) return;
    const int n = bits >> 3;
    u8* p = level[0];
    u8* const end = p + height * width * n;
    u8* start = p;
    int raw = 0;
    auto same = [n](const u8* a, const u8* b) {
        for (int i = 0; i < n; ++i)
            if (a[i] != b[i]) return false;
        return true;
    };
    auto flush = [&] {
        u8 h = u8(raw - 1);
        fwrite(&h, 1, 1, out);
        fwrite(start, unsigned(raw), unsigned(n), out);
    };
    if (p >= end) return;
    do {
        if (p + 2 * n < end && same(p, p + n) && same(p, p + 2 * n)) {
            if (raw > 0) flush();
            int run = 3;
            for (const u8* q = p + 3 * n; q < end && run < 0x7f && same(p, q); q += n) ++run;
            u8 h = u8((run - 1) | 0x80);
            fwrite(&h, 1, 1, out);
            fwrite(p, 1, unsigned(n), out);
            p += run * n;
            raw = 0;
            start = p;
        } else if (raw > 0x7e) {
            flush();
            raw = 0;
            start = p;
        } else {
            p += n;
            ++raw;
        }
    } while (p < end);
    if (raw > 0) flush();
}
// 0x100460b0: colour-mapped (1, 9: 24-bit maps, P8, the map's first index
// subtracted), true-colour (2, 10: 16, 24, 32 bits) and grey (3, 11: P8 with
// a grey palette) images, flipped unless the origin is at the top.
bool GtTga::Load(char* file) {
    CC_PROBE(GtTgaLoad);
    in = fopen(file, "rb");
    if (!in) return false;
    Free();
    u8 h[18];
    fread(h, 1, 0x12, in);
    fseek(in, h[0], 1);
    const int w = h[12] | h[13] << 8, ht = h[14] | h[15] << 8;
    switch (h[2]) {
    case 1: case 9: {
        if (!h[1] || h[7] != 0x18) break;
        const int n = h[5] | h[6] << 8;
        width = w, format = GT_FMT_P8, palette_size = n, height = ht;
        palette = reinterpret_cast<CcColorInt*>(alloc(unsigned(n) * 4));
        levels = 1;
        level[0] = alloc(unsigned(height * width));
        unsigned c = unsigned(reinterpret_cast<__UINTPTR_TYPE__>(file));
        u8* const pal = ptr_as<u8>(palette);
        for (int i = 0; i < n; ++i) {
            fread(&c, 1, 3, in);
            pal[i * 4 + 2] = u8(c >> 16), pal[i * 4 + 1] = u8(c >> 8), pal[i * 4] = u8(c), pal[i * 4 + 3] = 0;
        }
        if (h[2] == 9) ReadPacked();
        else fread(level[0], 1, unsigned(height * width), in);
        u8* p = level[0];
        for (int k = height * width; k; --k) *p++ -= h[3];
        if (!(h[17] & 0x20)) Flip(false, true);
        break;
    }
    case 2: case 10: {
        int bytes = 0;
        if (h[16] == 16) format = GT_FMT_RGB565, bytes = 2;
        else if (h[16] == 24) format = GT_FMT_RGB888, bytes = 3;
        else if (h[16] == 32) format = GT_FMT_ARGB8888, bytes = 4;
        else format = GT_FMT_NONE;
        if (!format) break;
        height = ht, width = w, levels = 1;
        level[0] = alloc(unsigned(ht * w * bytes));
        if (h[2] == 10) ReadPacked();
        else fread(level[0], 1, unsigned(height * bytes * width), in);
        if (!(h[17] & 0x20)) Flip(false, true);
        break;
    }
    case 3: case 11: {
        format = GT_FMT_P8, palette_size = 0x100, width = w, height = ht;
        palette = reinterpret_cast<CcColorInt*>(alloc(0x400));
        levels = 1;
        level[0] = alloc(unsigned(height * width));
        u8* const pal = ptr_as<u8>(palette);
        for (int i = 0; i < 0x100; ++i) pal[i * 4 + 2] = pal[i * 4 + 1] = pal[i * 4] = u8(i), pal[i * 4 + 3] = 0;
        if (h[2] == 11) ReadPacked();
        else fread(level[0], 1, unsigned(height * width), in);
        if (!(h[17] & 0x20)) Flip(false, true);
        break;
    }
    default: format = GT_FMT_NONE; break;
    }
    fclose(in);
    in = nullptr;
    return format != GT_FMT_NONE;
}
// 0x10046400: as BGR888 (or ARGB8888 if it has alpha), changing the image;
// a run-length true-colour TGA with the origin at the top.
bool GtTga::Save(char* file) {
    if (!Convert(GT_FMT_BGR888, false) && !Convert(GT_FMT_ARGB8888, false)) return false;
    out = fopen(file, "wb");
    if (!out) return false;
    u8 h[18] = {};
    h[2] = 10;
    h[12] = u8(width), h[13] = u8(width >> 8), h[14] = u8(height), h[15] = u8(height >> 8);
    h[16] = format == GT_FMT_ARGB8888 ? 32 : 24;
    h[17] = 0x20;
    fwrite(h, 1, 0x12, out);
    WritePacked();
    fclose(out);
    out = nullptr;
    return true;
}

// ---- GtPict (Softimage .pic) --------------------------------------------------------

namespace {
struct Channel {  // operator new(8); never freed
    Ptr32<Channel> next;
    u8 type;      // 0 raw, 1 run-length, 2 mixed (only 2 is decoded as packed)
    u8 channels;  // 0x80 r, 0x40 g, 0x20 b, 0x10 a
};
// 0x100450c0
Channel* read_channel(Channel* c, CcChunkReadStream& s) {
    const u8 chained = s.ReadChar();
    s.ReadChar();  // size
    c->type = s.ReadChar();
    c->channels = s.ReadChar();
    if (!chained) {
        c->next = nullptr;
        return c;
    }
    void* const p = ::operator new(8);
    c->next = p ? read_channel(static_cast<Channel*>(p), s) : nullptr;
    return c;
}
}  // namespace

GtPict::GtPict() {}                               // 0x10006e10
GtPict::GtPict(const GtPict& b) : GtImage(b) {}   // 0x10006e30
GtPict::~GtPict() {}                              // 0x10006e00: GtImage's
GtPict& GtPict::operator=(const GtPict& b) {      // 0x10006d90: GtImage's
    GtImage::operator=(b);
    return *this;
}
// 0x100454a0: the stream's byte swap is left as the stack had it (its
// constructor's second argument is unused); the .pic is big-endian.
int GtPict::Load(char* file) {
    CcChunkReadStream s(file, 1);
    if (s.ReadInt() != 0x5380f634u) return 0;
    s.ReadFloat();  // version
    s.SeekPos(0x58);
    if (s.ReadInt() != 0x50494354u) return 0;  // "PICT"
    width = s.ReadShort();
    height = s.ReadShort();
    s.SeekPos(0x68);
    ReadChannels(s);
    if (format == GT_FMT_ARGB8888) {
        u8* p = level[0];
        for (int n = width * height; n; --n, p += 4) {
            const u8 t = p[0];
            p[0] = p[2], p[2] = t;
        }
    }
    return 1;
}
// 0x10045130: the channel packets, then per row each packet's data: RGB
// (0xe0) and alpha (0x10) only; ARGB8888 if there is alpha, else RGB888.
void GtPict::ReadChannels(CcChunkReadStream& s) {
    void* const first = ::operator new(8);
    Channel* const list = first ? read_channel(static_cast<Channel*>(first), s) : nullptr;
    bool alpha = false;
    for (Channel* c = list; c; c = c->next)
        if (c->channels == 0x10) alpha = true;
    format = alpha ? GT_FMT_ARGB8888 : GT_FMT_RGB888;
    levels = 1;
    level[0] = alloc(unsigned(GetImageSize(0)));
    const int extra = alpha;
    for (int y = 0; y < height; ++y) {
        u8* const row = level[0] + width * y * (extra + 3);
        for (Channel* c = list; c; c = c->next) {
            if (c->channels == 0x10) {
                if (c->type == 2) {
                    ReadPacked(s, row + 3, width, 1, 3);
                } else {
                    u8* p = row + 3;
                    for (int n = width; n > 0; --n, p += 4) *p = s.ReadChar();
                }
            } else if (c->channels == 0xe0) {
                if (c->type == 2) {
                    ReadPacked(s, row, width, 3, extra);
                } else {
                    u8* p = row;
                    for (int n = width; n > 0; --n) {
                        for (int k = 3; k; --k) *p++ = s.ReadChar();
                        p += extra;
                    }
                }
            }
        }
    }
}
// 0x10045340: mixed run-length packets (a count byte: under 0x80 that many
// + 1 raw pixels; 0x80 a 16-bit count; above, (& 0x7f) + 1 repeats), n bytes
// per pixel, skip bytes after each.
void GtPict::ReadPacked(CcChunkReadStream& s, unsigned char* dst, int count, int n, int skip) {
    int done = 0;
    u8* const buf = alloc(unsigned(n));
    if (count > 0) {
        u8* p = dst;
        do {
            const u8 b = s.ReadChar();
            unsigned run = (b & 0x7f) + 1u;
            if (b == 0x80) run = s.ReadShort();
            if (b & 0x80) {
                for (int i = 0; i < n; ++i) buf[i] = s.ReadChar();
                if (run) {
                    done += int(run);
                    do {
                        for (int i = 0; i < n; ++i) *p++ = buf[i];
                        p += skip;
                    } while (--run);
                }
            } else if (run) {
                done += int(run);
                do {
                    for (int i = n; i > 0; --i) *p++ = s.ReadChar();
                    p += skip;
                } while (--run);
            }
        } while (done < count);
    }
    release(buf);
}
void GtPict::ReadRaw(CcChunkReadStream& s, unsigned char* dst, int count, int n, int skip) {  // 0x10045450
    if (count <= 0) return;
    do {
        for (int i = n; i > 0; --i) *dst++ = s.ReadChar();
        dst += skip;
    } while (--count);
}
