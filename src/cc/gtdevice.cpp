// Cc.dll's GtDevice, GtOpenDevice and GtEnumDevices (gtdevice.h), following
// the original's code (addresses below; docs/port/cc-replacement.md, "Step 4.6.4";
// docs/engine/engine-cc.md, "GtDevice base").
//
// The original hands its float arguments on with integer moves, so a value it
// does not compute with (a raw blit's position, the window's edge in a cut
// vertex) keeps its bits, signalling NaNs included. Ours does the same: such
// values go through bits() and cp(), and the slots are called with them as
// unsigned (vcall). Every value the original computes is rounded where it
// stores it (F).
#include "gtdevice.h"
#include "gtvcall.h"

#include "ccmath_impl.h"
#include "gttexture.h"
#include "probe.h"
#include "release.h"
#include "runtime.h"
#include "x87mem.h"

extern "C" {
CC_IMPORT void* __stdcall LoadLibraryA(const char* file);
CC_IMPORT void* __stdcall GetProcAddress(void* lib, const char* name);
CC_IMPORT int __stdcall FreeLibrary(void* lib);
CC_IMPORT void* __stdcall FindFirstFileA(const char* pattern, void* data);
CC_IMPORT int __stdcall FindNextFileA(void* find, void* data);
CC_IMPORT int __stdcall FindClose(void* find);
CC_IMPORT int __stdcall MessageBoxA(void* wnd, const char* text, const char* caption, unsigned type);
char* __cdecl _strlwr(char* s);
char* __cdecl strstr(const char* s, const char* sub);
int __cdecl sprintf(char* buf, const char* fmt, ...);
}

namespace {
using X = pux::cc::Real;
using pux::cc::pue1;
namespace nf = pux::cc::nf;
using pux::cc::F;
using Fp = pux::cc::Fpu<X>;
using pux::cc::x87::add;
using pux::cc::x87::ld;
using pux::cc::x87::lerp;
using pux::cc::x87::mul;
using pux::cc::x87::sub;
const float kHalf = 0.5f;
const float kQuarterPi = 0.785398185253143310546875f;  // pi/4 as a float (0x3f490fdb)

inline unsigned bits(const float& f) { return *reinterpret_cast<const volatile unsigned*>(&f); }
inline unsigned fbits(float f) {
    volatile float v = f;
    return *reinterpret_cast<volatile unsigned*>(const_cast<float*>(reinterpret_cast<volatile float*>(&v)));
}
inline void cp(float& d, const float& s) {
    *reinterpret_cast<volatile unsigned*>(&d) = *reinterpret_cast<const volatile unsigned*>(&s);
}
inline void set(float& d, unsigned b) { *reinterpret_cast<volatile unsigned*>(&d) = b; }
using pux::cc::gtv::vcall;  // a slot of the device's vftable, floats as bits (gtvcall.h)
enum : unsigned {
    kBlitC = 0x5c, kBlit = 0x60, kRotC = 0x6c, kRot = 0x70, kStretchC = 0x7c, kStretch = 0x80,
    kStretchRotC = 0x8c, kStretchRot = 0x90, kFillA = 0x9c,
};
constexpr unsigned kOne = 0x3f800000u, kZero = 0;
inline X ow(GtTexture* t) { return X(t->orig_w); }  // the size as loaded (+0x68)
inline X oh(GtTexture* t) { return X(t->orig_h); }
inline X K255() { return X(1.0f / 255.0f); }  // 0x3b808081
inline bool is_alpha(GtTexture* t) { return t->IsAlpha(); }

// The four colour channels as the blits store them: byte * (1/255), rounded.
struct Colour {
    float r, g, b, a;
    explicit Colour(CcColorInt c) {
        const unsigned v = c.value;
        a = F(X(int((v >> 24) & 0xff)) * K255());
        r = F(X(int((v >> 16) & 0xff)) * K255());
        g = F(X(int((v >> 8) & 0xff)) * K255());
        b = F(X(int(v & 0xff)) * K255());
    }
};
void colour_into(GtVertex& v, const Colour& c) { v.r = c.r, v.g = c.g, v.b = c.b, v.a = c.a; }
// Depth on: z and rhw from the device, projected, colour and uv times rhw.
void depth_into(GtVertex& v, GtDevice* d, bool uv) {
    cp(v.z, d->blit_z), cp(v.rhw, d->blit_rhw);
    v.projected = 1;
    if (uv) v.uw = F(mul(ld(v.u), d->blit_rhw)), v.vw = F(mul(ld(v.v), d->blit_rhw));
    v.rw = F(mul(ld(v.r), d->blit_rhw)), v.gw = F(mul(ld(v.g), d->blit_rhw));
    v.bw = F(mul(ld(v.b), d->blit_rhw)), v.aw = F(mul(ld(v.a), d->blit_rhw));
}
// NaN: on (PUE1 0x1003e7c9..: off)
bool depth_on(GtDevice* d) { return pue1() ? X(d->blit_z) > X(0) : !(X(d->blit_z) <= X(0)); }
void flat(GtVertex& v) {  // z 0, rhw 1, not projected
    set(v.z, kZero), set(v.rhw, kOne);
    v.projected = 0;
}
}  // namespace

