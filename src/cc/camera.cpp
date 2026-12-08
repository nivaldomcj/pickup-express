// Cc.dll's CcCamera (camera.h), following the original's code (addresses
// below; docs/port/cc-replacement.md, "Step 4.5.7.2"; docs/engine/engine-scene.md,
// "Per-frame flow").
#include "camera.h"

#include "ccmath_impl.h"
#include "light.h"
#include "mesh.h"
#include "object.h"
#include "objpoly.h"
#include "ph.h"
#include "probe.h"
#include "room.h"
#include "sprite.h"
#include "x87mem.h"
#include "gttexture.h"

namespace {
using X = pux::cc::Real;
using pux::cc::pue1;
namespace nf = pux::cc::nf;
using pux::cc::F;
using Fp = pux::cc::Fpu<X>;

inline void put_u(void* d, const void* s) {
    *static_cast<volatile unsigned*>(d) = *static_cast<const volatile unsigned*>(s);
}
inline void put_b(void* d, const void* s) {
    *static_cast<volatile unsigned char*>(d) = *static_cast<const volatile unsigned char*>(s);
}
inline void movn(void* d, const void* s, unsigned n) {
    for (unsigned k = 0; k < n; ++k) put_u(static_cast<unsigned*>(d) + k, static_cast<const unsigned*>(s) + k);
}
inline unsigned char byte_of(const void* p) { return *static_cast<const volatile unsigned char*>(p); }
inline X tan_of(X v) {  // fptan, the 1 popped
#ifdef CC_PORTABLE
    return X(pux::cc::x87::tan_portable(v));
#else
    X r;
    __asm__("fptan\n\tfstp %%st(0)" : "=t"(r) : "0"(v));
    return r;
#endif
}

// The device (GtDevice): slot 0 takes the chain's triangles; 15 SetZRange,
// 16 Begin(material, z mode, primitive), 17 End, 19 a line.
inline void* dev_of(CcCamera* c) { return c->device; }
inline void set_z_range(void* d, float n, float f) {
    using Fn = void(__thiscall*)(void*, float, float);
    (*reinterpret_cast<Fn* const*>(d))[15](d, n, f);
}
inline void begin(void* d, const void* m, int z, int prim) {
    using Fn = void(__thiscall*)(void*, const void*, int, int);
    (*reinterpret_cast<Fn* const*>(d))[16](d, m, z, prim);
}
inline void end(void* d) {
    using Fn = void(__thiscall*)(void*);
    (*reinterpret_cast<Fn* const*>(d))[17](d);
}
inline void draw_line(void* d, GtVertex& a, GtVertex& b) {
    using Fn = void(__thiscall*)(void*, GtVertex*, GtVertex*);
    (*reinterpret_cast<Fn* const*>(d))[19](d, &a, &b);
}
// A clip's ProcessPoly (slot 0) and a sort object's PostSort (slot 0).
inline void process(CcPolyProcess* p, CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) { p->ProcessPoly(a, b, c, 0); }
inline CcPolyProcess* as_process(GtDevice* d) { return reinterpret_cast<CcPolyProcess*>(d); }

// The camera's copy after the node: the camera data, then the tail.
void copy_camera(CcCamera* d, const CcCamera& b) {
    movn(&d->device, &b.device, 0x21c);
    put_u(&d->polys_drawn, &b.polys_drawn);
    put_b(&d->centre_set, &b.centre_set);
    put_b(&d->window_set, &b.window_set);
    put_b(&d->prev_valid, &b.prev_valid);
    movn(d->prev, b.prev, 14);
    movn(d->cur, b.cur, 14);
    put_b(&d->lod, &b.lod);
}

// a -> b clipped at the plane coordinate k of the side (axis 0: x, 1: y):
// the point replaces a. The x sides keep dx and t rounded as the original
// does, the y sides dy and t unrounded.
// PUE1 (0x100191a0): the differences rounded, t not; the x and y steps
// rounded, z's not.
void clip_x_pue1(CcCoord3d& a, const CcCoord3d& b, float k) {
    const float dx = F(X(b.x) - a.x), dy = F(X(b.y) - a.y), dz = F(X(b.z) - a.z);
    const X t = (X(k) - a.x) / (X(b.x) - a.x);
    const float x = F(X(F(X(dx) * t)) + a.x);
    const float y = F(X(F(X(dy) * t)) + a.y);
    const float z = F(t * dz + a.z);
    a.x = x, a.y = y, a.z = z;
}
void clip_x(CcCoord3d& a, const CcCoord3d& b, float k) {
    if (pue1()) return clip_x_pue1(a, b, k);
    const X dx = X(b.x) - a.x;
    const float dy = F(X(b.y) - a.y), dz = F(X(b.z) - a.z);
    const float t = F((X(k) - a.x) / dx);
    const float x = F(dx * t + a.x);
    const float y = F(X(dy) * t + a.y);
    const float z = F(X(F(X(dz) * t)) + a.z);
    a.x = x, a.y = y, a.z = z;
}
// PUE1: t rounded; y and z by their rounded differences, x by its unrounded one.
void clip_y_pue1(CcCoord3d& a, const CcCoord3d& b, float k) {
    const float dy = F(X(b.y) - a.y), dz = F(X(b.z) - a.z);
    const float t = F((X(k) - a.y) / (X(b.y) - a.y));
    const float y = F(X(F(X(dy) * t)) + a.y);
    const float z = F(X(F(X(dz) * t)) + a.z);
    const float x = F((X(b.x) - a.x) * t + a.x);
    a.x = x, a.y = y, a.z = z;
}
void clip_y(CcCoord3d& a, const CcCoord3d& b, float k) {
    if (pue1()) return clip_y_pue1(a, b, k);
    const X dx = X(b.x) - a.x, dy = X(b.y) - a.y;
    const float dyF = F(dy), dz = F(X(b.z) - a.z);
    const X t = (X(k) - a.y) / dy;
    const float x = F(X(F(dx * t)) + a.x);
    const float y = F(X(F(X(dyF) * t)) + a.y);
    const float z = F(t * dz + a.z);
    a.x = x, a.y = y, a.z = z;
}
// The last side's second case calls the vector operators (each step rounded).
void clip_y_ops(CcCoord3d& b, const CcCoord3d& a, float k) {
    const float t = F((X(k) - b.y) / (X(a.y) - b.y));
    const float d[3] = {F(X(a.x) - b.x), F(X(a.y) - b.y), F(X(a.z) - b.z)};
    const float s[3] = {F(X(t) * d[0]), F(X(t) * d[1]), F(X(t) * d[2])};
    const float x = F(X(s[0]) + b.x), y = F(X(s[1]) + b.y), z = F(X(s[2]) + b.z);
    b.x = x, b.y = y, b.z = z;
}

// A near or far clip of a line in camera space: the point replaces a.
void clip_z(CcCoord3d& a, const CcCoord3d& b, float k) {
    if (pue1()) {  // 0x10018b20: t and the x, y differences rounded
        const X d = X(b.z) - a.z;
        const float t = F((X(k) - a.z) / d);
        const float dx = F(X(b.x) - a.x), dy = F(X(b.y) - a.y);
        const float sx = F(X(dx) * t), sy = F(X(dy) * t);
        const float x = F(X(sx) + a.x), y = F(X(sy) + a.y), z = F(d * t + a.z);
        a.x = x, a.y = y, a.z = z;
        return;
    }
    const X d = X(b.z) - a.z;
    const X t = (X(k) - a.z) / d;
    const X dx = X(b.x) - a.x, dy = X(b.y) - a.y;
    const float dF = F(d);
    const float sx = F(dx * t), sy = F(dy * t);
    const X tz = t * dF;
    const float x = F(X(sx) + a.x), y = F(X(sy) + a.y), z = F(tz + a.z);
    a.x = x, a.y = y, a.z = z;
}
void project(CcCamera* c, CcCoord3d& a) {
    a.z = F(X(c->z_near) / a.z);
    a.x = F((X(a.x) * c->focal_over_near) * a.z + c->cx);
    a.y = F(X(c->cy) - (X(a.y) * c->focal_over_near) * a.z);
}
// p - the SRT's position, by its rotation and scale (14 floats at s).
void by_srt(CcCoord3d& p, const float* s) {
    const X dx = X(p.x) - s[11], dy = X(p.y) - s[12], dz = X(p.z) - s[13];
    const float x = F(((dz * s[2] + dy * s[1]) + dx * s[0]) * s[10]);
    const float y = F(((dz * s[5] + dy * s[4]) + dx * s[3]) * s[10]);
    const float z = F(((dz * s[8] + dy * s[7]) + dx * s[6]) * s[10]);
    p.x = x, p.y = y, p.z = z;
}
inline float colour(unsigned v) { return F(X(v) * __builtin_bit_cast(float, 0x3b808081u)); }
}  // namespace

