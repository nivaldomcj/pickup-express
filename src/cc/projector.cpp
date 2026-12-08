// Cc.dll's CcProjector and CcLensFlare (light.h), following the original's
// code (addresses below; docs/port/cc-replacement.md, "Step 4.5.5.1").
#include "light.h"

#include "ccmath_impl.h"
#include "ccstring.h"
#include "matbuild.h"
#include "mesh.h"
#include "object.h"
#include "objpoly.h"
#include "ph.h"
#include "probe.h"
#include "room.h"
#include "runtime.h"
#include "x87mem.h"

namespace {
using X = pux::cc::Real;
using pux::cc::F;
using Fp = pux::cc::Fpu<X>;
using pux::cc::pue1;
namespace nf = pux::cc::nf;

inline void put_u(void* d, const void* s) {
    *static_cast<volatile unsigned*>(d) = *static_cast<const volatile unsigned*>(s);
}
inline void copy_words(void* d, const void* s, unsigned n) {
    for (unsigned k = 0; k < n; ++k) put_u(static_cast<unsigned*>(d) + k, static_cast<const unsigned*>(s) + k);
}
// A float loaded and stored by the x87 (a signalling NaN comes back quiet).
inline float fpu(const float& s) {
#ifdef CC_PORTABLE
    return pux::cc::x87::quiet(s);
#else
    float r;
    __asm__ volatile("flds %1\n\tfstps %0" : "=m"(r) : "m"(s));
    return r;
#endif
}

using namespace pux::cc::matbuild;

char kLightStar[] = "LightStar", kLightFlare[] = "LightFlare", kProjector[] = "Projector";

// 0x100058d0 (inlined): p in the space of s, d being p minus s's
// translation (or a direction): s's rows, times 1 / scale squared.
void to_local(float* out, X dx, X dy, X dz, const CcSRT& s) {
    const float* m = s.m;
    out[0] = F(((dz * m[2] + dy * m[1]) + dx * m[0]) * s.inv_scale2);
    out[1] = F(((dz * m[5] + dy * m[4]) + dx * m[3]) * s.inv_scale2);
    out[2] = F(((dz * m[8] + dy * m[7]) + dx * m[6]) * s.inv_scale2);
}
inline const CcSRT& world_of(void* node) { return field<CcSRT>(static_cast<CcSrtNode*>(node), 0x58); }

// A collided polygon's texture layer (0x48), at the head of p's list, with
// the projector's colour and material; on *refs too when refs is set.
void add_layer(CcProjector* pj, CcTexLayer* l, const float* uvw, CcTexLayerReference** refs) {
    copy_words(l->uvw, uvw, 9);
    l->rgbi[3] = 0;
    copy_words(l->rgbi, ptr_as<char>(pj->material) + 0x38, 3);
    put_u(&l->rgbi[3], &pj->intensity);
    l->material = raw(pj->material);
    if (!refs) return;
    CcTexLayerReference* r = new CcTexLayerReference;
    r->layer = l;
    r->next = *refs;
    *refs = r;
}
// The three corners' (u, v, w) out of the box on one side.
bool outside(const float* t) {
    const float* u = t;
    const float* v = t + 1;
    const float* w = t + 2;
    // PUE1 (0x100041c0, 0x100049e0): a NaN is below 0 and -1
    if (nf::lt(w[0], 0.0f) && nf::lt(w[3], 0.0f) && nf::lt(w[6], 0.0f)) return true;
    if (w[0] > 1.0f && w[3] > 1.0f && w[6] > 1.0f) return true;
    if (u[0] > 1.0f && u[3] > 1.0f && u[6] > 1.0f) return true;
    if (nf::lt(u[0], -1.0f) && nf::lt(u[3], -1.0f) && nf::lt(u[6], -1.0f)) return true;
    if (v[0] > 1.0f && v[3] > 1.0f && v[6] > 1.0f) return true;
    if (nf::lt(v[0], -1.0f) && nf::lt(v[3], -1.0f) && nf::lt(v[6], -1.0f)) return true;
    return false;
}
}  // namespace