// ---- life ---------------------------------------------------------------------------

GtDevice::GtDevice(HINSTANCE__* l, HWND__* w) {  // 0x1003d250
    lib = l;
    textures = nullptr, objects = nullptr;
    mode_h = mode_w = 0;
    set(screen_h, kZero), set(screen_w, kZero);
    set(clip_x1, kZero), set(clip_x0, kZero), set(clip_y1, kZero), set(clip_y0, kZero);
    set(blit_z, kZero);
    fog = false;
    set(fog_density, kZero);
    wnd = w;
    set(z_near, 0x3c23d70au), set(z_far, 0x43480000u);
    set(blit_rhw, kOne);
    fog_colour.value = 0xffffff;
}
GtDevice::GtDevice(const GtDevice& b) : CcPolyProcess(b) {  // 0x10006120
    const unsigned* s = reinterpret_cast<const unsigned*>(&b);
    volatile unsigned* d = reinterpret_cast<volatile unsigned*>(this);
    for (int i = 3 + int(kVptrWords); i < 0x13 + int(kVptrWords); ++i) d[i] = s[i];  // past the vtable pointer
    fog = b.fog;
    d[0x14] = s[0x14];
    d[0x15] = s[0x15];
}
GtDevice& GtDevice::operator=(const GtDevice& b) {  // 0x100062c0
    const unsigned* s = reinterpret_cast<const unsigned*>(&b);
    volatile unsigned* d = reinterpret_cast<volatile unsigned*>(this);
    for (int i = 1 + int(kVptrWords); i < 0x13 + int(kVptrWords); ++i) d[i] = s[i];
    fog = b.fog;
    d[0x14] = s[0x14];
    d[0x15] = s[0x15];
    return *this;
}
GtDevice::~GtDevice() {  // 0x1003d2c0: each through its deleting destructor (slot 4), which unlinks it
    while (void* o = objects) pux::cc::vdelete_at(o, 4);
    while (GtTexture* t = textures) pux::cc::vdelete_at(t, 4);
}
void GtDevice::Release() {  // 0x1003d300
    GtDevice* d = this;
    __asm__("" : "+r"(d));  // the original tests this for 0
    if (!d) return;
    HINSTANCE__* l = d->lib;
    delete d;  // slot 46 (1)
    if (l) FreeLibrary(l);
}
void GtDevice::FlushTextures() {  // 0x10006100
    while (GtTexture* t = textures) pux::cc::vdelete_at(t, 4);
}
GtTexture* GtDevice::GetNextTexture(GtTexture* t) { return t ? t->next : textures; }  // 0x1003f770
GtTexture* GtDevice::CreateTexture(int, int, GT_FMT) { return nullptr; }               // 0x10009f40

// ---- the plugin's slots: _purecall ------------------------------------------------------

extern "C" int __cdecl _purecall();
bool GtDevice::SetMode(int, int, bool) { return _purecall(), false; }
bool GtDevice::Init() { return _purecall(), false; }
void GtDevice::Shutdown() { _purecall(); }
void GtDevice::Activate() { _purecall(); }
void GtDevice::Deactivate() { _purecall(); }
void GtDevice::Clear() { _purecall(); }
void GtDevice::Present() { _purecall(); }
void GtDevice::Begin(const GtBatchMaterial*, int, int) { _purecall(); }
void GtDevice::End() { _purecall(); }
void GtDevice::DrawPoint(GtVertex*) { _purecall(); }
void GtDevice::DrawLine(GtVertex*, GtVertex*) { _purecall(); }
void GtDevice::DrawTriangle(GtVertex*, GtVertex*, GtVertex*) { _purecall(); }
GtTexture* GtDevice::LoadTexture(char*, char*, bool, bool, bool, bool) { return _purecall(), nullptr; }

// ---- small slots --------------------------------------------------------------------

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wignored-qualifiers"
const float GtDevice::GetXCorrection() { return 0.0f; }  // 0x10005af0 (all four)
const float GtDevice::GetYCorrection() { return 0.0f; }
const float GtDevice::GetUCorrection() { return 0.0f; }
const float GtDevice::GetVCorrection() { return 0.0f; }
#pragma clang diagnostic pop
void GtDevice::FogEnable(CcColorInt c, float density) {  // 0x1003f580
    fog = true;
    fog_colour = c;
    cp(fog_density, density);
}
void GtDevice::FogDisable() { fog = false; }  // 0x1003f5a0
void GtDevice::SetZRange(float n, float f) { cp(z_near, n), cp(z_far, f); }         // 0x1003f5b0
void GtDevice::EnableBlitDepth(float z, float rhw) { cp(blit_z, z), cp(blit_rhw, rhw); }  // 0x10005b00
void GtDevice::DisableBlitDepth() { set(blit_z, kZero), set(blit_rhw, kOne); }      // 0x10005b20
GT_FMT GtDevice::GetScreenFormat() { return GT_FMT_NONE; }                         // 0x10005e90
GtImage* GtDevice::ReadScreen(GtImage*) { return nullptr; }                        // 0x10005ea0
bool GtDevice::WriteScreen(GtImage*, int, int) { return false; }                   // 0x10005eb0