// ---- construction -------------------------------------------------------------------

// 0x10018220
CcCamera::CcCamera() {
    CC_PROBE(CameraCtor);
    prev_valid = 0, centre_set = 0, window_set = 0;
    device = nullptr;
    room = nullptr;
    pos.x = pos.y = pos.z = 0;
    rot_mode = 1;
    rot.Reset();
    float* const ax = reinterpret_cast<float*>(axis_raw);
    ax[0] = ax[1] = ax[2] = 0;
    z_near = 1.0f, z_far = 100.0f, fov = 90.0f;
    cx = cy = 0.5f;
    wnd[0] = wnd[1] = 0, wnd[2] = wnd[3] = 1.0f;
    frame = 0;
    rect = new CcClippingRect(this);
    chain = new CcDistClip(this);
    with_world = 1;
    ambient[0] = ambient[1] = ambient[2] = 1.0f;
    lod = 1;
}
CcCamera::CcCamera(const CcCamera& b) : CcSrtNode(b) {  // 0x1000bb40
    copy_camera(this, b);
}
CcCamera& CcCamera::operator=(const CcCamera& b) {  // 0x1000bcc0
    CcSrtNode::operator=(b);
    copy_camera(this, b);
    return *this;
}
// 0x10018390: the clips (no destructors), then the node's.
CcCamera::~CcCamera() {
    CC_PROBE(CameraDtor);
    ::operator delete(rect);
    ::operator delete(chain);
}

// ---- settings -----------------------------------------------------------------------

