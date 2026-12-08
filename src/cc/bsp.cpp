// Cc.dll's BSP classes (bsp.h), following the original code
// (docs/port/cc-replacement.md, "Step 4.4.1"). Addresses below are the original
// Cc.dll's. Floats are moved as dwords; arithmetic in 80-bit long double with
// the original's grouping and roundings (ccmath_impl.h).
#include "bsp.h"

#include "ccmath_impl.h"
#include "probe.h"
#include "runtime.h"

namespace {
using X = pux::cc::Real;
using Fp = pux::cc::Fpu<X>;
using pux::cc::F;
namespace nf = pux::cc::nf;  // PUE1's NaN compares (release.h)

inline void mov32(void* d, const void* s) {
    *static_cast<volatile unsigned*>(d) = *static_cast<const volatile unsigned*>(s);
}
inline void movn(void* d, const void* s, int n) {  // n dwords
    for (int i = 0; i < n; ++i) mov32(static_cast<unsigned*>(d) + i, static_cast<const unsigned*>(s) + i);
}
// A store the compiler must keep even when the object is freed right after
// (the destructors end with them).
template <class T>
inline void keep_store(Ptr32<T>& field, T* v) {
    store_volatile(field, v);
}

// 0x100200e0: a x b, each component rounded.
void cross(const float* a, const float* b, float* r) {
    const float x = F(X(a[1]) * b[2] - X(b[1]) * a[2]);
    const float y = F(X(b[0]) * a[2] - X(a[0]) * b[2]);
    const float z = F(X(b[1]) * a[0] - X(a[1]) * b[0]);
    r[0] = x, r[1] = y, r[2] = z;
}

// The node polygon CreateBspTree makes for a splitter or a coplanar polygon
// (inlined): the area normal e1 x (e1 + e2) with the sums rounded.
void add_node_poly(CcBspNode* node, const CcBspPoly* p) {
    CcBspNodePoly* np = new CcBspNodePoly;
    movn(&np->v0, &p->v0, 3);
    movn(&np->e1, &p->e1, 3);
    movn(&np->e2, &p->e2, 3);
    const float s[3] = {F(X(p->e1.x) + p->e2.x), F(X(p->e1.y) + p->e2.y), F(X(p->e1.z) + p->e2.z)};
    float a[3];
    cross(&p->e1.x, s, a);
    movn(&np->area, a, 3);
    np->objpoly = p->objpoly;
    np->polygon = p->polygon;
    movn(&np->normal, &p->normal, 3);
    np->next = node->polys;
    node->polys = np;
}

// The plane distance of Split (0x1001f6f0): (dz nz + dy ny) + dx nx.
X split_dist(const float* v, const CcCoord3d& n, const CcCoord3d& p) {
    const X dx = X(v[0]) - p.x, dy = X(v[1]) - p.y, dz = X(v[2]) - p.z;
    return (dz * n.z + dy * n.y) + dx * n.x;
}

// A new polygon with p's source triangle and plane, and room for k vertices.
CcBspPoly* piece_fields(CcBspPoly* q, const CcBspPoly* p) {
    q->objpoly = p->objpoly;
    q->polygon = p->polygon;
    movn(&q->normal, &p->normal, 3);
    movn(&q->v0, &p->v0, 3);
    movn(&q->e1, &p->e1, 3);
    movn(&q->e2, &p->e2, 3);
    return q;
}

// Half the area of a fan from vertex 0 (Split's test for degenerate pieces).
X fan_area(const CcBspPoly* p) {
    X sum = 0.0f;
    const float* v = &p->verts[0].x;
    const float v0[3] = {v[0], v[1], v[2]};
    for (int k = 1; k + 1 < p->n; ++k) {
        const float* a = &p->verts[k].x;
        const float* b = &p->verts[k + 1].x;
        const X ax = X(a[0]) - v0[0], ay = X(a[1]) - v0[1], az = X(a[2]) - v0[2];
        const float bx = F(X(b[0]) - v0[0]), by = F(X(b[1]) - v0[1]);
        const X bz = X(b[2]) - v0[2];
        const float cx = F(bz * ay - X(by) * az);
        const float cy = F(X(bx) * az - bz * ax);
        const X cz = ax * by - X(bx) * ay;
        sum = sum + Fp::sqrt((cz * cz + X(cy) * cy) + X(cx) * cx) * 0.5f;
    }
    return sum;
}

}  // namespace