// 0x1003d320: the device vertices inside the corners (0 for a null corner).
void GtDevice::ProcessPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c, int) {
    CC_PROBE(GtDeviceProcessPoly);
    CcPolyVertex* pa = &a;
    CcPolyVertex* pb = &b;
    CcPolyVertex* pc = &c;
    __asm__("" : "+r"(pa), "+r"(pb), "+r"(pc));
    GtVertex* vc = pc ? &pc->gt : nullptr;
    GtVertex* vb = pb ? &pb->gt : nullptr;
    vcall<0x50>(this, pa ? &pa->gt : nullptr, vb, vc);
}

// ---- the clip window ----------------------------------------------------------------

// 0x1003f5d0: the corners corrected (X, X, Y, Y), then x kept within
// [X, X + screen w] and y within [Y, Y + screen h], the second edge not before the first.
void GtDevice::SetClipWindow(float x0, float y0, float x1, float y1) {
    CC_PROBE(GtDeviceSetClipWindow);
    x0 = F(add(GetXCorrection(), x0));
    x1 = F(add(GetXCorrection(), x1));
    y0 = F(add(GetYCorrection(), y0));
    y1 = F(add(GetYCorrection(), y1));
    const float lx = F(X(GetXCorrection()));
    const float ly = F(X(GetYCorrection()));
    const float hx = F(add(GetXCorrection(), screen_w));
    const X hy = add(GetYCorrection(), screen_h);  // kept unrounded
    if (nf::lt(X(x0), X(lx))) clip_x0 = lx;  // PUE1 0x1003fd90: NaN flips
    else if (X(x0) > X(hx)) clip_x0 = hx;
    else clip_x0 = x0;
    if (X(x1) > X(hx)) clip_x1 = hx;
    else if (nf::lt(X(x1), X(clip_x0))) cp(clip_x1, clip_x0);
    else clip_x1 = x1;
    if (nf::lt(X(y0), X(ly))) clip_y0 = ly;
    else if (X(y0) > hy) clip_y0 = F(hy);
    else clip_y0 = y0;
    if (X(y1) > hy) clip_y1 = F(hy);
    else if (nf::lt(X(y1), X(clip_y0))) cp(clip_y1, clip_y0);
    else clip_y1 = y1;
}
void GtDevice::ResetClipWindow() {  // 0x1003f730
    clip_x0 = F(X(GetXCorrection()));
    clip_x1 = F(add(GetXCorrection(), screen_w));
    clip_y0 = F(X(GetYCorrection()));
    clip_y1 = F(add(GetYCorrection(), screen_h));
}

// 0x1003f470: the point of a -> b on the plane (0 x0, 1 x1, 2 y0, 3 y1) into dst.
void GtDevice::ClipLine(GtVertex& a, GtVertex& b, GtVertex& dst, int plane) {
    float t;
    switch (plane) {
    case 0: case 1: {
        const float& e = plane == 0 ? clip_x0 : clip_x1;
        t = F(sub(ld(a.sx), e) / sub(ld(a.sx), b.sx));
        cp(dst.sx, e);
        dst.sy = F(lerp(b.sy, a.sy, t, a.sy));
        break;
    }
    case 2: case 3: {
        const float& e = plane == 2 ? clip_y0 : clip_y1;
        t = F(sub(ld(a.sy), e) / sub(ld(a.sy), b.sy));
        cp(dst.sy, e);
        dst.sx = F(lerp(b.sx, a.sx, t, a.sx));
        break;
    }
    default: return;
    }
    dst.z = F(lerp(b.z, a.z, t, a.z));
    dst.rhw = F(lerp(b.rhw, a.rhw, t, a.rhw));
    dst.ClipFrom(a, b, t);
}

// 0x1003f050: the triangle clipped to the window plane by plane (a vertex is
// out when strictly beyond the edge), then DrawTriangle (slot 20). PUE1
// (0x1003f800): a NaN is out on the x0 and y0 planes.
void GtDevice::ClipPoly(GtVertex& a, GtVertex& b, GtVertex& c, int plane) {
    CC_PROBE(GtDeviceClipPoly);
    bool oa, ob, oc;
    switch (plane) {
    case 0: oa = nf::lt(X(a.sx), X(clip_x0)), ob = nf::lt(X(b.sx), X(clip_x0)), oc = nf::lt(X(c.sx), X(clip_x0)); break;
    case 1: oa = X(a.sx) > X(clip_x1), ob = X(b.sx) > X(clip_x1), oc = X(c.sx) > X(clip_x1); break;
    case 2: oa = nf::lt(X(a.sy), X(clip_y0)), ob = nf::lt(X(b.sy), X(clip_y0)), oc = nf::lt(X(c.sy), X(clip_y0)); break;
    case 3: oa = X(a.sy) > X(clip_y1), ob = X(b.sy) > X(clip_y1), oc = X(c.sy) > X(clip_y1); break;
    default: vcall<0x50>(this, &a, &b, &c); return;
    }
    if (oa && ob && oc) return;
    if (!oa && !ob && !oc) {
        ClipPoly(a, b, c, plane + 1);
        return;
    }
    GtVertex p, q, r;
    if (oa != ob) ClipLine(a, b, p, plane);
    if (ob != oc) ClipLine(b, c, q, plane);
    if (oc != oa) ClipLine(c, a, r, plane);
    const int n = plane + 1;
    if (oa) {
        if (ob) ClipPoly(c, r, q, n);
        else if (oc) ClipPoly(p, b, q, n);
        else ClipPoly(p, b, c, n), ClipPoly(p, c, r, n);
    } else if (ob) {
        if (oc) ClipPoly(a, p, r, n);
        else ClipPoly(a, p, q, n), ClipPoly(c, a, q, n);
    } else {
        ClipPoly(b, q, r, n), ClipPoly(a, b, r, n);
    }
}