void CcCamera::Reset() { room = nullptr; }  // 0x10018550
void CcCamera::SetRoom(CcRoom* r) {           // 0x10018570
    if (r && r->world) room = r;
}
void CcCamera::SetWorld(CcWorld* w) {  // 0x10018570
    if (w && w->world) room = w;
}
// The setters copy their floats as integers (a signalling NaN stays one).
void CcCamera::SetClippingDist(float n, float f) {  // 0x100194f0
    put_u(&z_near, &n);
    put_u(&z_far, &f);
}
void CcCamera::SetFov(float d) { put_u(&fov, &d); }  // 0x10019510
int CcCamera::SetCentre(float x, float y) {  // 0x10019520
    put_u(&cx, &x);
    centre_set = 1;
    put_u(&cy, &y);
    return 1;
}
int CcCamera::SetWindow(float x0, float y0, float x1, float y1) {  // 0x10019550
    if (nf::le(x1, x0)) return 0;  // PUE1 0x10019970: a NaN returns 0
    if (nf::le(y1, y0)) return 0;
    put_u(&wnd[0], &x0), put_u(&wnd[1], &y0), put_u(&wnd[2], &x1), put_u(&wnd[3], &y1);
    window_set = 1;
    return 1;
}
void CcCamera::SetAmbient(CcColorFlt& c) {  // 0x100195b0
    movn(ambient, &c, 3);
}
// 0x1001aff0
CcCameraData* CcCamera::GetCameraData() {
    CcCamera* volatile self = this;
    CcCamera* const c = self;
    return c ? reinterpret_cast<CcCameraData*>(&c->device) : nullptr;
}
// 0x10018590: from the local position; dx and dy unrounded, dz rounded.
void CcCamera::PointAt(CcCoord3d& p, float r) {
    const X dx = X(p.x) - pos.x, dy = X(p.y) - pos.y;
    const float dz = F(X(p.z) - pos.z);
    if (rot_mode != 1) return;
    float* const ax = reinterpret_cast<float*>(axis_raw);
    put_u(&ax[2], &r);
    ax[0] = F(Fp::atan2(dy, Fp::sqrt(X(dz) * dz + dx * dx)));
    ax[1] = F(Fp::atan2(dx, dz));
}
// 0x10019400
bool CcCamera::SetPosAndTracePortals(CcCoord3d& p, float) {
    CC_PROBE(CameraSetPosAndTrace);
    if (!room) {
        movn(&pos, &p, 3);
        return false;
    }
    GetWorldRelation();
    unsigned from[3];
    movn(from, &world.t, 3);
    movn(&pos, &p, 3);
    world_hash = 0;
    rel_hash = 0;
    GetWorldRelation();
    CcRoom* const r = room;
    PhLine l;
    movn(&l.start, from, 3);
    movn(&l.end, &world.t, 3);
    l.room = r;
    CcRoom* const n = l.GetPortalBspCollision();
    if (n == r || !n) return false;
    room = n;
    return true;
}

// ---- points and lines -----------------------------------------------------------------

// 0x100192d0
int CcCamera::ScalePoint(CcCoord3d& p, float* rhw) {
    p.x = F(X(p.x) - world.t.x);
    p.y = F(X(p.y) - world.t.y);
    p.z = F(X(p.z) - world.t.z);
    const X x = p.x, y = p.y, z = p.z;
    const float* m = world.m;
    p.x = F(((z * m[2] + y * m[1]) + x * m[0]) * world.inv_scale2);
    p.y = F(((z * m[5] + y * m[4]) + x * m[3]) * world.inv_scale2);
    const float zc = F(((z * m[8] + y * m[7]) + x * m[6]) * world.inv_scale2);
    p.z = zc;
    if (nf::lt(zc, z_near)) return 0;  // PUE1 0x100196f0: NaN flips
    if (zc > z_far) return 0;
    const X r = X(z_near) / zc;
    p.x = F((X(focal_over_near) * p.x) * r + cx);
    p.y = F(X(cy) - (X(focal_over_near) * p.y) * r);
    if (rhw) *rhw = F(r);
    return 1;
}
// 0x10018de0: x0, x1, y0, y1 in turn; a side both ends are beyond gives 0.
int CcCamera::ClipLineToRect(CcCoord3d& a, CcCoord3d& b) {
    // PUE1 (0x100191a0): a NaN is beyond x0 and y0
    const bool ax0 = nf::lt(a.x, wnd[0]), bx0 = nf::lt(b.x, wnd[0]);
    if (ax0) {
        if (bx0) return 0;
        clip_x(a, b, wnd[0]);
    } else if (bx0) {
        clip_x(b, a, wnd[0]);
    }
    if (a.x > wnd[2]) {
        if (b.x > wnd[2]) return 0;
        clip_x(a, b, wnd[2]);
    } else if (b.x > wnd[2]) {
        clip_x(b, a, wnd[2]);
    }
    const bool ay0 = nf::lt(a.y, wnd[1]), by0 = nf::lt(b.y, wnd[1]);
    if (ay0) {
        if (by0) return 0;
        clip_y(a, b, wnd[1]);
    } else if (by0) {
        clip_y(b, a, wnd[1]);
    }
    if (a.y > wnd[3]) {
        if (b.y > wnd[3]) return 0;
        clip_y(a, b, wnd[3]);
    } else if (b.y > wnd[3]) {
        clip_y_ops(b, a, wnd[3]);
    }
    return 1;
}
// 0x100187b0
void CcCamera::RenderLine(CcCoord3d& a_, CcCoord3d& b_, int ca, int cb, bool proj, bool transform) {
    CC_PROBE(CameraRenderLine);
    CcCoord3d a, b;
    movn(&a, &a_, 3);
    movn(&b, &b_, 3);
    if (transform) {
        by_srt(a, cur);
        by_srt(b, cur);
    }
    if (proj) {
        // PUE1 0x10018b20: a NaN is nearer
        if (nf::lt(a.z, z_near) && nf::lt(b.z, z_near)) return;
        if (a.z > z_far && b.z > z_far) return;
        if (nf::lt(a.z, z_near)) clip_z(a, b, z_near);
        if (nf::lt(b.z, z_near)) clip_z(b, a, z_near);
        if (a.z > z_far) clip_z(a, b, z_far);
        if (b.z > z_far) clip_z(b, a, z_far);
        project(this, a);
        project(this, b);
    }
    if (!ClipLineToRect(a, b)) return;
    GtVertex va, vb;
    put_u(&va.rhw, &a.z);
    put_u(&va.sx, &a.x);
    put_u(&vb.rhw, &b.z);
    put_u(&vb.sx, &b.x);
    put_u(&va.sy, &a.y);
    put_u(&vb.sy, &b.y);
    const unsigned ua = unsigned(ca), ub = unsigned(cb);
    va.a = colour(ua >> 24), va.r = colour(ua >> 16 & 0xff), va.g = colour(ua >> 8 & 0xff), va.b = colour(ua & 0xff);
    struct {
        unsigned char gouraud, pad[3];
        unsigned w[3];
    } m;
    m.gouraud = 1;
    m.w[0] = m.w[1] = m.w[2] = 0;
    vb.a = colour(ub >> 24), vb.r = colour(ub >> 16 & 0xff), vb.g = colour(ub >> 8 & 0xff), vb.b = colour(ub & 0xff);
    void* const d = dev_of(this);
    begin(d, &m, 2, 2);
    draw_line(d, va, vb);
    end(d);
}
// 0x10018600: p by this frame's camera, the copy by the last frame's, each
// rotated back by its own matrix (transposed, unscaled).
void CcCamera::RenderPointMB(CcCoord3d& p, int c) {
    CcCoord3d q;
    movn(&q, &p, 3);
    if (!byte_of(&prev_valid)) return;
    {
        p.x = F(X(p.x) - cur[11]);
        p.y = F(X(p.y) - cur[12]);
        p.z = F(X(p.z) - cur[13]);
        const float* m = cur;
        const X y1 = (X(m[1]) * p.x + X(m[4]) * p.y) + X(m[7]) * p.z;
        const X z1 = (X(m[2]) * p.x + X(m[5]) * p.y) + X(m[8]) * p.z;
        const X x1 = (X(m[3]) * p.y + X(m[6]) * p.z) + X(p.x) * m[0];
        p.x = F(x1), p.y = F(y1), p.z = F(z1);
    }
    {
        const float x = F(X(q.x) - prev[11]), y = F(X(q.y) - prev[12]), z = F(X(q.z) - prev[13]);
        const float* m = prev;
        const X y1 = (X(z) * m[7] + X(y) * m[4]) + X(x) * m[1];
        const X z1 = (X(z) * m[8] + X(y) * m[5]) + X(x) * m[2];
        const X x1 = (X(z) * m[6] + X(y) * m[3]) + X(x) * m[0];
        q.x = F(x1), q.y = F(y1), q.z = F(z1);
    }
    const unsigned u = unsigned(c);
    RenderLine(p, q, int(u | 0xff000000u), int(u & 0xffffffu), true, false);
}