// ---- CcProjector (200) --------------------------------------------------------------

CcProjector::CcProjector() {  // 0x10003850
    CC_PROBE(ProjectorCtor);
    raw_field<int>(axis_raw, 0xc) = 0;  // CcAxisRot's constructor
    ResetMembers();
}
// 0x100038d0, DetachFromRoom's code: the projector keeps room = material = 0
// (out of line, or the compiler drops those stores as dead).
CcProjector::~CcProjector() {
    CC_PROBE(ProjectorDtor);
    DetachFromRoom();
}
CcProjector& CcProjector::operator=(const CcProjector& b) {  // 0x1000de30
    copy_words(this, &b, 50);
    return *this;
}
// 0x100039b0: not the frame's fields (+0x0c..+0x50) nor the axis order.
void CcProjector::ResetMembers() {
    next = prev = nullptr;
    room = nullptr;
    use_axis = 1;
    enabled = 1;
    origin = {0, 0, 0};
    rot.Reset();
    axis().x = axis().y = axis().z = 0;
    sx = sy = depth = intensity = 1.0f;
    material = nullptr;
    blend = 1;
    texture = nullptr;
    color = {1.0f, 1.0f, 1.0f};
}
// 0x100038d0: the material goes only when the projector was in a room.
__attribute__((noinline)) void CcProjector::DetachFromRoom() {
    if (!room) return;
    if (next) next->prev = prev;
    if (prev) prev->next = next;
    else room->projectors = next;
    CcMaterial* const m = material;
    room = nullptr;
    if (m) delete m;
    material = nullptr;
}
void CcProjector::SetLighten() {  // 0x10003a90
    blend = 1;
    if (material) blend_of(material) = 1;
}
void CcProjector::SetPartial() {  // 0x10003ab0
    CC_PROBE(ProjectorSetPartial);
    blend = 3;
    if (material) blend_of(material) = 3;
}
void CcProjector::SetDarken() {  // 0x10003ad0
    CC_PROBE(ProjectorSetDarken);
    blend = 2;
    if (material) blend_of(material) = 2;
}
void CcProjector::SetTexture(GtTexture* t) {  // 0x10003af0
    CC_PROBE(ProjectorSetTexture);
    texture = t;
    if (material) texture_of(material) = t;
}
void CcProjector::SetColor(float r, float g, float b) {  // 0x10003b10
    CC_PROBE(ProjectorSetColor);
    put_u(&color.r, &r);
    put_u(&color.g, &g);
    put_u(&color.b, &b);
    if (material) copy_words(material->colors + 1, &color, 3);
}
// 0x10003b50: the copy keeps this one's material pointer until AttachToRoom
// replaces it (this one's is forgotten).
CcProjector* CcProjector::AddToRoom(CcRoom* r) {
    CC_PROBE(ProjectorAddToRoom);
    CcProjector* const n = new CcProjector;
    copy_words(n, this, 50);
    n->room = nullptr;
    ResetMembers();
    n->AttachToRoom(r);
    return n;
}
// 0x10003c80
// The probe goes last: its control-word scratch shares the stack
// material's slot, whose padding the new material copies.
void CcProjector::AttachToRoom(CcRoom* r) {
    DetachFromRoom();
    prev = nullptr;
    room = r;
    next = r->projectors;
    if (next) next->prev = this;
    r->projectors = this;
    CcMaterial m;
    color_from_int(m.colors + 1, 0xffffff);
    color_from_int(m.colors + 4, 0xffffff);
    m.name().SetName(kProjector);
    blend_of(&m) = blend;
    texture_of(&m) = texture;
    CcWorld* const w = r->world;
    gouraud(&m) = 1;
    copy_words(m.colors + 1, &color, 3);
    material = copy_into_world(m, w);
    CC_PROBE(ProjectorAttachToRoom);
}
void CcProjector::SetRoom(CcRoom* r) {  // 0x10003e60
    CC_PROBE(ProjectorSetRoom);
    if (!r || room == r) return;
    if (room) {
        if (next) next->prev = prev;
        if (prev) prev->next = next;
        else room->projectors = next;
    }
    room = r;
    next = r->projectors;
    if (next) next->prev = this;
    prev = nullptr;
    room->projectors = this;
}
// 0x10003ec0
void CcProjector::GetCameraRelation(CcCamera* c) {
    CC_PROBE(ProjectorGetCameraRelation);
    reinterpret_cast<CcSrtNode*>(c)->GetWorldRelation();
    if (use_axis) rot.FromAxisRot(axis());
    const CcSRT& s = world_of(c);
    copy_words(&cam_origin, &origin, 3);
    to_local(&cam_origin.x, X(cam_origin.x) - s.t.x, X(cam_origin.y) - s.t.y, X(cam_origin.z) - s.t.z, s);
    for (int i = 0; i < 3; ++i) {
        float* a = &cam_axis[i].x;
        copy_words(a, rot.m + 3 * i, 3);
        to_local(a, a[0], a[1], a[2], s);
    }
    inv_sx = F(X(1.0f) / sx);
    related = 1;
    inv_sy = F(X(1.0f) / sy);
    inv_depth = F(X(1.0f) / depth);
    radius = F(Fp::sqrt(X(sy) * sy + X(sx) * sx));
}