// ---- CcBspNodePoly (0x4c) -------------------------------------------------------

CcBspNodePoly::CcBspNodePoly() : next(nullptr), objpoly(nullptr), polygon(nullptr) {  // 0x1001eb80
    CC_PROBE(BspNodePolyCtor);
}
CcBspNodePoly::CcBspNodePoly(const CcBspNodePoly& b) {  // 0x10009b50
    CC_PROBE(BspNodePolyCopyCtor);
    movn(&next, &b.next, 18);
}
CcBspNodePoly::~CcBspNodePoly() { CC_PROBE(BspNodePolyDtor); }  // 0x1001eba0
CcBspNodePoly& CcBspNodePoly::operator=(const CcBspNodePoly& b) {  // 0x10009bf0
    CC_PROBE(BspNodePolyAssign);
    movn(&next, &b.next, 18);
    return *this;
}

// ---- CcBspNode (0x28) -------------------------------------------------------------

CcBspNode::CcBspNode() : neg(nullptr), pos(nullptr), polys(nullptr) {  // 0x1001eb10
    CC_PROBE(BspNodeCtor);
}
CcBspNode::CcBspNode(const CcBspNode& b) {  // 0x10009a30
    CC_PROBE(BspNodeCopyCtor);
    movn(&neg, &b.neg, 9);
}
// 0x1001eb30: both subtrees, then the node polygons.
CcBspNode::~CcBspNode() {
    CC_PROBE(BspNodeDtor);
    if (neg) delete neg;
    if (pos) delete pos;
    while (CcBspNodePoly* p = polys) {
        CcBspNodePoly* n = p->next;
        delete p;
        keep_store(polys, n);
    }
}
CcBspNode& CcBspNode::operator=(const CcBspNode& b) {  // 0x10009a90
    CC_PROBE(BspNodeAssign);
    movn(&neg, &b.neg, 9);
    return *this;
}

// ---- CcBspTree (0xc) ---------------------------------------------------------------

CcBspTree::CcBspTree(CcBspTree* n) : next(n), root(nullptr) { CC_PROBE(BspTreeCtor); }  // 0x1001eac0
CcBspTree::CcBspTree(const CcBspTree& b) {  // 0x100099a0
    CC_PROBE(BspTreeCopyCtor);
    movn(&next, &b.next, 2);
}
CcBspTree::~CcBspTree() {  // 0x1001eae0: the rest of the chain, then the tree
    CC_PROBE(BspTreeDtor);
    if (next) delete next;
    if (root) delete root;
}
CcBspTree& CcBspTree::operator=(const CcBspTree& b) {  // 0x100047d0
    CC_PROBE(BspTreeAssign);
    movn(&next, &b.next, 2);
    return *this;
}

// ---- CcBspPoly (0x48) ---------------------------------------------------------------