// ---- temporary sprites ------------------------------------------------------------------

// 0x10019a40
void CcCamera::CreateTempSprite(CcRenderList& l, CcRoom* r, CcSpriteTemplate* t, CcCoord3d& p, CcCoord3d d,
                                CcColorFltA& c, CcColorFltA dc, float size, float dsize) {
    CC_PROBE(CameraCreateTempSprite);
    d.x = F(X(d.x) * 0.5);
    d.y = F(X(d.y) * 0.5);
    d.z = F(X(d.z) * 0.5);
    const X sx = X(d.x) + p.x, sy = pue1() ? X(F(X(d.y) + p.y)) : X(d.y) + p.y;  // PUE1 0x10019e60: y rounded
    const float sz = F(X(d.z) + p.z);
    const float qx = F(X(p.x) - world.t.x), qy = F(X(p.y) - world.t.y), qz = F(X(p.z) - world.t.z);
    const float ex = F(sx - world.t.x), ey = F(sy - world.t.y), ez = F(X(sz) - world.t.z);
    dc.r = F(X(dc.r) * 0.5), dc.g = F(X(dc.g) * 0.5), dc.b = F(X(dc.b) * 0.5), dc.a = F(X(dc.a) * 0.5);
    CcColorFltA k;
    k.r = F(X(dc.r) + c.r), k.g = F(X(dc.g) + c.g), k.b = F(X(dc.b) + c.b), k.a = F(X(dc.a) + c.a);
    CcTempSprite* const s = new CcTempSprite(l.temp_sprites, r);
    dsize = F(X(dsize) * 0.5);
    s->tmpl = t;
    const X h = X(size) + dsize;
    const float hF = F(h);
    const X hw = (h + h) * 0.5f;
    s->half_w = F(hw);
    s->half_h = F(hw);
    s->radius = F(Fp::sqrt((pue1() ? hw * F(hw) : hw * hw) + hw * hw));
    s->local.x = F(X(d.x) + p.x);
    s->local.y = F(X(d.y) + p.y);
    s->local.z = F(X(d.z) + p.z);
    movn(s->rgba, &k, 4);
    const X len2 = (X(ez) * ez + X(ey) * ey) + X(ex) * ex;
    float nx = ex, ny = ey;
    X nz = ez;
    if (nf::ne(len2, X(1.0f))) {
        const X inv = X(1.0f) / Fp::sqrt(len2);
        nx = F(X(ex) * inv);
        ny = F(X(ey) * inv);
        nz = inv * ez;
    }
    const X dot = (X(qz) * nz + X(ny) * qy) + X(nx) * qx;
    X rx, ry, rz;
    if (pue1()) {  // x and y rounded, z not
        rx = F(X(qx) - F(X(nx) * dot)), ry = F(X(qy) - F(X(ny) * dot)), rz = X(qz) - nz * dot;
    } else {
        const float ryF = F(X(ny) * dot), rzF = F(nz * dot);
        rx = X(qx) - X(nx) * dot, ry = X(qy) - ryF, rz = X(qz) - rzF;
    }
    const X dist2 = (rz * rz + ry * ry) + rx * rx;
    if (!nf::lt(X(size) * size, dist2)) return;
    CreateTempSprite(l, r, t, p, d, c, dc, size, dsize);
    CcCoord3d p2;
    p2.x = F(X(d.x) + p.x);
    p2.y = F(X(d.y) + p.y);
    p2.z = F(X(d.z) + p.z);
    CreateTempSprite(l, r, t, p2, d, k, dc, hF, dsize);
}
// 0x10019e50
bool CcCamera::CreateTempSprite(CcRenderList& l, CcRoom* r, CcSpriteTemplate* t, CcSplineData& sp, CcCoord3d& p,
                                float t0, float dt, CcColorFltA& c, CcColorFltA dc, float size, float dsize, int n) {
    CC_PROBE(CameraCreateTempSpriteSpline);
    dt = F(X(dt) * 0.5);
    const float tm = F(X(t0) + dt);
    const CcCoord3d P = sp.GetPos(tm);
    const float qx = F(X(p.x) - world.t.x), qy = F(X(p.y) - world.t.y), qz = F(X(p.z) - world.t.z);
    const float ex = F(X(P.x) - world.t.x), ey = F(X(P.y) - world.t.y), ez = F(X(P.z) - world.t.z);
    dc.r = F(X(dc.r) * 0.5), dc.g = F(X(dc.g) * 0.5), dc.b = F(X(dc.b) * 0.5), dc.a = F(X(dc.a) * 0.5);
    CcColorFltA k;
    k.r = F(X(dc.r) + c.r), k.g = F(X(dc.g) + c.g), k.b = F(X(dc.b) + c.b), k.a = F(X(dc.a) + c.a);
    const X len2 = (X(ez) * ez + X(ey) * ey) + X(ex) * ex;
    float nx = ex, ny = ey, nz = ez;
    if (nf::ne(len2, X(1.0f))) {  // PUE1 0x1001a280: a NaN is not normalised
        const X inv = X(1.0f) / Fp::sqrt(len2);
        nx = F(X(ex) * inv);
        ny = F(X(ey) * inv);
        nz = F(X(ez) * inv);
    }
    dsize = F(X(dsize) * 0.5);
    CcTempSprite* const s = new CcTempSprite(l.temp_sprites, r);
    const X h = X(size) + dsize;
    s->tmpl = t;
    const float hF = F(h);
    const X hw = (h + h) * 0.5f;
    s->half_w = F(hw);
    s->half_h = F(hw);
    s->radius = F(Fp::sqrt((pue1() ? hw * F(hw) : hw * hw) + hw * hw));
    movn(&s->local, &P, 3);
    const X dot = (X(nz) * qz + X(ny) * qy) + X(nx) * qx;
    movn(s->rgba, &k, 4);
    X rx, ry, rz;
    if (pue1()) {  // x and y rounded, z not
        rx = F(X(qx) - F(X(nx) * dot)), ry = F(X(qy) - F(X(ny) * dot)), rz = X(qz) - X(nz) * dot;
    } else {
        const float ryF = F(X(ny) * dot), rzF = F(X(nz) * dot);
        rx = X(qx) - X(nx) * dot, ry = X(qy) - ryF, rz = X(qz) - rzF;
    }
    const X dist2 = (rz * rz + ry * ry) + rx * rx;
    if (X(size) * size > dist2) return false;
    CreateTempSprite(l, r, t, sp, p, t0, dt, c, dc, size, dsize, n);
    CcCoord3d P2;
    movn(&P2, &P, 3);
    CreateTempSprite(l, r, t, sp, P2, tm, dt, k, dc, hF, dsize, n);
    return true;
}