// ---- the blits ----------------------------------------------------------------------

// The texture's whole rectangle (its size as loaded), with or without the corrections.
namespace {
struct Rect {
    unsigned u0 = kZero, v0 = kZero, u1, v1;
};
}  // namespace

// 0x1003d370 (slot 26)
void GtDevice::Blit(GtTexture* t, float x, float y, bool raw) {
    Rect q;
    q.u1 = fbits(F(ow(t))), q.v1 = fbits(F(oh(t)));
    unsigned bx = bits(x), by = bits(y);
    if (!raw) {
        bx = fbits(F(add(GetXCorrection(), x)));
        by = fbits(F(add(GetYCorrection(), y)));
        q.u0 = fbits(F(X(GetUCorrection())));
        q.v0 = fbits(F(X(GetVCorrection())));
        q.u1 = fbits(F(X(GetUCorrection()) + X(F(ow(t)))));
        q.v1 = fbits(F(X(GetVCorrection()) + X(F(oh(t)))));
    }
    vcall<kBlit>(this, t, bx, by, q.u0, q.v0, q.u1, q.v1, 1);
}
// 0x1003d430 (slot 25)
void GtDevice::Blit(GtTexture* t, float x, float y, CcColorInt c, bool raw) {
    Rect q;
    q.u1 = fbits(F(ow(t))), q.v1 = fbits(F(oh(t)));
    unsigned bx = bits(x), by = bits(y);
    if (!raw) {
        bx = fbits(F(add(GetXCorrection(), x)));
        by = fbits(F(add(GetYCorrection(), y)));
        q.u0 = fbits(F(X(GetUCorrection())));
        q.v0 = fbits(F(X(GetVCorrection())));
        q.u1 = fbits(F(X(GetUCorrection()) + X(F(ow(t)))));
        q.v1 = fbits(F(X(GetVCorrection()) + X(F(oh(t)))));
    }
    vcall<kBlitC>(this, t, bx, by, q.u0, q.v0, q.u1, q.v1, c.value, 1);
}
// 0x1003d4f0 (slot 24): BlitStretch to the rectangle's size.
void GtDevice::Blit(GtTexture* t, float x, float y, float u0, float v0, float u1, float v1, bool raw) {
    if (!raw) {
        x = F(add(GetXCorrection(), x));
        y = F(add(GetYCorrection(), y));
        u0 = F(add(GetUCorrection(), u0));
        v0 = F(add(GetVCorrection(), v0));
        u1 = F(add(GetUCorrection(), u1));
        v1 = F(add(GetVCorrection(), v1));
    }
    const float h = F(sub(ld(v1), v0));
    const float w = F(sub(ld(u1), u0));
    vcall<kStretch>(this, t, bits(x), bits(y), w, h, bits(u0), bits(v0), bits(u1), bits(v1), 1);
}
// 0x1003d5a0 (slot 23)
void GtDevice::Blit(GtTexture* t, float x, float y, float u0, float v0, float u1, float v1, CcColorInt c, bool raw) {
    if (!raw) {
        x = F(add(GetXCorrection(), x));
        y = F(add(GetYCorrection(), y));
        u0 = F(add(GetUCorrection(), u0));
        v0 = F(add(GetVCorrection(), v0));
        u1 = F(add(GetUCorrection(), u1));
        v1 = F(add(GetVCorrection(), v1));
    }
    const float h = F(sub(ld(v1), v0));
    const float w = F(sub(ld(u1), u0));
    vcall<kStretchC>(this, t, bits(x), bits(y), w, h, bits(u0), bits(v0), bits(u1), bits(v1), c.value, 1);
}

