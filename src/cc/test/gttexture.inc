// Included by ccdiff.cpp after gtfile.inc. Textures and fonts: GtTexture,
// GtTextureReference, GtTexturePath, GtTextureGroup, GtFont
// (docs/port/cc-replacement.md, "Step 4.6.3").
//
// The device is the test's: an arena block whose vftable (static) logs every
// call the code makes (the depth, blit, stretch and box calls of the fonts,
// LoadTexture and CreateTexture of the groups), floats bit for bit, strings
// by content. Its LoadTexture and CreateTexture make the original's
// textures (sometimes none), with images. The textures a run starts with
// (in the device's list, referenced by groups) are the original's too; the
// GtTexture members are tested on textures each DLL constructs itself, so
// that Scale goes through its own vftable. The files: ccdiff_t0-3.gti (a
// checksum chunk from a small pool, a random .gti, junk, none) and
// ccdiff_font.txt (lines before and after "[Font]": HSpace, glyphs of those
// textures, malformed keys and counts, section ends, mixed line ends).
// Compared: the arena (vftables as tokens), deletes and frees, the device's
// log, the result (all 80 bits of ST(0) for the measures and PutChar).

#include "../gttexture.h"

extern "C" __declspec(dllimport) int __cdecl sprintf(char*, const char*, ...);