// ---- rendering ------------------------------------------------------------------------

// 0x1001aef0
void CcCamera::RenderLayerPolys(CcRenderList& l) {
    CC_PROBE(CameraRenderLayerPolys);
    for (CcTexLayerPoly* p = l.layer_polys; p; p = ptr_as<CcTexLayerPoly>(p->next)) p->Render(this);
    if (l.layer_polys) {
        l.layer_polys->DeleteAll();
        l.layer_polys = nullptr;
    }
    CcRoom* rooms[2] = {room, room->world};
    for (int i = 0; i < 2; ++i) {
        if (i == 1 && rooms[0] == rooms[1]) break;
        for (CcProjector* pr = rooms[i]->projectors; pr; pr = pr->next) {
            if (!pr->polys) continue;
            begin(dev_of(this), pr->material, 3, 3);
            for (CcProjectorPoly* pp = pr->polys; pp; pp = pp->next)
                pp->Render(this, field<CcColorFlt>(pr->material, 0x38));
            end(dev_of(this));
            pr->polys->DeleteAll();
            pr->polys = nullptr;
        }
    }
}

// The polygons of each material in a texture's list (texture + 0x78, next
// + 0x7c), then of the untextured materials (material + 0x24), through
// Begin(material, z, 3) and CcObjPolygon::Render(mode).
void CcCamera::DrawBatches(CcRenderList& l, int z, int mode) {
    CcCamera* const c = this;
    void* const d = c->device;
    for (GtTexture* tex = ptr_as<GtTexture>(l.textures); tex; tex = field<Ptr32<GtTexture>>(tex, 0x7c))
        for (CcMaterial* m = field<Ptr32<CcMaterial>>(tex, 0x78); m; m = field<Ptr32<CcMaterial>>(m, 0x24)) {
            begin(d, m, z, 3);
            for (CcObjPolygon* p = field<Ptr32<CcObjPolygon>>(m, 0x28); p; p = field<Ptr32<CcObjPolygon>>(p, 4)) p->Render(c, mode);
            end(d);
        }
    for (CcMaterial* m = l.materials; m; m = field<Ptr32<CcMaterial>>(m, 0x24)) {
        begin(d, m, z, 3);
        for (CcObjPolygon* p = field<Ptr32<CcObjPolygon>>(m, 0x28); p; p = field<Ptr32<CcObjPolygon>>(p, 4)) p->Render(c, mode);
        end(d);
    }
}
void CcCamera::InitRooms(CcRoom* r) {
    r->InitializeForRendering();
    if (r != r->world) r->world->InitializeForRendering();
}
namespace {
// The chain room -> world when with_world and they differ.
void chain_rooms(CcCamera* c, CcRoom* r) {
    r->render_next = nullptr;
    if (byte_of(&c->with_world) && r != r->world) r->render_next = raw(r->world);
    r->world->render_next = nullptr;
}
void link_clip(CcCamera* c, CcScreenClip* clip) {
    c->chain->next = clip;
    if (clip != c->rect) clip->next = raw(c->rect);
}
}  // namespace

