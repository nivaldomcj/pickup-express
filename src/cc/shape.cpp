// Cc.dll's clipping shapes (clip.h): CcClippingShape, CcCSVertex, CcCSEdge,
// CcCSPoint and CcShapeBuilder, following the original's code (addresses
// below; docs/port/cc-replacement.md, "Step 4.5.2").
#include "ccmath_impl.h"
#include "clip_impl.h"
#include "pool.h"
#include "probe.h"
#include "runtime.h"

inline void* operator new(decltype(sizeof 0), void* p) noexcept { return p; }

namespace {
using X = pux::cc::Real;
using pux::cc::F;
using Fpu = pux::cc::Fpu<X>;
namespace cam = pux::cc::cam;
namespace nf = pux::cc::nf;
using pux::cc::pue1;
inline void put(float& d, const float& s) { __builtin_memcpy(&d, &s, 4); }
// Dword copies, as the original's (floats moved as integers).
inline void copy_words(void* dst, const void* src, unsigned from, unsigned to) {
    for (unsigned k = from; k < to; k += 4)
        *reinterpret_cast<volatile unsigned*>(static_cast<char*>(dst) + k) =
            *reinterpret_cast<const volatile unsigned*>(static_cast<const char*>(src) + k);
}

// The original's pools: plain arrays in its .bss in this order (edges
// 0x101680d8, points 0x101690d8, corners 0x1016e0d8, shapes 0x1016f0d8,
// counters 0x1016f958), so that an overflow (there is no bounds check) runs
// into the same neighbour. The original constructs the edge, corner and point
// slots at load (next 0) and destroys them at exit (each deletes the rest of
// its list); ours do neither: nothing reads a slot before its operator new and
// constructor, and nothing runs after the exit.
using pux::cc::pool::Counter;
struct Pools {
    alignas(4) unsigned char edges[256][0x10];
    unsigned char points[512][0x28];
    unsigned char verts[256][0x10];
    unsigned char shapes[32][0x44 + pux::cc::kVptrExtra];  // CcClippingShape has a vtable
    Counter shape, edge, vert, point;
};
Pools g_pools;
// The next slots (the original's .data 0x1005923c..0x10059248, same order).
struct Next {
    Ptr32<unsigned char> shape;
    Ptr32<unsigned char> edge;
    Ptr32<unsigned char> vert;
    Ptr32<unsigned char> point;
};
Next g_next = {g_pools.shapes[0], g_pools.edges[0], g_pools.verts[0], g_pools.points[0]};

using pux::cc::pool::take;
using pux::cc::pool::give;

// Squared distance of a corner to p, the two ways the original computes it:
// the differences kept unrounded (GetVertex, AddTri's first corner) or
// rounded to floats and dotted by the helper at 0x10005230.
inline X dist2_exact(const CcCSVertex* v, const CcCoord3d& p) {
    const X dx = X(v->x) - p.x, dy = X(v->y) - p.y, dz = X(v->z) - p.z;
    return (dz * dz + dy * dy) + dx * dx;
}
inline X dist2_rounded(const float* q, const float* p) {
    const float dx = F(X(q[0]) - p[0]), dy = F(X(q[1]) - p[1]), dz = F(X(q[2]) - p[2]);
    return (X(dz) * dz + X(dy) * dy) + X(dx) * dx;
}
// Normalises (x, y, z) unless its squared length (l, as the caller sums it)
// is exactly 1: r = 1 / sqrt(l) stays unrounded for the three products.
inline void normalise(float& x, float& y, float& z, X l) {
    if (nf::eq(l, X(1.0f))) return;  // PUE1 (0x10048460): a NaN is left as it is
    const X r = X(1.0f) / Fpu::sqrt(l);
    x = F(r * x);
    y = F(r * y);
    z = F(r * z);
}
}  // namespace

// ---- the pooled parts ------------------------------------------------------------

