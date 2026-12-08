// Cc.dll's CcLensEffect, CcSplineData, CcCameraData (camera.h) and
// CcRoom::AddVisibleLights, following the original's code (addresses below;
// docs/port/cc-replacement.md, "Step 4.5.7.1"; docs/engine/engine-scene.md, "Lens flares").
#include "camera.h"

#include "ccmath_impl.h"
#include "clip.h"
#include "light.h"
#include "pool.h"
#include "probe.h"
#include "room.h"
#include "runtime.h"
#include "x87mem.h"

extern "C" {
// msvcrt's arc cosine of ST(0), into ST(0).
extern void* const cc_imp_ciacos __asm__("__imp___CIacos");
}

namespace {
using X = pux::cc::Real;
using pux::cc::F;
using Fp = pux::cc::Fpu<X>;
namespace nf = pux::cc::nf;
using pux::cc::pue1;
using namespace pux::cc::pool;

inline void put_u(void* d, const void* s) {
    *static_cast<volatile unsigned*>(d) = *static_cast<const volatile unsigned*>(s);
}
inline void movn(void* d, const void* s, unsigned n) {
    for (unsigned k = 0; k < n; ++k) put_u(static_cast<unsigned*>(d) + k, static_cast<const unsigned*>(s) + k);
}
template <class O>
inline float f(O* p, unsigned off) { return field<float>(p, off); }
inline unsigned char byte_of(const void* p) { return *static_cast<const volatile unsigned char*>(p); }
inline X ciacos(X v) {
#ifdef CC_PORTABLE
    return X(pux::cc::ptrig::acos_pc24(v));
#else
    X r;
    __asm__ volatile("call *%1" : "=t"(r) : "m"(cc_imp_ciacos), "0"(v) : "eax", "ecx", "edx", "memory");
    return r;
#endif
}

// The camera's fields (step 4.5.7.2).
namespace cam {
enum : unsigned {
    kFocal = 0x908,
    kNear = 0x928,
    kFar = 0x92c,
    kCx = 0x934,
    kCy = 0x938,
    kWndLeft = 0x93c,
    kWndRight = 0x944,
    kScreenClip = 0x950,  // the main screen clip; lens quads go straight to it
};
}
inline CcScreenClip* screen_clip(CcCamera* c) { return field<Ptr32<CcScreenClip>>(c, cam::kScreenClip); }
// The clip's slot 3, IsPointVisible, its result byte as the original tests it.
inline unsigned char point_visible(CcScreenClip* s, const CcCoord3d& p) {
    using Fn = unsigned char(__thiscall*)(CcScreenClip*, const CcCoord3d*);
    return (*reinterpret_cast<Fn* const*>(s))[3](s, &p);
}

const double kTiny = __builtin_bit_cast(double, 0x3f50624dd2f1a9fcull);  // 0.001
const float kTinyF = __builtin_bit_cast(float, 0x3a83126fu);             // 0.001f
const float kPi = __builtin_bit_cast(float, 0x40490fdbu);

// The flare's 15 elements: position along the line (0x100580d0) and size (0x10058094).
const unsigned kFlarePos[15] = {0xbfa8e502, 0xbf8b0aa2, 0xbf02dcd5, 0xbee50274, 0xbed4a6da, 0xbe516154, 0xbc82dcd5, 0x3e87c51d,
                                0x3ece1bcf, 0x3ee1bcef, 0x3eed3041, 0x3f23940a, 0x3f2bc1d7, 0x3f7d8bdc, 0x3fa7aaf0};
const unsigned kFlareSize[15] = {0x429a0000, 0x41100000, 0x40a00000, 0x41700000, 0x40e00000, 0x40a00000, 0x40000000, 0x40400000,
                                 0x41200000, 0x41980000, 0x40a00000, 0x41000000, 0x40a00000, 0x41c80000, 0x42480000};

// c = (z - near) / |(x, y, z - near)| for the effect's position.
X axial(const CcLensEffect* e, CcCamera* c) {
    const X dz = X(e->pos.z) - f(c, cam::kNear);
    const X x = e->pos.x, y = e->pos.y;
    return dz / Fp::sqrt((x * x + y * y) + dz * dz);
}
inline void flags(CcPolyVertex& v) { v.gt.projected = 1, v.gt.rhw_valid = 1, v.gt.has_uv = 1; }
inline void uv(CcPolyVertex& v, float u, float w) {
    put_u(&v.gt.uw, &u);
    put_u(&v.gt.vw, &w);
}
}  // namespace