// PUE1's mirror (0x1001a670): Nz and the origin's z offset rounded, y's not; per
// row the x and y corrections rounded, z's not; the translation's y not, z's rounded.
void CcCamera::mirror_pue1(const float* n, const CcCoord3d& pt) {
    float* const m = world.m;
    const X Ny = (X(n[0]) * m[1] + X(n[2]) * m[7]) + X(n[1]) * m[4];
    const float Nz = F((X(n[0]) * m[2] + X(n[2]) * m[8]) + X(n[1]) * m[5]);
    const X Nx = (X(n[2]) * m[6] + X(n[1]) * m[3]) + X(n[0]) * m[0];
    const X q1 = (X(pt.z) * m[7] + X(pt.y) * m[4]) + X(pt.x) * m[1];
    const float q2 = F((X(pt.z) * m[8] + X(pt.y) * m[5]) + X(pt.x) * m[2]);
    const float Wx = F(((X(pt.z) * m[6] + X(pt.y) * m[3]) + X(pt.x) * m[0]) + world.t.x);
    const X Wy = q1 + world.t.y;
    const X Wz = X(q2) + world.t.z;
    for (int row = 0; row < 3; ++row) {
        float* const a = m + 3 * row;
        const X k = ((X(Nz) * a[2] + Ny * a[1]) + Nx * a[0]) * 2;
        const float kx = F(k * Nx), ky = F(k * Ny);
        const X kz = k * Nz;
        const float a0 = F(X(a[0]) - kx), a1 = F(X(a[1]) - ky), a2 = F(X(a[2]) - kz);
        a[0] = a0, a[1] = a1, a[2] = a2;
    }
    CcCoord3d& t = world.t;
    const X e2 = ((X(Nz) * t.z + Ny * t.y) + Nx * t.x) * 2;
    const X g = e2 - ((Wz * Nz + Wy * Ny) + X(Wx) * Nx) * 2;
    const float gF = F(g);
    const float gx = F(g * Nx), gz = F(X(gF) * Nz);
    const X gy = Ny * gF;
    const float tx = F(X(t.x) - gx), ty = F(X(t.y) - gy);
    t.x = tx, t.y = ty;
    t.z = F(X(t.z) - gz);
}