// 0x100483d0 (all three)
CcCSVertex::CcCSVertex() : next(nullptr) {}
CcCSEdge::CcCSEdge() : next(nullptr) {}
CcCSPoint::CcCSPoint() : next(nullptr) {}
// 0x10048590
CcCSVertex::CcCSVertex(CcClippingShape* s) {
    ++s->nverts;
    next = s->verts;
    s->verts = this;
}
// 0x100483b0
CcCSEdge::CcCSEdge(CcClippingShape* s) {
    next = s->edges;
    s->edges = this;
    a = nullptr;
    b = nullptr;
    count = 0;
}
// 0x10048760
CcCSPoint::CcCSPoint(CcClippingShape* s) {
    next = s->points;
    s->points = this;
}
// 0x100485b0, 0x100483e0, 0x10048780: the rest of the list, deepest first.
// The stores are volatile: the compiler could drop them before the delete.
CcCSVertex::~CcCSVertex() {
    CcCSVertex* volatile self = this;
    if (next) delete next;
    self->next = nullptr;
}
CcCSEdge::~CcCSEdge() {
    CcCSEdge* volatile self = this;
    if (next) delete next;
    self->next = nullptr;
}
CcCSPoint::~CcCSPoint() {
    CcCSPoint* volatile self = this;
    if (next) delete next;
    self->next = nullptr;
}
// 0x100053f0 (both), 0x100052f0: every dword
CcCSVertex& CcCSVertex::operator=(const CcCSVertex& o) {
    copy_words(this, &o, 0, sizeof *this);
    return *this;
}
CcCSEdge& CcCSEdge::operator=(const CcCSEdge& o) {
    copy_words(this, &o, 0, sizeof *this);
    return *this;
}
CcCSPoint& CcCSPoint::operator=(const CcCSPoint& o) {
    copy_words(this, &o, 0, sizeof *this);
    return *this;
}
// 0x10048500, 0x10048540
void* CcCSVertex::operator new(decltype(sizeof 0)) { return take(g_next.vert, 0x10, g_pools.vert); }
void CcCSVertex::operator delete(void* p) { give(p, g_next.vert, g_pools.verts[0], 0x10, g_pools.vert); }
// 0x10048320, 0x10048360
void* CcCSEdge::operator new(decltype(sizeof 0)) { return take(g_next.edge, 0x10, g_pools.edge); }
void CcCSEdge::operator delete(void* p) { give(p, g_next.edge, g_pools.edges[0], 0x10, g_pools.edge); }
// 0x100486d0, 0x10048710
void* CcCSPoint::operator new(decltype(sizeof 0)) { return take(g_next.point, 0x28, g_pools.point); }
void CcCSPoint::operator delete(void* p) { give(p, g_next.point, g_pools.points[0], 0x28, g_pools.point); }

// ---- the shape ---------------------------------------------------------------------

// 0x100474a0
CcClippingShape::CcClippingShape(CcCamera* c)
    : camera(c), verts(nullptr), edges(nullptr), points(nullptr), nverts(0), no_plane(0) {}
// 0x100474d0
CcClippingShape::CcClippingShape() : verts(nullptr), edges(nullptr), points(nullptr) {}
// 0x10004940: dwords +0x04..+0x3c and the byte at +0x40 (not the padding)
CcClippingShape::CcClippingShape(const CcClippingShape& o) : CcScreenClip(o) {
    copy_words(this, &o, 0xc + pux::cc::kVptrExtra, 0x40 + pux::cc::kVptrExtra);
    no_plane = o.no_plane;
}
// 0x10005270
CcClippingShape& CcClippingShape::operator=(const CcClippingShape& o) {
    copy_words(this, &o, 4 + pux::cc::kVptrExtra, 0x40 + pux::cc::kVptrExtra);
    no_plane = o.no_plane;
    return *this;
}
// 0x100474f0
CcClippingShape::~CcClippingShape() {
    CcClippingShape* volatile self = this;
    if (points) delete points;
    self->points = nullptr;
    if (verts) delete verts;
    self->verts = nullptr;
    if (edges) delete edges;
    self->edges = nullptr;
}
// 0x10047410, 0x10047450
void* CcClippingShape::operator new(decltype(sizeof 0)) { return take(g_next.shape, 0x44 + pux::cc::kVptrExtra, g_pools.shape); }
void CcClippingShape::operator delete(void* p) { give(p, g_next.shape, g_pools.shapes[0], 0x44 + pux::cc::kVptrExtra, g_pools.shape); }