// 0x1003d660 (slot 30): angle 0 (or -0) is a plain blit.
void GtDevice::BlitRotate(GtTexture* t, float x, float y, float angle, bool raw) {
    Rect q;
    q.u1 = fbits(F(ow(t))), q.v1 = fbits(F(oh(t)));
    unsigned bx = bits(x), by = bits(y);
    if (!raw) {
        bx = fbits(F(add(GetXCorrection(), x)));
        by = fbits(F(add(GetYCorrection(), y)));
        q.u0 = fbits(F(X(GetUCorrection())));
        q.v0 = fbits(F(X(GetVCorrection())));
        q.u1 = fbits(F(X(GetUCorrection()) + X(F(ow(t)))));
        q.v1 = fbits(F(X(GetVCorrection()) + X(F(oh(t)))));
    }
    if (nf::eq(X(angle), X(0))) vcall<kBlit>(this, t, bx, by, q.u0, q.v0, q.u1, q.v1, 1);
    else vcall<kRot>(this, t, bx, by, q.u0, q.v0, q.u1, q.v1, bits(angle), 1);
}
// 0x1003d760 (slot 29)
void GtDevice::BlitRotate(GtTexture* t, float x, float y, float angle, CcColorInt c, bool raw) {
    Rect q;
    q.u1 = fbits(F(ow(t))), q.v1 = fbits(F(oh(t)));
    unsigned bx = bits(x), by = bits(y);
    if (!raw) {
        bx = fbits(F(add(GetXCorrection(), x)));
        by = fbits(F(add(GetYCorrection(), y)));
        q.u0 = fbits(F(X(GetUCorrection())));
        q.v0 = fbits(F(X(GetVCorrection())));
        q.u1 = fbits(F(X(GetUCorrection()) + X(F(ow(t)))));
        q.v1 = fbits(F(X(GetVCorrection()) + X(F(oh(t)))));
    }
    if (nf::eq(X(angle), X(0))) vcall<kBlitC>(this, t, bx, by, q.u0, q.v0, q.u1, q.v1, c.value, 1);
    else vcall<kRotC>(this, t, bx, by, q.u0, q.v0, q.u1, q.v1, bits(angle), c.value, 1);
}
// 0x1003d860 (slot 28)
void GtDevice::BlitRotate(GtTexture* t, float x, float y, float u0, float v0, float u1, float v1, float angle, bool raw) {
    if (!raw) {
        x = F(add(GetXCorrection(), x));
        y = F(add(GetYCorrection(), y));
        u0 = F(add(GetUCorrection(), u0));
        v0 = F(add(GetVCorrection(), v0));
        u1 = F(add(GetUCorrection(), u1));
        v1 = F(add(GetVCorrection(), v1));
    }
    const bool zero = nf::eq(X(angle), X(0));
    const float h = F(sub(ld(v1), v0));
    const float w = F(sub(ld(u1), u0));
    if (zero) vcall<kStretch>(this, t, bits(x), bits(y), w, h, bits(u0), bits(v0), bits(u1), bits(v1), 1);
    else vcall<kStretchRot>(this, t, bits(x), bits(y), w, h, bits(u0), bits(v0), bits(u1), bits(v1), bits(angle), 1);
}
// 0x1003d970 (slot 27). The original adds the U correction to y and the X
// correction to u0 here (kept); the plugins' X correction is 0.
void GtDevice::BlitRotate(GtTexture* t, float x, float y, float u0, float v0, float u1, float v1, float angle, CcColorInt c,
                          bool raw) {
    if (!raw) {
        x = F(add(GetXCorrection(), x));
        y = F(add(GetUCorrection(), y));
        u0 = F(add(GetXCorrection(), u0));
        v0 = F(add(GetVCorrection(), v0));
        u1 = F(add(GetUCorrection(), u1));
        v1 = F(add(GetVCorrection(), v1));
    }
    const bool zero = nf::eq(X(angle), X(0));
    const float h = F(sub(ld(v1), v0));
    const float w = F(sub(ld(u1), u0));
    if (zero) vcall<kStretchC>(this, t, bits(x), bits(y), w, h, bits(u0), bits(v0), bits(u1), bits(v1), c.value, 1);
    else vcall<kStretchRotC>(this, t, bits(x), bits(y), w, h, bits(u0), bits(v0), bits(u1), bits(v1), bits(angle), c.value, 1);
}

// 0x1003da80 (slot 34). The corrections go to w and h too (X and Y).
void GtDevice::BlitStretch(GtTexture* t, float x, float y, float w, float h, bool raw) {
    Rect q;
    q.u1 = fbits(F(ow(t))), q.v1 = fbits(F(oh(t)));
    unsigned bx = bits(x), by = bits(y), bw = bits(w), bh = bits(h);
    if (!raw) {
        bx = fbits(F(add(GetXCorrection(), x)));
        by = fbits(F(add(GetYCorrection(), y)));
        bw = fbits(F(add(GetXCorrection(), w)));
        bh = fbits(F(add(GetYCorrection(), h)));
        q.u0 = fbits(F(X(GetUCorrection())));
        q.v0 = fbits(F(X(GetVCorrection())));
        q.u1 = fbits(F(X(GetUCorrection()) + X(F(ow(t)))));
        q.v1 = fbits(F(X(GetVCorrection()) + X(F(oh(t)))));
    }
    vcall<kStretch>(this, t, bx, by, bw, bh, q.u0, q.v0, q.u1, q.v1, 1);
}
// 0x1003db60 (slot 33)
void GtDevice::BlitStretch(GtTexture* t, float x, float y, float w, float h, CcColorInt c, bool raw) {
    Rect q;
    q.u1 = fbits(F(ow(t))), q.v1 = fbits(F(oh(t)));
    unsigned bx = bits(x), by = bits(y), bw = bits(w), bh = bits(h);
    if (!raw) {
        bx = fbits(F(add(GetXCorrection(), x)));
        by = fbits(F(add(GetYCorrection(), y)));
        bw = fbits(F(add(GetXCorrection(), w)));
        bh = fbits(F(add(GetYCorrection(), h)));
        q.u0 = fbits(F(X(GetUCorrection())));
        q.v0 = fbits(F(X(GetVCorrection())));
        q.u1 = fbits(F(X(GetUCorrection()) + X(F(ow(t)))));
        q.v1 = fbits(F(X(GetVCorrection()) + X(F(oh(t)))));
    }
    vcall<kStretchC>(this, t, bx, by, bw, bh, q.u0, q.v0, q.u1, q.v1, c.value, 1);
}
// 0x1003dc40 (slot 32): the colour variant in white.
void GtDevice::BlitStretch(GtTexture* t, float x, float y, float w, float h, float u0, float v0, float u1, float v1, bool raw) {
    if (!raw) {
        x = F(add(GetXCorrection(), x));
        y = F(add(GetYCorrection(), y));
        w = F(add(GetXCorrection(), w));
        h = F(add(GetYCorrection(), h));
        u0 = F(add(GetUCorrection(), u0));
        v0 = F(add(GetVCorrection(), v0));
        u1 = F(add(GetUCorrection(), u1));
        v1 = F(add(GetVCorrection(), v1));
    }
    vcall<kStretchC>(this, t, bits(x), bits(y), bits(w), bits(h), bits(u0), bits(v0), bits(u1), bits(v1), 0xffffffffu, 1);
}