// 0x10004120
void CcProjector::PaintProjection(CcTexLayerReference** refs) {
    CC_PROBE(ProjectorPaintProjection);
    if (use_axis) rot.FromAxisRot(axis());
    inv_sx = F(X(1.0f) / sx);
    inv_sy = F(X(1.0f) / sy);
    inv_depth = F(X(1.0f) / depth);
    radius = F(Fp::sqrt(X(sx) * sx + X(sy) * sy));
    PhOBB obb;
    copy_words(obb.rows, &rot, 11);
    reinterpret_cast<CcMatrixRot*>(obb.rows)->OrthoNormalize();
    {
        const X h = X(depth) * 0.5f;
        if (pue1()) {  // 0x100041c0: x and y steps rounded, z's not
            const float hx = F(h * rot.m[6]), hy = F(h * rot.m[7]);
            obb.center.x = F(X(hx) + origin.x);
            obb.center.y = F(X(hy) + origin.y);
            obb.center.z = F(h * rot.m[8] + origin.z);
        } else {
            const float hy = F(h * rot.m[7]), hz = F(h * rot.m[8]);
            obb.center.x = F(h * rot.m[6] + origin.x);
            obb.center.y = F(X(hy) + origin.y);
            obb.center.z = F(X(hz) + origin.z);
        }
        obb.room = room;
        obb.ext.x = fpu(sx);
        obb.ext.y = fpu(sy);
        obb.ext.z = F(h);
        obb.dynamic = obb.follow = true;
    }
    if (!obb.GetBspCollision()) return;
    // The axes scaled to the box: u and v to [-0.5, 0.5], w to [0, 1].
    float U[3], V[3], D[3];
    copy_words(U, rot.m, 3);
    copy_words(V, rot.m + 3, 3);
    copy_words(D, rot.m + 6, 3);
    if (pue1()) {  // the half first, the lengths summed x, z, y
        const auto len = [](const float* a) { return Fp::sqrt((X(a[0]) * a[0] + X(a[2]) * a[2]) + X(a[1]) * a[1]); };
        X k = (X(inv_sx) * 0.5f) / len(U);
        U[0] = F(U[0] * k), U[1] = F(U[1] * k), U[2] = F(U[2] * k);
        k = (X(inv_sy) * 0.5f) / len(V);
        V[0] = F(V[0] * k), V[1] = F(V[1] * k), V[2] = F(V[2] * k);
        k = X(inv_depth) / len(D);
        D[0] = F(D[0] * k), D[1] = F(D[1] * k), D[2] = F(D[2] * k);
    } else {
        X k = X(inv_sx) / Fp::sqrt((X(U[1]) * U[1] + X(U[2]) * U[2]) + X(U[0]) * U[0]) * 0.5f;
        U[0] = F(U[0] * k), U[1] = F(U[1] * k), U[2] = F(U[2] * k);
        k = X(inv_sy) / Fp::sqrt((X(V[1]) * V[1] + X(V[2]) * V[2]) + X(V[0]) * V[0]) * 0.5f;
        V[0] = F(V[0] * k), V[1] = F(V[1] * k), V[2] = F(V[2] * k);
        k = X(inv_depth) / Fp::sqrt((X(D[1]) * D[1] + X(D[2]) * D[2]) + X(D[0]) * D[0]);
        D[0] = F(D[0] * k), D[1] = F(D[1] * k), D[2] = F(D[2] * k);
    }
    using pux::cc::CollidedPoly;
    for (CollidedPoly* e = obb.polys->head; e; e = e->next) {
        bool later = false;
        for (CollidedPoly* o = e->next; o && !later; o = o->next) later = o->poly == e->poly;
        if (later) continue;  // the last entry of a polygon counts
        const X dx = X(e->v0.x) - origin.x, dy = X(e->v0.y) - origin.y, dz = X(e->v0.z) - origin.z;
        const float p1[3] = {F(dx + e->e1.x), F(dy + e->e1.y), F(dz + e->e1.z)};
        const float p2[3] = {F(dx + e->e12.x), F(dy + e->e12.y), F(dz + e->e12.z)};
        float t[9];
        t[0] = F(((U[2] * dz + U[1] * dy) + dx * U[0]) + 0.5f);
        t[1] = F(((V[2] * dz + V[1] * dy) + dx * V[0]) + 0.5f);
        t[2] = F((D[2] * dz + D[1] * dy) + dx * D[0]);
        const float* const p[2] = {p1, p2};
        for (int i = 0; i < 2; ++i) {
            const float* q = p[i];
            t[3 + 3 * i] = F(((X(U[2]) * q[2] + X(U[1]) * q[1]) + X(q[0]) * U[0]) + 0.5f);
            t[4 + 3 * i] = F(((X(V[2]) * q[2] + X(V[1]) * q[1]) + X(q[0]) * V[0]) + 0.5f);
            t[5 + 3 * i] = F((X(D[2]) * q[2] + X(D[1]) * q[1]) + X(q[0]) * D[0]);
        }
        if (outside(t) || !e->poly) continue;
        add_layer(this, new CcTexLayer(e->poly), t, refs);
    }
}