CcBspPoly::CcBspPoly() : next(nullptr), n(0), verts(nullptr) { CC_PROBE(BspPolyCtor); }  // 0x1001ef40
// 0x1001ec00 / 0x1001eda0: e1 = b - a, e2 = c - b, normal = e1 x e2
// normalised (unless its length squared is exactly 1), three vertices.
static void init_poly(CcBspPoly* p, const CcCoord3d& a, const CcCoord3d& b, const CcCoord3d& c) {
    movn(&p->v0, &a, 3);
    const float e1[3] = {F(X(b.x) - a.x), F(X(b.y) - a.y), F(X(b.z) - a.z)};
    movn(&p->e1, e1, 3);
    const float e2[3] = {F(X(c.x) - b.x), F(X(c.y) - b.y), F(X(c.z) - b.z)};
    movn(&p->e2, e2, 3);
    const float nr[3] = {F(X(e1[1]) * e2[2] - X(e2[1]) * e1[2]), F(X(e1[2]) * e2[0] - X(e1[0]) * e2[2]),
                         F(X(e2[1]) * e1[0] - X(e1[1]) * e2[0])};
    movn(&p->normal, nr, 3);
    float* nm = &p->normal.x;
    const X len2 = (X(nm[0]) * nm[0] + X(nm[1]) * nm[1]) + X(nm[2]) * nm[2];
    if (nf::ne(len2, X(1.0f))) {  // PUE1 0x1001f1b0 / 0x1001f350: a NaN left as it is
        const X inv = X(1.0f) / Fp::sqrt(len2);
        nm[0] = F(inv * nm[0]);
        nm[1] = F(inv * nm[1]);
        nm[2] = F(inv * nm[2]);
    }
    p->verts = static_cast<CcCoord3d*>(::operator new(0x24));
    movn(&p->verts[0], &a, 3);
    movn(&p->verts[1], &b, 3);
    movn(&p->verts[2], &c, 3);
    p->n = 3;
}
CcBspPoly::CcBspPoly(CcObjPolygon* p, CcCoord3d& a, CcCoord3d& b, CcCoord3d& c)
    : next(nullptr), objpoly(p), polygon(nullptr) {
    CC_PROBE(BspPolyCtorObj);
    init_poly(this, a, b, c);
}
CcBspPoly::CcBspPoly(CcPolygon* p, CcCoord3d& a, CcCoord3d& b, CcCoord3d& c)
    : next(nullptr), objpoly(nullptr), polygon(p) {
    CC_PROBE(BspPolyCtorPolygon);
    init_poly(this, a, b, c);
}
CcBspPoly::CcBspPoly(const CcBspPoly& b) {  // 0x10009d80
    CC_PROBE(BspPolyCopyCtor);
    movn(&next, &b.next, 17);
}
CcBspPoly::~CcBspPoly() {  // 0x1001ef60
    CC_PROBE(BspPolyDtor);
    ::operator delete(verts);
}
CcBspPoly& CcBspPoly::operator=(const CcBspPoly& b) {  // 0x10009e10
    CC_PROBE(BspPolyAssign);
    movn(&next, &b.next, 17);
    return *this;
}
void CcBspPoly::AddToList(CcBspPolyList* l) {  // 0x1001f5d0: at the head
    CC_PROBE(BspPolyAddToList);
    next = l->head;
    l->head = this;
    ++l->count;
}
// 0x1001f5f0: a node polygon at the head of the node's list; here the sums
// e1 + e2 of the area normal stay unrounded.
void CcBspPoly::AddToNode(CcBspNode* node) {
    CC_PROBE(BspPolyAddToNode);
    CcBspNodePoly* np = new CcBspNodePoly;
    movn(&np->v0, &v0, 3);
    movn(&np->e1, &e1, 3);
    movn(&np->e2, &e2, 3);
    const X sx = X(e2.x) + e1.x, sy = X(e1.y) + e2.y, sz = X(e1.z) + e2.z;
    const float a[3] = {F(sz * e1.y - sy * e1.z), F(sx * e1.z - sz * e1.x), F(sy * e1.x - sx * e1.y)};
    movn(&np->area, a, 3);
    np->objpoly = objpoly;
    np->polygon = polygon;
    movn(&np->normal, &normal, 3);
    np->next = node->polys;
    node->polys = np;
}
// 0x10020040: (dx nx + dz nz) + dy ny per vertex.
int CcBspPoly::GetSplitSide(CcCoord3d& nr, CcCoord3d& pt) {
    CC_PROBE(BspPolyGetSplitSide);
    if (n <= 0) return 2;
    bool nopos = true, noneg = true;
    for (int i = 0; i < n; ++i) {
        const float* v = &verts[i].x;
        const X dx = X(v[0]) - pt.x, dy = X(v[1]) - pt.y, dz = X(v[2]) - pt.z;
        const X d = (dx * nr.x + dz * nr.z) + dy * nr.y;
        if (d >= 1e-6) nopos = false;
        if (nf::le(d, -1e-6)) noneg = false;  // PUE1 0x10020630: a NaN is on both sides
    }
    if (nopos) return noneg ? 2 : -1;
    return noneg ? 1 : 0;
}
// 0x1001f6f0. Vertices at or above the plane (distance >= 0, NaN counts as
// below) go to pos, the others to neg; each edge crossing the plane adds the
// crossing point to both, computed twice with different roundings (pos with
// the unrounded parameter, neg with it rounded). A piece whose fan area is
// under 0.0001 is deleted. False when every vertex is within 1e-6 of the plane.
bool CcBspPoly::Split(CcCoord3d& nr, CcCoord3d& pt, CcBspPoly*& negp, CcBspPoly*& posp) {
    CC_PROBE(BspPolySplit);
    negp = nullptr;
    posp = nullptr;
    const int cnt = n;
    bool coplanar = true, allpos = true, allneg = true;
    int nneg = 0, npos = 0;
    for (int i = 0; i < cnt;) {
        const float* v = &verts[i].x;
        ++i;
        const X d = split_dist(v, nr, pt);
        const float d2 = F(split_dist(&verts[i % cnt].x, nr, pt));
        if (d >= 1e-6 || nf::le(d, -1e-6)) coplanar = false;  // PUE1 0x1001fcb0: a NaN is off the plane
        if (!(d >= 0.0f)) allpos = false, ++nneg;
        else allneg = false, ++npos;
        if ((d >= 0.0f) != (X(d2) >= 0.0f)) ++nneg, ++npos;
    }
    if (coplanar) return false;
    if (allpos || allneg) {  // a copy, on its side
        CcBspPoly* q = new CcBspPoly;
        (allpos ? posp : negp) = q;
        q->n = n;
        q->verts = static_cast<CcCoord3d*>(::operator new((unsigned)n * 12));
        piece_fields(q, this);
        for (int k = 0; k < n; ++k) movn(&q->verts[k], &verts[k], 3);
        return true;
    }
    CcBspPoly* qn = new CcBspPoly;
    negp = qn;
    piece_fields(qn, this);
    qn->n = nneg;
    qn->verts = static_cast<CcCoord3d*>(::operator new((unsigned)nneg * 12));
    CcBspPoly* qp = new CcBspPoly;
    posp = qp;
    piece_fields(qp, this);
    qp->n = npos;
    qp->verts = static_cast<CcCoord3d*>(::operator new((unsigned)npos * 12));
    int in = 0, ip = 0;
    for (int i = 0; i < n;) {
        float A[3], B[3];
        movn(A, &verts[i], 3);
        ++i;
        const X d = split_dist(A, nr, pt);
        const float dF = F(d);
        movn(B, &verts[i % n], 3);
        float d2F;
        if (pux::cc::pue1()) {  // PUE1 0x10020204: (dy ny + dx nx) + dz nz
            const X bx = X(B[0]) - pt.x, by = X(B[1]) - pt.y, bz = X(B[2]) - pt.z;
            d2F = F((by * nr.y + bx * nr.x) + bz * nr.z);
        } else {
            d2F = F(split_dist(B, nr, pt));
        }
        if (d >= 0.0f) movn(&qp->verts[ip++], A, 3);
        else movn(&qn->verts[in++], A, 3);
        if ((d >= 0.0f) == (X(d2F) >= 0.0f)) continue;
        if (pux::cc::pue1()) {
            // PUE1 0x100202e5: one point for both pieces, from t rounded; x from the
            // unrounded edge, y and z from the rounded edges' products
            const X ex = X(B[0]) - A[0];
            const float eyF = F(X(B[1]) - A[1]), ezF = F(X(B[2]) - A[2]);
            const float tF = F(Fp::neg(X(dF)) / (X(d2F) - dF));
            const float py = F(X(eyF) * tF), pz = F(X(ezF) * tF);
            const float P[3] = {F(ex * tF + A[0]), F(X(A[1]) + py), F(X(A[2]) + pz)};
            movn(&qp->verts[ip++], P, 3);
            movn(&qn->verts[in++], P, 3);
            continue;
        }
        const X ex = X(B[0]) - A[0], ey = X(B[1]) - A[1], ez = X(B[2]) - A[2];
        const float exF = F(ex), ezF = F(ez);
        const X t = Fp::neg(X(dF)) / (X(d2F) - dF);
        const float tF = F(t);
        const float px = F(X(exF) * t), py = F(ey * t);
        const X pz = ez * t;
        const float P[3] = {F(X(px) + A[0]), F(X(A[1]) + py), F(X(A[2]) + pz)};
        movn(&qp->verts[ip++], P, 3);
        const float nx = F(X(exF) * tF), ny = F(ey * tF);
        const X nz = X(tF) * ezF;
        const float N[3] = {F(X(nx) + A[0]), F(X(A[1]) + ny), F(X(A[2]) + nz)};
        movn(&qn->verts[in++], N, 3);
    }
    if (nf::lt(fan_area(qn), 0.0001)) {  // PUE1: a NaN area is deleted too
        delete qn;
        negp = nullptr;
    }
    if (nf::lt(fan_area(qp), 0.0001)) {
        delete qp;
        posp = nullptr;
    }
    return true;
}