// 0x1003dd10 (slot 31): the quad (x, y) - (x + w, y + h) as two triangles.
void GtDevice::BlitStretch(GtTexture* t, float x, float y, float w, float h, float u0, float v0, float u1, float v1, CcColorInt c,
                           bool raw) {
    CC_PROBE(GtDeviceStretch);
    GtVertex a, b, cc, d;  // the corners (x, y), (x + w, y), (x + w, y + h), (x, y + h)
    if (!raw) {
        x = F(add(GetXCorrection(), x));
        y = F(add(GetYCorrection(), y));
        w = F(add(GetXCorrection(), w));
        h = F(add(GetYCorrection(), h));
        u0 = F(add(GetUCorrection(), u0));
        v0 = F(add(GetVCorrection(), v0));
        u1 = F(add(GetUCorrection(), u1));
        v1 = F(add(GetVCorrection(), v1));
    }
    const Colour k(c);
    float su0, sv0, su1, sv1;
    const float xw = F(add(ld(x), w)), yh = F(add(ld(y), h));
    if (pue1()) {  // 0x1003e450: divided by the size
        const float W = F(X(ow(t)));
        const X H = oh(t);
        su0 = F(X(u0) / W), sv0 = F(X(v0) / H), su1 = F(X(u1) / W), sv1 = F(X(v1) / H);
    } else {
        const X iw = X(1.0f) / ow(t);  // unrounded for u0, rounded for u1
        const float iwf = F(iw);
        const X ih = X(1.0f) / oh(t);
        su0 = F(mul(iw, u0)), sv0 = F(ld(v0) * ih);
        su1 = F(mul(ld(iwf), u1));
        sv1 = F(mul(ih, v1));
    }
    GtVertex* const v[4] = {&a, &b, &cc, &d};
    for (GtVertex* p : v) flat(*p), p->has_uv = 1, colour_into(*p, k);
    cp(a.sx, x), cp(a.sy, y), a.u = su0, a.v = sv0;
    b.sx = xw, cp(b.sy, y), b.u = su1, b.v = sv0;
    cc.sx = xw, cc.sy = yh, cc.u = su1, cc.v = sv1;
    cp(d.sx, x), d.sy = yh, d.u = su0, d.v = sv1;
    GtBatchMaterial m;
    m.gouraud = 0;
    m.alpha = is_alpha(t) ? GT_ALPHA_BLEND : GT_ALPHA_NONE;
    m.texture = t;
    m.unknown_c = 0;
    if (depth_on(this)) {
        for (GtVertex* p : v) depth_into(*p, this, true);
        vcall<0x40>(this, &m, 1, 3);
    } else {
        vcall<0x40>(this, &m, 4, 3);
    }
    ClipPoly(a, b, cc, 0);
    ClipPoly(a, cc, d, 0);
    vcall<0x44>(this);
}