// ---- CcLensEffect (0x2c) ------------------------------------------------------------

void* CcLensEffect::operator new(decltype(sizeof 0) size) {  // 0x1000a130
    (void)size;
    return take(g_render_next.lens_effect, sizeof(CcLensEffect), g_render.lens_effect);
}
void CcLensEffect::operator delete(void* p) {  // 0x1000a170
    give(p, g_render_next.lens_effect, g_render.lens_effects[0], sizeof(CcLensEffect), g_render.lens_effect);
}
CcLensEffect::CcLensEffect() : next(nullptr) {  // 0x1000a2e0
    light = reinterpret_cast<CcLight*>(0xc0decafeu);
}
CcLensEffect::CcLensEffect(CcLight* l) {  // 0x1000a2c0
    light = l;
    next = l->flare->effects;
    l->flare->effects = this;
}
// 0x1000a2f0. The stores stay (the slot is reused).
CcLensEffect::~CcLensEffect() {
    CC_PROBE(LensEffectDtor);
    *reinterpret_cast<volatile unsigned*>(&light) = 0xc0decafeu;
    if (CcLensEffect* const n = next) {
        n->~CcLensEffect();
        operator delete(n);
    }
    store_volatile(next, static_cast<CcLensEffect*>(nullptr));
}
CcLensEffect& CcLensEffect::operator=(const CcLensEffect& b) {  // 0x10001990
    movn(this, &b, 11);
    return *this;
}
// 0x1000a5f0
void CcLensEffect::GetWBufferValue(CcCamera*) {
    // PUE1 (0x1000a380): only above, not a NaN
    if (!nf::le(X(light->flare_intensity), X(kTiny)) || !nf::le(X(light->star_intensity) * fade, X(kTiny))) wbuffer = 1.0f;
}
// 0x1000a6c0: intensity ((far - z) fade / (far - near) c)^3 times the
// light's flare intensity, grey; each element a quad of the 4 x 4 atlas.
void CcLensEffect::RenderLensFlare(CcCamera* c) {
    CC_PROBE(LensEffectRenderFlare);
    if (wbuffer > rhw) return;
    if (nf::le(light->flare_intensity, kTinyF)) return;  // PUE1 0x1000a4c0: NaN flips
    CcPolyVertex V[4];
    const X ax = axial(this, c);
    for (CcPolyVertex& v : V) flags(v), v.gt.rhw = 1.0f;
    const X t = ax * (((X(f(c, cam::kFar)) - pos.z) * fade) / (X(f(c, cam::kFar)) - f(c, cam::kNear)));
    const X k = t * ((t * light->flare_intensity) * t);
    if (nf::lt(k, X(0.0f))) return;
    for (CcPolyVertex& v : V) v.gt.r = v.gt.g = v.gt.b = F(k), v.gt.a = 1.0f;
    const float dx = F(X(sx) - f(c, cam::kCx));
    const float dy = F(X(sy) - f(c, cam::kCy));
    CcScreenClip* const clip = screen_clip(c);
    for (int i = 0; i < 15; ++i) {
        const float pos_i = __builtin_bit_cast(float, kFlarePos[i]);
        const float px = F(X(f(c, cam::kCx)) - X(dx) * pos_i);
        // PUE1 (0x1000a4c0): py and the half size unrounded
        const X pyx = X(f(c, cam::kCy)) - X(dy) * pos_i;
        const X halfx = ((X(f(c, cam::kWndRight)) - f(c, cam::kWndLeft)) * __builtin_bit_cast(float, kFlareSize[i])) *
                        __builtin_bit_cast(float, 0x3acccccdu);
        const X py = pue1() ? pyx : X(F(pyx));
        const X half = pue1() ? halfx : X(F(halfx));
        const X x0 = X(px) - half, y0 = py - half;
        V[0].gt.sx = F(x0);
        V[0].gt.sy = F(y0);
        const float u = F(X(i & 3) * 0.25f), w = F(X(i >> 2) * 0.25f);
        uv(V[0], u, w);
        put_u(&V[2].gt.uw, &u);
        put_u(&V[1].gt.vw, &w);
        const float x1 = F(half + px);
        V[1].gt.sx = x1;
        V[1].gt.sy = F(y0);
        const float u1 = F(X(u) + 0.25f);
        V[3].gt.sx = x1;
        V[1].gt.uw = u1;
        V[2].gt.sx = F(x0);
        const float y1 = F(half + py);
        V[2].gt.sy = y1;
        const float w1 = F(X(w) + 0.25f);
        V[2].gt.vw = w1;
        V[3].gt.vw = w1;
        V[3].gt.sy = y1;
        V[3].gt.uw = u1;
        clip->ProcessPoly(V[0], V[1], V[2], 0);
        clip->ProcessPoly(V[3], V[1], V[2], 0);
    }
}
// 0x1000b1f0: k = star intensity x fade; a quad of half size star
// direction size x rhw x c^2 x S (S = star size x focal x rhw) in the
// light's colour, then (unless hidden) one of half size S in grey.
void CcLensEffect::RenderLensStar(CcCamera* c) {
    CC_PROBE(LensEffectRenderStar);
    if (wbuffer > rhw) return;
    const X kx = X(light->star_intensity) * fade;
    const float k = F(kx);
    if (nf::le(kx, X(kTiny))) return;  // PUE1 0x1000b0f0: NaN flip
    const float S = F((X(light->star_size) * f(c, cam::kFocal)) * rhw);
    const X ax = axial(this, c);
    const float h = F(((X(light->star_dir_size) * rhw) * ax) * ax);
    CcPolyVertex V[4];  // A, B, C, D: (x0, y0), (x1, y0), (x0, y1), (x1, y1)
    CcScreenClip* const clip = screen_clip(c);
    const float uvs[4][2] = {{0, 0}, {1.0f, 0}, {0, 1.0f}, {1.0f, 1.0f}};
    if (h > 0.0f) {
        const X hs = X(h) * S;
        const X x0 = X(sx) - hs, y0 = X(sy) - hs;
        const float x1 = F(hs + sx);
        const float y1 = F(hs + sy);
        V[0].gt.sx = F(x0), V[0].gt.sy = F(y0);
        V[1].gt.sx = x1, V[1].gt.sy = F(y0);
        V[2].gt.sx = F(x0), V[2].gt.sy = y1;
        V[3].gt.sx = x1, V[3].gt.sy = y1;
        const float r = F(X(k) * light->color.r), g = F(X(k) * light->color.g), b = F(X(k) * light->color.b);
        for (int n = 0; n < 4; ++n) {
            CcPolyVertex& v = V[n];
            flags(v);
            v.gt.rhw = 1.0f, v.gt.a = 1.0f;
            v.gt.uw = uvs[n][0], v.gt.vw = uvs[n][1];
            v.gt.r = r, v.gt.g = g, v.gt.b = b;
        }
        clip->ProcessPoly(V[0], V[1], V[2], 0);
        clip->ProcessPoly(V[3], V[1], V[2], 0);
    }
    if (byte_of(&hidden)) return;
    {
        const X x0 = X(sx) - S, y0 = X(sy) - S;
        const float x1 = F(X(S) + sx);
        const float y1 = F(X(S) + sy);
        V[0].gt.sx = F(x0), V[0].gt.sy = F(y0);
        V[1].gt.sx = x1, V[1].gt.sy = F(y0);
        V[2].gt.sx = F(x0), V[2].gt.sy = y1;
        V[3].gt.sx = x1, V[3].gt.sy = y1;
        for (int n = 0; n < 4; ++n) {
            CcPolyVertex& v = V[n];
            flags(v);
            v.gt.rhw = 1.0f, v.gt.a = 1.0f;
            v.gt.uw = uvs[n][0], v.gt.vw = uvs[n][1];
            put_u(&v.gt.r, &k), put_u(&v.gt.g, &k), put_u(&v.gt.b, &k);
        }
        clip->ProcessPoly(V[0], V[1], V[2], 0);
        clip->ProcessPoly(V[3], V[1], V[2], 0);
    }
}