namespace gttexture_test {

using clip_test::fresh;

#define GT3_OPS(X)                                                                                                    \
    X(T_CTOR, "GtTexture::GtTexture(GtDevice*)", "??0GtTexture@@IAE@PAVGtDevice@@@Z")                                 \
    X(T_COPY, "GtTexture::GtTexture(const&)", "??0GtTexture@@QAE@ABV0@@Z")                                            \
    X(T_ASSIGN, "GtTexture::operator=", "??4GtTexture@@QAEAAV0@ABV0@@Z")                                              \
    X(T_DTOR, "GtTexture::~GtTexture", "??1GtTexture@@MAE@XZ")                                                        \
    X(T_DELETE, "GtTexture::`vftable' (delete)", "??_7GtTexture@@6B@")                                                \
    X(T_NAME, "GtTexture::GetName", "?GetName@GtTexture@@QAEPADXZ")                                                   \
    X(T_FILE, "GtTexture::GetFilename", "?GetFilename@GtTexture@@QAEPADXZ")                                           \
    X(T_NEXTREF, "GtTexture::GetNextReference", "?GetNextReference@GtTexture@@QAEPAVGtTextureReference@@PAV2@@Z")     \
    X(T_OWIDTH, "GtTexture::GetOriginalWidth", "?GetOriginalWidth@GtTexture@@QAEHH@Z")                                \
    X(T_OHEIGHT, "GtTexture::GetOriginalHeight", "?GetOriginalHeight@GtTexture@@QAEHH@Z")                             \
    X(T_LOADAS, "GtTexture::LoadAs", "?LoadAs@GtTexture@@IAE_NW4GT_FMT@@@Z")                                          \
    X(T_SCALE, "GtTexture::Scale", "?Scale@GtTexture@@UAEXM@Z")                                                       \
    X(T_RESIZE, "GtTexture::Resize", "?Resize@GtTexture@@MAE_NHH_N@Z")                                                \
    X(T_NOTIFY, "GtTexture::NotifyUpdate", "?NotifyUpdate@GtTexture@@UAEXXZ")                                         \
    X(R_CTOR, "GtTextureReference::GtTextureReference", "??0GtTextureReference@@IAE@PAVGtTextureGroup@@PAVGtTexture@@@Z") \
    X(R_DTOR, "GtTextureReference::~GtTextureReference", "??1GtTextureReference@@QAE@XZ")                             \
    X(R_ASSIGN, "GtTextureReference::operator=", "??4GtTextureReference@@QAEAAV0@ABV0@@Z")                            \
    X(R_TEX, "GtTextureReference::GetTexture", "?GetTexture@GtTextureReference@@QAEPAVGtTexture@@XZ")                 \
    X(P_CTOR, "GtTexturePath::GtTexturePath", "??0GtTexturePath@@IAE@PAVGtTextureGroup@@PAD@Z")                       \
    X(P_DTOR, "GtTexturePath::~GtTexturePath", "??1GtTexturePath@@IAE@XZ")                                            \
    X(P_ASSIGN, "GtTexturePath::operator=", "??4GtTexturePath@@QAEAAV0@ABV0@@Z")                                      \
    X(G_CTOR, "GtTextureGroup::GtTextureGroup", "??0GtTextureGroup@@QAE@PAVGtDevice@@@Z")                             \
    X(G_DTOR, "GtTextureGroup::~GtTextureGroup", "??1GtTextureGroup@@QAE@XZ")                                         \
    X(G_ASSIGN, "GtTextureGroup::operator=", "??4GtTextureGroup@@QAEAAV0@ABV0@@Z")                                    \
    X(G_ADDPATH, "GtTextureGroup::AddSearchPath", "?AddSearchPath@GtTextureGroup@@QAAXPADZZ")                         \
    X(G_FLIP, "GtTextureGroup::SetFlipParameters", "?SetFlipParameters@GtTextureGroup@@QAEX_N0@Z")                    \
    X(G_ROT, "GtTextureGroup::SetRotateParameters", "?SetRotateParameters@GtTextureGroup@@QAEX_N0@Z")                 \
    X(G_RESET, "GtTextureGroup::ResetParameters", "?ResetParameters@GtTextureGroup@@QAEXXZ")                          \
    X(G_LOAD, "GtTextureGroup::LoadTexture", "?LoadTexture@GtTextureGroup@@QAAPAVGtTextureReference@@PADZZ")          \
    X(G_CREATE, "GtTextureGroup::CreateTexture", "?CreateTexture@GtTextureGroup@@QAEPAVGtTextureReference@@HHW4GT_FMT@@@Z") \
    X(G_FLUSH, "GtTextureGroup::Flush", "?Flush@GtTextureGroup@@QAEXXZ")                                              \
    X(G_NEXTREF, "GtTextureGroup::GetNextReference", "?GetNextReference@GtTextureGroup@@QAEPAVGtTextureReference@@PAV2@@Z") \
    X(F_CTOR, "GtFont::GtFont", "??0GtFont@@QAE@PAVGtDevice@@PAD@Z")                                                  \
    X(F_DTOR, "GtFont::~GtFont", "??1GtFont@@QAE@XZ")                                                                 \
    X(F_ASSIGN, "GtFont::operator=", "??4GtFont@@QAEAAV0@ABV0@@Z")                                                    \
    X(F_ALIGN, "GtFont::Align", "?Align@GtFont@@QAEXW4GTFONTALIGN@@0@Z")                                              \
    X(F_SCALE, "GtFont::Scale", "?Scale@GtFont@@QAEXM@Z")                                                             \
    X(F_SUBPIXEL, "GtFont::EnableSubpixel", "?EnableSubpixel@GtFont@@QAEXXZ")                                         \
    X(F_COLOR, "GtFont::SetColor", "?SetColor@GtFont@@QAEXVCcColorInt@@@Z")                                           \
    X(F_LOAD, "GtFont::Load", "?Load@GtFont@@QAEHPAD@Z")                                                              \
    X(F_UNLOAD, "GtFont::Unload", "?Unload@GtFont@@QAEXXZ")                                                           \
    X(F_READ, "GtFont::Read", "?Read@GtFont@@IAE_NPAD@Z")                                                             \
    X(F_READLINE, "GtFont::ReadLine", "?ReadLine@GtFont@@IAEPADPAD00@Z")                                              \
    X(F_PRINT, "GtFont::Print", "?Print@GtFont@@QAEXMMPAD@Z")                                                         \
    X(F_PRINTF, "GtFont::Printf", "?Printf@GtFont@@QAAXMMPADZZ")                                                      \
    X(F_DEPTH, "GtFont::PrintDepth", "?PrintDepth@GtFont@@QAEXMMMMPAD@Z")                                             \
    X(F_DEPTHF, "GtFont::PrintDepthf", "?PrintDepthf@GtFont@@QAAXMMMMPADZZ")                                          \
    X(F_PUTCHAR, "GtFont::PutChar", "?PutChar@GtFont@@IAEMMMH@Z")                                                     \
    X(F_SWIDTH, "GtFont::GetStringWidth", "?GetStringWidth@GtFont@@QAAMPADZZ")                                        \
    X(F_LWIDTH, "GtFont::GetLineWidth", "?GetLineWidth@GtFont@@IAAMPADZZ")                                            \
    X(F_SHEIGHT, "GtFont::GetStringHeight", "?GetStringHeight@GtFont@@QAAMPADZZ")                                     \
    X(F_LHEIGHT, "GtFont::GetLineHeight", "?GetLineHeight@GtFont@@IAAMPADZZ")                                         \
    X(F_ROWS, "GtFont::GetStringRows", "?GetStringRows@GtFont@@QAAHPADZZ")
enum Gt3OpId {
#define GT3_ID(id, label, name) id,
    GT3_OPS(GT3_ID)
#undef GT3_ID
        GT3_COUNT
};
static const struct {
    const char* label;
    const char* name;
} kGt3Ops[GT3_COUNT] = {
#define GT3_DEF(id, label, name) {label, name},
    GT3_OPS(GT3_DEF)
#undef GT3_DEF
};
static const void* g_fn[2][GT3_COUNT];
static u32 g_vft[2][2];  // GtImage's, GtTexture's
static u32 g_cov[2];     // references or glyphs made; device calls

// ---- the device ---------------------------------------------------------------------

static u32 g_log[1 << 14];
static int g_nlog;
static void logw(u32 x) {
    if (g_nlog < (int)(sizeof g_log / 4)) g_log[g_nlog++] = x;
}
static void logf(float f) {
    u32 u;
    memcpy(&u, &f, 4);
    logw(u);
}
static void logs(const char* s) {
    int n = 0;
    while (s[n] && n < 300) ++n;
    logw((u32)n);
    for (int i = 0; i < n; i += 4) {
        u32 w = 0;
        for (int j = 0; j < 4 && i + j < n; ++j) w |= (u32)(unsigned char)s[i + j] << (8 * j);
        logw(w);
    }
}

static const void* g_otex_ctor;  // the original's GtTexture(GtDevice*), GtTextureReference(group, texture)
static const void* g_oref_ctor;
static void image_into(u32* t, int f = -1) {  // pixels by the original's Create
    if (f < 0) f = gtimage_test::fmt();
    const int w = gtimage_test::side() >> (rnd() % 2), h = rnd() % 3 ? w : gtimage_test::side();
    const u32 a[3] = {(u32)w, (u32)h, (u32)f};
    call_thiscall(gtimage_test::g_fn[0][gtimage_test::I_CREATE], t, a, 3, nullptr);
    GtImage* g = (GtImage*)t;
    for (int i = 0; i < ((w * h * gtimage_test::bits(f)) >> 3); ++i) g->level[0][i] = (unsigned char)(rnd() % 3 ? 0x40 * (rnd() % 4) : rnd());
}
static const u32 kCrcs[4] = {0, 0x1111u, 0x2222u, 0x3333u};
static GtTexture* orig_texture(u32* dev) {
    u32* t = fresh(0x84);
    const u32 a[1] = {(u32)dev};
    call_thiscall(g_otex_ctor, t, a, 1, nullptr);
    if (rnd() % 6) image_into(t);
    GtTexture* x = (GtTexture*)t;
    const u32 k = rnd() % 4;
    x->checksum = k == 0 ? 0 : k == 1 ? kCrcs[1 + rnd() % 3] : rnd() | 1;
    if (!x->levels) x->checksum = kCrcs[1 + rnd() % 3];
    return x;
}

static void __thiscall dev_depth(u32*, float a, float b) { logw(0x54), logf(a), logf(b); }
static void __thiscall dev_undepth(u32*) { logw(0x58); }
static void __thiscall dev_blit_c(u32*, u32 t, float x, float y, float u0, float v0, float u1, float v1, u32 c, u32 f) {
    logw(0x5c), logw(t), logf(x), logf(y), logf(u0), logf(v0), logf(u1), logf(v1), logw(c), logw(f & 0xff);
}
static void __thiscall dev_blit(u32*, u32 t, float x, float y, float u0, float v0, float u1, float v1, u32 f) {
    logw(0x60), logw(t), logf(x), logf(y), logf(u0), logf(v0), logf(u1), logf(v1), logw(f & 0xff);
}
static void __thiscall dev_stretch_c(u32*, u32 t, float x, float y, float w, float h, float u0, float v0, float u1, float v1, u32 c,
                                     u32 f) {
    logw(0x7c), logw(t), logf(x), logf(y), logf(w), logf(h), logf(u0), logf(v0), logf(u1), logf(v1), logw(c), logw(f & 0xff);
}
static void __thiscall dev_stretch(u32*, u32 t, float x, float y, float w, float h, float u0, float v0, float u1, float v1, u32 f) {
    logw(0x80), logw(t), logf(x), logf(y), logf(w), logf(h), logf(u0), logf(v0), logf(u1), logf(v1), logw(f & 0xff);
}
static void __thiscall dev_box(u32*, u32 c, float x, float y, float w, float h, u32 f) {
    logw(0xa0), logw(c), logf(x), logf(y), logf(w), logf(h), logw(f & 0xff);
}
static GtTexture* __thiscall dev_load(u32* dev, const char* name, const char* file, u32 fh, u32 fv, u32 ra, u32 rb) {
    logw(0xbc), logs(name), logs(file), logw(fh & 0xff), logw(fv & 0xff), logw(ra & 0xff), logw(rb & 0xff);
    if (rnd() % 5 == 0) return nullptr;
    GtTexture* t = orig_texture(dev);
    t->name = (char*)hook_strdup(name), t->filename = (char*)hook_strdup(file);
    return t;
}
static GtTexture* __thiscall dev_create(u32* dev, int w, int h, int f) {
    logw(0xc0), logw((u32)w), logw((u32)h), logw((u32)f);
    if (rnd() % 5 == 0) return nullptr;
    GtTexture* t = orig_texture(dev);
    t->name = (char*)hook_strdup("made"), t->filename = (char*)hook_strdup("made.gti");
    return t;
}
static void* g_dev_vft[64];
static u32* new_device() {
    if (!g_dev_vft[0x54 / 4]) {
        g_dev_vft[0x54 / 4] = (void*)&dev_depth, g_dev_vft[0x58 / 4] = (void*)&dev_undepth;
        g_dev_vft[0x5c / 4] = (void*)&dev_blit_c, g_dev_vft[0x60 / 4] = (void*)&dev_blit;
        g_dev_vft[0x7c / 4] = (void*)&dev_stretch_c, g_dev_vft[0x80 / 4] = (void*)&dev_stretch;
        g_dev_vft[0xa0 / 4] = (void*)&dev_box, g_dev_vft[0xbc / 4] = (void*)&dev_load;
        g_dev_vft[0xc0 / 4] = (void*)&dev_create;
    }
    u32* d = fresh(0x80);
    d[0] = (u32)g_dev_vft;
    d[0x3c / 4] = 0;
    return d;
}

// ---- objects ------------------------------------------------------------------------

static const char* const kTex[4] = {"ccdiff_t0", "ccdiff_t1", "ccdiff_t2", "ccdiff_t3"};
static const char* const kPaths[4] = {".", "ccdiff_nodir", ".", "CCDIFF_NODIR"};
static char* tex_filename(int i) {  // ".\ccdiff_tN.gti", the case random
    char b[40];
    sprintf(b, ".\\%s.gti", kTex[i]);
    for (char* p = b; *p; ++p)
        if (*p >= 'a' && *p <= 'z' && rnd() % 3 == 0) *p -= 32;
    return (char*)hook_strdup(b);
}
// The device's own textures, some named like the files, some with their checksums.
static void device_textures(u32* dev, int n) {
    for (int i = 0; i < n; ++i) {
        GtTexture* t = orig_texture(dev);
        t->name = (char*)hook_strdup("pre");
        t->filename = rnd() % 2 ? tex_filename((int)(rnd() % 4)) : (char*)hook_strdup("other.gti");
    }
}
static GtTextureGroup* new_group(u32* dev) {
    GtTextureGroup* g = (GtTextureGroup*)fresh(0x18);
    g->device = (GtDevice*)dev;
    g->refs = nullptr, g->paths = nullptr;
    return g;
}
static GtTextureReference* orig_reference(GtTextureGroup* g, GtTexture* t) {
    u32* r = fresh(0x18);
    const u32 a[2] = {(u32)g, (u32)t};
    call_thiscall(g_oref_ctor, r, a, 2, nullptr);
    return (GtTextureReference*)r;
}
// n references in g, to new textures or to ones already referenced (from other groups too).
static void group_references(GtTextureGroup* g, u32* dev, int n) {
    GtTextureGroup* other = new_group(dev);
    GtTexture* last = nullptr;
    for (int i = 0; i < n; ++i) {
        GtTexture* t = last && rnd() % 3 == 0 ? last : orig_texture(dev);
        t->name = (char*)hook_strdup("ref"), t->filename = (char*)hook_strdup("ref.gti");
        if (rnd() % 4 == 0) orig_reference(other, t);
        orig_reference(g, t);
        last = t;
    }
}
static GtTexturePath* new_path(GtTextureGroup* g, const char* s) {  // appended
    GtTexturePath* p = (GtTexturePath*)fresh(0x10);
    p->group = g, p->next = nullptr, p->path = s ? (char*)hook_strdup(s) : nullptr;
    GtTexturePath* q = g->paths;
    if (!q) {
        g->paths = p, p->prev = nullptr;
    } else {
        while (q->next) q = q->next;
        q->next = p, p->prev = q;
    }
    return p;
}
static void group_paths(GtTextureGroup* g, int n) {
    for (int i = 0; i < n; ++i) new_path(g, kPaths[rnd() % 4]);
}
static u32* new_texture(int v, u32* dev) {  // by the DLL's own constructor
    u32* t = fresh(0x84);
    const u32 a[1] = {(u32)dev};
    call_thiscall(g_fn[v][T_CTOR], t, a, 1, nullptr);
    return t;
}

// A font with glyphs (some without references), for the drawing.
static const float kScales[6] = {1.0f, 1.0f, 0.5f, 2.0f, 1.5f, 0.75f};
// A float's bits (returned as bits: a float return goes through ST(0), which
// would quieten the signalling NaN).
static u32 some_float() {
    if (rnd() % 16 == 0) {  // signalling and quiet NaNs, infinities, -0, a denormal
        static const u32 kSpecial[7] = {0x7fa00000u, 0x7fc00000u, 0xffc00001u, 0x7f800000u, 0xff800000u, 0x80000000u, 0x00000001u};
        return kSpecial[rnd() % 7];
    }
    const u32 k = rnd() % 5;
    float f;
    if (k == 0) f = (float)((int)(rnd() % 1200) - 600);
    else if (k == 1) f = (float)((int)(rnd() % 2400) - 1200) * 0.5f;
    else if (k == 2) f = (float)((int)(rnd() % 20000) - 10000) / 37.0f;
    else if (k == 3) f = (float)(rnd() % 1000000) * 1.37f;
    else f = (float)((int)(rnd() % 400) - 200) / 3.0f;
    u32 u;
    memcpy(&u, &f, 4);
    return u;
}
static GtFont* draw_font(u32* dev) {
    GtFont* f = (GtFont*)fresh(0x420);
    f->device = (GtDevice*)dev;
    f->group = (GtTextureGroup*)fresh(0x18);
    f->subpixel = rnd() % 3 == 0;
    f->scale = rnd() % 4 ? kScales[rnd() % 6] : (float)(1 + rnd() % 3000) / 1000.0f;
    f->halign = (GTFONTALIGN)(rnd() % 7 ? rnd() % 3 : 3);
    f->valign = (GTFONTALIGN)(rnd() % 7 ? rnd() % 3 : 3);
    f->colour.value = rnd() % 2 ? 0xffffffffu : rnd();
    f->hspace = (int)(rnd() % 8) - 2;
    u32* tex = fresh(0x84);
    const u32 dense = rnd() % 4;
    for (int c = 0; c < 256; ++c) {
        if (rnd() % 4 > dense) {
            f->chars[c] = nullptr;
            continue;
        }
        u32* g = fresh(0x14);
        const bool big = rnd() % 8 == 0;
        g[0] = big ? rnd() : rnd() % 256, g[1] = big ? rnd() % 100000 : rnd() % 256;
        g[2] = rnd() % 40, g[3] = big ? rnd() : rnd() % 40;
        if (rnd() % 10 == 0) {
            g[4] = 0;
        } else {
            u32* r = fresh(0x18);
            r[5] = (u32)tex;
            g[4] = (u32)r;
        }
        f->chars[c] = (GtFontChar*)g;
    }
    return f;
}
// The arguments of the formats: strings, for %s and %d alike (3 at most).
static const char* const kArgs[3] = {"ab", "Ab\nq", ""};
static char* draw_text(bool fmt) {  // codes 1-10, glyphs or none, high codes; no '%' (all are formats)
    static const char kSet[] = "AaBbQqzZ019 .,-!'=[]";
    char* s = (char*)fresh(64);
    const int n = (int)(rnd() % 40);
    int i = 0, args = 0;
    for (; i < n; ++i) {
        const u32 k = rnd() % 8;
        s[i] = k == 0 ? (char)(1 + rnd() % 10) : k == 1 ? (char)(0x80 + rnd() % 0x7f) : k == 2 ? '\n' : kSet[rnd() % (sizeof kSet - 1)];
        if (fmt && args < 3 && i + 2 < n && rnd() % 12 == 0) s[i++] = '%', s[i] = rnd() % 2 ? 'd' : 's', ++args;
    }
    s[i] = 0;
    return s;
}

// ---- files --------------------------------------------------------------------------

static void write_file(const char* name, const unsigned char* b, int n) {
    FILE* f = fopen(name, "wb");
    if (f) fwrite(b, 1, (size_t)n, f), fclose(f);
}
static void tex_files() {
    using gtfile_test::g_buf;
    using gtfile_test::g_len;
    for (int i = 0; i < 4; ++i) {
        char name[32];
        sprintf(name, "%s.gti", kTex[i]);
        const u32 k = rnd() % 6;
        if (k == 0) {
            remove(name);
            continue;
        }
        g_len = 0;
        if (k == 1) {
            gtfile_test::put_random(1 + (int)(rnd() % 12));
        } else if (k <= 3) {
            gtfile_test::put4(0x6d497447u), gtfile_test::put4(4);
            gtfile_test::put4(0x30435243u), gtfile_test::put4(4), gtfile_test::put4(k == 2 ? rnd() | 1 : kCrcs[rnd() % 4]);
        } else {
            gtfile_test::gti_file();
        }
        write_file(name, g_buf, g_len);
    }
}
static char kFont[] = "ccdiff_font.txt";
static void font_file() {
    static char b[8192];
    int n = 0, longest = 6;
    const int lines = (int)(rnd() % 24);
    const int at = rnd() % 8 ? (int)(rnd() % 4) : -1;  // the "[Font]" line
    for (int l = 0; l < lines; ++l) {
        char s[220];
        const u32 k = rnd() % 12;
        if (l == at) {
            static const char* const kHead[4] = {"[Font]", "[font]", "[FONT]", " [Font]"};
            sprintf(s, "%s", kHead[rnd() % 8 ? 0 : rnd() % 4]);
        } else if (k == 0) {
            static const char* const kH[5] = {"HSpace = %d", "hspace=%d", "HSpace %d", "HSpace = %d 3", "HSpace  =   %d"};
            sprintf(s, kH[rnd() % 5], (int)(rnd() % 12) - 3);
        } else if (k <= 6) {
            static const char kC[] = "AaBbZz09 ='.!";
            const char c = rnd() % 10 ? kC[rnd() % (sizeof kC - 1)] : (char)(0x80 + rnd() % 0x7f);
            const int x = (int)(rnd() % 256), y = (int)(rnd() % 256), w = (int)(rnd() % 40) - 2, h = (int)(rnd() % 40);
            const char* t = rnd() % 8 ? kTex[rnd() % 4] : "missing";
            static const char* const kG[6] = {"'%c' = %d %d %d %d %s", "'%c'=%d %d %d %d %s", "'%c'  =  %d  %d %d %d   %s",
                                              "'%c' %d %d %d %d %s",   "'%c' = %d %d %d %s",   "'%c' = %d %d %d %d %s 7"};
            const int g = rnd() % 3 ? 0 : (int)(rnd() % 6);
            if (g == 4) sprintf(s, kG[g], c, x, y, w, t);
            else sprintf(s, kG[g], c, x, y, w, h, t);
        } else if (k == 7) {
            static const char* const kEnd[4] = {"[Other] = 1", "[End]=x", "[Other]", "[a b]"};
            sprintf(s, "%s", kEnd[rnd() % 4]);
        } else if (k == 8) {
            int m = sprintf(s, "'Q' =");
            const int tokens = (int)(rnd() % 24);
            for (int i = 0; i < tokens; ++i) m += sprintf(s + m, " %d", (int)(rnd() % 100));
        } else {
            static const char kJ[] = "ab =' ;[]xyz";
            const int m = (int)(rnd() % 30);
            for (int i = 0; i < m; ++i) s[i] = kJ[rnd() % (sizeof kJ - 1)];
            s[m] = 0;
        }
        int len = 0;
        while (s[len]) ++len;
        const bool last = l + 1 == lines;
        if (last && rnd() % 4 == 0) {  // no line end: not past the longest line (the rest of the buffer is the stack's)
            if (len > longest) len = longest;
            memcpy(b + n, s, (size_t)len), n += len;
            break;
        }
        memcpy(b + n, s, (size_t)len), n += len;
        if (len > longest) longest = len;
        static const char* const kEol[6] = {"\n", "\r\n", "\r", "\n\n", "\r\r\n", ""};
        const u32 e = rnd() % 10 < 6 ? 0 : 1 + rnd() % 5;
        if (e == 5) b[n++] = 0;
        else for (const char* p = kEol[e]; *p; ++p) b[n++] = *p;
    }
    write_file(kFont, (const unsigned char*)b, n);
}

// ---- runs ---------------------------------------------------------------------------

static u32 token(u32 x) {
    for (int d = 0; d < 2; ++d)
        for (int k = 0; k < 2; ++k)
            if (x && x == g_vft[d][k]) return 0x7ff79000u + (u32)k;
    return x;
}
static bool st0_op(int op) {
    return op == F_PUTCHAR || op == F_SWIDTH || op == F_LWIDTH || op == F_SHEIGHT || op == F_LHEIGHT;
}

static int gt3_run(int v, int op, u32* out, unsigned short cw) {
    arena_reset();
    g_nlog = 0;
    g_arena_on = true;
    set_cw(0x027f);
    void* self = nullptr;
    u32 a[12] = {};
    int na = 0;
    u32 ret_mask = 0;
    const void* fn = g_fn[v][op];
    for (u32& c : gtimage_test::g_colours) c = rnd();
    u32* dev = new_device();
    switch (op) {
    case T_CTOR:
        device_textures(dev, (int)(rnd() % 3));
        self = fresh(0x84), a[0] = (u32)dev, na = 1, ret_mask = 0xffffffffu;
        break;
    case T_COPY: case T_ASSIGN: {
        u32* b = fresh(0x84);
        if (rnd() % 2) b[0] = g_vft[0][1];
        self = op == T_COPY ? fresh(0x84) : new_texture(v, dev);
        a[0] = (u32)b, na = 1, ret_mask = 0xffffffffu;
        break;
    }
    case T_DTOR: case T_DELETE: {
        device_textures(dev, (int)(rnd() % 2));
        u32* t = new_texture(v, dev);
        device_textures(dev, (int)(rnd() % 2));
        GtTexture* x = (GtTexture*)t;
        if (rnd() % 4) image_into(t);
        x->name = rnd() % 4 ? (char*)hook_strdup("name") : nullptr;
        x->filename = rnd() % 4 ? (char*)hook_strdup("file.gti") : nullptr;
        self = t;
        if (op == T_DELETE) {
            fn = ((void**)t[0])[4];
            a[0] = rnd() % 4 ? 1 : 0, na = 1, ret_mask = 0xffffffffu;
        }
        break;
    }
    case T_NAME: case T_FILE: {
        u32* t = new_texture(v, dev);
        ((GtTexture*)t)->name = (char*)fresh(8), ((GtTexture*)t)->filename = (char*)fresh(8);
        self = rnd() % 4 ? t : nullptr, ret_mask = 0xffffffffu;
        break;
    }
    case T_NEXTREF: {
        u32* t = new_texture(v, dev);
        if (rnd() % 2) orig_reference(new_group(dev), (GtTexture*)t);
        self = t, a[0] = (u32)fresh(0x18), na = 1, ret_mask = 0xffffffffu;
        break;
    }
    case T_OWIDTH: case T_OHEIGHT: {
        GtTexture* t = (GtTexture*)new_texture(v, dev);
        t->levels = (int)(rnd() % 10), t->orig_w = (int)rnd(), t->orig_h = (int)rnd();
        self = t, a[0] = (u32)((int)(rnd() % 14) - 2), na = 1, ret_mask = 0xffffffffu;
        break;
    }
    case T_LOADAS: {
        if (rnd() % 10) gtfile_test::gti_file(), gtfile_test::write_input();
        GtTexture* t = (GtTexture*)new_texture(v, dev);
        if (rnd() % 3) image_into((u32*)t);
        t->filename = gtfile_test::kFile;
        self = t, a[0] = (u32)gtfile_test::some_format(), na = 1, ret_mask = 0xff;
        break;
    }
    case T_SCALE: case T_RESIZE: {
        GtTexture* t = (GtTexture*)new_texture(v, dev);
        image_into((u32*)t);
        t->orig_w = (int)(rnd() % 300), t->orig_h = (int)(rnd() % 300);
        self = t;
        if (op == T_SCALE) {
            static const float kF[6] = {1.0f, 0.5f, 2.0f, 0.75f, 1.3f, 0.25f};
            const float f = rnd() % 4 ? kF[rnd() % 6] : (float)(1 + rnd() % 2000) / 997.0f;
            memcpy(&a[0], &f, 4), na = 1;
        } else {
            a[0] = 1 + rnd() % 40, a[1] = 1 + rnd() % 40, a[2] = rnd() & 1, na = 3, ret_mask = 0xff;
        }
        break;
    }
    case T_NOTIFY: self = new_texture(v, dev); break;
    case R_CTOR: {
        GtTextureGroup* g = new_group(dev);
        group_references(g, dev, (int)(rnd() % 3));
        GtTexture* t = orig_texture(dev);
        if (rnd() % 2) orig_reference(new_group(dev), t);
        self = fresh(0x18), a[0] = (u32)g, a[1] = (u32)t, na = 2, ret_mask = 0xffffffffu;
        break;
    }
    case R_DTOR: {
        GtTextureGroup* g = new_group(dev);
        group_references(g, dev, (int)(rnd() % 3));
        GtTexture* t = orig_texture(dev);
        t->name = (char*)hook_strdup("t"), t->filename = rnd() % 2 ? (char*)hook_strdup("t.gti") : nullptr;
        if (rnd() % 2) orig_reference(new_group(dev), t);
        self = orig_reference(g, t);
        if (rnd() % 2) orig_reference(new_group(dev), t);
        group_references(g, dev, (int)(rnd() % 2));
        break;
    }
    case R_ASSIGN: case P_ASSIGN: case G_ASSIGN:
        self = fresh(0x18), a[0] = (u32)fresh(0x18), na = 1, ret_mask = 0xffffffffu;
        break;
    case R_TEX: self = rnd() % 4 ? fresh(0x18) : nullptr, ret_mask = 0xffffffffu; break;
    case P_CTOR: {
        GtTextureGroup* g = new_group(dev);
        group_paths(g, (int)(rnd() % 4));
        self = fresh(0x10), a[0] = (u32)g, a[1] = (u32)kPaths[rnd() % 4], na = 2, ret_mask = 0xffffffffu;
        break;
    }
    case P_DTOR: {
        GtTextureGroup* g = new_group(dev);
        group_paths(g, (int)(rnd() % 3));
        self = new_path(g, rnd() % 6 ? "here" : nullptr);
        group_paths(g, (int)(rnd() % 3));
        break;
    }
    case G_CTOR: self = fresh(0x18), a[0] = (u32)dev, na = 1, ret_mask = 0xffffffffu; break;
    case G_DTOR: case G_FLUSH: {
        GtTextureGroup* g = new_group(dev);
        group_references(g, dev, (int)(rnd() % 5));
        group_paths(g, (int)(rnd() % 4));
        self = g;
        break;
    }
    case G_ADDPATH: {
        GtTextureGroup* g = new_group(dev);
        group_paths(g, (int)(rnd() % 4));
        static char kF1[] = "%s", kF2[] = "dir%d", kF3[] = ".", kF4[] = "CCDIFF_nodir";
        static char* const kFmt[4] = {kF1, kF2, kF3, kF4};
        self = g, a[0] = (u32)g, a[1] = (u32)kFmt[rnd() % 4], na = 3;
        a[2] = (u32)kPaths[rnd() % 4];
        if (a[1] == (u32)kF2) a[2] = rnd() % 3;
        break;
    }
    case G_FLIP: case G_ROT:
        self = fresh(0x18), a[0] = rnd(), a[1] = rnd(), na = 2;  // only the low bytes are the bools
        break;
    case G_RESET: self = fresh(0x18); break;
    case G_LOAD: {
        tex_files();
        device_textures(dev, (int)(rnd() % 4));
        GtTextureGroup* g = new_group(dev);
        group_paths(g, (int)(rnd() % 4));
        if (rnd() % 2) group_references(g, dev, 1);
        unsigned char* fl = &((unsigned char*)g)[0xc];
        for (int k = 0; k < 4; ++k) fl[k] = (unsigned char)(rnd() % 3 ? rnd() & 1 : rnd());
        static char kN1[] = "ccdiff_t%d", kN2[] = "%s";
        self = g, a[0] = (u32)g, na = 3;
        if (rnd() % 2) a[1] = (u32)kN1, a[2] = rnd() % 5;
        else a[1] = (u32)kN2, a[2] = (u32)(rnd() % 5 ? kTex[rnd() % 4] : "CCDIFF_T1");
        ret_mask = 0xffffffffu;
        break;
    }
    case G_CREATE: {
        GtTextureGroup* g = new_group(dev);
        group_references(g, dev, (int)(rnd() % 2));
        self = g, a[0] = rnd() % 64, a[1] = rnd() % 64, a[2] = (u32)gtimage_test::fmt(), na = 3, ret_mask = 0xffffffffu;
        break;
    }
    case G_NEXTREF: {
        GtTextureGroup* g = new_group(dev);
        group_references(g, dev, (int)(rnd() % 3));
        self = g, a[0] = (u32)fresh(0x18), na = 1, ret_mask = 0xffffffffu;
        break;
    }
    case F_CTOR: {
        static char kP1[] = ".", kP2[] = "ccdiff_nodir";
        self = fresh(0x420), a[0] = (u32)dev, a[1] = rnd() % 3 == 0 ? 0 : (u32)(rnd() % 2 ? kP1 : kP2), na = 2;
        ret_mask = 0xffffffffu;
        break;
    }
    case F_DTOR: case F_LOAD: case F_UNLOAD: case F_READ: {
        static char kP1[] = ".", kP2[] = "ccdiff_nodir";
        u32* f = fresh(0x420);
        const u32 ca[2] = {(u32)dev, rnd() % 6 == 0 ? 0 : (u32)(rnd() % 5 ? kP1 : kP2)};
        call_thiscall(g_fn[0][F_CTOR], f, ca, 2, nullptr);
        GtFont* font = (GtFont*)f;
        if (!font->group->paths && rnd() % 2) new_path(font->group, ".");
        group_references(font->group, dev, (int)(rnd() % 3));
        for (int i = 0, n = (int)(rnd() % 6); i < n; ++i) font->chars[rnd() % 256] = (GtFontChar*)fresh(0x14);
        font->hspace = (int)(rnd() % 5);
        self = f;
        if (op == F_LOAD || op == F_READ) {
            tex_files();
            device_textures(dev, (int)(rnd() % 3));
            if (rnd() % 12) font_file();
            else remove(kFont);
            a[0] = (u32)kFont, na = 1, ret_mask = op == F_LOAD ? 0xffffffffu : 0xff;
        }
        break;
    }
    case F_ASSIGN: self = fresh(0x420), a[0] = (u32)fresh(0x420), na = 1, ret_mask = 0xffffffffu; break;
    case F_ALIGN: self = fresh(0x420), a[0] = rnd() % 4, a[1] = rnd() % 4, na = 2; break;
    case F_SCALE: case F_COLOR: self = fresh(0x420), a[0] = rnd() % 4 ? rnd() : 0x7f800001u + rnd() % 0x3fffffu, na = 1; break;
    case F_SUBPIXEL: self = fresh(0x420); break;
    case F_READLINE: {
        const int n = (int)(rnd() % 48);
        char* buf = (char*)fresh((u32)n + 8);
        static const char kL[] = "ab \n\r\n\r\0x";
        for (int i = 0; i < n + 8; ++i) buf[i] = kL[rnd() % (sizeof kL - 1)];
        const int at = n ? (int)(rnd() % (u32)(n + 1)) : 0;
        self = fresh(0x420), a[0] = (u32)(buf + at), a[1] = (u32)(buf + n), a[2] = (u32)fresh(64), na = 3, ret_mask = 0xffffffffu;
        break;
    }
    case F_PRINT: case F_PRINTF: case F_DEPTH: case F_DEPTHF: case F_PUTCHAR: {
        GtFont* f = draw_font(dev);
        self = f;
        a[0] = some_float(), a[1] = some_float();
        if (op == F_PUTCHAR) {
            a[2] = rnd() % 256, na = 3;
        } else if (op == F_PRINT || op == F_PRINTF) {
            a[2] = (u32)draw_text(op == F_PRINTF), na = 3;
        } else {
            a[2] = some_float(), a[3] = some_float();
            a[4] = (u32)draw_text(op == F_DEPTHF), na = 5;
        }
        if (op == F_PRINTF || op == F_DEPTHF) {  // cdecl: this first, then the arguments for %d and %s
            for (int k = na; k > 0; --k) a[k] = a[k - 1];
            a[0] = (u32)f, ++na;
            for (int k = 0; k < 3; ++k) a[na++] = (u32)kArgs[rnd() % 3];
        }
        break;
    }
    case F_SWIDTH: case F_LWIDTH: case F_SHEIGHT: case F_LHEIGHT: case F_ROWS: {
        GtFont* f = draw_font(dev);
        self = f;
        a[0] = (u32)f, a[1] = rnd() % 12 ? (u32)draw_text(true) : 0, na = 2;
        for (int k = 0; k < 3; ++k) a[na++] = (u32)kArgs[rnd() % 3];
        if (op == F_ROWS) ret_mask = 0xffffffffu;
        break;
    }
    default: break;
    }
    set_cw(cw);
    srt_test::paint_stack();
    unsigned char st0[10] = {};
    const u32 ret = call_thiscall(fn, self, a, na, st0_op(op) ? st0 : nullptr);
    const bool leak = fpu_tags() != 0xffff;
    if (leak) fpu_reset(cw);
    int k = 0;
    const u32* w = (const u32*)g_arena;
    for (u32 i = 0; i < g_arena_used / 4; ++i) out[k++] = token(w[i]);
    out[k++] = (u32)g_ndel;
    for (int i = 0; i < g_ndel; ++i) out[k++] = g_dels[i];
    out[k++] = ret_mask ? token(ret & ret_mask) : 0;
    if (st0_op(op)) {
        u32 s[3] = {};
        memcpy(s, st0, 10);
        for (u32 x : s) out[k++] = x;
    }
    out[k++] = leak;
    out[k++] = (u32)g_nlog;
    for (int i = 0; i < g_nlog; ++i) out[k++] = token(g_log[i]);
    if (v == 0) {
        if (g_nlog) ++g_cov[1];
        if ((op == G_LOAD || op == G_CREATE) && ret) ++g_cov[0];
        if (op == F_LOAD && ((GtFont*)self)->group->refs) ++g_cov[0];  // Read made glyphs
    }
    g_arena_on = false;
    gtimage_test::clear_tail();
    return k;
}

static void remove_files() {
    remove(kFont), remove(gtfile_test::kFile);
    for (const char* t : kTex) {
        char name[32];
        sprintf(name, "%s.gti", t);
        remove(name);
    }
}

static int run_gttexture(void* orig_dll, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < GT3_COUNT; ++op) {
        g_fn[0][op] = GetProcAddress(orig_dll, kGt3Ops[op].name);
        g_fn[1][op] = GetProcAddress(ours, kGt3Ops[op].name);
        if (!g_fn[0][op] || !g_fn[1][op]) {
            printf("%-42s missing export\n", kGt3Ops[op].label);
            return 1;
        }
        if (g_fn[0][op] != g_fn[1][op] && (!filter || filter_hit(kGt3Ops[op].label, filter))) any = true;
    }
    if (!any) return 0;
    static const char* const kVft[2] = {"??_7GtImage@@6B@", "??_7GtTexture@@6B@"};
    for (int d = 0; d < 2; ++d)
        for (int k = 0; k < 2; ++k) g_vft[d][k] = (u32)GetProcAddress(d ? ours : orig_dll, kVft[k]);
    for (int k = 0; k < gtimage_test::GI_COUNT; ++k) {
        gtimage_test::g_fn[0][k] = GetProcAddress(orig_dll, gtimage_test::kGiOps[k].name);
        gtimage_test::g_fn[1][k] = GetProcAddress(ours, gtimage_test::kGiOps[k].name);
    }
    gtimage_test::g_vft[0] = g_vft[0][0], gtimage_test::g_vft[1] = g_vft[1][0];
    g_otex_ctor = g_fn[0][T_CTOR], g_oref_ctor = g_fn[0][R_CTOR];
    if (!hook_heap(orig_dll, ours) || !hook_strings(orig_dll, ours)) {
        printf("%-42s imports not found: skipped\n", "GtTexture");
        return 1;
    }
    set_cw(cw);
    for (int d = 0; d < 2; ++d) gtimage_test::same_quantiser_state(d);
    int failures = 0;
    for (int op = 0; op < GT3_COUNT; ++op) {
        if (filter && !filter_hit(kGt3Ops[op].label, filter)) continue;
        if (g_fn[0][op] == g_fn[1][op] && op != T_DELETE) continue;
        printf("%-42s ", kGt3Ops[op].label);
        fflush(nullptr);
        Stat sd = {};
        int shown = 0;
        for (u32& c : g_cov) c = 0;
        const bool big = op == T_LOADAS || op == T_SCALE || op == T_RESIZE || op == G_LOAD || op == F_LOAD || op == F_READ ||
                         op == F_PRINT || op == F_PRINTF || op == F_DEPTH || op == F_DEPTHF || op == F_PUTCHAR ||
                         op == F_SWIDTH || op == F_LWIDTH || op == F_SHEIGHT || op == F_LHEIGHT || op == F_READLINE;
        const int n = big ? iterations / 10 : iterations / 40;
        for (int it = 0; it < n; ++it) {
            static u32 wa[1 << 18], wb[1 << 18];
            const u64 seed = 0x7e3du ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            int na = 0;
            if (!guard_orig([&] { na = gt3_run(0, op, wa, cw); })) continue;
            u32 keep[2];
            memcpy(keep, g_cov, sizeof keep);
            g_rng = seed;
            int nb = 0;
            guard_ours([&] { nb = gt3_run(1, op, wb, cw); });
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
        remove_files();
        const bool ok = sd.exact == sd.n;
        if (!ok) ++failures;
        printf("%8u %12s %22s %22s  (%u made or loaded, %u with device calls)\n", sd.n, ok ? "exact" : "DIFF", "(arena)", "",
               g_cov[0], g_cov[1]);
        fflush(nullptr);
    }
    return failures;
}

}  // namespace gttexture_test
using gttexture_test::run_gttexture;