namespace {
// A corner at p (the pool slot is assumed, as in the original).
CcCSVertex* new_vertex(CcClippingShape* s, const float* p) {
    void* const m = CcCSVertex::operator new(sizeof(CcCSVertex));
    CcCSVertex* const v = m ? ::new (m) CcCSVertex(s) : nullptr;
    put(v->x, p[0]), put(v->y, p[1]), put(v->z, p[2]);
    return v;
}
// An outline point at v's position.
void add_point(CcClippingShape* s, const CcCSVertex* v) {
    void* const m = CcCSPoint::operator new(sizeof(CcCSPoint));
    CcCSPoint* const p = m ? ::new (m) CcCSPoint(s) : nullptr;
    put(p->x, v->x), put(p->y, v->y), put(p->z, v->z);
}
// The points freed (Finish when the outline does not close or is too small).
void drop_points(CcClippingShape* s) {
    CcClippingShape* volatile self = s;
    if (s->points) delete s->points;
    self->points = nullptr;
}
}  // namespace

// 0x100480b0
CcCSVertex* CcClippingShape::GetVertex(CcCoord3d& p) {
    CcCSVertex* best = nullptr;
    float d = __builtin_bit_cast(float, 0x3727c5acu);  // 1e-5
    for (CcCSVertex* v = verts; v; v = v->next) {
        const X q = dist2_exact(v, p);
        if (nf::lt(q, d)) d = F(q), best = v;  // PUE1 0x10048af0: NaN flip
    }
    if (best) return best;
    return new_vertex(this, &p.x);
}
// 0x10048180
CcCSEdge* CcClippingShape::GetEdge(CcCSVertex* a, CcCSVertex* b) {
    for (CcCSEdge* e = edges; e; e = e->next) {
        if (e->a == a && e->b == b) return e;
        if (e->a == b && e->b == a) return e;
    }
    CcCSEdge* const e = static_cast<CcCSEdge*>(CcCSEdge::operator new(sizeof(CcCSEdge)));
    if (e) e->next = edges, edges = e, e->a = nullptr, e->b = nullptr, e->count = 0;
    e->b = b;
    e->a = a;
    return e;
}
// 0x10048220
CcCSVertex* CcClippingShape::GetFirstVertex() {
    for (CcCSEdge* e = edges; e; e = e->next)
        if (e->count < 2) return e->b;
    return nullptr;
}
// 0x10048240
CcCSVertex* CcClippingShape::GetNextVertex(CcCSVertex* v) {
    for (CcCSEdge* e = edges; e; e = e->next)
        if (e->count < 2 && e->b == v) return e->a;
    return nullptr;
}
// 0x100477b0: the first corner is looked up as GetVertex does, the other two
// with rounded differences; the first edge is found inline, the others with
// GetEdge.
void CcClippingShape::AddTri(CcCoord3d& p1, CcCoord3d& p2, CcCoord3d& p3) {
    CcCSVertex* a = nullptr;
    float d = __builtin_bit_cast(float, 0x3727c5acu);
    for (CcCSVertex* v = verts; v; v = v->next) {
        const X q = dist2_exact(v, p1);
        if (nf::lt(q, d)) d = F(q), a = v;  // PUE1 0x100481f0: NaN flips
    }
    if (!a) a = new_vertex(this, &p1.x);
    CcCSVertex* b = nullptr;
    d = __builtin_bit_cast(float, 0x3727c5acu);
    for (CcCSVertex* v = verts; v; v = v->next) {
        const X q = dist2_rounded(&v->x, &p2.x);
        if (nf::lt(q, d)) d = F(q), b = v;
    }
    if (!b) b = new_vertex(this, &p2.x);
    CcCSVertex* c = nullptr;
    d = __builtin_bit_cast(float, 0x3727c5acu);
    for (CcCSVertex* v = verts; v; v = v->next) {
        const X q = dist2_rounded(&v->x, &p3.x);
        if (nf::lt(q, d)) d = F(q), c = v;
    }
    if (!c) c = new_vertex(this, &p3.x);
    if (a == b || b == c || c == a) return;
    CcCSEdge* e = edges;
    for (; e; e = e->next)
        if ((e->a == a && e->b == b) || (e->a == b && e->b == a)) break;
    if (!e) {
        void* const m = CcCSEdge::operator new(sizeof(CcCSEdge));
        e = m ? ::new (m) CcCSEdge(this) : nullptr;
        e->a = a;
        e->b = b;
    }
    ++e->count;
    ++GetEdge(b, c)->count;
    ++GetEdge(c, a)->count;
}
// 0x10047a30
void CcClippingShape::Finish(CcCoord3d& n, CcCoord3d& p) {
    CC_PROBE(CcClippingShapeFinish);
    put(na, n.x), put(nb, n.y), put(nc, n.z);
    normalise(na, nb, nc, (X(nb) * nb + X(nc) * nc) + X(na) * na);
    nd = F((X(nc) * p.z + X(nb) * p.y) + X(na) * p.x);
    if (!edges) return;
    // the outline: from the first edge used once, follow the edges used once
    // (b to a) back to the start, at most nverts + 1 steps
    CcCSEdge* e = edges;
    while (e->count > 1)
        if (!(e = e->next)) return;
    CcCSVertex* const start = e->b;
    if (!start) return;
    add_point(this, start);
    CcCSVertex* cur = start;
    for (int i = 0;; ++i) {
        if (i > nverts) return drop_points(this);
        CcCSEdge* f = edges;
        while (f && !(f->count <= 1 && f->b == cur)) f = f->next;
        if (!f || !f->a) return drop_points(this);
        cur = f->a;
        add_point(this, cur);
        if (cur == start) break;
    }
    {
        CcClippingShape* volatile self = this;
        if (verts) delete verts;
        self->verts = nullptr;
        if (edges) delete edges;
        self->edges = nullptr;
    }
    // each point's edge to the next: the 2D line and the camera-space plane
    // through the eye
    CcCamera* const c = camera;
    for (CcCSPoint* q = points; q->next; q = q->next) {
        const CcCSPoint* const r = q->next;
        const float dx = F(X(r->x) - q->x);
        const X dyx = X(r->y) - q->y;
        const float dy = F(dyx);
        const X len = Fpu::sqrt(dyx * dy + X(dx) * dx);
        const X inv = X(1.0f) / len;
        const X la = X(dy) * inv;
        q->a = F(la);
        const X lb = Fpu::neg(inv * dx);
        q->b = F(lb);
        q->c = pue1() ? F(X(q->a) * q->x + lb * q->y) : F(lb * q->y + la * q->x);  // PUE1: a rounded
        const X w = (X(q->y) - cam::f(c, cam::kCentreY)) * dx - (X(q->x) - cam::f(c, cam::kCentreX)) * dy;
        const float fx = F(X(dx) * cam::f(c, cam::kFocal));
        q->nx = F(X(dy) * cam::f(c, cam::kFocal));
        q->ny = fx;
        q->nz = F(w);
        normalise(q->nx, q->ny, q->nz, (X(q->nx) * q->nx + X(q->ny) * q->ny) + X(q->nz) * q->nz);
    }
    // the plane in (sx, sy, rhw): the largest cross product of the first edge
    // with the others from the first point
    CcCSPoint* const p0 = points;
    const CcCSPoint* const p1 = p0->next;
    if (!p1) return drop_points(this);
    const float x0 = p0->x, y0 = p0->y, z0 = p0->z;
    const float ex = F(X(p1->x) - x0), ey = F(X(p1->y) - y0), ez = F(X(p1->z) - z0);
    float best = 0.0f;
    for (const CcCSPoint* q = p1->next; q; q = q->next) {
        const X fx = X(q->x) - x0, fy = X(q->y) - y0, fz = X(q->z) - z0;
        const float cx = F(X(ey) * fz - fy * ez);
        const float cy = F(fx * ez - fz * ex);
        const X czx = fy * ex - fx * ey;
        const float cz = F(czx);
        const X m = (czx * cz + X(cy) * cy) + X(cx) * cx;
        if (m > best) {
            best = F(m);
            put(pa, cx), put(pb, cy), put(pc, cz);
        }
    }
    normalise(pa, pb, pc, (X(pa) * pa + X(pb) * pb) + X(pc) * pc);
    pd = F((X(pc) * p0->z + X(pb) * p0->y) + X(p0->x) * pa);
    // the outline's area (from the first point; the sum stays unrounded):
    // below 100 the points are dropped
    const CcCSPoint* prev = p0->next;
    const CcCSPoint* q = prev->next;
    if (!q) return drop_points(this);
    X area = X(0.0f);
    for (; q; prev = q, q = q->next) {
        const X ta = (X(x0) - prev->x) * (X(prev->y) + y0);
        const X tb = (X(x0) - q->x) * (X(q->y) + y0);
        const X tc = (X(q->y) + prev->y) * (X(q->x) - prev->x);
        const float term = F(((ta - tb) - tc) * 0.5);
        area = area + term;
    }
    if (!nf::lt(area, X(100.0f))) return;
    drop_points(this);
}
// 0x100487f0
bool CcClippingShape::IsObjectVisible(CcCoord3d& c, float radius) {
    if (!points) return false;
    for (const CcCSPoint* q = points; q->next; q = q->next)
        if ((X(q->nz) * c.z + X(q->ny) * c.y) + X(q->nx) * c.x > radius) return false;
    if (!no_plane && ((X(nc) * c.z + X(nb) * c.y) + X(na) * c.x) - nd < Fpu::neg(radius)) return false;
    return true;
}
// 0x10048870
bool CcClippingShape::IsPointVisible(CcCoord3d& c) {
    if (!points) return false;
    for (const CcCSPoint* q = points; q->next; q = q->next)
        if ((X(q->nz) * c.z + X(q->ny) * c.y) + X(q->nx) * c.x > 0.0f) return false;
    // PUE1 (0x100492a0): a NaN is behind
    if (!no_plane && nf::lt(((X(nc) * c.z + X(nb) * c.y) + X(na) * c.x) - nd, X(0.0f))) return false;
    return true;
}
// 0x100488f0
void CcClippingShape::CopyPlaneClippingTo(CcClippingShape* s) {
    s->no_plane = no_plane;
    copy_words(s, this, 0x1c + pux::cc::kVptrExtra, 0x3c + pux::cc::kVptrExtra);
}
// 0x10048940
void CcClippingShape::ProcessPoly(CcPolyVertex& v1, CcPolyVertex& v2, CcPolyVertex& v3, int stage) {
    CC_PROBE(CcClippingShapeProcessPoly);
    if (discard && discard->DiscardPoly(v1, v2, v3)) return;
    CcCSPoint* q = ptr_from_bits<CcCSPoint>(static_cast<unsigned>(stage));  // the next point as a 32-bit word (an arena offset natively)
    float d[3];
    bool a;
    CcCSPoint* after;
    if (!q && !(no_plane && points)) {
        // the plane: the first distance stays unrounded for its test
        const X s1 = ((X(v1.gt.rhw) * pc + X(v1.gt.sy) * pb) + X(v1.gt.sx) * pa) - pd;
        d[0] = F(s1);
        d[1] = F(((X(v2.gt.rhw) * pc + X(v2.gt.sy) * pb) + X(v2.gt.sx) * pa) - pd);
        d[2] = F(((X(v3.gt.rhw) * pc + X(v3.gt.sy) * pb) + X(v3.gt.sx) * pa) - pd);
        a = s1 > 0.0f;
        after = points;
    } else {
        if (!q) q = points;
        if (!q->next) {
            next->ProcessPoly(v1, v2, v3, 0);
            return;
        }
        const X s1 = (X(v1.gt.sy) * q->b + X(v1.gt.sx) * q->a) - q->c;
        d[0] = F(s1);
        d[1] = F((X(v2.gt.sy) * q->b + X(v2.gt.sx) * q->a) - q->c);
        d[2] = F((X(v3.gt.sy) * q->b + X(v3.gt.sx) * q->a) - q->c);
        a = s1 > 0.0f;
        after = q->next;
    }
    const bool b = d[1] > 0.0f, c = d[2] > 0.0f;
    const int n = static_cast<int>(ptr_bits(after));
    clip_split(
        v1, v2, v3, a, b, c,
        [&](CcPolyVertex& out, CcPolyVertex& in, CcPolyVertex& dst, int o, int i) {
            ClipLine(out, in, dst, F(X(d[o]) / (X(d[o]) - d[i])));
        },
        [&](CcPolyVertex& x, CcPolyVertex& y, CcPolyVertex& z) { ProcessPoly(x, y, z, n); });
}
// 0x10048d80
void CcClippingShape::ClipLine(CcPolyVertex& p1, CcPolyVertex& p2, CcPolyVertex& dst, float t) {
    dst.gt.sx = F((X(p2.gt.sx) - p1.gt.sx) * t + p1.gt.sx);
    dst.gt.sy = F((X(p2.gt.sy) - p1.gt.sy) * t + p1.gt.sy);
    dst.gt.z = F((X(p2.gt.z) - p1.gt.z) * t + p1.gt.z);
    dst.gt.rhw = F((X(p2.gt.rhw) - p1.gt.rhw) * t + p1.gt.rhw);
    dst.gt.ClipFrom(p1.gt, p2.gt, t);
}