// ---- CcSplineData (0x30), CcCameraData (0x870) ----------------------------------------

// 0x10028ac0: c = 2 p0 + t0 + t1 - 2 p1, b = p0 + t1 - 2 c - p1, each
// coordinate rounded where the original stores it.
CcSplineData::CcSplineData(CcCoord3d& p0_, CcCoord3d& p1, CcCoord3d& t0, CcCoord3d& t1) {
    movn(&p0, &p0_, 3);
    movn(&a, &t0, 3);
    if (pux::cc::pue1()) {  // PUE1 0x10029090: c.x and b.x kept to the end, the rest stored at each step
        c.x = F(((X(p0.x) * 2 + a.x) + t1.x) - X(p1.x) * 2);
        c.y = F(X(F(X(F(X(F(X(p0.y) * 2)) + a.y)) + t1.y)) - F(X(p1.y) * 2));
        c.z = F(X(F(X(F(X(F(X(p0.z) * 2)) + a.z)) + t1.z)) - F(X(p1.z) * 2));
        b.x = F(((X(t1.x) + p0.x) - X(c.x) * 2) - p1.x);
        b.y = F(X(F(X(F(X(t1.y) + p0.y)) - F(X(c.y) * 2))) - p1.y);
        b.z = F(X(F(X(F(X(t1.z) + p0.z)) - F(X(c.z) * 2))) - p1.z);
        return;
    }
    {
        const X q2x = X(p1.x) * 2, q2y = X(p1.y) * 2;
        const float q2z = F(X(p1.z) * 2);
        const float sx0 = F(X(p0.x) * 2 + a.x);
        const X sy0 = X(p0.y) * 2 + a.y;
        const X sz0 = X(F(X(p0.z) * 2)) + a.z;
        const float sx1 = F(X(sx0) + t1.x), sy1 = F(sy0 + t1.y), sz1 = F(sz0 + t1.z);
        c.x = F(X(sx1) - q2x);
        c.y = F(X(sy1) - q2y);
        c.z = F(X(sz1) - q2z);
    }
    {
        const X c2x = X(c.x) * 2, c2y = X(c.y) * 2;
        const float c2z = F(X(c.z) * 2);
        const X ux = X(t1.x) + p0.x;
        const float uy = F(X(t1.y) + p0.y), uz = F(X(t1.z) + p0.z);
        const float bx = F(ux - c2x);
        const X by = X(uy) - c2y, bz = X(uz) - c2z;
        b.x = F(X(bx) - p1.x);
        b.y = F(by - p1.y);
        b.z = F(bz - p1.z);
    }
}
CcSplineData& CcSplineData::operator=(const CcSplineData& o) {  // 0x10001e40
    movn(this, &o, 12);
    return *this;
}
// 0x10028c10
CcCoord3d CcSplineData::GetPos(float t) {
    const X t2 = X(t) * t, t3 = X(t) * t2;
    if (pux::cc::pue1()) {  // PUE1 0x100291f0: its own store points, the sums grouped as PT-BR's
        CcCoord3d r;
        r.x = F(X(F(t3 * c.x)) + F((X(t) * a.x + p0.x) + X(F(t2 * b.x))));
        r.y = F(X(F(t3 * c.y)) + F(X(F(t2 * b.y)) + F(X(F(X(t) * a.y)) + p0.y)));
        r.z = F((t2 * b.z + F(X(F(X(t) * a.z)) + p0.z)) + F(t3 * c.z));
        return r;
    }
    const float cx = F(t3 * c.x), cy = F(t3 * c.y);
    const X cz = t3 * c.z;
    const X bx = t2 * b.x;
    const float by = F(t2 * b.y), bz = F(t2 * b.z);
    const float ax = F(X(t) * a.x + p0.x), ay = F(X(t) * a.y + p0.y);
    const float az = F(X(F(X(t) * a.z)) + p0.z);
    CcCoord3d r;
    r.x = F((bx + ax) + cx);
    r.y = F((X(ay) + by) + cy);
    r.z = F(X(F(X(az) + bz)) + cz);
    return r;
}
CcCameraData::CcCameraData() {}  // 0x1000bb10
CcCameraData& CcCameraData::operator=(const CcCameraData& b) {  // 0x1000bb20
    movn(this, &b, 0x21c);
    return *this;
}

