// Included by ccdiff.cpp after gtimage.inc. The image files: GtImage's .gti
// load and save and its file helpers, GtTga, GtPict (docs/port/cc-replacement.md,
// "Step 4.6.2.2").
//
// Each case writes its input file (ccdiff_img.bin) from the seed: a .gti of
// 0-4 chunks (checksums, images in random formats with their mip levels and
// palettes, unknown chunks; the header now and then wrong), a TGA (every
// image type, random header fields and data, padded so that the original's
// misreading of packed data stays inside the file) or a Softimage .pic
// (1-3 channel packets, raw or mixed run-length rows). The images come from
// gtimage.inc's generator. Compared: the arena (the three vftables and the
// test's FILE pointers as tokens), the deletes, the result, the file
// positions, and the files afterwards (the input, the output of the
// helpers, and that no ".$$$" file is left).

extern "C" {
__declspec(dllimport) int __cdecl fseek(FILE*, long, int);
__declspec(dllimport) long __cdecl ftell(FILE*);
}

namespace gtfile_test {

using clip_test::fresh;

#define GF2_OPS(X)                                                                                        \
    X(F_ISVALID, "GtImage::IsValid", "?IsValid@GtImage@@QAE_NPAD@Z")                                      \
    X(F_AVAIL, "GtImage::FormatAvailable", "?FormatAvailable@GtImage@@QAE_NPADW4GT_FMT@@@Z")              \
    X(F_LOADCRC, "GtImage::LoadChecksum", "?LoadChecksum@GtImage@@QAEIPAD@Z")                             \
    X(F_LOADAS, "GtImage::LoadAs", "?LoadAs@GtImage@@QAE_NPADW4GT_FMT@@_N2@Z")                            \
    X(F_SAVECRC, "GtImage::SaveChecksum", "?SaveChecksum@GtImage@@QAE_NPAD@Z")                            \
    X(F_SAVE, "GtImage::Save", "?Save@GtImage@@UAE_NPAD@Z")                                               \
    X(H_RINT, "GtImage::ReadInt", "?ReadInt@GtImage@@IAEHXZ")                                             \
    X(H_RSHORT, "GtImage::ReadShort", "?ReadShort@GtImage@@IAEFXZ")                                       \
    X(H_RCHAR, "GtImage::ReadChar", "?ReadChar@GtImage@@IAEDXZ")                                          \
    X(H_RBLOCK, "GtImage::ReadBlock", "?ReadBlock@GtImage@@IAEXPAXH@Z")                                   \
    X(H_GETPOS, "GtImage::GetPos", "?GetPos@GtImage@@IAEHXZ")                                             \
    X(H_SETPOS, "GtImage::SetPos", "?SetPos@GtImage@@IAEXH@Z")                                            \
    X(H_SIZE, "GtImage::GetSize", "?GetSize@GtImage@@IAEHXZ")                                             \
    X(H_WINT, "GtImage::WriteInt", "?WriteInt@GtImage@@IAEXH@Z")                                          \
    X(H_WSHORT, "GtImage::WriteShort", "?WriteShort@GtImage@@IAEXF@Z")                                    \
    X(H_WCHAR, "GtImage::WriteChar", "?WriteChar@GtImage@@IAEXD@Z")                                       \
    X(H_WBLOCK, "GtImage::WriteBlock", "?WriteBlock@GtImage@@IAEXPAXH@Z")                                 \
    X(H_CINT, "GtImage::CopyInt", "?CopyInt@GtImage@@IAEXXZ")                                             \
    X(H_CSHORT, "GtImage::CopyShort", "?CopyShort@GtImage@@IAEXXZ")                                       \
    X(H_CCHAR, "GtImage::CopyChar", "?CopyChar@GtImage@@IAEXXZ")                                          \
    X(H_CBLOCK, "GtImage::CopyBlock", "?CopyBlock@GtImage@@IAEXH@Z")                                      \
    X(T_CTOR, "GtTga::GtTga", "??0GtTga@@QAE@XZ")                                                         \
    X(T_COPY, "GtTga::GtTga(const&)", "??0GtTga@@QAE@ABV0@@Z")                                            \
    X(T_DTOR, "GtTga::~GtTga", "??1GtTga@@QAE@XZ")                                                        \
    X(T_ASSIGN, "GtTga::operator=", "??4GtTga@@QAEAAV0@ABV0@@Z")                                          \
    X(T_LOAD, "GtTga::Load", "?Load@GtTga@@QAE_NPAD@Z")                                                   \
    X(T_SAVE, "GtTga::Save", "?Save@GtTga@@UAE_NPAD@Z")                                                   \
    X(T_RPACK, "GtTga::ReadPacked", "?ReadPacked@GtTga@@IAEXXZ")                                          \
    X(T_WPACK, "GtTga::WritePacked", "?WritePacked@GtTga@@IAEXXZ")                                        \
    X(P_CTOR, "GtPict::GtPict", "??0GtPict@@QAE@XZ")                                                      \
    X(P_COPY, "GtPict::GtPict(const&)", "??0GtPict@@QAE@ABV0@@Z")                                         \
    X(P_DTOR, "GtPict::~GtPict", "??1GtPict@@QAE@XZ")                                                     \
    X(P_ASSIGN, "GtPict::operator=", "??4GtPict@@QAEAAV0@ABV0@@Z")                                        \
    X(P_LOAD, "GtPict::Load", "?Load@GtPict@@QAEHPAD@Z")                                                  \
    X(P_CHANNELS, "GtPict::ReadChannels", "?ReadChannels@GtPict@@IAEXAAVCcChunkReadStream@@@Z")           \
    X(P_RPACK, "GtPict::ReadPacked", "?ReadPacked@GtPict@@IAEXAAVCcChunkReadStream@@PAEHHH@Z")            \
    X(P_RRAW, "GtPict::ReadRaw", "?ReadRaw@GtPict@@IAEXAAVCcChunkReadStream@@PAEHHH@Z")
enum Gf2OpId {
#define GF2_ID(id, label, name) id,
    GF2_OPS(GF2_ID)
#undef GF2_ID
        GF2_COUNT
};
static const struct {
    const char* label;
    const char* name;
} kGf2Ops[GF2_COUNT] = {
#define GF2_DEF(id, label, name) {label, name},
    GF2_OPS(GF2_DEF)
#undef GF2_DEF
};
static const void* g_fn[2][GF2_COUNT];
static u32 g_vft[2][3];
static const void* g_stream_ctor;  // the original's CcChunkReadStream(char*, int) and destructor
static const void* g_stream_dtor;
static u32 g_cov[2];  // successful loads / saves; files with chunks or packets

static char kFile[] = "ccdiff_img.bin";
static char kTmp[] = "ccdiff_img.bin.$$$";
static char kOut[] = "ccdiff_imgout.bin";

static unsigned char g_buf[1 << 17];
static int g_len;
static void put1(u32 v) { g_buf[g_len++] = (unsigned char)v; }
static void put4(u32 v) { for (int k = 0; k < 4; ++k) put1(v >> (8 * k)); }
static void put2be(u32 v) { put1(v >> 8), put1(v); }
static void put4be(u32 v) { put2be(v >> 16), put2be(v); }
static void put_random(int n) { for (int i = 0; i < n; ++i) put1(rnd()); }
static void write_input() {
    FILE* f = fopen(kFile, "wb");
    if (f) fwrite(g_buf, 1, (size_t)g_len, f), fclose(f);
}

// ---- inputs -------------------------------------------------------------------------

static int palette_of(int f) { return f == 3 || f == 4 ? 256 : f == 1 || f == 2 ? 16 : 0; }
static int g_fmts[4], g_nfmts;  // the image chunks' formats
static void gti_file() {
    g_len = 0, g_nfmts = 0;
    put4(rnd() % 12 ? 0x6d497447u : rnd());
    put4(rnd() % 12 ? 4 : 3);
    const int n = (int)(rnd() % 5);
    for (int c = 0; c < n; ++c) {
        const u32 kind = rnd() % 4;
        if (kind == 0) {
            put4(0x30435243u), put4(4), put4(rnd() % 3 ? rnd() : 0);
        } else if (kind == 3) {
            const int len = (int)(rnd() % 17);
            put4(rnd() % 3 ? 0x61746144u : rnd()), put4((u32)len), put_random(len);
        } else {
            const int f = gtimage_test::fmt(), w = gtimage_test::side(), h = gtimage_test::side();
            const int pal = palette_of(f);
            int levels = 1 + (int)(rnd() % 3), data = 0;
            for (int k = 0; k < levels; ++k) {
                const int sz = ((h * w * gtimage_test::bits(f)) >> 3) >> (2 * k);
                if (!sz) {
                    levels = k;
                    break;
                }
                data += sz;
            }
            put4(0x67616d49u), put4((u32)(0x14 + pal * 4 + data));
            put4((u32)f), put4((u32)w), put4((u32)h), put4((u32)pal), put4((u32)levels);
            put_random(pal * 4 + data);
            if (g_nfmts < 4) g_fmts[g_nfmts++] = f;
            ++g_cov[1];
        }
    }
}
static int some_format() {
    if (g_nfmts && rnd() % 2) return g_fmts[rnd() % (u32)g_nfmts];
    return gtimage_test::fmt();
}
static void tga_file() {
    g_len = 0;
    static const unsigned char kTypes[] = {1, 2, 3, 9, 10, 11, 1, 2, 3, 9, 10, 11, 0, 4, 7, 12};
    const int idlen = (int)(rnd() % 7), type = kTypes[rnd() % sizeof kTypes];
    const int cmap = type == 1 || type == 9 ? (rnd() % 8 ? 1 : 0) : (int)(rnd() % 2);
    const int clen = type == 1 || type == 9 ? (int)(rnd() % 257) : (int)(rnd() % 4);
    const int w = 1 + (int)(rnd() % 32), h = 1 + (int)(rnd() % 32);
    static const unsigned char kBpp[] = {16, 24, 32, 16, 24, 32, 8, 15};
    put1((u32)idlen), put1((u32)cmap), put1((u32)type);
    put1(rnd() % 4), put1(0);  // the map's first index
    put1((u32)clen), put1((u32)clen >> 8), put1(rnd() % 8 ? 24 : 16);
    put_random(4);
    put1((u32)w), put1((u32)w >> 8), put1((u32)h), put1((u32)h >> 8);
    put1(kBpp[rnd() % sizeof kBpp]);
    put1(rnd() % 3 ? (rnd() & 1) * 0x20 : rnd());
    put_random(idlen + clen * 3 + w * h * 4 + 2 * w * h + 64);
    if (type) ++g_cov[1];
}
// Softimage mixed run-length data: exactly count pixels of n bytes.
static void pic_packed(int count, int n) {
    while (count > 0) {
        const u32 kind = rnd() % 3;
        if (kind == 0) {  // raw
            const int k = 1 + (int)(rnd() % (u32)(count < 128 ? count : 128));
            put1((u32)k - 1), put_random(k * n), count -= k;
        } else if (kind == 1 && count >= 2) {  // a short run (2-128; 0x80 is the long run's mark)
            const int k = 2 + (int)(rnd() % (u32)((count < 128 ? count : 128) - 1));
            put1(0x80u | (u32)(k - 1)), put_random(n), count -= k;
        } else if (kind == 2) {  // a long run
            const int k = 1 + (int)(rnd() % (u32)count);
            put1(0x80), put2be((u32)k), put_random(n), count -= k;
        } else {
            put1(0), put_random(n), count -= 1;
        }
    }
}
static int g_pic_w, g_pic_h;
static void pic_channels(int& npk, unsigned char* types, unsigned char* chans) {
    npk = 1 + (int)(rnd() % 3);
    static const unsigned char kChan[] = {0xe0, 0xe0, 0x10, 0xf0, 0x80};
    for (int i = 0; i < npk; ++i) {
        types[i] = (unsigned char)(rnd() % 3), chans[i] = kChan[rnd() % sizeof kChan];
        put1(i + 1 < npk ? 1 + rnd() % 255 : 0), put1(8), put1(types[i]), put1(chans[i]);
    }
}
static void pic_rows(int npk, const unsigned char* types, const unsigned char* chans, int w, int h) {
    for (int y = 0; y < h; ++y)
        for (int i = 0; i < npk; ++i) {
            const int n = chans[i] == 0x10 ? 1 : chans[i] == 0xe0 ? 3 : 0;
            if (!n) continue;
            if (types[i] == 2) pic_packed(w, n);
            else put_random(w * n);
        }
}
static void pic_file() {
    g_len = 0;
    put4be(rnd() % 10 ? 0x5380f634u : rnd());
    put4be(0x40433333u);  // 3.05
    put_random(80);
    put4be(rnd() % 10 ? 0x50494354u : rnd());
    g_pic_w = 1 + (int)(rnd() % 24), g_pic_h = 1 + (int)(rnd() % 24);
    put2be((u32)g_pic_w), put2be((u32)g_pic_h);
    put4be(0x3f800000u), put2be(3), put2be(0);
    int npk;
    unsigned char types[3], chans[3];
    pic_channels(npk, types, chans);
    pic_rows(npk, types, chans, g_pic_w, g_pic_h);
    put_random(64);
    ++g_cov[1];
}

// ---- runs ---------------------------------------------------------------------------

static u32 g_files[2];  // the test's FILE pointers in this run
static u32 token(u32 x) {
    for (int d = 0; d < 2; ++d)
        for (int k = 0; k < 3; ++k)
            if (x == g_vft[d][k]) return 0x7ff79000u + (u32)k;
    for (int k = 0; k < 2; ++k)
        if (x && x == g_files[k]) return 0x7ff7a000u + (u32)k;
    return x;
}
static int append_file(const char* path, u32* out, int k) {
    FILE* f = fopen(path, "rb");
    if (!f) {
        out[k++] = 0xffffffffu;
        return k;
    }
    static unsigned char b[1 << 17];
    const int n = (int)fread(b, 1, sizeof b, f);
    fclose(f);
    out[k++] = (u32)n;
    for (int i = 0; i < n; i += 4) {
        u32 w = 0;
        for (int j = 0; j < 4 && i + j < n; ++j) w |= (u32)b[i + j] << (8 * j);
        out[k++] = w;
    }
    return k;
}
static u32* plain_image(int f, int w, int h) {  // the original's constructor and Create
    u32* img = fresh(0x50);
    gtimage_test::orig(gtimage_test::I_CTOR, img, nullptr, 0);
    const u32 a[3] = {(u32)w, (u32)h, (u32)f};
    gtimage_test::orig(gtimage_test::I_CREATE, img, a, 3);
    GtImage* g = (GtImage*)img;
    for (int i = 0; i < ((w * h * gtimage_test::bits(f)) >> 3); ++i) g->level[0][i] = (unsigned char)(rnd() % 3 ? gtimage_test::g_colours[rnd() % 3] : rnd());
    return img;
}

static int gf2_run(int v, int op, u32* out, unsigned short cw) {
    arena_reset();
    remove(kFile), remove(kTmp), remove(kOut);
    g_files[0] = g_files[1] = 0;
    g_arena_on = true;
    set_cw(0x027f);
    void* self = nullptr;
    u32 a[6] = {};
    int na = 0;
    u32 ret_mask = 0;  // 0: no result
    FILE* fin = nullptr;
    FILE* fout = nullptr;
    u32* stream = nullptr;
    for (u32& c : gtimage_test::g_colours) c = rnd();
    switch (op) {
    case F_ISVALID: case F_AVAIL: case F_LOADCRC: case F_LOADAS: {
        if (rnd() % 10) gti_file(), write_input();
        self = rnd() % 3 ? gtimage_test::new_image() : plain_image(8, 8, 8);
        a[0] = (u32)kFile, na = 1, ret_mask = op == F_LOADCRC ? 0xffffffffu : 0xff;
        if (op == F_AVAIL) a[1] = (u32)some_format(), na = 2;
        if (op == F_LOADAS) a[1] = (u32)some_format(), a[2] = rnd() % 3 == 0, a[3] = rnd() % 2, na = 4;
        break;
    }
    case F_SAVECRC: case F_SAVE: {
        const u32 k = rnd() % 4;
        if (k == 0) g_len = 0;
        else if (k == 1) g_len = 0, put_random(1 + (int)(rnd() % 12)), write_input();
        else gti_file(), write_input();
        if (op == F_SAVE && rnd() % 12 == 0) {
            self = fresh(0x50);
            gtimage_test::orig(gtimage_test::I_CTOR, self, nullptr, 0);
        } else {
            self = gtimage_test::new_image();
        }
        a[0] = (u32)kFile, na = 1, ret_mask = 0xff;
        break;
    }
    case H_RINT: case H_RSHORT: case H_RCHAR: case H_RBLOCK: case H_GETPOS: case H_SETPOS: case H_SIZE:
    case H_CINT: case H_CSHORT: case H_CCHAR: case H_CBLOCK: {
        g_len = 0, put_random((int)(rnd() % 24)), write_input();
        if (rnd() % 6) {
            set_cw(0x027f);
            fin = fopen(kFile, "rb");
            if (fin && g_len) fseek(fin, (long)(rnd() % (u32)(g_len + 1)), 0);
        }
        if (op >= H_CINT && rnd() % 6) fout = fopen(kOut, "wb");
        self = gtimage_test::new_image(-1, false);
        ((GtImage*)self)->in = fin, ((GtImage*)self)->out = fout;
        ret_mask = op == H_RINT || op == H_GETPOS || op == H_SIZE ? 0xffffffffu : op == H_RSHORT ? 0xffff : op == H_RCHAR ? 0xff : 0;
        if (op == H_RBLOCK) a[0] = (u32)fresh(16), a[1] = rnd() % 13, na = 2;
        if (op == H_SETPOS) a[0] = rnd() % 30, na = 1;
        if (op == H_CBLOCK) a[0] = rnd() % 13, na = 1;
        break;
    }
    case H_WINT: case H_WSHORT: case H_WCHAR: case H_WBLOCK:
        if (rnd() % 6) fout = fopen(kOut, "wb");
        self = gtimage_test::new_image(-1, false);
        ((GtImage*)self)->out = fout;
        if (op == H_WBLOCK) {
            unsigned char* s = (unsigned char*)fresh(16);
            for (int i = 0; i < 16; ++i) s[i] = (unsigned char)rnd();
            a[0] = (u32)s, a[1] = rnd() % 13, na = 2;
        } else {
            a[0] = rnd(), na = 1;
        }
        break;
    case T_CTOR: case P_CTOR: self = fresh(0x50); break;
    case T_COPY: case P_COPY: self = fresh(0x50), a[0] = (u32)gtimage_test::new_image(), na = 1; break;
    case T_DTOR: case P_DTOR: self = gtimage_test::new_image(); break;
    case T_ASSIGN: case P_ASSIGN: self = gtimage_test::new_image(), a[0] = (u32)gtimage_test::new_image(), na = 1, ret_mask = 0xffffffffu; break;
    case T_LOAD:
        if (rnd() % 12) tga_file(), write_input();
        self = rnd() % 3 ? gtimage_test::new_image() : plain_image(8, 8, 8);
        a[0] = (u32)kFile, na = 1, ret_mask = 0xff;
        break;
    case T_SAVE:
        self = gtimage_test::new_image(rnd() % 3 ? -1 : (rnd() & 1 ? 8 : 7));
        a[0] = (u32)kFile, na = 1, ret_mask = 0xff;
        break;
    case T_RPACK: {
        static const int kF[] = {3, 5, 7, 8, 18, 20};
        const int w = 1 + (int)(rnd() % 32), h = 1 + (int)(rnd() % 32);
        g_len = 0, put_random(4 * w * h + 2 * w * h + 64), write_input();
        fin = fopen(kFile, "rb");
        self = plain_image(kF[rnd() % 6], w, h);
        ((GtImage*)self)->in = fin;
        break;
    }
    case T_WPACK: {
        static const int kF[] = {7, 8, 7, 8, 20, 21, 5};
        fout = fopen(kOut, "wb");
        self = plain_image(kF[rnd() % 7], 1 + (int)(rnd() % 32), 1 + (int)(rnd() % 32));
        ((GtImage*)self)->out = fout;
        break;
    }
    case P_LOAD:
        pic_file(), write_input();  // (a missing or empty file: a read through a null FILE)
        self = rnd() % 3 ? gtimage_test::new_image() : plain_image(8, 8, 8);
        a[0] = (u32)kFile, na = 1, ret_mask = 0xffffffffu;
        break;
    case P_CHANNELS: case P_RPACK: case P_RRAW: {
        g_len = 0;
        const int w = 1 + (int)(rnd() % 24), h = 1 + (int)(rnd() % 24);
        const int n = 1 + (int)(rnd() % 4), skip = (int)(rnd() % 3);
        if (op == P_CHANNELS) {
            int npk;
            unsigned char types[3], chans[3];
            pic_channels(npk, types, chans);
            pic_rows(npk, types, chans, w, h);
        } else if (op == P_RPACK) {
            pic_packed(w, n);
        } else {
            put_random(w * n);
        }
        put_random(16);
        write_input();
        stream = fresh(0x1c);
        const u32 sa[2] = {(u32)kFile, 1};
        call_thiscall(g_stream_ctor, stream, sa, 2, nullptr);
        ((CcChunkReadStream*)stream)->swap = op == P_RRAW ? (int)(rnd() & 1) : 1;  // long runs' counts big-endian
        self = gtimage_test::new_image(-1, false);
        if (op == P_CHANNELS) {
            ((GtImage*)self)->width = w, ((GtImage*)self)->height = h;
            a[0] = (u32)stream, na = 1;
        } else {
            u32* dst = fresh((u32)(w * (n + skip) + 8));
            a[0] = (u32)stream, a[1] = (u32)dst, a[2] = (u32)w, a[3] = (u32)n, a[4] = (u32)skip, na = 5;
        }
        break;
    }
    default: break;
    }
    g_files[0] = (u32)fin, g_files[1] = (u32)fout;
    set_cw(cw);
    srt_test::paint_stack();
    const u32 ret = call_thiscall(g_fn[v][op], self, a, na, nullptr);
    const bool leak = fpu_tags() != 0xffff;
    if (leak) fpu_reset(cw);
    int k = 0;
    const u32* w = (const u32*)g_arena;
    const u32 used = g_arena_used;
    for (u32 i = 0; i < used / 4; ++i) out[k++] = token(w[i]);
    out[k++] = (u32)g_ndel;
    for (int i = 0; i < g_ndel; ++i) out[k++] = g_dels[i];
    out[k++] = ret_mask ? token(ret & ret_mask) : 0;
    out[k++] = leak;
    if (ret_mask && (op == F_LOADAS || op == F_SAVECRC || op == F_SAVE || op == T_LOAD || op == T_SAVE) && (ret & 0xff) && v == 0) ++g_cov[0];
    if (ret_mask == 0xffffffffu && op == P_LOAD && ret && v == 0) ++g_cov[0];
    out[k++] = fin ? (u32)ftell(fin) : 0xfffffffeu;
    if (stream) {
        out[k++] = (u32)((CcChunkReadStream*)stream)->pos;
        call_thiscall(g_stream_dtor, stream, nullptr, 0, nullptr);
    }
    g_arena_on = false;
    if (fin) fclose(fin);
    if (fout) fclose(fout);
    k = append_file(kFile, out, k);
    k = append_file(kOut, out, k);
    FILE* t = fopen(kTmp, "rb");
    out[k++] = t != nullptr;
    if (t) fclose(t);
    gtimage_test::clear_tail();
    return k;
}

static int run_gtfile(void* orig_dll, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < GF2_COUNT; ++op) {
        g_fn[0][op] = GetProcAddress(orig_dll, kGf2Ops[op].name);
        g_fn[1][op] = GetProcAddress(ours, kGf2Ops[op].name);
        if (!g_fn[0][op] || !g_fn[1][op]) {
            printf("%-42s missing export\n", kGf2Ops[op].label);
            return 1;
        }
        if (g_fn[0][op] != g_fn[1][op] && (!filter || filter_hit(kGf2Ops[op].label, filter))) any = true;
    }
    if (!any) return 0;
    static const char* const kVft[3] = {"??_7GtImage@@6B@", "??_7GtTga@@6B@", "??_7GtPict@@6B@"};
    for (int d = 0; d < 2; ++d)
        for (int k = 0; k < 3; ++k) g_vft[d][k] = (u32)GetProcAddress(d ? ours : orig_dll, kVft[k]);
    for (int k = 0; k < gtimage_test::GI_COUNT; ++k) {  // gtimage.inc's generator calls the original
        gtimage_test::g_fn[0][k] = GetProcAddress(orig_dll, gtimage_test::kGiOps[k].name);
        gtimage_test::g_fn[1][k] = GetProcAddress(ours, gtimage_test::kGiOps[k].name);
    }
    gtimage_test::g_vft[0] = g_vft[0][0], gtimage_test::g_vft[1] = g_vft[1][0];
    g_stream_ctor = GetProcAddress(orig_dll, "??0CcChunkReadStream@@QAE@PADH@Z");
    g_stream_dtor = GetProcAddress(orig_dll, "??1CcChunkReadStream@@QAE@XZ");
    if (!hook_heap(orig_dll, ours) || !g_stream_ctor || !g_stream_dtor) {
        printf("%-42s imports not found: skipped\n", "GtImage files");
        return 1;
    }
    set_cw(cw);
    for (int d = 0; d < 2; ++d) gtimage_test::same_quantiser_state(d);
    int failures = 0;
    for (int op = 0; op < GF2_COUNT; ++op) {
        if (filter && !filter_hit(kGf2Ops[op].label, filter)) continue;
        if (g_fn[0][op] == g_fn[1][op]) continue;
        printf("%-42s ", kGf2Ops[op].label);
        fflush(nullptr);
        Stat sd = {};
        int shown = 0;
        for (u32& c : g_cov) c = 0;
        const bool big = op == F_LOADAS || op == F_SAVECRC || op == F_SAVE || op == F_LOADCRC || op == T_LOAD ||
                         op == T_SAVE || op == T_RPACK || op == T_WPACK || op == P_LOAD || op == P_CHANNELS || op == P_RPACK;
        const int n = big ? iterations / 10 : iterations / 40;
        for (int it = 0; it < n; ++it) {
            static u32 wa[1 << 18], wb[1 << 18];
            const u64 seed = 0x3e5bu ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            int na = 0;
            if (!guard_orig([&] { na = gf2_run(0, op, wa, cw); })) continue;
            u32 keep[2];
            memcpy(keep, g_cov, sizeof keep);
            g_rng = seed;
            int nb = 0;
            guard_ours([&] { nb = gf2_run(1, op, wb, cw); });
            memcpy(g_cov, keep, sizeof keep);
            arena_reset();
            const Diff dd = con_diff(wa, na, wb, nb);
            add(sd, dd);
            if (!dd.exact && shown < examples) {
                ++shown;
                printf("\n  mismatch %d (%d vs %d words):\n", it, na, nb);
                for (int i = 0, mm = 0; i < na && i < nb && mm < 8; ++i)
                    if (wa[i] != wb[i]) printf("    word %d (from the end %d): %08x vs %08x\n", i, na - i, wa[i], wb[i]), ++mm;
            }
        }
        remove(kFile), remove(kTmp), remove(kOut);
        const bool ok = sd.exact == sd.n;
        if (!ok) ++failures;
        printf("%8u %12s %22s %22s  (%u loaded or saved, %u chunks or files)\n", sd.n, ok ? "exact" : "DIFF", "(arena)", "",
               g_cov[0], g_cov[1]);
        fflush(nullptr);
    }
    return failures;
}

}  // namespace gtfile_test
using gtfile_test::run_gtfile;