// ---- the builder ---------------------------------------------------------------------

// 0x10048df0
CcShapeBuilder::CcShapeBuilder(CcCamera* c) {
    void* const m = CcClippingShape::operator new(sizeof(CcClippingShape));
    shape = m ? ::new (m) CcClippingShape(c) : nullptr;
}
// 0x10005310
CcShapeBuilder::CcShapeBuilder(const CcShapeBuilder& b) : CcPolyProcess(b), shape(b.shape) {}
CcShapeBuilder& CcShapeBuilder::operator=(const CcShapeBuilder& b) {
    next = b.next;
    discard = b.discard;
    shape = b.shape;
    return *this;
}
// 0x10048e70
CcShapeBuilder::~CcShapeBuilder() {
    if (shape) shape->CcClippingShape::~CcClippingShape(), CcClippingShape::operator delete(shape);
}
// 0x10048f80: the corners of v1, v3, v2 (screen x, y and rhw), welded with
// rounded differences; the edges v1-v3, v3-v2, v2-v1 (the reverse winding of
// AddTri).
void CcShapeBuilder::ProcessPoly(CcPolyVertex& v1, CcPolyVertex& v2, CcPolyVertex& v3, int) {
    CcClippingShape* const s = shape;
    float p[3][3];
    const CcPolyVertex* const v[3] = {&v1, &v2, &v3};
    for (int k = 0; k < 3; ++k) put(p[k][0], v[k]->gt.sx), put(p[k][1], v[k]->gt.sy), put(p[k][2], v[k]->gt.rhw);
    CcCSVertex* found[3];
    const int order[3] = {0, 2, 1};
    for (int k : order) {
        CcCSVertex* f = nullptr;
        float d = __builtin_bit_cast(float, 0x3727c5acu);
        for (CcCSVertex* w = s->verts; w; w = w->next) {
            const X q = dist2_rounded(&w->x, p[k]);
            if (nf::lt(q, d)) d = F(q), f = w;  // PUE1 0x100499f0: NaN flips
        }
        found[k] = f ? f : new_vertex(s, p[k]);
    }
    CcCSVertex* const a = found[0];
    CcCSVertex* const b = found[2];
    CcCSVertex* const c = found[1];
    if (a == b || b == c || c == a) return;
    CcCSEdge* e = s->edges;
    for (; e; e = e->next)
        if ((e->a == a && e->b == b) || (e->a == b && e->b == a)) break;
    if (!e) {
        void* const m = CcCSEdge::operator new(sizeof(CcCSEdge));
        e = m ? ::new (m) CcCSEdge(s) : nullptr;
        e->a = a;
        e->b = b;
    }
    ++e->count;
    ++s->GetEdge(b, c)->count;
    ++s->GetEdge(c, a)->count;
}