// 0x1003e2d0 (slot 38). The U/V corrections are read and dropped: the
// rectangle is the texture's, uncorrected.
void GtDevice::BlitStretchRotate(GtTexture* t, float x, float y, float w, float h, float angle, bool raw) {
    unsigned bx = bits(x), by = bits(y), bw = bits(w), bh = bits(h);
    if (!raw) {
        bx = fbits(F(add(GetXCorrection(), x)));
        by = fbits(F(add(GetYCorrection(), y)));
        bw = fbits(F(add(GetXCorrection(), w)));
        bh = fbits(F(add(GetYCorrection(), h)));
        GetUCorrection(), GetVCorrection(), GetUCorrection(), GetVCorrection();
    }
    const unsigned u1 = fbits(F(ow(t))), v1 = fbits(F(oh(t)));
    if (nf::eq(X(angle), X(0))) vcall<kStretch>(this, t, bx, by, bw, bh, kZero, kZero, u1, v1, 1);
    else vcall<kStretchRot>(this, t, bx, by, bw, bh, kZero, kZero, u1, v1, bits(angle), 1);
}
// 0x1003e3d0 (slot 37)
void GtDevice::BlitStretchRotate(GtTexture* t, float x, float y, float w, float h, float angle, CcColorInt c, bool raw) {
    unsigned bx = bits(x), by = bits(y), bw = bits(w), bh = bits(h);
    if (!raw) {
        bx = fbits(F(add(GetXCorrection(), x)));
        by = fbits(F(add(GetYCorrection(), y)));
        bw = fbits(F(add(GetXCorrection(), w)));
        bh = fbits(F(add(GetYCorrection(), h)));
        GetUCorrection(), GetVCorrection(), GetUCorrection(), GetVCorrection();
    }
    const unsigned u1 = fbits(F(ow(t))), v1 = fbits(F(oh(t)));
    if (nf::eq(X(angle), X(0))) vcall<kStretchC>(this, t, bx, by, bw, bh, kZero, kZero, u1, v1, c.value, 1);
    else vcall<kStretchRotC>(this, t, bx, by, bw, bh, kZero, kZero, u1, v1, bits(angle), c.value, 1);
}
// 0x1003e4c0 (slot 36): in white.
void GtDevice::BlitStretchRotate(GtTexture* t, float x, float y, float w, float h, float u0, float v0, float u1, float v1,
                                 float angle, bool raw) {
    if (!raw) {
        x = F(add(GetXCorrection(), x));
        y = F(add(GetYCorrection(), y));
        w = F(add(GetXCorrection(), w));
        h = F(add(GetYCorrection(), h));
        u0 = F(add(GetUCorrection(), u0));
        v0 = F(add(GetVCorrection(), v0));
        u1 = F(add(GetUCorrection(), u1));
        v1 = F(add(GetVCorrection(), v1));
    }
    if (nf::eq(X(angle), X(0)))
        vcall<kStretchC>(this, t, bits(x), bits(y), bits(w), bits(h), bits(u0), bits(v0), bits(u1), bits(v1), 0xffffffffu, 1);
    else
        vcall<kStretchRotC>(this, t, bits(x), bits(y), bits(w), bits(h), bits(u0), bits(v0), bits(u1), bits(v1), bits(angle),
              0xffffffffu, 1);
}

// 0x1003e5d0 (slot 35): the quad turned by angle about its centre.
void GtDevice::BlitStretchRotate(GtTexture* t, float x, float y, float w, float h, float u0, float v0, float u1, float v1,
                                 float angle, CcColorInt c, bool raw) {
    GtVertex a, b, cc, d;
    CC_PROBE(GtDeviceStretchRotate);
    if (!raw) {
        x = F(add(GetXCorrection(), x));
        y = F(add(GetYCorrection(), y));
        w = F(add(GetXCorrection(), w));
        h = F(add(GetYCorrection(), h));
        u0 = F(add(GetUCorrection(), u0));
        v0 = F(add(GetVCorrection(), v0));
        u1 = F(add(GetUCorrection(), u1));
        v1 = F(add(GetVCorrection(), v1));
    }
    if (nf::eq(X(angle), X(0))) {
        vcall<kStretchC>(this, t, bits(x), bits(y), bits(w), bits(h), bits(u0), bits(v0), bits(u1), bits(v1), c.value, 1);
        return;
    }
    const X hw = mul(ld(w), kHalf), hh = mul(ld(h), kHalf);
    const float cx = F(add(hw, x));
    const float cy = F(ld(y) + hh);
    const X r = Fp::sqrt(hh * hh + hw * hw);
    const X turn = add(ld(angle), kQuarterPi);
    const float s = F(Fp::sin(turn) * r);
    const X co = Fp::cos(turn) * r;  // unrounded
    const Colour k(c);
    float su0, sv0, su1, sv1;
    if (pue1()) {  // 0x1003ed60: divided by the size
        const float W = F(X(ow(t))), H = F(X(oh(t)));
        su0 = F(X(u0) / W), sv0 = F(X(v0) / H), su1 = F(X(u1) / W), sv1 = F(X(v1) / H);
    } else {
        const X iw = X(1.0f) / ow(t);
        const float iwf = F(iw);
        const X ih = X(1.0f) / oh(t);
        su0 = F(mul(iw, u0)), sv0 = F(ld(v0) * ih);
        su1 = F(mul(ld(iwf), u1)), sv1 = F(mul(ih, v1));
    }
    GtVertex* const v[4] = {&a, &b, &cc, &d};
    for (GtVertex* p : v) flat(*p), p->has_uv = 1, colour_into(*p, k);
    a.sx = F(X(cx) - s), a.sy = F(X(cy) - co), a.u = su0, a.v = sv0;
    b.sx = F(co + cx), b.sy = F(X(cy) - s), b.u = su1, b.v = sv0;
    cc.sx = F(X(cx) - co), cc.sy = F(X(s) + cy), cc.u = su0, cc.v = sv1;
    d.sx = F(X(s) + cx), d.sy = F(co + cy), d.u = su1, d.v = sv1;
    GtBatchMaterial m;
    m.gouraud = 0;
    m.alpha = is_alpha(t) ? GT_ALPHA_BLEND : GT_ALPHA_NONE;
    m.texture = t;
    m.unknown_c = 0;
    if (depth_on(this)) {
        for (GtVertex* p : v) depth_into(*p, this, true);
        vcall<0x40>(this, &m, 1, 3);
    } else {
        vcall<0x40>(this, &m, 4, 3);
    }
    ClipPoly(a, b, cc, 0);
    ClipPoly(b, d, cc, 0);
    vcall<0x44>(this);
}