// 0x1001a210 (docs/engine/engine-scene.md, "Per-frame flow"): the backdrops, the
// portals (each a clip of its own, a recursion through its target; type 1
// a mirror), the mirrors' glass, then the room's and world's objects,
// custom objects and sprites, the opaque batches, the texture layers and
// projectors, the sorted objects, and the layers again.
void CcCamera::RenderRoom(CcRoom* r, CcScreenClip* clip, int backdrops, int depth) {
    CC_PROBE(CameraRenderRoom);
    CcRenderList l;
    chain_rooms(this, r);
    l.objects = nullptr, l.backdrops = nullptr, l.portals = nullptr;
    l.textures = nullptr, l.materials = nullptr, l.sorted = nullptr;
    l.layer_polys = nullptr, l.temp_sprites = nullptr;
    l.clip = clip;
    l.rooms = r;
    render_list = &l;
    link_clip(this, clip);
    InitRooms(r);
    if (backdrops) {
        for (CcRoom* q = l.rooms; q; q = q->render_next) q->AddVisibleObjectsToRenderList(this, l, field<Ptr32<CcObject>>(q, 0xc));
        if (!l.rooms) goto backdrop_pass;
    }
    for (CcRoom* q = l.rooms; q; q = q->render_next) q->AddVisibleLights(this, clip);
backdrop_pass:
    rect->next = as_process(device);
    ++frame;
    l.textures = nullptr, l.materials = nullptr, l.sorted = nullptr;
    for (CcObject* o = l.backdrops; o; o = o->render_next) o->AddVisiblePolygonsToRenderList(this, l, false);
    DrawBatches(l, 2, 1);
    if (depth < 5) {
        for (CcObject* o = field<Ptr32<CcObject>>(r, 0x10); o; o = o->room_next) {
            if (field<int>(o, 0x130) == 0 && field<Ptr32<CcRoom>>(o, 0x12c) == r) continue;
            if (byte_of(o, 0x149)) {
                o->GetNodeRelation(this);
                const X q = X(o->relative.t.z) / o->relative.scale;
                if (q > field<float>(o, 0x150)) continue;
                if (nf::lt(q, field<float>(o, 0x14c))) continue;  // PUE1 0x1001a670: NaN flip
            }
            l.portals = nullptr;
            r->AddVisibleObjectsToRenderList(this, l, o);
            if (!l.portals) continue;
            o->AddVisiblePolygonsToRenderList(this, l, true);
            int visible = 0;
            CcRectBuilder rb(this);
            if (clip == rect) {
                chain->next = &rb;
            } else {
                chain->next = clip;
                clip->next = &rb;
            }
            for (CcSortObject* p = l.sorted; p; p = p->sort_next) static_cast<CcObjPolygon*>(p)->RenderToShape(this);
            rb.Finnish();
            CcPolyCounter counter;
            rb.clip->next = &counter;
            CcPolyVertex V[4];  // the window: (x0, y0), (x1, y1), (x0, y1), (x1, y0)
            V[0].gt.sx = wnd[0], V[2].gt.sx = wnd[0];
            V[1].gt.sx = wnd[2], V[3].gt.sx = wnd[2];
            V[0].gt.sy = wnd[1], V[3].gt.sy = wnd[1];
            V[2].gt.sy = wnd[3], V[1].gt.sy = wnd[3];
            process(rb.clip, V[0], V[3], V[1]);
            process(rb.clip, V[0], V[1], V[2]);
            if (counter.count > 0) visible = 1;
            CcRoom* const target = field<Ptr32<CcRoom>>(o, 0x12c);
            if (target && visible) {
                unsigned saved[14];
                movn(saved, &world, 14);
                const unsigned char s_mirror = mirror, s_in_mirror = in_mirror, s_with = with_world, s_portal = in_portal;
                in_portal = 1;
                const int s_hash = world_hash;
                if (field<int>(o, 0x130) != 1) {
                    with_world = 0;
                    RenderRoom(target, rb.clip, 0, depth + 1);
                } else {
                    // The mirror: the plane through the portal's camera-space
                    // origin with its local z axis; the camera reflected.
                    CC_PROBE(CameraRenderMirror);
                    float n[3];
                    movn(n, &field<CcCoord3d>(o, 0x38), 3);
                    const X len2 = (X(n[2]) * n[2] + X(n[1]) * n[1]) + X(n[0]) * n[0];
                    if (nf::ne(len2, X(1.0f))) {
                        const X inv = X(1.0f) / Fp::sqrt(len2);
                        n[0] = F(X(n[0]) * inv);
                        n[1] = F(X(n[1]) * inv);
                        n[2] = F(X(n[2]) * inv);
                    }
                    float* const m = world.m;
                    if (pue1()) {
                        mirror_pue1(n, o->relative.t);
                        goto reflected;
                    }
                    {
                    const X Ny = (X(n[0]) * m[1] + X(n[2]) * m[7]) + X(n[1]) * m[4];
                    const X Nz = (X(n[0]) * m[2] + X(n[2]) * m[8]) + X(n[1]) * m[5];
                    const float pt[3] = {o->relative.t.x, o->relative.t.y, o->relative.t.z};
                    const X Nx = (X(n[2]) * m[6] + X(n[1]) * m[3]) + X(n[0]) * m[0];
                    const X q1 = (X(pt[2]) * m[7] + X(pt[1]) * m[4]) + X(pt[0]) * m[1];
                    const X q2 = (X(pt[2]) * m[8] + X(pt[1]) * m[5]) + X(pt[0]) * m[2];
                    const X q3 = (X(pt[2]) * m[6] + X(pt[1]) * m[3]) + X(pt[0]) * m[0];
                    const float Wx = F(q3 + world.t.x);
                    const float Wy = F(q1 + world.t.y);
                    const X Wz = q2 + world.t.z;
                    for (int row = 0; row < 3; ++row) {
                        float* const a = m + 3 * row;
                        const X k = ((Nz * a[2] + Ny * a[1]) + Nx * a[0]) * 2;
                        const float ky = F(k * Ny), kz = F(k * Nz);
                        const float a0 = F(X(a[0]) - k * Nx);
                        const float a1 = F(X(a[1]) - ky), a2 = F(X(a[2]) - kz);
                        a[0] = a0, a[1] = a1, a[2] = a2;
                    }
                    CcCoord3d& t = world.t;
                    const X e2 = ((Nz * t.z + Ny * t.y) + Nx * t.x) * 2;
                    const X g = e2 - ((Wz * Nz + X(Wy) * Ny) + X(Wx) * Nx) * 2;
                    const float gF = F(g);
                    const float gx = F(g * Nx), gy = F(X(gF) * Ny);
                    const X gz = X(gF) * Nz;
                    const float tx = F(X(t.x) - gx), ty = F(X(t.y) - gy);
                    t.x = tx, t.y = ty;
                    t.z = F(X(t.z) - gz);
                    }
                reflected:
                    CalcHashValue();
                    in_mirror = 1;
                    rel_hash = world_hash;
                    mirror = !byte_of(&mirror);
                    with_world = 1;
                    RenderRoom(target, rb.clip, 1, depth + 1);
                }
                render_list = &l;
                InitRooms(r);
                link_clip(this, clip);
                mirror = s_mirror;
                movn(&world, saved, 14);
                with_world = s_with;
                in_portal = s_portal;
                in_mirror = s_in_mirror;
                world_hash = s_hash;
                rel_hash = s_hash;
            }
            l.sorted = nullptr;
        }
        // The mirrors' glass: their blended polygons over the reflection.
        link_clip(this, clip);
        rect->next = as_process(device);
        l.portals = nullptr;
        for (CcObject* o = field<Ptr32<CcObject>>(r, 0x10); o; o = o->room_next) {
            if (field<int>(o, 0x130) != 1) continue;
            l.portals = nullptr;
            r->AddVisibleObjectsToRenderList(this, l, o);
            if (l.portals) o->AddVisiblePolygonsToRenderList(this, l, false);
        }
        for (CcSortObject* s = l.sorted; s; s = s->sort_next) {
            CcObjPolygon* const p = static_cast<CcObjPolygon*>(s);
            begin(dev_of(this), field<Ptr32<void>>(p->poly, 0x14), 2, 3);
            p->Render(this, 0);
            end(dev_of(this));
        }
    }
    chain_rooms(this, r);
    for (CcRoom* q = l.rooms; q; q = q->render_next) q->AddVisibleObjectsToRenderList(this, l, field<Ptr32<CcObject>>(q, 8));
    rect->next = as_process(device);
    ++frame;
    l.textures = nullptr, l.materials = nullptr, l.sorted = nullptr;
    for (CcRoom* q = l.rooms; q; q = q->render_next) {
        q->AddVisibleCusObjectsToRenderList(this, l, field<Ptr32<CcCustomObject>>(q, 0x18));
        q->AddVisibleSpritesToRenderList(this, l, field<Ptr32<CcSprite>>(q, 0x14));
    }
    for (CcObject* o = l.objects; o; o = o->render_next) o->AddVisiblePolygonsToRenderList(this, l, false);
    DrawBatches(l, 1, 0);
    RenderLayerPolys(l);
    sorter.Sort(l.sorted);
    sorter.PostSort(&device);
    RenderLayerPolys(l);
}