// ---- CcRoom::AddVisibleLights -------------------------------------------------------

// 0x1001b310: each light of the room with a flare, enabled, with a star or
// flare intensity above 0 (or NaN): its camera relation (and spot direction:
// grouped otherwise than CcLight::GetCameraRelation), the near and far test
// (unless +0x14e), the clip's point test (and the main screen clip's, for
// the hidden flag), then a lens effect on its flare's list.
void CcRoom::AddVisibleLights(CcCamera* c, CcScreenClip* clip) {
    CC_PROBE(RoomAddVisibleLights);
    for (CcLight* l = lights; l; l = l->room_next) {
        if (!l->flare || !byte_of(&l->enabled)) continue;
        // PUE1 (0x1001b7b0): a NaN is at or below 0, below pi and below far
        if (nf::le(l->star_intensity, 0.0f) && nf::le(l->flare_intensity, 0.0f)) continue;
        if (l->GetNodeRelation(reinterpret_cast<CcSrtNode*>(c)) && nf::lt(l->cone_inner, kPi)) {
            movn(&l->cam_dir, &l->dir, 3);
            float* v = &l->cam_dir.x;
            const float* m = l->relative.m;
            const X x = (X(m[6]) * v[2] + X(m[3]) * v[1]) + X(m[0]) * v[0];
            const X y = (X(m[7]) * v[2] + X(m[4]) * v[1]) + X(m[1]) * v[0];
            const X z = (X(m[8]) * v[2] + X(m[5]) * v[1]) + X(m[2]) * v[0];
            v[0] = F(x), v[1] = F(y), v[2] = F(z);
        }
        const CcCoord3d& p = l->relative.t;
        if (!byte_of(&l->unknown_14e)) {
            if (!(p.z > f(c, cam::kNear))) continue;
            if (!nf::lt(p.z, f(c, cam::kFar))) continue;
        }
        if (clip != screen_clip(c) && !point_visible(clip, p)) continue;
        const unsigned char in_main = point_visible(screen_clip(c), p);
        CcLensEffect* const e = new CcLensEffect(l);
        movn(&e->pos, &p, 3);
        const X rhw = X(f(c, cam::kNear)) / p.z;
        e->rhw = F(rhw);
        e->sx = F((rhw * e->pos.x) * f(c, cam::kFocal) + f(c, cam::kCx));
        e->sy = F(X(f(c, cam::kCy)) - (X(e->pos.y) * e->rhw) * f(c, cam::kFocal));
        e->hidden = 1;
        const float fade = F(Fp::cos(((X(e->pos.z) - f(c, cam::kNear)) * __builtin_bit_cast(float, 0x3fc90fdbu)) /
                                     (X(f(c, cam::kFar)) - f(c, cam::kNear))));
        e->fade = fade;
        if (nf::lt(l->cone_inner, kPi)) {
            const X ex = e->pos.x, ey = e->pos.y, ez = e->pos.z;
            const float len = F(Fp::sqrt((ex * ex + ey * ey) + ez * ez));
            const X inv = X(1.0f) / len;
            const X d = pux::cc::pue1() ? (X(l->cam_dir.y) * ey + X(l->cam_dir.x) * ex) + X(l->cam_dir.z) * ez  // PUE1: y, x, z
                                        : (X(l->cam_dir.y) * ey + X(l->cam_dir.z) * ez) + X(l->cam_dir.x) * ex;
            const X ang = ciacos(Fp::neg(inv * d));
            const float angf = F(ang);
            if (ang > l->cone_inner) {
                if (angf > l->cone_outer) {
                    e->fade = 0;
                    continue;
                }
                e->fade = F(((X(l->cone_outer) - angf) * l->inv_cone) * fade);
            }
        }
        if (in_main) e->hidden = 0;
    }
}
