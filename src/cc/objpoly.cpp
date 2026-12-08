// Cc.dll's per-polygon render classes (objpoly.h), following the original's
// code (addresses below; docs/port/cc-replacement.md, "Step 4.5.4.1"). Floats are
// moved as dwords unless the original moves them through the x87 (fld /
// fstp, which quietens a signalling NaN): those go through fpu().
#include "objpoly.h"

#include "ccmath_impl.h"
#include "pool.h"
#include "polypaint.h"
#include "probe.h"
#include "runtime.h"
#include "x87mem.h"
#include "camera.h"
#include "light.h"
#include "renderlist.h"
#include "ccsyms.h"

extern "C" {
// Ours (the destructors put them back as the original does).
}

namespace pux::cc::pool {
RenderPools g_render;
RenderNext g_render_next = {g_render.projector_polys[0], g_render.texlayer_polys[0], g_render.lens_effects[0]};
}  // namespace pux::cc::pool

namespace {
using X = pux::cc::Real;
using pux::cc::F;
using Fpu = pux::cc::Fpu<X>;
using namespace pux::cc::pool;
namespace cam = pux::cc::cam;
namespace nf = pux::cc::nf;
using pux::cc::pue1;

inline void put(float& d, const float& s) { __builtin_memcpy(&d, &s, 4); }
inline void put_u(void* d, const void* s) {
    *static_cast<volatile unsigned*>(d) = *static_cast<const volatile unsigned*>(s);
}
inline void copy_words(void* dst, const void* src, unsigned from, unsigned to) {
    for (unsigned k = from; k < to; k += 4) put_u(static_cast<char*>(dst) + k, static_cast<const char*>(src) + k);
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

inline float w_of(const CcPolyVertexClipD& v) { return __builtin_bit_cast(float, v.extra); }
inline void set_w(CcPolyVertexClipD& v, float w) { __builtin_memcpy(&v.extra, &w, 4); }

// The camera's fields (step 4.5.7).
inline bool mirrored(CcCamera* c) { return field<unsigned char>(c, 0x91c) != 0; }
inline CcPolyProcess* chain(CcCamera* c) { return field<Ptr32<CcPolyProcess>>(c, 0x954); }
inline void* device(CcCamera* c) { return field<Ptr32<void>>(c, 0xf8); }
// The device's slot 16 Begin(material, zmode, primitive) and 17 End()
// (docs/engine/renderer-plugin.md).
inline void begin(void* dev, void* material, int a, int b) {
    using Fn = void(__thiscall*)(void*, void*, int, int);
    (*reinterpret_cast<Fn* const*>(dev))[16](dev, material, a, b);
}
inline void end(void* dev) {
    using Fn = void(__thiscall*)(void*);
    (*reinterpret_cast<Fn* const*>(dev))[17](dev);
}

// CcObjVertex::GetOow, as the render functions inline it.
inline void oow(CcObjVertex* v, CcCamera* c) {
    if (v->visible) return;
    // fcomp, test ah 0x41, jp: divides when z > near or unordered
    // PUE1 (0x10017670, 0x10017820): only z > near divides
    if (!nf::le(v->z, cam::f(c, cam::kNear))) v->oow = F(X(cam::f(c, cam::kNear)) / v->z);
    else put(v->oow, 1.0f);
    v->visible = 1;
}

// The projector's fields (step 4.5.5): scales v (+0xc), u (+0x10), w
// (+0x14), position (+0x1c), axes u (+0x28), v (+0x34), w (+0x40, also the
// direction), the list of polygons (+0x4c), the intensity (+0xc4).
inline const float* pf(CcProjector* p, unsigned off) { return &field<float>(p, off); }
inline Ptr32<CcProjectorPoly>& polys(CcProjector* p) { return field<Ptr32<CcProjectorPoly>>(p, 0x4c); }

// u, v, w of a corner in projector space.
void projector_uvw(CcProjector* p, const CcPolyVertex& v, float* out) {
    const float* const o = pf(p, 0x1c);
    const float* const au = pf(p, 0x28);
    const float* const av = pf(p, 0x34);
    const float* const aw = pf(p, 0x40);
    const X dx = X(v.x) - o[0], dy = X(v.y) - o[1], dz = X(v.z) - o[2];
    out[0] = F(((dx * au[0] + dz * au[2]) + dy * au[1]) * *pf(p, 0x10));
    // PUE1 (0x10017820): v summed x, z, y
    out[1] = F((pue1() ? (dx * av[0] + dz * av[2]) + dy * av[1] : (dz * av[2] + dy * av[1]) + dx * av[0]) * *pf(p, 0xc));
    out[2] = F(((dz * aw[2] + dy * aw[1]) + dx * aw[0]) * *pf(p, 0x14));
}
}  // namespace

// ---- CcObjVertex (0x1c) ------------------------------------------------------------

// 0x1000d260
CcObjVertex::CcObjVertex(int i) : index(i), visible(0), shade(nullptr) {}
// 0x1000d2b0
CcObjVertex::~CcObjVertex() { ::operator delete(shade); }
// 0x10002480
CcObjVertex& CcObjVertex::operator=(const CcObjVertex& b) {
    copy_words(this, &b, 0, sizeof *this);
    return *this;
}
// 0x1000d2c0
void CcObjVertex::GetOow(CcCamera* c) {
    if (!nf::le(z, cam::f(c, cam::kNear))) oow = F(X(cam::f(c, cam::kNear)) / z);
    else put(oow, 1.0f);
    visible = 1;
}
// 0x1000d300
void CcObjVertex::PrepAsVisible(CcCamera*, CcObject* o) {
    CcVertex* const mv = ptr_as<Ptr32<CcVertex>>(o->mesh->vert_end)[index];
    if (!mv->normal || !shade) return;
    if (const float* s = mv->extra) {
        put_u(&shade[0], &s[0]), put_u(&shade[1], &s[1]), put_u(&shade[2], &s[2]);
        return;
    }
    put(shade[0], 1.0f), put(shade[1], 1.0f), put(shade[2], 1.0f);
}

// ---- CcObjPolygon (0x1c) -----------------------------------------------------------

// 0x10017200
CcObjPolygon::CcObjPolygon(CcPolygon* p) : owner(nullptr), poly(p), normal(nullptr), layers(nullptr) {}
// 0x1000f8a0
CcObjPolygon::CcObjPolygon(const CcObjPolygon& b) : CcSortObject(b) { copy_words(this, &b, 0xc + pux::cc::kVptrExtra, sizeof *this); }
// 0x1000f930
CcObjPolygon& CcObjPolygon::operator=(const CcObjPolygon& b) {
    CcSortObject::operator=(b);
    copy_words(this, &b, 0xc + pux::cc::kVptrExtra, sizeof *this);
    return *this;
}
// 0x10017220
CcObjPolygon::~CcObjPolygon() {
    CcObjPolygon* volatile self = this;
    *reinterpret_cast<const void* volatile*>(self) = cc_objpolygon_vftable;
    ::operator delete(normal);
    for (CcTexLayer* q = layers; q;) {
        CcTexLayer* const n = q->next;
        if (q->owner) {
            if (n) n->prev = q->prev;
            if (!q->prev) q->owner->layers = q->next;
            else q->prev->next = q->next;
            q->owner = nullptr;
        }
        if (q->refs < 1) ::operator delete(q);
        q = n;
    }
}
// 0x10017290
void CcObjPolygon::PostSort(void* camera_data) {
    begin(raw_field<Ptr32<void>>(camera_data, 0), poly->material, 3, 3);
    // camera_data is the camera's +0xf8 (the device field; natively after the wider vptr)
    Render(reinterpret_cast<CcCamera*>(static_cast<char*>(camera_data) - 0xf8 - pux::cc::kVptrExtra), 0);
    end(raw_field<Ptr32<void>>(camera_data, 0));
}
// 0x100172d0, 0x10017300, 0x10017320, 0x10017330, 0x10041ae0, 0x10001520
// The mesh's flags as bytes (the original tests the whole byte, a bool
// would be tested by its low bit).
static inline unsigned char byte_of(const bool& b) { return *reinterpret_cast<const volatile unsigned char*>(&b); }
CC_MESHTYPE CcObjPolygon::GetMeshType() {
    const CcMesh* const m = owner->mesh;
    return static_cast<CC_MESHTYPE>(byte_of(m->portal) ? 2 : byte_of(m->backdrop) != 0);
}
CC_PORTALTYPE CcObjPolygon::GetPortalType() {
    return static_cast<CC_PORTALTYPE>(byte_of(owner->mesh->portal) ? owner->portal_type : -1);
}
CcRoom* CcObjPolygon::GetPortalRoom() { return owner->portal_room; }
bool CcObjPolygon::GetObjectVisible() { return owner->visible; }
CcPolygon* CcObjPolygon::GetMeshPoly() { return poly; }
CcObject* CcObjPolygon::GetOwnerObject() { return owner; }

// 0x10017340: corners a, b, c (b and c swapped in a mirror), oow first.
void CcObjPolygon::RenderToShape(CcCamera* c) {
    CC_PROBE(ObjPolygonRenderToShape);
    Ptr32<CcObjVertex>* const vs = owner->vertices;
    CcObjVertex* const a = vs[poly->a];
    CcObjVertex* b = vs[poly->b];
    CcObjVertex* d = vs[poly->c];
    if (mirrored(c)) {
        CcObjVertex* const t = b;
        b = d, d = t;
    }
    oow(a, c), oow(b, c), oow(d, c);
    CcPolyVertex v[3];
    v[0] = a, v[1] = b, v[2] = d;
    chain(c)->ProcessPoly(v[0], v[1], v[2], 0);
}

// 0x100174f0
void CcObjPolygon::Render(CcCamera* c, int mode) {
    CC_PROBE(ObjPolygonRender);
    CcPolygon* const mp = poly;
    CcObject* const obj = owner;
    CcObjVertex* const a = obj->vertices[mp->a];
    const float* const uv = mp->uv->uv;
    CcObjVertex* const d = obj->vertices[mp->c];
    oow(a, c);
    CcMaterial* const mat = mp->material;
    oow(d, c);
    CcObjVertex* const b = obj->vertices[mp->b];
    oow(b, c);
    CcPolyVertex va, vb, vc;
    va = a, vb = b, vc = d;
    unsigned uv0 = 0;
    if (mat->unknown_08) put_u(&uv0, &uv[0]);

    // A projector polygon for each projector the polygon faces that reaches it.
    // (the object's CcAffectingProjector list: 32-bit words, also natively)
    using Link = CcAffectingProjector;
    if (Link* l = field<Ptr32<Link>>(obj, 0x128)) {
        const X e1x = X(vb.x) - va.x, e1y = X(vb.y) - va.y, e1z = X(vb.z) - va.z;
        const float e2x = F(X(vc.x) - va.x), e2y = F(X(vc.y) - va.y);
        const X e2z = X(vc.z) - va.z;
        float n[3];
        n[0] = F(X(e2y) * e1z - e2z * e1y);
        n[1] = F(e2z * e1x - X(e2x) * e1z);
        n[2] = F(X(e2x) * e1y - X(e2y) * e1x);
        if (mirrored(c))
            for (float& k : n) k = F(Fpu::neg(k));
        for (; l; l = l->next) {
            CcProjector* const p = l->projector;
            const float* const dir = pf(p, 0x40);
            // and 0x4100, je: skips when the dot is above 0 (not NaN)
            if ((X(n[2]) * dir[2] + X(n[1]) * dir[1]) + X(n[0]) * dir[0] > X(0.0f)) continue;
            float t[3][3];
            projector_uvw(p, va, t[0]);
            projector_uvw(p, vb, t[1]);
            projector_uvw(p, vc, t[2]);
            const auto all = [&](int k, bool (*out)(float)) { return out(t[0][k]) && out(t[1][k]) && out(t[2][k]); };
            // PUE1: a NaN is below 0 and -1
            if (all(2, [](float f) { return nf::lt(f, 0.0f); }) || all(2, [](float f) { return f > 1.0f; }) ||
                all(0, [](float f) { return f > 1.0f; }) || all(0, [](float f) { return nf::lt(f, -1.0f); }) ||
                all(1, [](float f) { return f > 1.0f; }) || all(1, [](float f) { return nf::lt(f, -1.0f); }))
                continue;
            CcProjectorPoly* const q = new CcProjectorPoly;
            q->intensity = fpu(*pf(p, 0xc4));
            const CcPolyVertex* const v[3] = {&va, &vb, &vc};
            for (int k = 0; k < 3; ++k) {
                put(q->p[k].x, v[k]->x), put(q->p[k].y, v[k]->y), put(q->p[k].z, v[k]->z);
                put(q->uvw[k].x, t[k][0]), put(q->uvw[k].y, t[k][1]), put(q->uvw[k].z, t[k][2]);
            }
            q->next = polys(p);
            polys(p) = q;
        }
    }

    // Read here by the original (fld), stored after the layers.
    float uv3 = 0;
    if (mat->unknown_08) uv3 = fpu(uv[3]);

    // A texture-layer polygon for each layer, on the render list.
    for (CcTexLayer* l = layers; l; l = l->next) {
        CcTexLayerPoly* const q = new CcTexLayerPoly;
        q->material = l->material;
        const CcPolyVertex* const v[3] = {&va, &vb, &vc};
        for (int k = 0; k < 3; ++k) put(q->p[k].x, v[k]->x), put(q->p[k].y, v[k]->y), put(q->p[k].z, v[k]->z);
        copy_words(q->uvw, l->uvw, 0, sizeof q->uvw);
        copy_words(q->rgbi, l->rgbi, 0, sizeof q->rgbi);
        q->AddToRenderList(field<Ptr32<CcRenderList>>(c, 0x920));
    }

    if (mat->unknown_08) {
        va.gt.has_uv = vb.gt.has_uv = vc.gt.has_uv = 1;
        put(vb.gt.v, uv3);
        put_u(&va.gt.u, &uv0);
        put_u(&va.gt.v, &uv[1]);
        put_u(&vc.gt.u, &uv[4]);
        put_u(&vb.gt.u, &uv[2]);
        put_u(&vc.gt.v, &uv[5]);
    }
    CcPolyVertex* const all3[3] = {&va, &vb, &vc};
    if (CcPolyPaint* const paint = ptr_as<CcPolyPaint>(mp->paint)) {
        put(vc.gt.a, 1.0f), put(vb.gt.a, 1.0f), put(va.gt.a, 1.0f);
        if (mat->unknown_04 == 4) paint->PaintPolyA(va, vb, vc);
        else paint->PaintPoly(va, vb, vc);
    } else {
        const float al = fpu(mat->colors[0]);
        put(vc.gt.a, al), put(vb.gt.a, al), put(va.gt.a, al);
        for (CcPolyVertex* v : all3) put_u(&v->gt.r, &mat->colors[1]);
        for (CcPolyVertex* v : all3) put_u(&v->gt.g, &mat->colors[2]);
        for (CcPolyVertex* v : all3) put_u(&v->gt.b, &mat->colors[3]);
    }
    const unsigned char smooth = mat->flag ? 1 : 0;
    for (CcPolyVertex* v : all3) v->gt.gouraud = smooth;
    for (CcPolyVertex* v : all3) v->gt.alpha = smooth;
    for (CcPolyVertex* v : all3) {
        v->gt.r = F(X(v->gt.r) * obj->ambience[0]);
        v->gt.g = F(X(v->gt.g) * obj->ambience[1]);
        v->gt.b = F(X(v->gt.b) * obj->ambience[2]);
    }
    // The material's z bias, added to the device z the corners do not set
    // yet (CcPolyVertex::Project overwrites it).
    for (CcPolyVertex* v : all3) v->gt.z = F(X(v->gt.z) + mat->unknown_0c);
    ++field<int>(c, 0x968);
    chain(c)->ProcessPoly(va, vb, vc, mode != 0);
}

// ---- CcProjectorPoly (0x54) and CcTexLayerPoly (0x68) ------------------------------

// 0x10002940, 0x10002980
void* CcProjectorPoly::operator new(decltype(sizeof 0)) {
    return take(g_render_next.projector_poly, 0x54 + pux::cc::kVptrExtra, g_render.projector_poly);
}
void CcProjectorPoly::operator delete(void* p) {
    give(p, g_render_next.projector_poly, g_render.projector_polys[0], 0x54 + pux::cc::kVptrExtra, g_render.projector_poly);
}
// 0x100029d0
CcProjectorPoly::CcProjectorPoly() : next(nullptr) {}
// 0x1000de50, 0x1000df40
CcProjectorPoly::CcProjectorPoly(const CcProjectorPoly& b) { copy_words(this, &b, 4 + pux::cc::kVptrExtra, sizeof *this); }
CcProjectorPoly& CcProjectorPoly::operator=(const CcProjectorPoly& b) {
    copy_words(this, &b, 4 + pux::cc::kVptrExtra, sizeof *this);
    return *this;
}
// 0x100029e0 (also CcTexLayerPoly's)
CcProjectorPoly::~CcProjectorPoly() {
    CcProjectorPoly* volatile self = this;
    *reinterpret_cast<const void* volatile*>(self) = cc_projector_poly_vftable;
}
// 0x100029f0: each through its deleting destructor (slot 0, its own pool).
void CcProjectorPoly::DeleteAll() {
    CcProjectorPoly* p = this;
    __asm__("" : "+r"(p));  // the original tests this for 0
    while (p) {
        CcProjectorPoly* const n = p->next;
        delete p;
        p = n;
    }
}
// 0x10002a10
void CcProjectorPoly::AddToRenderer(CcProjector* pr) {
    CcProjectorPoly* const q = new CcProjectorPoly;
    *q = *this;
    q->next = polys(pr);
    polys(pr) = q;
    next = nullptr;
}

// 0x10002b10: the split order of the 4.5.1 clippers, but the cuts are made
// along a-b, b-c, c-a whichever corner is out.
void CcProjectorPoly::ClipPolygon(CcCamera* c, CcPolyVertexClipD& a, CcPolyVertexClipD& b, CcPolyVertexClipD& d,
                                  int stage) {
    CC_PROBE(ProjectorPolyClipPolygon);
    bool oa, ob, od;
    switch (stage) {
    case 0: oa = w_of(a) > 1.0f, ob = w_of(b) > 1.0f, od = w_of(d) > 1.0f; break;
    // PUE1 (0x10002b80): a NaN is below 0
    case 1: oa = nf::lt(w_of(a), 0.0f), ob = nf::lt(w_of(b), 0.0f), od = nf::lt(w_of(d), 0.0f); break;
    case 2: oa = a.gt.u > 1.0f, ob = b.gt.u > 1.0f, od = d.gt.u > 1.0f; break;
    case 3: oa = nf::lt(a.gt.u, 0.0f), ob = nf::lt(b.gt.u, 0.0f), od = nf::lt(d.gt.u, 0.0f); break;
    case 4: oa = a.gt.v > 1.0f, ob = b.gt.v > 1.0f, od = d.gt.v > 1.0f; break;
    case 5: oa = nf::lt(a.gt.v, 0.0f), ob = nf::lt(b.gt.v, 0.0f), od = nf::lt(d.gt.v, 0.0f); break;
    default: chain(c)->ProcessPoly(a, b, d, 0); return;
    }
    const int s = stage + 1;
    if (oa) {
        if (ob && od) return;
    } else if (!ob && !od) {
        ClipPolygon(c, a, b, d, s);
        return;
    }
    CcPolyVertexClipD p1, p2, p3;
    if (oa != ob) ClipLine(a, b, p1, stage);
    if (ob != od) ClipLine(b, d, p2, stage);
    if (od != oa) ClipLine(d, a, p3, stage);
    if (oa) {
        if (ob) ClipPolygon(c, d, p3, p2, s);
        else if (od) ClipPolygon(c, p1, b, p2, s);
        else ClipPolygon(c, p1, b, d, s), ClipPolygon(c, p1, d, p3, s);
    } else if (ob) {
        if (od) ClipPolygon(c, a, p1, p3, s);
        else ClipPolygon(c, a, p1, p2, s), ClipPolygon(c, d, a, p2, s);
    } else {
        ClipPolygon(c, b, p2, p3, s), ClipPolygon(c, a, b, p3, s);
    }
}

// 0x100030a0. The other coordinate is offset by a's x, not its u or v (the
// original's slip): GtVertex::ClipFrom overwrites both when a has uv, as
// every corner the render functions make does.
void CcProjectorPoly::ClipLine(CcPolyVertexClipD& a, CcPolyVertexClipD& b, CcPolyVertexClipD& d, int stage) {
    float t;
    switch (stage) {
    case 0:
    case 1:
        t = stage == 0 ? F((X(w_of(a)) - 1.0f) / (X(w_of(a)) - w_of(b))) : F(X(w_of(a)) / (X(w_of(a)) - w_of(b)));
        d.gt.u = F((X(b.gt.u) - a.gt.u) * t + a.x);
        d.gt.v = F((X(b.gt.v) - a.gt.v) * t + a.x);
        break;
    case 2:
    case 3:
        t = stage == 2 ? F((X(a.gt.u) - 1.0f) / (X(a.gt.u) - b.gt.u)) : F(X(a.gt.u) / (X(a.gt.u) - b.gt.u));
        put(d.gt.u, stage == 2 ? 1.0f : 0.0f);
        d.gt.v = F((X(b.gt.v) - a.gt.v) * t + a.x);
        break;
    case 4:
    case 5:
        t = stage == 4 ? F((X(a.gt.v) - 1.0f) / (X(a.gt.v) - b.gt.v)) : F(X(a.gt.v) / (X(a.gt.v) - b.gt.v));
        put(d.gt.v, stage == 4 ? 1.0f : 0.0f);
        d.gt.u = F((X(b.gt.u) - a.gt.u) * t + a.x);
        break;
    default: return;
    }
    d.x = F((X(b.x) - a.x) * t + a.x);
    d.y = F((X(b.y) - a.y) * t + a.y);
    d.z = F((X(b.z) - a.z) * t + a.z);
    d.gt.ClipFrom(a.gt, b.gt, t);
    if (stage < 2) set_w(d, stage == 0 ? 1.0f : 0.0f);
}

// 0x10003300
void CcProjectorPoly::Render(CcCamera* c, CcColorFlt& col) {
    CC_PROBE(ProjectorPolyRender);
    CcPolyVertexClipD v[3];
    const float r = fpu(col.r), g = fpu(col.g), b = fpu(col.b);
    for (int k = 0; k < 3; ++k) {
        CcPolyVertexClipD& e = v[k];
        e.gt.gouraud = 0, e.gt.alpha = 0, e.gt.has_uv = 1;
        e.x = F(X(p[k].x) * 0.99f);
        e.y = F(X(p[k].y) * 0.99f);
        e.z = F(X(p[k].z) * 0.99f);
        e.gt.u = F((X(uvw[k].x) + 1.0f) * 0.5f);
        e.gt.v = F((X(uvw[k].y) + 1.0f) * 0.5f);
        put(e.gt.r, r), put(e.gt.g, g), put(e.gt.b, b);
        const float al = F((X(1.0f) - uvw[k].z) * intensity);
        put(e.gt.a, al);
        set_w(e, al);
    }
    ClipPolygon(c, v[0], v[1], v[2], 0);
}

// 0x10003580, 0x100035c0
void* CcTexLayerPoly::operator new(decltype(sizeof 0)) {
    return take(g_render_next.texlayer_poly, 0x68 + pux::cc::kVptrExtra, g_render.texlayer_poly);
}
void CcTexLayerPoly::operator delete(void* p) {
    give(p, g_render_next.texlayer_poly, g_render.texlayer_polys[0], 0x68 + pux::cc::kVptrExtra, g_render.texlayer_poly);
}
// 0x10003610
CcTexLayerPoly::CcTexLayerPoly() {}
// 0x1000fab0, 0x1000fb80
CcTexLayerPoly::CcTexLayerPoly(const CcTexLayerPoly& b) : CcProjectorPoly(b) { copy_words(this, &b, 0x54 + pux::cc::kVptrExtra, sizeof *this); }
CcTexLayerPoly& CcTexLayerPoly::operator=(const CcTexLayerPoly& b) {
    copy_words(this, &b, 4 + pux::cc::kVptrExtra, sizeof *this);
    return *this;
}
// 0x100029e0: the base's code (the vftable becomes CcProjectorPoly's).
CcTexLayerPoly::~CcTexLayerPoly() {}
// 0x10003620
void CcTexLayerPoly::AddToRenderList(CcRenderList* l) {
    next = field<Ptr32<CcProjectorPoly>>(l, 0x20);
    field<Ptr32<CcTexLayerPoly>>(l, 0x20) = this;
}
// 0x10003630
void CcTexLayerPoly::Render(CcCamera* c) {
    CC_PROBE(TexLayerPolyRender);
    CcPolyVertexClipD v[3];
    const float r = fpu(rgbi[0]), g = fpu(rgbi[1]), b = fpu(rgbi[2]);
    for (int k = 0; k < 3; ++k) {
        CcPolyVertexClipD& e = v[k];
        e.gt.gouraud = 1, e.gt.alpha = 1, e.gt.has_uv = 1;
        e.x = F(X(p[k].x) * 0.99f);
        e.y = F(X(p[k].y) * 0.99f);
        e.z = F(X(p[k].z) * 0.99f);
        put(e.gt.u, uvw[k].x), put(e.gt.v, uvw[k].y);
        put(e.gt.r, r), put(e.gt.g, g), put(e.gt.b, b);
        const float w = F(X(1.0f) - uvw[k].z);
        set_w(e, w);
        e.gt.a = F(X(w) * rgbi[3]);
    }
    begin(device(c), material, 3, 3);
    ClipPolygon(c, v[0], v[1], v[2], 0);
    end(device(c));
}

// ---- CcTexLayer (0x48), CcTexLayerReference (8) ------------------------------------

// 0x10018010
CcTexLayer::CcTexLayer(CcObjPolygon* p) {
    owner = p;
    next = p->layers;
    if (next) next->prev = this;
    p->layers = this;
    prev = nullptr;
    material = nullptr;
    refs = 0;
}
// 0x1001e220
CcTexLayer::~CcTexLayer() {}
// 0x100053d0
CcTexLayer& CcTexLayer::operator=(const CcTexLayer& b) {
    copy_words(this, &b, 0, sizeof *this);
    return *this;
}
// 0x10018040
void CcTexLayer::AttemptDelete() {
    if (owner) {
        if (next) next->prev = prev;
        if (!prev) owner->layers = next;
        else prev->next = next;
        owner = nullptr;
    }
    if (refs < 1) delete this;
}
// 0x10018080
void CcTexLayer::Release() {
    if (--refs < 1) AttemptDelete();
}
// 0x100180d0
void CcTexLayer::AddReference() { ++refs; }

// 0x10001620
CcTexLayerReference::CcTexLayerReference() : next(nullptr), layer(nullptr) {}
// 0x100054a0: the rest of the list, last first.
CcTexLayerReference::~CcTexLayerReference() {
    if (CcTexLayerReference* const n = next) {
        n->~CcTexLayerReference();
        ::operator delete(n);
    }
}
// 0x100024c0
CcTexLayerReference& CcTexLayerReference::operator=(const CcTexLayerReference& b) {
    copy_words(this, &b, 0, sizeof *this);
    return *this;
}