// 0x1003ec70 (slot 40): no blend, and its own flag not passed on (0).
void GtDevice::Fill(CcColorInt c, float x, float y, float w, float h, bool) {
    vcall<kFillA>(this, c.value, bits(x), bits(y), bits(w), bits(h), int(GT_ALPHA_NONE), 0);
}
// 0x1003eca0 (slot 39): the untextured quad; no corrections, the flag unused.
void GtDevice::Fill(CcColorInt c, float x, float y, float w, float h, GT_ALPHA alpha, bool) {
    CC_PROBE(GtDeviceFill);
    GtVertex a, b, cc, d;
    const Colour k(c);
    const float xw = F(add(ld(x), w));
    const float yh = F(add(ld(y), h));
    GtVertex* const v[4] = {&a, &b, &cc, &d};
    for (GtVertex* p : v) flat(*p), colour_into(*p, k);
    cp(a.sx, x), cp(a.sy, y);
    b.sx = xw, cp(b.sy, y);
    cc.sx = xw, cc.sy = yh;
    cp(d.sx, x), d.sy = yh;
    GtBatchMaterial m;
    m.gouraud = 0;
    m.alpha = alpha;
    m.texture = nullptr;
    m.unknown_c = 0;
    if (depth_on(this)) {
        for (GtVertex* p : v) depth_into(*p, this, false);
        vcall<0x40>(this, &m, 1, 3);
    } else {
        vcall<0x40>(this, &m, 4, 3);
    }
    ClipPoly(a, b, cc, 0);
    ClipPoly(a, cc, d, 0);
    vcall<0x44>(this);
}

// ---- the plugins ----------------------------------------------------------------------

namespace {
constexpr unsigned kVersion = 0x10b;
struct FindData {  // WIN32_FIND_DATAA
    unsigned attributes;
    unsigned times[6];
    unsigned size_high, size_low, reserved[2];
    char name[260];
    char short_name[14];
};
static_assert(sizeof(FindData) == 0x140);
}  // namespace

// 0x1003a460: every gt*.dll but the _profile and _debug builds, by its
// lowercased file name and its dllName, while cb returns true.
bool GtEnumDevices(bool (*cb)(char* file, char* name, void* user), void* user) {
    CC_PROBE(GtEnumDevices);
    FindData fd;
    void* const h = FindFirstFileA("gt*.dll", &fd);
    if (h == reinterpret_cast<void*>(-1)) return false;
    bool keep = true;
    do {
        char file[256];
        for (int i = 0;; ++i)
            if (!(file[i] = fd.name[i])) break;
        _strlwr(file);
        if (strstr(file, "_profile.dll") || strstr(file, "_debug.dll")) continue;
        void* const lib = LoadLibraryA(file);
        if (!lib) continue;
        char* const name = static_cast<char*>(GetProcAddress(lib, "dllName"));
        const unsigned* const ver = static_cast<const unsigned*>(GetProcAddress(lib, "dllVer"));
        if (name && ver && *ver == kVersion) keep = cb(file, name, user);
        FreeLibrary(lib);
    } while (keep && FindNextFileA(h, &fd));
    FindClose(h);
    return true;
}

// 0x1003a580: the plugin's dllCreate(lib, wnd), after its version; a message
// box (and 0) when it is wrong or the device fails.
GtDevice* GtOpenDevice(char* file, HWND__* wnd) {
    CC_PROBE(GtOpenDevice);
    void* const lib = LoadLibraryA(file);
    if (!lib) return nullptr;
    const unsigned* const ver = static_cast<const unsigned*>(GetProcAddress(lib, "dllVer"));
    char* const name = static_cast<char*>(GetProcAddress(lib, "dllName"));
    using Create = GtDevice*(__cdecl*)(void*, HWND__*);
    const Create create = reinterpret_cast<Create>(GetProcAddress(lib, "dllCreate"));
    if (ver && create && name) {
        char buf[256];
        const unsigned v = *ver;
        if (v != kVersion) {
            // The driver's version as the original prints it: v >> 8, then v != 0.
            sprintf(buf, "There was an error loading the %s driver (%s)\nVersion mismatch - driver: %x%02x, system: %x%02x\n", name,
                    file, int(v) >> 8, v != 0, 1, 1);
        } else {
            if (GtDevice* d = create(lib, wnd)) return d;
            // The original passes only the name, so its second %s reads the stack;
            // ours gives the file.
            sprintf(buf, "There was an error creating the %s driver (%s)\n", name, file);
        }
        MessageBoxA(nullptr, buf, "GtDevice load failure", 0x30);
    }
    FreeLibrary(lib);
    return nullptr;
}