// ---- CcBspPolyList (0xc) -------------------------------------------------------------

CcBspPolyList::CcBspPolyList() : count(0), head(nullptr) { CC_PROBE(BspPolyListCtor); }  // 0x1001ebb0
CcBspPolyList::CcBspPolyList(const CcBspPolyList& b) {  // 0x10009cf0
    CC_PROBE(BspPolyListCopyCtor);
    movn(&count, &b.count, 2);
}
// 0x1001ebd0: deletes the polygons (count is left as it was).
CcBspPolyList::~CcBspPolyList() {
    CC_PROBE(BspPolyListDtor);
    while (CcBspPoly* p = head) {
        CcBspPoly* n = p->next;
        delete p;
        keep_store(head, n);
    }
}
CcBspPolyList& CcBspPolyList::operator=(const CcBspPolyList& b) {  // 0x100047d0
    CC_PROBE(BspPolyListAssign);
    movn(&count, &b.count, 2);
    return *this;
}

// 0x1001ef80. The splitter is the polygon with the best
// (2 - |back - front| / n) (2 - (back + front) / n) over the n others (a
// polygon on both sides counts on both); polygons in its plane become node
// polygons, the others are split into the negative and positive lists, built
// recursively. With no splitter (one polygon), a node of the first polygon
// only. The callback, if any, is told for every candidate.
CcBspNode* CcBspPolyList::CreateBspTree(CcCallback* cb) {
    CC_PROBE(BspPolyListCreateBspTree);
    CcBspPoly* best = nullptr;
    float best_score = -1.0f;
    for (CcBspPoly* c = head; c; c = c->next) {
        if (cb) cb->Callbackf(0.0f, const_cast<char*>("Creating BSP: Finding best split"));
        int others = 0, front = 0, back = 0;
        const float* nr = &c->normal.x;
        for (CcBspPoly* p = head; p; p = p->next) {
            if (p == c) continue;
            ++others;
            if (p->n <= 0) continue;
            bool nopos = true, noneg = true;
            for (int k = 0; k < p->n; ++k) {
                const float* v = &p->verts[k].x;
                const float a[3] = {F(X(v[0]) - c->v0.x), F(X(v[1]) - c->v0.y), F(X(v[2]) - c->v0.z)};
                const X d = (X(nr[2]) * a[2] + X(nr[1]) * a[1]) + X(nr[0]) * a[0];  // 0x10005230
                if (d >= 1e-6) nopos = false;
                if (nf::le(d, -1e-6)) noneg = false;  // PUE1 0x1001f530
            }
            if (nopos) {
                if (!noneg) ++back;
            } else if (noneg) {
                ++front;
            } else {
                ++back, ++front;
            }
        }
        const int diff = back - front;
        const X nn = X(others);
        const X score = (X(2.0f) - X(diff < 0 ? -diff : diff) / nn) * (X(2.0f) - X(back + front) / nn);
        if (score > best_score) {
            best_score = F(score);
            best = c;
        }
    }
    if (best) {
        CcBspPolyList* nl = new CcBspPolyList;
        CcBspPolyList* pl = new CcBspPolyList;
        CcBspNode* node = new CcBspNode;
        movn(&node->normal, &best->normal, 3);
        movn(&node->point, &best->v0, 3);
        add_node_poly(node, best);
        for (CcBspPoly* p = head; p; p = p->next) {
            if (p == best) continue;
            CcBspPoly *a, *b;
            if (p->Split(best->normal, best->v0, a, b)) {
                if (a) a->next = nl->head, nl->head = a, ++nl->count;
                if (b) b->next = pl->head, pl->head = b, ++pl->count;
            } else {
                add_node_poly(node, p);
            }
        }
        if (nl->count) node->neg = nl->CreateBspTree(nullptr);
        if (pl->count) node->pos = pl->CreateBspTree(nullptr);
        delete nl;
        delete pl;
        return node;
    }
    if (!head) return nullptr;
    CcBspNode* node = new CcBspNode;
    movn(&node->normal, &head->normal, 3);
    movn(&node->point, &head->v0, 3);
    add_node_poly(node, head);
    return node;
}