// 0x100195d0
void CcCamera::Render(bool with) {
    CC_PROBE(CameraRender);
    if (!byte_of(&centre_set) || !byte_of(&window_set) || !room || !device) return;
    width = F(X(wnd[2]) - wnd[0]);
    GetWorldRelation();
    set_z_range(device, z_near, z_far);
    roll = 0;
    const X tiny = __builtin_bit_cast(double, 0x3ee4f8b580000000ull);
    if (__builtin_fabsl(world.m[1]) > tiny && __builtin_fabsl(world.m[4]) > tiny) roll = F(Fp::atan2(world.m[4], world.m[1]));
    X fv = fov;
    if (fv > 175.0f) fv = 175.0f;
    else if (nf::lt(fv, X(1.0f))) fv = 1.0f;  // PUE1 0x100199f0: a NaN becomes 1
    // keep(): a clamped fov is a constant, and LLVM would fold its product at 64 bits
    // where the x87 rounds it to the precision control's (24 bits under Direct3D)
    const X f = (X(width) * 0.5f) / tan_of(Fp::keep(fv) * __builtin_bit_cast(float, 0x3c0efa35u));
    focal = F(f);
    const X in = X(1.0f) / z_near;
    inv_near = F(in);
    inv_far = F(X(1.0f) / z_far);
    focal_over_near = F(in * f);
    far_over_near = F(in * z_far);
    {
        const X dy = X(wnd[3]) - wnd[1], dx = X(wnd[2]) - wnd[0];
        half_inv_diag = F(X(0.5f) / Fp::sqrt(dx * dx + dy * dy));
    }
    // The far corner (both offsets from the centre's x, as the original).
    const float ax = F(__builtin_fabsl(X(wnd[0]) - cx));
    const X ay = __builtin_fabsl(X(wnd[1]) - cx);
    const X bx = __builtin_fabsl(X(wnd[2]) - cx);
    const float mx = bx > ax ? F(bx) : ax;
    const X by = __builtin_fabsl(X(wnd[3]) - cx);
    const float byF = F(by);
    const X my = by > ay ? X(byF) : ay;
    // PUE1: multiplied, then divided
    const X diag = Fp::sqrt((f * f + my * my) + X(mx) * mx);
    far_corner = F(pue1() ? (diag * z_far) / f : (X(z_far) / f) * diag);
    rect->SetRect(reinterpret_cast<CcClipWnd*>(wnd));
    room->ClearPosFromPortals(world.t, F(pue1() ? (X(z_near) * far_corner) / z_far : (X(z_near) / z_far) * far_corner));
    CalcHashValue();
    reinterpret_cast<CcMatrixRot&>(relative).Reset();
    relative.t.x = relative.t.y = relative.t.z = 0;
    rel_hash = world_hash;
    movn(prev, cur, 14);
    prev_valid = 1;
    movn(cur, &world, 14);
    for (CcLensFlare* lf = room->world->lens_flares; lf; lf = lf->next) lf->effects = nullptr;
    with_world = with;
    mirror = 0, in_portal = 0, in_mirror = 0;
    RenderRoom(room, rect, 1, 0);
    chain->next = rect;
    rect->next = as_process(device);
    for (CcLensFlare* lf = room->world->lens_flares; lf; lf = lf->next) {
        for (CcLensEffect* e = lf->effects; e; e = e->next) e->GetWBufferValue(this);
        if (lf->star) {
            begin(dev_of(this), lf->star, 4, 3);
            for (CcLensEffect* e = lf->effects; e; e = e->next) e->RenderLensStar(this);
            end(dev_of(this));
        }
        if (lf->flare) {
            begin(dev_of(this), lf->flare, 4, 3);
            for (CcLensEffect* e = lf->effects; e; e = e->next) e->RenderLensFlare(this);
            end(dev_of(this));
        }
        if (CcLensEffect* const e = lf->effects) delete e;
        lf->effects = nullptr;
    }
}
