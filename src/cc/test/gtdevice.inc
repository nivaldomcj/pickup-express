// Included by ccdiff.cpp after gttexture.inc. The device base: GtDevice and
// GtEnumDevices (docs/port/cc-replacement.md, "Step 4.6.4"). GtOpenDevice shows
// message boxes on failure and creates a real device on success: it is tested
// in the game (step 4.6.5).
//
// Each case builds a device with the DLL's own constructor, then gives it a
// vftable of the test's: the DLL's own slots, with the pure ones (Begin, End,
// DrawPoint, DrawLine, DrawTriangle, ...) and the X/Y/U/V corrections replaced
// by functions that log each call. A triangle is logged by the fields its
// vertices define (uv when has_uv, the rhw-scaled set when projected; the
// rest is the stack's). The corrections are 0, the Direct3D plugins' 0.5 for
// U and V, small values or special ones; the positions, sizes, uv and angles
// include signalling NaNs, infinities and -0 (passed as bits); the clip
// window, screen size and blit depth vary. Compared: the arena (the vftables
// as tokens), the deletes and frees, the log, the result (80 bits of ST(0)
// for the corrections).

#include "../gtdevice.h"

namespace gtdevice_test {

using clip_test::fresh;

// Argument shapes: T texture, f position or size, u texture coordinate, a
// angle, c colour, b bool, A blend mode, i small int, F format, I image.
#define GT4_OPS(X)                                                                                                     \
    X(D_CTOR, "GtDevice::GtDevice", "??0GtDevice@@IAE@PAUHINSTANCE__@@PAUHWND__@@@Z", "")                               \
    X(D_COPY, "GtDevice::GtDevice(const&)", "??0GtDevice@@QAE@ABV0@@Z", "")                                             \
    X(D_ASSIGN, "GtDevice::operator=", "??4GtDevice@@QAEAAV0@ABV0@@Z", "")                                              \
    X(D_DTOR, "GtDevice::~GtDevice", "??1GtDevice@@MAE@XZ", "")                                                         \
    X(D_DELETE, "GtDevice::`vftable' (delete)", "??_7GtDevice@@6B@", "")                                                \
    X(D_RELEASE, "GtDevice::Release", "?Release@GtDevice@@QAEXXZ", "")                                                  \
    X(D_FLUSH, "GtDevice::FlushTextures", "?FlushTextures@GtDevice@@IAEXXZ", "")                                        \
    X(D_NEXT, "GtDevice::GetNextTexture", "?GetNextTexture@GtDevice@@QAEPAVGtTexture@@PAV2@@Z", "")                     \
    X(D_CREATE, "GtDevice::CreateTexture", "?CreateTexture@GtDevice@@MAEPAVGtTexture@@HHW4GT_FMT@@@Z", "iiF")          \
    X(D_PROCESS, "GtDevice::ProcessPoly", "?ProcessPoly@GtDevice@@UAEXAAVCcPolyVertex@@00H@Z", "")                     \
    X(D_XCORR, "GtDevice::GetXCorrection", "?GetXCorrection@GtDevice@@UAE?BMXZ", "")                                    \
    X(D_YCORR, "GtDevice::GetYCorrection", "?GetYCorrection@GtDevice@@UAE?BMXZ", "")                                    \
    X(D_UCORR, "GtDevice::GetUCorrection", "?GetUCorrection@GtDevice@@UAE?BMXZ", "")                                    \
    X(D_VCORR, "GtDevice::GetVCorrection", "?GetVCorrection@GtDevice@@UAE?BMXZ", "")                                    \
    X(D_FOGON, "GtDevice::FogEnable", "?FogEnable@GtDevice@@UAEXVCcColorInt@@M@Z", "cf")                                \
    X(D_FOGOFF, "GtDevice::FogDisable", "?FogDisable@GtDevice@@UAEXXZ", "")                                             \
    X(D_ZRANGE, "GtDevice::SetZRange", "?SetZRange@GtDevice@@UAEXMM@Z", "ff")                                           \
    X(D_DEPTHON, "GtDevice::EnableBlitDepth", "?EnableBlitDepth@GtDevice@@UAEXMM@Z", "ff")                              \
    X(D_DEPTHOFF, "GtDevice::DisableBlitDepth", "?DisableBlitDepth@GtDevice@@UAEXXZ", "")                               \
    X(D_BLIT_C, "GtDevice::Blit(uv, colour)", "?Blit@GtDevice@@UAEXPAVGtTexture@@MMMMMMVCcColorInt@@_N@Z", "Tffuuuucb") \
    X(D_BLIT_UV, "GtDevice::Blit(uv)", "?Blit@GtDevice@@UAEXPAVGtTexture@@MMMMMM_N@Z", "Tffuuuub")                      \
    X(D_BLIT_COL, "GtDevice::Blit(colour)", "?Blit@GtDevice@@UAEXPAVGtTexture@@MMVCcColorInt@@_N@Z", "Tffcb")           \
    X(D_BLIT, "GtDevice::Blit", "?Blit@GtDevice@@UAEXPAVGtTexture@@MM_N@Z", "Tffb")                                     \
    X(D_ROT_C, "GtDevice::BlitRotate(uv, colour)", "?BlitRotate@GtDevice@@UAEXPAVGtTexture@@MMMMMMMVCcColorInt@@_N@Z", "Tffuuuuacb") \
    X(D_ROT_UV, "GtDevice::BlitRotate(uv)", "?BlitRotate@GtDevice@@UAEXPAVGtTexture@@MMMMMMM_N@Z", "Tffuuuuab")         \
    X(D_ROT_COL, "GtDevice::BlitRotate(colour)", "?BlitRotate@GtDevice@@UAEXPAVGtTexture@@MMMVCcColorInt@@_N@Z", "Tffacb") \
    X(D_ROT, "GtDevice::BlitRotate", "?BlitRotate@GtDevice@@UAEXPAVGtTexture@@MMM_N@Z", "Tffab")                        \
    X(D_STR_C, "GtDevice::BlitStretch(uv, colour)", "?BlitStretch@GtDevice@@UAEXPAVGtTexture@@MMMMMMMMVCcColorInt@@_N@Z", "Tffffuuuucb") \
    X(D_STR_UV, "GtDevice::BlitStretch(uv)", "?BlitStretch@GtDevice@@UAEXPAVGtTexture@@MMMMMMMM_N@Z", "Tffffuuuub")     \
    X(D_STR_COL, "GtDevice::BlitStretch(colour)", "?BlitStretch@GtDevice@@UAEXPAVGtTexture@@MMMMVCcColorInt@@_N@Z", "Tffffcb") \
    X(D_STR, "GtDevice::BlitStretch", "?BlitStretch@GtDevice@@UAEXPAVGtTexture@@MMMM_N@Z", "Tffffb")                    \
    X(D_SROT_C, "GtDevice::BlitStretchRotate(uv, colour)", "?BlitStretchRotate@GtDevice@@UAEXPAVGtTexture@@MMMMMMMMMVCcColorInt@@_N@Z", "Tffffuuuuacb") \
    X(D_SROT_UV, "GtDevice::BlitStretchRotate(uv)", "?BlitStretchRotate@GtDevice@@UAEXPAVGtTexture@@MMMMMMMMM_N@Z", "Tffffuuuuab") \
    X(D_SROT_COL, "GtDevice::BlitStretchRotate(colour)", "?BlitStretchRotate@GtDevice@@UAEXPAVGtTexture@@MMMMMVCcColorInt@@_N@Z", "Tffffacb") \
    X(D_SROT, "GtDevice::BlitStretchRotate", "?BlitStretchRotate@GtDevice@@UAEXPAVGtTexture@@MMMMM_N@Z", "Tffffab")     \
    X(D_FILL_A, "GtDevice::Fill(blend)", "?Fill@GtDevice@@UAEXVCcColorInt@@MMMMW4GT_ALPHA@@_N@Z", "cffffAb")           \
    X(D_FILL, "GtDevice::Fill", "?Fill@GtDevice@@UAEXVCcColorInt@@MMMM_N@Z", "cffffb")                                  \
    X(D_SCREENFMT, "GtDevice::GetScreenFormat", "?GetScreenFormat@GtDevice@@UAE?AW4GT_FMT@@XZ", "")                     \
    X(D_READ, "GtDevice::ReadScreen", "?ReadScreen@GtDevice@@UAEPAVGtImage@@PAV2@@Z", "I")                              \
    X(D_WRITE, "GtDevice::WriteScreen", "?WriteScreen@GtDevice@@UAE_NPAVGtImage@@HH@Z", "Iii")                          \
    X(D_SETCLIP, "GtDevice::SetClipWindow", "?SetClipWindow@GtDevice@@UAEXMMMM@Z", "ffff")                              \
    X(D_RESETCLIP, "GtDevice::ResetClipWindow", "?ResetClipWindow@GtDevice@@UAEXXZ", "")                                \
    X(D_CLIPPOLY, "GtDevice::ClipPoly", "?ClipPoly@GtDevice@@IAEXAAVGtVertex@@00H@Z", "")                               \
    X(D_CLIPLINE, "GtDevice::ClipLine", "?ClipLine@GtDevice@@IAEXAAVGtVertex@@00H@Z", "")                               \
    X(D_ENUM, "GtEnumDevices", "?GtEnumDevices@@YA_NP6A_NPAD0PAX@Z1@Z", "")                                             \
    X(D_OPEN, "GtOpenDevice", "?GtOpenDevice@@YAPAVGtDevice@@PADPAUHWND__@@@Z", "")
enum Gt4OpId {
#define GT4_ID(id, label, name, shape) id,
    GT4_OPS(GT4_ID)
#undef GT4_ID
        GT4_COUNT
};
static const struct {
    const char* label;
    const char* name;
    const char* shape;
} kGt4Ops[GT4_COUNT] = {
#define GT4_DEF(id, label, name, shape) {label, name, shape},
    GT4_OPS(GT4_DEF)
#undef GT4_DEF
};
static const void* g_fn[2][GT4_COUNT];
static u32 g_vft[2];        // each DLL's GtDevice vftable
static void* g_tvft[2][49];  // the test's, per DLL
static u32 g_cov[2];        // triangles drawn; cut vertices (clipped triangles)

// ---- the log ------------------------------------------------------------------------

static u32 g_log[1 << 15];
static int g_nlog, g_ntri;
static void logw(u32 x) {
    if (g_nlog < (int)(sizeof g_log / 4)) g_log[g_nlog++] = x;
}
static void logf(const float& f) { logw(*(const volatile u32*)&f); }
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
static void log_vertex(const GtVertex* v) {
    if (!v) {
        logw(0xdead0000u);
        return;
    }
    logw(v->gouraud | v->alpha << 8 | v->has_uv << 16 | v->rhw_valid << 24), logw(v->projected);
    logf(v->sx), logf(v->sy), logf(v->z), logf(v->r), logf(v->g), logf(v->b), logf(v->a), logf(v->rhw);
    if (v->has_uv) logf(v->u), logf(v->v);
    if (v->projected) {
        logf(v->rw), logf(v->gw), logf(v->bw), logf(v->aw);
        if (v->has_uv) logf(v->uw), logf(v->vw);
    }
}

// ---- the test's slots ---------------------------------------------------------------

static float g_corr[4];  // X, Y, U, V
static void __thiscall t_none0(u32*) { logw(0xd0); }
static bool __thiscall t_setmode(u32*, int, int, u32) { logw(0xd2); return false; }
static float __thiscall t_corr_x(u32*) { logw(0xd9); return g_corr[0]; }
static float __thiscall t_corr_y(u32*) { logw(0xda); return g_corr[1]; }
static float __thiscall t_corr_u(u32*) { logw(0xdb); return g_corr[2]; }
static float __thiscall t_corr_v(u32*) { logw(0xdc); return g_corr[3]; }
static void __thiscall t_begin(u32*, const GtBatchMaterial* m, int zmode, int prim) {
    logw(0xe0), logw(m->gouraud), logw((u32)m->alpha), logw((u32)m->texture), logw(m->unknown_c), logw((u32)zmode), logw((u32)prim);
}
static void __thiscall t_end(u32*) { logw(0xe1); }
static void __thiscall t_point(u32*, GtVertex* a) { logw(0xe2), log_vertex(a); }
static void __thiscall t_line(u32*, GtVertex* a, GtVertex* b) { logw(0xe3), log_vertex(a), log_vertex(b); }
static void __thiscall t_tri(u32*, GtVertex* a, GtVertex* b, GtVertex* c) {
    logw(0xe4), log_vertex(a), log_vertex(b), log_vertex(c);
    ++g_ntri;
}
static GtTexture* __thiscall t_load(u32*, char*, char*, u32, u32, u32, u32) {
    logw(0xef);
    return nullptr;
}
static void build_vftable(int v) {
    const void* const* real = (const void* const*)g_vft[v];
    for (int k = 0; k < 49; ++k) g_tvft[v][k] = (void*)real[k];
    for (int k = 3; k <= 8; ++k) g_tvft[v][k] = (void*)&t_none0;
    g_tvft[v][2] = (void*)&t_setmode;
    g_tvft[v][9] = (void*)&t_corr_x, g_tvft[v][10] = (void*)&t_corr_y;
    g_tvft[v][11] = (void*)&t_corr_u, g_tvft[v][12] = (void*)&t_corr_v;
    g_tvft[v][16] = (void*)&t_begin, g_tvft[v][17] = (void*)&t_end;
    g_tvft[v][18] = (void*)&t_point, g_tvft[v][19] = (void*)&t_line, g_tvft[v][20] = (void*)&t_tri;
    g_tvft[v][47] = (void*)&t_load;
}

// The objects at +0x40: their deleting destructor (slot 4) unlinks and logs.
struct TestObject {
    void** vft;
    TestObject* next;
    u32* device;
};
static void __thiscall t_obj_delete(TestObject* o, int flags) {
    logw(0xf0), logw((u32)o), logw((u32)flags);
    *(TestObject**)((char*)o->device + 0x40) = o->next;
}
static void* g_obj_vft[5] = {nullptr, nullptr, nullptr, nullptr, (void*)&t_obj_delete};

// ---- inputs -------------------------------------------------------------------------

static const u32 kSpecials[8] = {0x7fa00000u, 0x7fc00000u, 0xffc00001u, 0x7f800000u, 0xff800000u, 0x80000000u, 0x00000001u, 0};
static u32 bits_of(float f) {
    u32 u;
    memcpy(&u, &f, 4);
    return u;
}
static u32 gen(char kind) {
    if (rnd() % 24 == 0) return kSpecials[rnd() % 8];
    switch (kind) {
    case 'f': {  // around a 640 x 480 window
        const u32 k = rnd() % 4;
        if (k == 0) return bits_of((float)((int)(rnd() % 900) - 130));
        if (k == 1) return bits_of((float)((int)(rnd() % 1800) - 260) * 0.5f);
        if (k == 2) return bits_of((float)((int)(rnd() % 90000) - 13000) / 97.0f);
        return bits_of((float)((int)(rnd() % 4000) - 2000) / 3.0f);
    }
    case 'u': return bits_of(rnd() % 3 ? (float)(rnd() % 260) : (float)((int)(rnd() % 6000) - 1000) / 17.0f);
    case 'a': {
        const u32 k = rnd() % 6;
        if (k == 0) return 0;
        if (k == 1) return 0x80000000u;
        return bits_of((float)((int)(rnd() % 20000) - 10000) / 1371.0f);
    }
    default: return rnd();
    }
}
static void set_corrections() {
    const u32 k = rnd() % 4;
    for (int i = 0; i < 4; ++i) {
        u32 b = 0;
        if (k == 1) b = i >= 2 ? 0x3f000000u : 0;
        else if (k == 2) b = bits_of((float)((int)(rnd() % 17) - 8) / 8.0f);
        else if (k == 3) b = rnd() % 3 ? bits_of((float)((int)(rnd() % 200) - 100) / 7.0f) : kSpecials[1 + rnd() % 6];
        memcpy(&g_corr[i], &b, 4);
    }
}
static u32* texture_for_blit() {  // only the format (IsAlpha) and the original size are read
    u32* t = fresh(0x84);
    GtTexture* x = (GtTexture*)t;
    x->format = (GT_FMT)gtimage_test::fmt();
    x->orig_w = rnd() % 16 ? (int)(1 + rnd() % 512) : (int)(rnd() % 3) - 1;
    x->orig_h = rnd() % 16 ? (int)(1 + rnd() % 512) : (int)(rnd() % 3) - 1;
    return t;
}
static void random_vertex(GtVertex* v, bool proj, bool uv) {
    v->gouraud = (unsigned char)(rnd() & 1), v->alpha = (unsigned char)(rnd() & 1);
    v->has_uv = uv, v->rhw_valid = (unsigned char)(rnd() & 1), v->projected = proj;
    u32* f = (u32*)&v->sx;
    for (int i = 0; i < 16; ++i) f[i] = gen(i < 2 ? 'f' : 'u');
}
static u32* new_device(int v) {
    u32* d = fresh(0x58);
    const u32 a[2] = {0, rnd()};  // no library: Release would free it
    call_thiscall(g_fn[v][D_CTOR], d, a, 2, nullptr);
    GtDevice* g = (GtDevice*)d;
    const u32 k = rnd() % 4;
    g->screen_w = k ? 640.0f : (float)(rnd() % 1200), g->screen_h = k ? 480.0f : (float)(rnd() % 1000);
    if (rnd() % 3) {  // a window inside the screen or random
        g->clip_x0 = (float)(rnd() % 200), g->clip_x1 = 400.0f + (float)(rnd() % 300);
        g->clip_y0 = (float)(rnd() % 150), g->clip_y1 = 300.0f + (float)(rnd() % 200);
    } else {
        g->clip_x0 = 0, g->clip_x1 = g->screen_w, g->clip_y0 = 0, g->clip_y1 = g->screen_h;
    }
    const u32 z = rnd() % 4;
    if (z == 1) g->blit_z = (float)(1 + rnd() % 1000) / 1000.0f, g->blit_rhw = (float)(1 + rnd() % 100) / 50.0f;
    else if (z == 2) g->blit_z = -(float)(rnd() % 10);
    else if (z == 3 && rnd() % 4 == 0) memcpy(&g->blit_z, &kSpecials[1], 4);
    d[0] = (u32)g_tvft[v];
    return d;
}
static void device_lists(u32* d) {
    for (int i = 0, n = (int)(rnd() % 3); i < n; ++i) gttexture_test::orig_texture(d);
    for (int i = 0, n = (int)(rnd() % 3); i < n; ++i) {
        TestObject* o = (TestObject*)fresh(sizeof(TestObject));
        o->vft = g_obj_vft, o->device = d;
        o->next = *(TestObject**)((char*)d + 0x40);
        *(TestObject**)((char*)d + 0x40) = o;
    }
}

// GtEnumDevices' callback (cdecl): the file and the driver's name, logged.
static bool __cdecl t_enum(char* file, char* name, void* user) {
    logw(0xc0), logs(file), logs(name), logw((u32)user);
    return rnd() % 4 != 0;
}

// ---- runs ---------------------------------------------------------------------------

static u32 token(u32 x) {
    for (int d = 0; d < 2; ++d) {
        if (x && x == g_vft[d]) return 0x7ff7b000u;
        if (x && x == (u32)g_tvft[d]) return 0x7ff7b001u;
        if (x && x == gttexture_test::g_vft[d][0]) return 0x7ff79000u;
        if (x && x == gttexture_test::g_vft[d][1]) return 0x7ff79001u;
    }
    return x;
}
static bool st0_op(int op) { return op >= D_XCORR && op <= D_VCORR; }

static int gt4_run(int v, int op, u32* out, unsigned short cw) {
    arena_reset();
    g_nlog = 0, g_ntri = 0;
    gttexture_test::g_nlog = 0;
    g_arena_on = true;
    set_cw(0x027f);
    set_corrections();
    void* self = nullptr;
    u32 a[16] = {};
    int na = 0;
    u32 ret_mask = 0;
    const void* fn = g_fn[v][op];
    void* lib = nullptr;
    switch (op) {
    case D_CTOR: self = fresh(0x58), a[0] = rnd(), a[1] = rnd(), na = 2, ret_mask = 0xffffffffu; break;
    case D_COPY: case D_ASSIGN:
        self = op == D_COPY ? fresh(0x58) : new_device(v);
        a[0] = (u32)fresh(0x58), na = 1, ret_mask = 0xffffffffu;
        break;
    case D_DTOR: case D_DELETE: case D_RELEASE: case D_FLUSH: {
        u32* d = new_device(v);
        device_lists(d);
        self = d;
        if (op == D_DELETE) fn = ((void**)g_tvft[v])[46], a[0] = rnd() % 4 ? 1 : 0, na = 1, ret_mask = 0xffffffffu;
        if (op == D_RELEASE) {
            if (rnd() % 3 == 0) lib = LoadLibraryA("msvcrt.dll"), ((GtDevice*)d)->lib = (HINSTANCE__*)lib;  // freed by Release
            else ((GtDevice*)d)->lib = nullptr;
            if (rnd() % 8 == 0) self = nullptr;
        }
        break;
    }
    case D_NEXT: {
        u32* d = new_device(v);
        device_lists(d);
        GtTexture* t = ((GtDevice*)d)->textures;
        self = d, a[0] = t && rnd() % 2 ? (u32)t : 0, na = 1, ret_mask = 0xffffffffu;
        break;
    }
    case D_PROCESS: {
        u32* d = new_device(v);
        self = d;
        for (int k = 0; k < 3; ++k) {
            u32* p = fresh(0x54);
            random_vertex((GtVertex*)(p + 3), rnd() & 1, rnd() & 1);
            a[k] = rnd() % 10 ? (u32)p : 0;
        }
        a[3] = rnd() % 4, na = 4;
        break;
    }
    case D_CLIPPOLY: case D_CLIPLINE: {
        u32* d = new_device(v);
        self = d;
        const bool proj = rnd() & 1, uv = rnd() % 3 != 0;
        for (int k = 0; k < 3; ++k) {
            GtVertex* x = (GtVertex*)fresh(0x48);
            random_vertex(x, proj, uv);
            a[k] = (u32)x;
        }
        if (op == D_CLIPLINE) a[2] = (u32)fresh(0x48), ((GtVertex*)a[2])->has_uv = 0, ((GtVertex*)a[2])->projected = 0;
        a[3] = rnd() % 8 ? rnd() % 5 : (u32)-1, na = 4;
        if (op == D_CLIPLINE) a[3] = rnd() % 6;
        break;
    }
    case D_ENUM: {
        static const u32 kUser = 0x1234;
        self = nullptr, a[0] = (u32)&t_enum, a[1] = kUser, na = 2, ret_mask = 0xff;
        break;
    }
    default: {
        u32* d = new_device(v);
        self = d;
        if (op == D_RESETCLIP || op == D_SETCLIP) {
            GtDevice* g = (GtDevice*)d;
            g->screen_w = (float)(rnd() % 1300) - (rnd() % 8 == 0 ? 2000.0f : 0.0f), g->screen_h = (float)(rnd() % 1000);
            if (rnd() % 12 == 0) memcpy(&g->screen_h, &kSpecials[rnd() % 7], 4);
        }
        const char* s = kGt4Ops[op].shape;
        for (; *s; ++s) {
            u32 x;
            switch (*s) {
            case 'T': x = (u32)texture_for_blit(); break;
            case 'c': x = rnd() % 3 ? rnd() : 0xffffffffu; break;
            case 'b': x = (rnd() & ~0xffu) | (rnd() % 3 == 0 ? 1 : 0); break;
            case 'A': x = rnd() % 4; break;
            case 'i': x = rnd() % 300; break;
            case 'F': x = (u32)gtimage_test::fmt(); break;
            case 'I': x = (u32)fresh(0x50); break;
            default: x = gen(*s); break;
            }
            a[na++] = x;
        }
        ret_mask = op == D_CREATE || op == D_READ || op == D_SCREENFMT ? 0xffffffffu : op == D_WRITE ? 0xff : 0;
        break;
    }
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
        u32 s3[3] = {};
        memcpy(s3, st0, 10);
        for (u32 x : s3) out[k++] = x;
    }
    out[k++] = leak;
    out[k++] = (u32)g_nlog;
    for (int i = 0; i < g_nlog; ++i) out[k++] = token(g_log[i]);
    if (v == 0) g_cov[0] += (u32)g_ntri, g_cov[1] += g_ntri > 2 ? 1 : 0;
    g_arena_on = false;
    gtimage_test::clear_tail();
    (void)lib;
    return k;
}

static int run_gtdevice(void* orig_dll, void* ours, unsigned short cw, int iterations, const char* filter, int examples) {
    bool any = false;
    for (int op = 0; op < GT4_COUNT; ++op) {
        g_fn[0][op] = GetProcAddress(orig_dll, kGt4Ops[op].name);
        g_fn[1][op] = GetProcAddress(ours, kGt4Ops[op].name);
        if (!g_fn[0][op] || !g_fn[1][op]) {
            printf("%-42s missing export\n", kGt4Ops[op].label);
            return 1;
        }
        if (g_fn[0][op] != g_fn[1][op] && (!filter || filter_hit(kGt4Ops[op].label, filter))) any = true;
    }
    if (!any) return 0;
    for (int d = 0; d < 2; ++d) g_vft[d] = (u32)g_fn[d][D_DELETE], build_vftable(d);
    // gttexture.inc's helpers (the original's textures) and their vftables.
    static const char* const kTexVft[2] = {"??_7GtImage@@6B@", "??_7GtTexture@@6B@"};
    for (int d = 0; d < 2; ++d)
        for (int i = 0; i < 2; ++i) gttexture_test::g_vft[d][i] = (u32)GetProcAddress(d ? ours : orig_dll, kTexVft[i]);
    gttexture_test::g_otex_ctor = GetProcAddress(orig_dll, "??0GtTexture@@IAE@PAVGtDevice@@@Z");
    for (int i = 0; i < gtimage_test::GI_COUNT; ++i) {
        gtimage_test::g_fn[0][i] = GetProcAddress(orig_dll, gtimage_test::kGiOps[i].name);
        gtimage_test::g_fn[1][i] = GetProcAddress(ours, gtimage_test::kGiOps[i].name);
    }
    if (!hook_heap(orig_dll, ours) || !hook_strings(orig_dll, ours)) {
        printf("%-42s imports not found: skipped\n", "GtDevice");
        return 1;
    }
    set_cw(cw);
    int failures = 0;
    for (int op = 0; op < GT4_COUNT; ++op) {
        if (filter && !filter_hit(kGt4Ops[op].label, filter)) continue;
        if (op == D_OPEN) {
            printf("%-42s %8s %12s  (tested in the game: message boxes, a real device)\n", kGt4Ops[op].label, "-", "skipped");
            continue;
        }
        printf("%-42s ", kGt4Ops[op].label);
        fflush(nullptr);
        Stat sd = {};
        int shown = 0;
        for (u32& c : g_cov) c = 0;
        const bool small = op == D_CTOR || op == D_COPY || op == D_ASSIGN || op == D_FOGOFF || op == D_DEPTHOFF ||
                           op == D_SCREENFMT || op == D_READ || op == D_WRITE || op == D_CREATE || (op >= D_XCORR && op <= D_VCORR) ||
                           op == D_ENUM;
        const int n = small ? iterations / 40 : iterations / 10;
        for (int it = 0; it < n; ++it) {
            static u32 wa[1 << 18], wb[1 << 18];
            const u64 seed = 0x9d41u ^ cw ^ ((u64)op << 36) ^ ((u64)it << 12);
            g_rng = seed;
            int na = 0;
            if (!guard_orig([&] { na = gt4_run(0, op, wa, cw); })) continue;
            u32 keep[2];
            memcpy(keep, g_cov, sizeof keep);
            g_rng = seed;
            int nb = 0;
            guard_ours([&] { nb = gt4_run(1, op, wb, cw); });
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
        const bool ok = sd.exact == sd.n;
        if (!ok) ++failures;
        printf("%8u %12s %22s %22s  (%u triangles, %u clipped calls)\n", sd.n, ok ? "exact" : "DIFF", "(arena)", "", g_cov[0], g_cov[1]);
        fflush(nullptr);
    }
    return failures;
}

}  // namespace gtdevice_test
using gtdevice_test::run_gtdevice;