// 0x100049d0: the box's axes and origin in the object's space.
void CcProjector::PaintObject(CcObject* o, CcTexLayerReference** refs) {
    CC_PROBE(ProjectorPaintObject);
    CcMesh* const mesh = o->mesh;
    if (!mesh) return;
    o->GetWorldRelation();
    const CcSRT& W = o->world;
    const float* w = W.m;
    const X isc = W.inv_scale2;
    const X ez = X(W.t.z) - origin.z;
    const float d[3] = {F(X(W.t.x) - origin.x), F(X(W.t.y) - origin.y), F(ez)};
    {
        const X a = (ez * rot.m[2] + X(d[1]) * rot.m[1]) + X(d[0]) * rot.m[0];
        const X b = (X(d[2]) * rot.m[5] + X(d[1]) * rot.m[4]) + X(d[0]) * rot.m[3];
        const X r = X(o->current_radius) + radius;
        if (nf::lt(r * r, b * b + a * a)) return;
    }
    float U[3], V[3], D[3], L[3];
    copy_words(U, rot.m, 3);
    copy_words(V, rot.m + 3, 3);
    copy_words(D, rot.m + 6, 3);
    const X ux = U[0], uy = U[1], vx = V[0], vy = V[1], ex = D[0], ey = D[1];
    const bool sv = pue1();  // 0x100049e0: U's x and y summed x, z, y; V's z rounded
    X uz;
    if (sv) {
        uz = ((X(w[7]) * uy + X(w[6]) * ux) + X(U[2]) * w[8]) * isc;
        U[0] = F(((X(w[0]) * ux + X(U[2]) * w[2]) + uy * w[1]) * isc);
        U[1] = F(((X(w[3]) * ux + X(U[2]) * w[5]) + uy * w[4]) * isc);
    } else {
        U[0] = F(((U[2] * X(w[2]) + uy * w[1]) + X(w[0]) * U[0]) * isc);
        U[1] = F(((U[2] * X(w[5]) + uy * w[4]) + X(w[3]) * ux) * isc);
        uz = ((U[2] * X(w[8]) + X(w[7]) * uy) + X(w[6]) * ux) * isc;
    }
    V[0] = F(((X(w[0]) * V[0] + X(V[2]) * w[2]) + X(V[1]) * w[1]) * isc);
    V[1] = F(((X(w[3]) * vx + X(V[2]) * w[5]) + X(V[1]) * w[4]) * isc);
    X vz = ((X(w[7]) * vy + X(w[6]) * vx) + X(V[2]) * w[8]) * isc;
    if (sv) vz = F(vz);
    D[0] = F(((X(w[0]) * D[0] + X(D[2]) * w[2]) + X(D[1]) * w[1]) * isc);
    D[1] = F(((X(w[3]) * ex + X(D[2]) * w[5]) + X(D[1]) * w[4]) * isc);
    D[2] = F(((X(w[7]) * ey + X(w[6]) * ex) + X(D[2]) * w[8]) * isc);
    L[0] = F(((X(w[2]) * d[2] + X(w[1]) * d[1]) + X(w[0]) * d[0]) * isc);
    L[1] = F(((X(w[5]) * d[2] + X(w[4]) * d[1]) + X(w[3]) * d[0]) * isc);
    L[2] = F(((X(w[8]) * d[2] + X(w[7]) * d[1]) + X(w[6]) * d[0]) * isc);
    {
        X k = sv ? (X(inv_sx) * 0.5f) / Fp::sqrt((X(U[0]) * U[0] + X(U[1]) * U[1]) + uz * uz)
                 : X(inv_sx) / Fp::sqrt((X(U[0]) * U[0] + X(U[1]) * U[1]) + uz * uz) * 0.5f;
        U[0] = F(U[0] * k), U[1] = F(U[1] * k), U[2] = F(uz * k);
        k = sv ? (X(inv_sy) * 0.5f) / Fp::sqrt((X(V[0]) * V[0] + vz * vz) + X(V[1]) * V[1])
               : X(inv_sy) / Fp::sqrt((X(V[0]) * V[0] + X(V[1]) * V[1]) + vz * vz) * 0.5f;
        V[0] = F(V[0] * k), V[1] = F(V[1] * k), V[2] = F(vz * k);
        k = X(inv_depth) / Fp::sqrt((X(D[0]) * D[0] + X(D[2]) * D[2]) + X(D[1]) * D[1]);
        D[0] = F(D[0] * k), D[1] = F(D[1] * k), D[2] = F(D[2] * k);
    }
    for (int i = 0; i < mesh->npolygons; ++i) {
        CcObjPolygon* const p = o->polygons[i];
        CcPolygon* const mp = field<Ptr32<CcPolygon>>(p, 0x10);
        Ptr32<float>* const verts = field<Ptr32<Ptr32<float>>>(mesh, 0x128);
        const float* A = verts[field<int>(mp, 8)];
        const float* B = verts[field<int>(mp, 0xc)];
        const float* C = verts[field<int>(mp, 0x10)];
        const X ax = X(L[0]) + A[0], ay = X(L[1]) + A[1], az = X(L[2]) + A[2];
        const float p1[3] = {F(X(L[0]) + B[0]), F(X(L[1]) + B[1]), F(X(L[2]) + B[2])};
        const float p2[3] = {F(X(L[0]) + C[0]), F(X(L[1]) + C[1]), F(X(L[2]) + C[2])};
        float t[9];
        t[0] = F(((U[2] * az + U[1] * ay) + ax * U[0]) + 0.5f);
        t[1] = F(((V[2] * az + V[1] * ay) + ax * V[0]) + 0.5f);
        t[2] = F((D[2] * az + D[1] * ay) + ax * D[0]);
        t[3] = F(((X(U[2]) * p1[2] + X(U[1]) * p1[1]) + X(p1[0]) * U[0]) + 0.5f);
        t[4] = F(((X(V[2]) * p1[2] + X(V[1]) * p1[1]) + X(p1[0]) * V[0]) + 0.5f);
        t[5] = F((X(D[2]) * p1[2] + X(D[1]) * p1[1]) + X(p1[0]) * D[0]);
        if (sv) {  // summed x, z, y
            t[6] = F(((X(p2[0]) * U[0] + X(U[2]) * p2[2]) + X(U[1]) * p2[1]) + 0.5f);
            t[7] = F(((X(p2[0]) * V[0] + X(V[2]) * p2[2]) + X(V[1]) * p2[1]) + 0.5f);
        } else {
            t[6] = F(((X(U[2]) * p2[2] + X(U[1]) * p2[1]) + X(p2[0]) * U[0]) + 0.5f);
            t[7] = F(((X(V[2]) * p2[2] + X(V[1]) * p2[1]) + X(p2[0]) * V[0]) + 0.5f);
        }
        t[8] = F((X(p2[2]) * D[2] + X(p2[1]) * D[1]) + X(p2[0]) * D[0]);
        if (outside(t)) continue;
        add_layer(this, new CcTexLayer(p), t, refs);
    }
}

// ---- CcLensFlare (0x18) ----------------------------------------------------------------

CcLensFlare::CcLensFlare(CcWorld* w) {  // 0x100024e0 (the probe last, as in AttachToRoom)
    world = w;
    next = w->lens_flares;
    w->lens_flares = this;
    if (next) next->prev = this;
    prev = nullptr;
    CcMaterial m;
    color_from_int(m.colors + 4, 0xffffff);
    m.name().SetName(kLightStar);
    gouraud(&m) = 0, blend_of(&m) = 1, texture_of(&m) = nullptr;
    star = copy_into_world(m, w);
    m.name().SetName(kLightFlare);
    gouraud(&m) = 0, blend_of(&m) = 1, texture_of(&m) = nullptr;
    flare = copy_into_world(m, w);
    effects = nullptr;
    CC_PROBE(LensFlareCtor);
}
CcLensFlare::~CcLensFlare() {  // 0x100026d0
    CC_PROBE(LensFlareDtor);
    if (next) next->prev = prev;
    if (prev) prev->next = next;
    else world->lens_flares = next;
    if (flare) delete flare;
    if (star) delete star;
}
CcLensFlare& CcLensFlare::operator=(const CcLensFlare& b) {  // 0x10005a90
    copy_words(this, &b, 6);
    return *this;
}
void CcLensFlare::SetFlareTexture(GtTexture* t) { texture_of(flare) = t; }  // 0x10002820
void CcLensFlare::SetStarTexture(GtTexture* t) { texture_of(star) = t; }    // 0x10002830
GtTexture* CcLensFlare::GetFlareTexture() { return flare ? texture_of(flare) : nullptr; }  // 0x10002840
GtTexture* CcLensFlare::GetStarTexture() { return flare ? texture_of(star) : nullptr; }    // 0x10002850
// 0x10002870
CcLensFlare* CcLensFlare::Create(CcWorld* w, GtTexture* star_t, GtTexture* flare_t) {
    CC_PROBE(LensFlareCreate);
    for (CcLensFlare* f = w->lens_flares; f; f = f->next)
        if (f->GetFlareTexture() == flare_t && f->GetStarTexture() == star_t) return f;
    CcLensFlare* const f = new CcLensFlare(w);
    texture_of(f->star) = star_t;
    texture_of(f->flare) = flare_t;
    return f;
}
