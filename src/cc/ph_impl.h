// Cc.dll's collision classes, following the original x87 code operation by
// operation (docs/port/cc-replacement.md, "Step 3.3"; addresses are the original
// Cc.dll's). Same conventions as ccmath_impl.h: X is the type of the values
// the original keeps on the x87 stack, F() rounds where it stores a float.
//
// Env supplies the calls into classes we haven't ported (the original's):
//   int portal_type(CcObjPolygon*)      CcObjPolygon::GetPortalType
//   CcRoom* portal_room(CcObjPolygon*)  CcObjPolygon::GetPortalRoom
//   bool object_visible(CcObjPolygon*)  CcObjPolygon::GetObjectVisible
//   void world_relation(char* object)   CcSrtNode::GetWorldRelation
//   long double current_radius(char*)   CcObject::GetCurrentRadius (unrounded ST(0))
//   CollidedPolyList* new_poly_list()   PhCollidedPolyList's pool operator new + constructor
//   CollidedRoom* new_room(CcRoom*, Ptr32<CollidedRoom>* head)   same, pushed at *head
//   CollidedPoly* new_poly(CollidedPolyList*)              same, pushed on the list
//   void best_axis(int id, bool flip)   GetCollisionAndBestFree's winning axis (test coverage)
#pragma once

#include "ccmath_impl.h"
#include "ph.h"

namespace pux::cc {

// A float (or three) moved the way the original moves it: as integers, so
// that a signalling NaN pattern is not quietened by the x87.
inline void mov32(void* dst, const void* src) {
    *static_cast<volatile unsigned*>(dst) = *static_cast<const volatile unsigned*>(src);
}
inline void mov96(void* dst, const void* src) {
    for (int i = 0; i < 3; ++i) mov32(static_cast<unsigned*>(dst) + i, static_cast<const unsigned*>(src) + i);
}

template <class X, class Env>
struct Coll {
    using Fp = Fpu<X>;
    using M = Math<X>;

    static constexpr float kEps = 1e-6f;  // 0x1004a5fc, -0x1004a610, and the double at 0x1004a618
    static constexpr float kFltMax = 3.40282347e38f;

    static BspNode* node(CcBspNode* n) { return reinterpret_cast<BspNode*>(n); }
    static CcBspNode* cc(BspNode* n) { return reinterpret_cast<CcBspNode*>(n); }

    // 0x1002c760 (inlined CcCoord3d normalize): unchanged when the squared
    // length is exactly 1.
    static void normalize(CcCoord3d& v) {
        const X len2 = (X(v.x) * v.x + X(v.y) * v.y) + X(v.z) * v.z;
        if (len2 == X(1.0f)) return;
        const X inv = X(1.0f) / Fp::sqrt(len2);
        v.x = F(inv * v.x);
        v.y = F(inv * v.y);
        v.z = F(inv * v.z);
    }

    // 0x10035380 PhLine::TraceBspNode. [ta, tb]: the part of the segment this
    // node covers; tm, where the whole segment crosses the node plane. Near
    // child over [ta, min(tm, tb)], the node's polygons if the segment crosses
    // (or touches) the plane nearer than the best hit, then the far child over
    // [max(tm, ta), tb]. A polygon is hit one-sided (from its negative side)
    // and inside its triangle (three edge sign tests); the hit is recorded at
    // tm, with the node's normal, first polygon only.
    static bool trace(PhLine& L, BspNode* n, float ta, float tb) {
        if (!n) return false;
        bool hit = false;
        const CcCoord3d& P = n->point;
        const CcCoord3d& N = n->normal;
        const float sp[3] = {F(X(L.start.x) - P.x), F(X(L.start.y) - P.y), F(X(L.start.z) - P.z)};
        const float ep[3] = {F(X(L.end.x) - P.x), F(X(L.end.y) - P.y), F(X(L.end.z) - P.z)};
        const float d0 = F((X(sp[2]) * N.z + X(sp[1]) * N.y) + X(sp[0]) * N.x);
        const float d1 = F((X(ep[2]) * N.z + X(ep[1]) * N.y) + X(ep[0]) * N.x);
        const float tm = F(X(d0) / (X(d0) - d1));
        if (tm >= ta) hit = trace(L, d0 >= 0 ? n->pos : n->neg, ta, tm > tb ? tb : tm);
        // PUE1 0x10035910: a NaN counts as near the plane, before the best hit
        const bool crosses = (d0 >= 0) != (d1 >= 0) || nf::lt(d0 < 0 ? -d0 : d0, kEps) || nf::lt(d1 < 0 ? -d1 : d1, kEps);
        if (crosses && nf::lt(tm, L.t)) {
            const CcCoord3d& D = L.dir;
            for (BspNodePoly* p = n->polys; p; p = p->next) {
                const CcCoord3d& Q = p->normal;
                if (nf::lt((X(Q.y) * D.y + X(Q.z) * D.z) + X(Q.x) * D.x, X(0.0f))) continue;
                if (!(Fp::neg((X(sp[2]) * Q.z + X(sp[1]) * Q.y) + X(sp[0]) * Q.x) >= X(-kEps))) continue;
                if (!nf::le(Fp::neg((X(ep[2]) * Q.z + X(ep[1]) * Q.y) + X(ep[0]) * Q.x), X(kEps))) continue;
                const float A[3] = {F(X(p->v0.x) - L.start.x), F(X(p->v0.y) - L.start.y), F(X(p->v0.z) - L.start.z)};
                const CcCoord3d& e1 = p->e1;
                const CcCoord3d& e2 = p->e2;
                {  // edge e1
                    const X cx = X(e1.y) * D.z - X(e1.z) * D.y;
                    const X cy = X(e1.z) * D.x - X(e1.x) * D.z;
                    const X cz = X(e1.x) * D.y - X(e1.y) * D.x;
                    const X f = (X(A[2]) * cz + cy * A[1]) + cx * A[0];
                    const X g = (X(e2.z) * cz + X(e2.y) * cy) + X(e2.x) * cx;
                    if ((f > X(0.0f)) == (F(g + f) > 0)) continue;
                }
                const float e3[3] = {F(Fp::neg(X(e1.x)) - e2.x), F(Fp::neg(X(e1.y)) - e2.y),
                                     F(X(F(Fp::neg(X(e1.z)))) - e2.z)};
                {  // edge e2
                    const X cx = X(e2.y) * D.z - X(e2.z) * D.y;
                    const X cy = X(e2.z) * D.x - X(e2.x) * D.z;
                    const X cz = X(e2.x) * D.y - X(e2.y) * D.x;
                    const X f = (X(A[2]) * cz + cy * A[1]) + cx * A[0];
                    const X g = (cz * e3[2] + cy * e3[1]) + cx * e3[0];
                    if ((f > X(0.0f)) == (F(f - g) > 0)) continue;
                }
                {  // edge e3 = -(e1 + e2)
                    const X cx = X(e3[1]) * D.z - X(e3[2]) * D.y;
                    const X cy = X(e3[2]) * D.x - X(e3[0]) * D.z;
                    const X cz = X(e3[0]) * D.y - X(e3[1]) * D.x;
                    const X f = (X(A[2]) * cz + cy * A[1]) + cx * A[0];
                    const X g = (X(e1.z) * cz + X(e1.y) * cy) + cx * e1.x;
                    if ((f > X(0.0f)) == (F(g + f) > 0)) continue;
                }
                L.t = tm;
                L.normal = N;
                L.poly = p->poly;
                hit = true;
                if (const float* m = L.rot) {  // back to world space: R^T n
                    const CcCoord3d v = L.normal;
                    if (pue1()) {
                        // PUE1 0x10035da6: y and z grouped (y, x), z; the
                        // normalisation inlined, skipped when the length is 1 or NaN
                        const X y = (X(m[4]) * v.y + X(m[1]) * v.x) + X(m[7]) * v.z;
                        const X z = (X(m[5]) * v.y + X(m[2]) * v.x) + X(m[8]) * v.z;
                        const X x = (X(m[3]) * v.y + X(m[6]) * v.z) + X(m[0]) * v.x;
                        L.normal = {F(x), F(y), F(z)};
                        CcCoord3d& w = L.normal;
                        const X len2 = (X(w.x) * w.x + X(w.y) * w.y) + X(w.z) * w.z;
                        if (!p1::eq(len2, X(1.0f))) {
                            const X inv = X(1.0f) / Fp::sqrt(len2);
                            w.x = F(inv * w.x), w.y = F(inv * w.y), w.z = F(inv * w.z);
                        }
                        break;
                    }
                    const X y = (X(m[4]) * v.y + X(m[7]) * v.z) + X(m[1]) * v.x;
                    const X z = (X(m[5]) * v.y + X(m[8]) * v.z) + X(m[2]) * v.x;
                    const X x = (X(m[3]) * v.y + X(m[6]) * v.z) + X(m[0]) * v.x;
                    L.normal = {F(x), F(y), F(z)};
                    normalize(L.normal);
                }
                break;
            }
        }
        if (!nf::lt(tm, tb)) return hit;
        return trace(L, d1 >= 0 ? n->pos : n->neg, nf::lt(tm, ta) ? ta : tm, tb) | hit;
    }

    // The start of the segment continued behind a portal: start + t dir, the
    // x product kept unrounded, y and z products stored first (as compiled).
    static CcCoord3d advance(const PhLine& L) {
        const X t = L.t;
        if (pue1()) {  // PUE1 0x10035661, 0x10035865: x and y products stored, z kept
            const float px = F(t * L.dir.x), py = F(t * L.dir.y);
            return {F(X(px) + L.start.x), F(X(py) + L.start.y), F(t * L.dir.z + L.start.z)};
        }
        const float py = F(t * L.dir.y), pz = F(t * L.dir.z);
        return {F(t * L.dir.x + L.start.x), F(X(py) + L.start.y), F(X(pz) + L.start.z)};
    }

    static void set_dir(PhLine& L) {
        L.dir = {F(X(L.end.x) - L.start.x), F(X(L.end.y) - L.start.y), F(X(L.end.z) - L.start.z)};
    }

    // World point p into an object's BSP space: m (p - pos) / scale^2.
    static CcCoord3d to_local(const CcCoord3d& p, char* o) {
        const float* m = ObjectView::rot(o);
        const CcCoord3d& c = ObjectView::pos(o);
        const X s = ObjectView::inv_scale2(o);
        const X x = X(p.x) - c.x, y = X(p.y) - c.y, z = X(p.z) - c.z;
        return {F(((z * m[2] + y * m[1]) + x * m[0]) * s), F(((z * m[5] + y * m[4]) + x * m[3]) * s),
                F(((z * m[8] + y * m[7]) + x * m[6]) * s)};
    }

    // 0x10034d40 PhLine::GetBspCollision.
    static bool get_bsp_collision(PhLine& L) {
        if (!L.room) return false;
        set_dir(L);
        L.t = kFltMax;
        L.rot = nullptr;
        bool hit = false;
        for (BspTree* tr = RoomView::static_bsp(L.room); tr; tr = tr->next) hit |= trace(L, tr->root, 0.0f, 1.0f);
        if (L.dynamic) {
            // Bounding-sphere test against each object with an enabled dynamic BSP.
            const float mx = F((X(L.end.x) + L.start.x) * 0.5f);
            const float my = F(X(F1(X(L.start.y) + L.end.y)) * 0.5f);  // PUE1 0x100352f0 stores the sum
            const float mz = F(X(F(X(L.start.z) + L.end.z)) * 0.5f);
            const float half =
                F(Fp::sqrt((X(L.dir.x) * L.dir.x + X(L.dir.y) * L.dir.y) + X(L.dir.z) * L.dir.z) * 0.5f);
            for (char* o = RoomView::dynamic_objects(L.room); o; o = ObjectView::next_dynamic(o)) {
                if (!ObjectView::dynamic_bsp_enabled(o)) continue;
                BspTree* tr = ObjectView::dynamic_bsp(o);
                if (!tr) continue;
                Env::world_relation(o);
                const X r = X(Env::current_radius(o)) + half;
                const CcCoord3d& c = ObjectView::pos(o);
                const X dx = X(mx) - c.x, dy = X(my) - c.y, dz = X(mz) - c.z;
                if (nf::lt(r * r, (dz * dz + dy * dy) + dx * dx)) continue;  // PUE1 0x100352f0
                const CcCoord3d s = L.start, e = L.end, d = L.dir;
                L.start = to_local(s, o);
                L.end = to_local(e, o);
                set_dir(L);
                L.rot = ObjectView::rot(o);  // left set after the loop, as the original
                hit |= trace(L, tr->root, 0.0f, 1.0f);
                L.start = s, L.end = e, L.dir = d;
            }
        }
        if (!hit || !L.follow || !L.poly || Env::portal_type(L.poly) != 0 || !Env::object_visible(L.poly)) return hit;
        // A visible room portal: continue in the room behind it.
        alignas(4) unsigned char buf[sizeof(PhLine)];
        PhLine& l = *reinterpret_cast<PhLine*>(buf);
        l.start = advance(L);
        l.end = L.end;
        l.room = Env::portal_room(L.poly);
        l.follow = true;
        l.dynamic = L.dynamic;
        if (!get_bsp_collision(l)) return false;
        L.poly = l.poly;
        L.t = F((X(1.0f) - L.t) * l.t + L.t);
        L.normal = l.normal;
        return true;
    }

    // 0x100351e0 PhLine::GetPortalBspCollision: the room the end point is in.
    static CcRoom* get_portal_bsp_collision(PhLine& L) {
        CcRoom* room = L.room;
        if (!room) return nullptr;
        set_dir(L);
        // PUE1 0x10035770: a NaN direction counts as none
        if (nf::eq(L.dir.x, 0) && nf::eq(L.dir.y, 0) && nf::eq(L.dir.z, 0)) return room;
        L.t = kFltMax;
        L.rot = nullptr;
        bool hit = false;
        for (BspTree* tr = RoomView::portal_bsp(room); tr; tr = tr->next) hit |= trace(L, tr->root, 0.0f, 1.0f);
        if (!hit || !L.poly) return room;
        if (!L.follow) return Env::portal_room(L.poly);
        if (Env::portal_type(L.poly) != 0 || !Env::object_visible(L.poly)) return room;
        alignas(4) unsigned char buf[sizeof(PhLine)];
        PhLine& l = *reinterpret_cast<PhLine*>(buf);
        l.start = advance(L);
        l.end = L.end;
        l.follow = true;
        l.dynamic = true;
        l.room = Env::portal_room(L.poly);
        return get_portal_bsp_collision(l);
    }

    // ---- PhSphere ---------------------------------------------------------

    // 0x10005230: a . b with b's terms first: (b.z a.z + b.y a.y) + b.x a.x.
    static X dot(const float* a, const float* b) { return (X(b[2]) * a[2] + X(b[1]) * a[1]) + X(b[0]) * a[0]; }

    // Inline normalisations: (z^2 + y^2) + x^2, unchanged when exactly 1.
    static void normalize_zyx(float* v) {
        const X len2 = (X(v[2]) * v[2] + X(v[1]) * v[1]) + X(v[0]) * v[0];
        if (same(len2, X(1.0f))) return;  // PUE1: a NaN too
        const X inv = X(1.0f) / Fp::sqrt(len2);
        v[0] = F(X(v[0]) * inv), v[1] = F(X(v[1]) * inv), v[2] = F(X(v[2]) * inv);
    }
    // 0x1002c760 and its inlined copies: (x^2 + y^2) + z^2.
    static void normalize_xyz(float* v) {
        const X len2 = (X(v[0]) * v[0] + X(v[1]) * v[1]) + X(v[2]) * v[2];
        if (same(len2, X(1.0f))) return;  // PUE1: a NaN too
        const X inv = X(1.0f) / Fp::sqrt(len2);
        v[0] = F(inv * v[0]), v[1] = F(inv * v[1]), v[2] = F(inv * v[2]);
    }
    // 0x1001bda0: v = M^T v in place (no translation).
    static void rotate_t(float* v, const float* m) {
        const X y = (X(m[7]) * v[2] + X(m[1]) * v[0]) + X(m[4]) * v[1];
        const X z = (X(m[8]) * v[2] + X(m[2]) * v[0]) + X(m[5]) * v[1];
        const X x = (X(m[6]) * v[2] + X(m[3]) * v[1]) + X(m[0]) * v[0];
        v[0] = F(x), v[1] = F(y), v[2] = F(z);
    }
    // rotate_t as PUE1 inlines it in PhSphere::TraceBspNode and PhMesh::GetCollision:
    // y and z sum their middle term second.
    static void rotate_t_mid(float* v, const float* m) {
        const X y = (X(m[7]) * v[2] + X(m[4]) * v[1]) + X(m[1]) * v[0];
        const X z = (X(m[8]) * v[2] + X(m[5]) * v[1]) + X(m[2]) * v[0];
        const X x = (X(m[6]) * v[2] + X(m[3]) * v[1]) + X(m[0]) * v[0];
        v[0] = F(x), v[1] = F(y), v[2] = F(z);
    }
    static float* f3(CcCoord3d& v) { return &v.x; }
    static const float* f3(const CcCoord3d& v) { return &v.x; }

    // 0x100330b0 PhSphere::GetCollision(v0, v1, v2, n): sphere against a
    // triangle with plane normal n, by separating axes: n, the directions to
    // the three vertices, and the perpendiculars from the centre to the three
    // edges. An axis separates when all the vertices it is tested with lie
    // beyond +r, or all beyond -r.
    static bool sphere_tri(const PhSphere& s, const CcCoord3d& v0, const CcCoord3d& v1, const CcCoord3d& v2,
                           const CcCoord3d& n) {
        const float r = s.radius;
        const CcCoord3d& c = s.center;
        const float A[3] = {F(X(v0.x) - c.x), F(X(v0.y) - c.y), F(X(v0.z) - c.z)};
        X dn = (X(A[2]) * n.z + X(A[1]) * n.y) + X(A[0]) * n.x;
        if (dn < X(0.0f)) dn = Fp::neg(dn);  // fabs
        if (nf::lt(X(r), dn)) return false;  // PUE1 0x10033670: every "< -r" and this flip for a NaN
        const float B[3] = {F(X(v1.x) - c.x), F(X(v1.y) - c.y), F(X(v1.z) - c.z)};
        const float C[3] = {F(X(v2.x) - c.x), F(X(v2.y) - c.y), F(X(v2.z) - c.z)};
        const float nr = F(Fp::neg(X(r)));
        // The directions to the vertices: v0, v1, v2 each tested with all three.
        const float* const verts[3] = {A, B, C};
        for (const float* V : verts) {
            float u[3] = {V[0], V[1], V[2]};
            normalize_zyx(u);
            const X pa = (X(u[2]) * A[2] + X(u[1]) * A[1]) + X(u[0]) * A[0];
            const float pb = F((X(u[2]) * B[2] + X(u[1]) * B[1]) + X(u[0]) * B[0]);
            const float pc = F((X(u[2]) * C[2] + X(u[1]) * C[1]) + X(u[0]) * C[0]);
            if (pa > X(r) && pb > r && pc > r) return false;
            if (nf::lt(pa, X(nr)) && nf::lt(pb, nr) && nf::lt(pc, nr)) return false;
        }
        {  // edge v0 -> v1, tested with v0 and v2 (its products kept unrounded, as compiled)
            const X ex = X(v1.x) - v0.x, ey = X(v1.y) - v0.y, ez = X(v1.z) - v0.z;
            const float fz = F(ez);
            float u[3];
            if (pue1()) {  // PUE1 0x10033b5e: y rounded first; x's product kept, y's and z's stored
                const float fy = F(ey);
                const X num = (ez * A[2] + X(fy) * A[1]) + ex * A[0];
                const X den = (X(fz) * fz + X(fy) * fy) + ex * ex;
                const float k = F(num / den);
                const X px = ex * k;
                const float py = F(X(fy) * k), pz = F(X(fz) * k);
                u[0] = F(X(A[0]) - px), u[1] = F(X(A[1]) - py), u[2] = F(X(A[2]) - pz);
            } else {
                const X num = (ez * A[2] + ey * A[1]) + ex * A[0];
                const X den = (X(fz) * fz + ey * ey) + ex * ex;
                const float k = F(num / den);
                const float px = F(ex * k);
                const X py = ey * k, pz = X(fz) * k;
                u[0] = F(X(A[0]) - px), u[1] = F(X(A[1]) - py), u[2] = F(X(A[2]) - pz);
            }
            normalize_zyx(u);
            const X pa = (X(u[2]) * A[2] + X(u[1]) * A[1]) + X(u[0]) * A[0];
            const float pc = F((X(u[2]) * C[2] + X(u[1]) * C[1]) + X(u[0]) * C[0]);
            if (pa > X(r) && pc > r) return false;
            if (nf::lt(pa, X(nr)) && nf::lt(pc, nr)) return false;
        }
        // Edges v1 -> v2 (tested with v1 and v0) and v2 -> v0 (with v2 and v1).
        auto edge = [&](const float* E, const float* P, const float* Q) {
            const float num = F(dot(P, E));
            const float k = F(X(num) / dot(E, E));
            const float pr[3] = {F(X(k) * E[0]), F(X(k) * E[1]), F(X(k) * E[2])};
            float u[3] = {F(X(P[0]) - pr[0]), F(X(P[1]) - pr[1]), F(X(P[2]) - pr[2])};
            normalize_xyz(u);
            const float pp = F(dot(u, P));
            const X pq = dot(u, Q);
            if (pp > r && pq > X(r)) return true;
            if (nf::lt(pp, nr) && nf::lt(pq, X(nr))) return true;
            return false;
        };
        const float E2[3] = {F(X(v2.x) - v1.x), F(X(v2.y) - v1.y), F(X(v2.z) - v1.z)};
        if (edge(E2, B, A)) return false;
        const float E3[3] = {F(X(v0.x) - v2.x), F(X(v0.y) - v2.y), F(X(v0.z) - v2.z)};
        if (edge(E3, C, B)) return false;
        return true;
    }

    static bool in_room_list(CollidedRoom* r, CcRoom* room) {  // 0x10034ce0
        for (; r; r = r->next)
            if (r->room == room) return true;
        return false;
    }
    static CollidedRoom* unprocessed(CollidedRoom* r) {  // 0x10034d00
        for (; r; r = r->next)
            if (!r->processed) return r;
        return nullptr;
    }

    // 0x10033c20 PhSphere::TraceBspNode: every node the sphere reaches (both
    // sides when it straddles the plane); each polygon of the node that the
    // sphere touches is recorded as a PhCollidedPoly in world space (through
    // +0xc for a dynamic BSP), unless it is a visible room portal: then the
    // room behind it is queued (with +0x34). A portal leading nowhere is
    // recorded like a wall.
    static bool sphere_trace(PhSphere& s, BspNode* n) {
        if (!n) return false;
        const CcCoord3d& P = n->point;
        const CcCoord3d& N = n->normal;
        const X dx = X(s.center.x) - P.x, dy = X(s.center.y) - P.y, dz = X(s.center.z) - P.z;
        const float d = F((X(N.z) * dz + X(N.y) * dy) + X(N.x) * dx);
        bool hit = false;
        // PUE1 0x100341e0: a NaN distance goes to both sides
        if (nf::ge(X(d), Fp::neg(X(s.radius)))) hit = sphere_trace(s, n->pos);
        if (nf::lt(d, s.radius)) hit |= sphere_trace(s, n->neg);
        for (BspNodePoly* p = n->polys; p; p = p->next) {
            const float e12[3] = {F(X(p->e1.x) + p->e2.x), F(X(p->e1.y) + p->e2.y), F(X(p->e1.z) + p->e2.z)};
            const CcCoord3d v2 = {F(X(e12[0]) + p->v0.x), F(X(e12[1]) + p->v0.y), F(X(e12[2]) + p->v0.z)};
            const CcCoord3d v1 = {F(X(p->e1.x) + p->v0.x), F(X(p->e1.y) + p->v0.y), F(X(p->e1.z) + p->v0.z)};
            if (!sphere_tri(s, p->v0, v1, v2, N)) continue;
            CcObjPolygon* op = p->poly;
            if (op && Env::portal_type(op) == 0) {
                if (!s.follow || !Env::object_visible(op)) continue;
                CcRoom* room = Env::portal_room(op);
                if (room == s.rooms->room || in_room_list(s.rooms->next, room)) continue;
                if (room) {
                    Env::new_room(room, &s.rooms);
                    continue;
                }
            }
            CollidedPoly* q = Env::new_poly(s.polys);
            q->poly = op;
            q->v0 = p->v0;
            q->e1 = p->e1;
            q->e12 = {e12[0], e12[1], e12[2]};
            q->area_normal = p->area_normal;
            q->normal = {F(Fp::neg(X(p->normal.x))), F(Fp::neg(X(p->normal.y))), F(Fp::neg(X(p->normal.z)))};
            if (const float* m = s.srt) {  // back to world space: M^T v (+ t for the point)
                float* v = f3(q->v0);
                const X y = (X(m[1]) * v[0] + X(m[7]) * v[2]) + X(m[4]) * v[1];
                const X z = (X(m[2]) * v[0] + X(m[8]) * v[2]) + X(m[5]) * v[1];
                const X x = (X(m[6]) * v[2] + X(m[3]) * v[1]) + X(v[0]) * m[0];
                if (pue1()) {  // PUE1 0x100345a0: z rounded before its translation, e1 inline as below
                    v[0] = F(x + m[11]), v[1] = F(y + m[12]), v[2] = F(X(F(z)) + m[13]);
                    rotate_t_mid(f3(q->e1), m);
                } else {
                    v[0] = F(x + m[11]), v[1] = F(y + m[12]), v[2] = F(z + m[13]);
                    rotate_t(f3(q->e1), m);
                }
                rotate_t(f3(q->e12), m);
                rotate_t(f3(q->area_normal), m);
                rotate_t(f3(q->normal), m);
                normalize_xyz(f3(q->normal));
            }
            hit = true;
        }
        return hit;
    }

    // 0x10033970 PhSphere::GetBspCollision: a new poly list (+4) and a room
    // work list (+8) starting with the sphere's room; each unprocessed room's
    // static BSPs are traced (and with +0x35 the dynamic BSPs of its objects
    // whose bounding sphere it touches, the sphere moved into object space),
    // until no room is left. The room list is deleted; the poly list stays.
    static bool sphere_bsp(PhSphere& s) {
        if (s.polys) vdelete(s.polys), s.polys = nullptr;
        if (s.rooms) vdelete(s.rooms), s.rooms = nullptr;
        if (!s.room) return false;
        bool hit = false;
        s.polys = Env::new_poly_list();
        Env::new_room(s.room, &s.rooms);
        for (;;) {
            CollidedRoom* r = s.rooms;
            if (r->processed) {
                if (!r->next) break;
                r = unprocessed(r->next);
            }
            if (!r) break;
            r->processed = true;
            s.srt = nullptr;
            for (BspTree* tr = RoomView::static_bsp(r->room); tr; tr = tr->next) hit |= sphere_trace(s, tr->root);
            if (!s.dynamic) continue;
            for (char* o = RoomView::dynamic_objects(r->room); o; o = ObjectView::next_dynamic(o)) {
                if (!ObjectView::dynamic_bsp_enabled(o)) continue;
                BspTree* tr = ObjectView::dynamic_bsp(o);
                if (!tr) continue;
                Env::world_relation(o);
                const X R = X(Env::current_radius(o)) + s.radius;
                const CcCoord3d& c = ObjectView::pos(o);
                const X dx = X(s.center.x) - c.x, dy = X(s.center.y) - c.y, dz = X(s.center.z) - c.z;
                if (nf::lt(R * R, (dz * dz + dy * dy) + dx * dx)) continue;  // PUE1 0x100340d6
                unsigned center[3], radius;
                mov96(center, &s.center);
                mov32(&radius, &s.radius);
                s.center = to_local(s.center, o);
                s.srt = ObjectView::rot(o);
                s.radius = F(X(ObjectView::scale(o)) * s.radius);
                hit |= sphere_trace(s, tr->root);
                mov32(&s.radius, &radius);
                mov96(&s.center, center);
            }
        }
        if (s.rooms) vdelete(s.rooms), s.rooms = nullptr;
        return hit;
    }

    // 0x100340b0 PhSphere::GetCollision(PhLine&): the segment against the
    // sphere (quadratic in t, a 1e-6 added to the denominator); the nearer
    // root in [0, 1] goes to the line's +0x34. Sets +0x34 = 0 and +0x38 = 1
    // first.
    static bool sphere_line(const PhSphere& s, PhLine& L) {
        L.t = 0;
        L.unknown_38 = 0x3f800000;
        const CcCoord3d& c = s.center;
        const CcCoord3d& S = L.start;
        const X dx = X(S.x) - c.x, dy = X(S.y) - c.y, dz = X(S.z) - c.z;
        const X Dx = X(L.end.x) - S.x, Dy = X(L.end.y) - S.y, Dz = X(L.end.z) - S.z;
        const X a = (Dz * Dz + Dy * Dy) + Dx * Dx;
        const float A2 = F(a + a);
        const X b = (Dz * dz + Dy * dy) + Dx * dx;
        const float B = F(b + b);
        const X q = Fp::neg(X(B) / (X(A2) + kEps));
        const X ss = (X(S.x) * S.x + X(S.y) * S.y) + X(S.z) * S.z;
        const X cc = (X(c.x) * c.x + X(c.y) * c.y) + X(c.z) * c.z;
        const X sc = (X(S.z) * c.z + X(S.y) * c.y) + X(S.x) * c.x;
        const X k = ((ss + cc) - (sc + sc)) - X(s.radius) * s.radius;
        const X ka = k * A2;
        const float disc = F(X(B) * B - (ka + ka));
        if (nf::lt(disc, 0)) return false;  // PUE1 0x10034680: the three "<" flip for a NaN
        X t = q;
        if (disc > 0) {
            const X h = Fp::sqrt(X(disc)) / A2;
            const float t1 = F(h + q);
            const X t2 = q - h;
            t = nf::lt(X(t1), t2) ? X(t1) : t2;
        }
        if (t > X(1.0f) || nf::lt(t, X(0.0f))) return false;
        L.t = F(t);
        return true;
    }

    // 0x10034240 PhSphere::GetCollision(PhSphere&): overlap of two spheres;
    // each gets the direction to the other (+0x14) and the overlap over its
    // radius (+0x10, 0 if negative). b's +0x10 is cleared first.
    static bool sphere_sphere(PhSphere& s, PhSphere& b) {
        b.pen = 0;
        const X dx = X(b.center.x) - s.center.x, dy = X(b.center.y) - s.center.y, dz = X(b.center.z) - s.center.z;
        const X R = X(b.radius) + s.radius;
        const X pen = R - Fp::sqrt((dz * dz + dy * dy) + dx * dx);
        if (nf::lt(pen, X(0.0f))) return false;  // PUE1 0x10034810: the three "<" flip
        s.dir = {F(X(b.center.x) - s.center.x), F(X(b.center.y) - s.center.y), F(X(b.center.z) - s.center.z)};
        X q = pen / s.radius;
        s.pen = F(q);
        if (nf::lt(q, X(0.0f))) s.pen = 0;
        b.dir = {F(X(s.center.x) - b.center.x), F(X(s.center.y) - b.center.y), F(X(s.center.z) - b.center.z)};
        q = pen / b.radius;
        b.pen = F(q);
        if (nf::lt(q, X(0.0f))) b.pen = 0;
        return true;
    }

    // Centre distance for the OBB tests: the z difference is squared
    // unrounded times rounded (as compiled).
    static X obb_dist(const PhSphere& s, const ObbView& o, float* d) {
        const X dz = X(o.center.z) - s.center.z;
        d[0] = F(X(o.center.x) - s.center.x);
        d[1] = F(X(o.center.y) - s.center.y);
        d[2] = F(dz);
        return Fp::sqrt((dz * d[2] + X(d[1]) * d[1]) + X(d[0]) * d[0]);
    }

    // 0x10034930 PhSphere::GetCollision(PhOBB&): true if the sphere crosses
    // the box's surface; false if it is apart or entirely inside.
    static bool sphere_obb(const PhSphere& s, const ObbView& o) {
        float d[3];
        const X dist = obb_dist(s, o, d);
        const float* e = f3(o.ext);
        const X elen = Fp::sqrt((X(e[0]) * e[0] + X(e[1]) * e[1]) + X(e[2]) * e[2]);
        if (dist > elen + s.radius) return false;
        if (nf::lt(elen + dist, X(s.radius))) return false;  // PUE1 0x10034ee0: every "<" flips
        bool inside = true;
        for (int i = 0; i < 3; ++i) {
            const float* m = o.rows + 3 * i;
            const X p = (X(d[2]) * m[2] + X(d[1]) * m[1]) + X(d[0]) * m[0];
            const X lo = p - s.radius;
            const float flo = F(lo);
            if (lo > X(e[i])) return false;
            const X hi = p + s.radius;
            const float ne = F(Fp::neg(X(e[i])));
            if (nf::lt(hi, X(ne))) return false;
            inside = inside && nf::lt(hi, X(e[i])) && flo > ne;
        }
        return !inside;
    }

    static bool above_1e5(X a) {  // |a| against the double 1e-5 at 0x1004a608
        if constexpr (sizeof(X) == 4)
            return double(a) > 1e-5;
        else
            return a > X(1e-5);
    }

    // 0x10034350 PhSphere::GetCollisionAndFree(PhOBB&, v): as GetCollision,
    // and for the axes the movement v goes against the box with, the
    // smallest distance to free the sphere along v (+0x10, starts at
    // FLT_MAX) and the face normal it was found on (+0x14, normalised).
    static bool sphere_obb_free(PhSphere& s, const ObbView& o, const CcCoord3d& v) {
        float d[3];
        const X dist = obb_dist(s, o, d);
        const float e[3] = {o.ext.x, o.ext.y, o.ext.z};
        const X elen = Fp::sqrt((X(e[2]) * e[2] + X(e[1]) * e[1]) + X(e[0]) * e[0]);
        if (dist > elen + s.radius) return false;
        if (nf::lt(dist + elen, X(s.radius))) return false;  // PUE1 0x10034920: every "<" flips
        s.pen = kFltMax;
        bool inside = true;
        for (int i = 0; i < 3; ++i) {
            const float* m = o.rows + 3 * i;
            const X p = (X(m[2]) * d[2] + X(m[1]) * d[1]) + X(m[0]) * d[0];
            const float P = F(p);
            const X lo = p - s.radius;
            const float flo = F(lo);
            if (lo > X(e[i])) return false;
            const X hi = X(P) + s.radius;
            const float ne = F(Fp::neg(X(e[i])));
            if (nf::lt(hi, X(ne))) return false;
            const float nm[3] = {F(Fp::neg(X(m[0]))), F(Fp::neg(X(m[1]))), F(Fp::neg(X(m[2])))};
            const X vn = pue1() ? (X(nm[2]) * v.z + X(nm[1]) * v.y) + X(nm[0]) * v.x  // PUE1 0x10034ac0
                                : (X(nm[0]) * v.x + X(nm[2]) * v.z) + X(nm[1]) * v.y;
            if (above_1e5(vn < X(0.0f) ? Fp::neg(vn) : vn)) {
                X t;
                if (vn > X(0.0f))
                    t = ((X(s.radius) - P) + e[i]) / vn;
                else
                    t = Fp::neg((pue1() ? (X(e[i]) + s.radius) + P : (X(e[i]) + P) + s.radius) / vn);
                if (nf::lt(t, X(s.pen))) {
                    s.pen = F(t);
                    mov96(&s.dir, P > 0 ? m : nm);
                }
            }
            inside = inside && nf::lt(hi, X(e[i])) && flo > ne;
        }
        if (inside) return false;
        normalize_xyz(f3(s.dir));
        return true;
    }

    // ---- PhOBB ------------------------------------------------------------

    static X fabsx(X v) {
        if constexpr (sizeof(X) > 8)
            return __builtin_fabsl(v);
        else if constexpr (sizeof(X) == 8)
            return __builtin_fabs(v);
        else
            return __builtin_fabsf(v);
    }
    static bool above(X a, double limit) {  // a against a double constant
        if constexpr (sizeof(X) == 4)
            return double(a) > limit;
        else
            return a > X(limit);
    }
    // (E.z r.z + E.y r.y) + E.x r.x
    static X dotr(const float* E, const float* r) { return (X(E[2]) * r[2] + X(E[1]) * r[1]) + X(E[0]) * r[0]; }
    // The box's extent along a direction: |N.r2| ez + |N.r1| ey + |N.r0| ex + 1e-6.
    static X box_reach(const float* N, const ObbView& o) {
        const X a = fabsx(dotr(N, o.rows + 6)) * o.ext.z + fabsx(dotr(N, o.rows + 3)) * o.ext.y;
        return (a + fabsx(dotr(N, o.rows)) * o.ext.x) + kEps;
    }
    // The triangle's projections pv0 (v0), pv1 (v0 + e1), pv2 (v0 + e1 + e2)
    // on a box axis against [-e, e], with the original's min/max branches.
    // (u.z e.z + u.y e.y) + F(e.x u.x): PUE1's list tests' dot products.
    static X zyx(const float* u, const float* e) { return (X(u[2]) * e[2] + X(u[1]) * e[1]) + F(X(e[0]) * u[0]); }
    static bool tri_overlaps(float pv0, const float* e1, const float* e12, const float* r, float e, bool zx = false) {
        const float pv1 = F((zx ? zyx(r, e1) : dotr(e1, r)) + pv0);
        const float pv2 = F((zx ? zyx(r, e12) : dotr(e12, r)) + pv0);
        float mn, mx;
        if (pv0 > pv1) {
            if (pv0 > pv2)
                mx = pv0, mn = nf::lt(pv1, pv2) ? pv1 : pv2;  // PUE1: its "<" true for a NaN
            else
                mx = pv2, mn = pv1;
        } else {
            if (pv1 > pv2)
                mx = pv1, mn = nf::lt(pv2, pv0) ? pv2 : pv0;
            else
                mx = pv2, mn = pv0;
        }
        if (mn > e) return false;
        if (nf::lt(X(mx), Fp::neg(X(e)))) return false;
        return true;
    }
    // Back to world space for a recorded polygon (+ t for the point): the
    // three summation orders below are the compiled ones.
    static void obb_to_world(CollidedPoly* q, const float* m) {
        float* v = f3(q->v0);
        if (pue1()) {  // PUE1 0x10037330: the point as the normals below, its z rounded
                       // first; the edges and the normals swap their orders
            const X y = (X(m[4]) * v[1] + X(m[7]) * v[2]) + X(m[1]) * v[0];
            const float z = F((X(m[5]) * v[1] + X(m[8]) * v[2]) + X(m[2]) * v[0]);
            const X x = (X(m[3]) * v[1] + X(m[6]) * v[2]) + X(m[0]) * v[0];
            v[0] = F(x + m[11]), v[1] = F(y + m[12]), v[2] = F(X(z) + m[13]);
            float* const edges[2] = {f3(q->e1), f3(q->e12)};
            for (float* w : edges) {
                const X wy = (X(m[4]) * w[1] + X(m[1]) * w[0]) + X(m[7]) * w[2];
                const X wz = (X(m[5]) * w[1] + X(m[2]) * w[0]) + X(m[8]) * w[2];
                const X wx = (X(m[3]) * w[1] + X(m[6]) * w[2]) + X(m[0]) * w[0];
                w[0] = F(wx), w[1] = F(wy), w[2] = F(wz);
            }
            float* const normals[2] = {f3(q->area_normal), f3(q->normal)};
            for (float* w : normals) {
                const X wy = (X(m[4]) * w[1] + X(m[7]) * w[2]) + X(m[1]) * w[0];
                const X wz = (X(m[5]) * w[1] + X(m[8]) * w[2]) + X(m[2]) * w[0];
                const X wx = (X(m[3]) * w[1] + X(m[6]) * w[2]) + X(m[0]) * w[0];
                w[0] = F(wx), w[1] = F(wy), w[2] = F(wz);
            }
            normalize_xyz(f3(q->normal));
            return;
        }
        {
            const X y = (X(m[4]) * v[1] + X(m[1]) * v[0]) + X(m[7]) * v[2];
            const X z = (X(m[5]) * v[1] + X(m[2]) * v[0]) + X(m[8]) * v[2];
            const X x = (X(m[3]) * v[1] + X(m[6]) * v[2]) + X(v[0]) * m[0];
            v[0] = F(x + m[11]), v[1] = F(y + m[12]), v[2] = F(z + m[13]);
        }
        float* const edges[2] = {f3(q->e1), f3(q->e12)};
        for (float* w : edges) {
            const X y = (X(m[4]) * w[1] + X(m[7]) * w[2]) + X(m[1]) * w[0];
            const X z = (X(m[5]) * w[1] + X(m[8]) * w[2]) + X(m[2]) * w[0];
            const X x = (X(m[3]) * w[1] + X(m[6]) * w[2]) + X(m[0]) * w[0];
            w[0] = F(x), w[1] = F(y), w[2] = F(z);
        }
        float* const normals[2] = {f3(q->area_normal), f3(q->normal)};
        for (float* w : normals) {
            const X y = (X(m[4]) * w[1] + X(m[1]) * w[0]) + X(m[7]) * w[2];
            const X z = (X(m[5]) * w[1] + X(m[2]) * w[0]) + X(m[8]) * w[2];
            const X x = (X(m[3]) * w[1] + X(m[6]) * w[2]) + X(m[0]) * w[0];
            w[0] = F(x), w[1] = F(y), w[2] = F(z);
        }
        normalize_xyz(f3(q->normal));
    }

    // 0x10035d80 PhOBB::TraceBspNode: the box against each node polygon by
    // separating axes (the three box axes, the triangle normal, the nine
    // edge x axis crosses); a touched polygon is recorded as in PhSphere, a
    // visible room portal queues its room (with +0x68).
    static bool obb_trace(ObbView& o, BspNode* n) {
        if (!n) return false;
        const float* r[3] = {o.rows, o.rows + 3, o.rows + 6};
        const float e[3] = {o.ext.x, o.ext.y, o.ext.z};
        const float* N = f3(n->normal);
        const float rb = F(box_reach(N, o));
        const X dx = X(n->point.x) - o.center.x, dy = X(n->point.y) - o.center.y, dz = X(n->point.z) - o.center.z;
        // PUE1 0x10036330: x and z first; a NaN goes to both sides
        const float d = pue1() ? F((dx * N[0] + X(N[2]) * dz) + X(N[1]) * dy) : F((X(N[2]) * dz + X(N[1]) * dy) + dx * N[0]);
        bool hit = false;
        if (nf::lt(Fp::neg(X(rb)), X(d))) hit = obb_trace(o, n->neg);
        if (nf::lt(d, rb)) hit |= obb_trace(o, n->pos);
        for (BspNodePoly* p = n->polys; p; p = p->next) {
            CcRoom* room = nullptr;
            const X dzu = X(p->v0.z) - o.center.z;
            const float D[3] = {F(X(p->v0.x) - o.center.x), F(X(p->v0.y) - o.center.y), F(dzu)};
            const float* e1 = f3(p->e1);
            const float* e2 = f3(p->e2);
            const float e12[3] = {F(X(e1[0]) + e2[0]), F(X(e1[1]) + e2[1]), F(X(e1[2]) + e2[2])};
            if (!tri_overlaps(F((dzu * r[0][2] + X(D[1]) * r[0][1]) + X(D[0]) * r[0][0]), e1, e12, r[0], e[0])) continue;
            if (!tri_overlaps(F(dotr(D, r[1])), e1, e12, r[1], e[1])) continue;
            CcObjPolygon* op = p->poly;
            if (op && Env::portal_type(op) == 0) {
                if (!o.follow || !Env::object_visible(op)) continue;
                room = Env::portal_room(op);
                if (room == o.rooms->room || in_room_list(o.rooms->next, room)) continue;
            }
            if (!tri_overlaps(F(dotr(D, r[2])), e1, e12, r[2], e[2])) continue;
            const float* A = f3(p->area_normal);
            const X pd = dotr(A, D);
            const X rn = box_reach(A, o);
            if (pd > rn || nf::lt(pd, Fp::neg(rn))) continue;
            // The nine crosses: E x r[j], E in (e1, e1 + e2, e2); the box's
            // reach uses the two other axes.
            static constexpr int ka[3] = {1, 0, 0}, kb[3] = {2, 2, 1};
            static constexpr int xa[3] = {2, 2, 1}, xb[3] = {1, 0, 0};
            bool apart = false;
            for (int j = 0; j < 3 && !apart; ++j) {
                const float* rj = r[j];
                const float* edges[3] = {e1, e12, e2};
                for (int k = 0; k < 3 && !apart; ++k) {
                    const float* E = edges[k];
                    const float R = F((fabsx(dotr(E, r[ka[j]])) * e[xa[j]] + fabsx(dotr(E, r[kb[j]])) * e[xb[j]]) + kEps);
                    const X cx = X(E[2]) * rj[1] - X(E[1]) * rj[2];
                    const X cy = X(E[0]) * rj[2] - X(E[2]) * rj[0];
                    const X cz = X(E[1]) * rj[0] - X(E[0]) * rj[1];
                    const X pp = (cz * D[2] + cy * D[1]) + cx * D[0];
                    const X an = dotr(A, rj);
                    const float q = F(k == 0 ? an + pp : pp - an);
                    if (pp > X(R) && q > R) apart = true;
                    const float nR = F(Fp::neg(X(R)));
                    if (nf::lt(pp, X(nR)) && nf::lt(q, nR)) apart = true;
                }
            }
            if (apart) continue;
            if (room) {
                Env::new_room(room, &o.rooms);
                continue;
            }
            CollidedPoly* q = Env::new_poly(o.polys);
            q->poly = p->poly;
            q->v0 = p->v0;
            q->e1 = p->e1;
            q->e12 = {e12[0], e12[1], e12[2]};
            q->area_normal = p->area_normal;
            q->normal = {F(Fp::neg(X(p->normal.x))), F(Fp::neg(X(p->normal.y))), F(Fp::neg(X(p->normal.z)))};
            if (o.srt) obb_to_world(q, o.srt);
            hit = true;
        }
        return hit;
    }

    // 0x10035a00 PhOBB::GetBspCollision: as PhSphere's, the box moved into
    // a dynamic BSP's object space with CcMatrixRot::ConvertToBase and
    // ScaleBy (its extents times the object's +0x7c).
    static bool obb_bsp(ObbView& o) {
        if (o.rooms) vdelete(o.rooms), o.rooms = nullptr;
        if (o.polys) vdelete(o.polys), o.polys = nullptr;
        if (!o.room) return false;
        bool hit = false;
        o.polys = Env::new_poly_list();
        Env::new_room(o.room, &o.rooms);
        float elen = 0;
        if (o.dynamic)
            elen = F(Fp::sqrt((X(o.ext.x) * o.ext.x + X(o.ext.y) * o.ext.y) + X(o.ext.z) * o.ext.z));
        CcMatrixRot& rot = *reinterpret_cast<CcMatrixRot*>(o.rows);
        for (;;) {
            CollidedRoom* r = o.rooms;
            if (r->processed) {
                if (!r->next) break;
                r = unprocessed(r->next);
            }
            if (!r) break;
            r->processed = true;
            o.srt = nullptr;
            for (BspTree* tr = RoomView::static_bsp(r->room); tr; tr = tr->next) hit |= obb_trace(o, tr->root);
            if (!o.dynamic) continue;
            for (char* ob = RoomView::dynamic_objects(r->room); ob; ob = ObjectView::next_dynamic(ob)) {
                if (!ObjectView::dynamic_bsp_enabled(ob)) continue;
                BspTree* tr = ObjectView::dynamic_bsp(ob);
                if (!tr) continue;
                Env::world_relation(ob);
                const X R = X(Env::current_radius(ob)) + elen;
                const CcCoord3d& c = ObjectView::pos(ob);
                const X dx = X(o.center.x) - c.x, dy = X(o.center.y) - c.y, dz = X(o.center.z) - c.z;
                if (nf::lt(R * R, (dz * dz + dy * dy) + dx * dx)) continue;  // PUE1 0x100361a1
                unsigned center[3], rows[11], ext[3];
                mov96(center, &o.center);
                for (int i = 0; i < 11; ++i) mov32(&rows[i], o.rows + i);
                mov96(ext, &o.ext);
                o.center = to_local(o.center, ob);
                M::rot_convert_to_base(rot, *reinterpret_cast<const CcMatrixRot*>(ObjectView::rot(ob)));
                const float f = F(X(o.inv_scale2) * o.scale);
                const X sc = ObjectView::scale(ob);
                o.ext = {F(sc * o.ext.x), F(sc * o.ext.y), F(sc * o.ext.z)};
                M::rot_scale_by(rot, f);
                o.srt = ObjectView::rot(ob);
                hit |= obb_trace(o, tr->root);
                for (int i = 0; i < 11; ++i) mov32(o.rows + i, &rows[i]);
                mov96(&o.ext, ext);
                mov96(&o.center, center);
            }
        }
        if (o.rooms) vdelete(o.rooms), o.rooms = nullptr;
        return hit;
    }

    // 0x10037660 PhOBB::GetRoughCollision: bounding spheres (half diagonals).
    static bool obb_rough(const ObbView& a, const ObbView& b) {
        const X dx = X(b.center.x) - a.center.x, dy = X(b.center.y) - a.center.y, dz = X(b.center.z) - a.center.z;
        const X dist = Fp::sqrt((dz * dz + dy * dy) + dx * dx);
        const X lb = Fp::sqrt((X(b.ext.x) * b.ext.x + X(b.ext.y) * b.ext.y) + X(b.ext.z) * b.ext.z);
        const X la = Fp::sqrt((X(a.ext.x) * a.ext.x + X(a.ext.y) * a.ext.y) + X(a.ext.z) * a.ext.z);
        return !nf::lt(lb + la, dist);  // PUE1 0x10037c71
    }

    // 0x10036f90 PhOBB::GetCollision(PhLine&, clip): the segment against the
    // box: three slabs, then the three segment x axis crosses. With clip,
    // the entry and exit parameters go to the line's +0x34 and +0x38 (set to
    // 0 and 1 first).
    static bool obb_line(const ObbView& o, PhLine& L, bool clip) {
        const float S[3] = {F(X(L.start.x) - o.center.x), F(X(L.start.y) - o.center.y), F(X(L.start.z) - o.center.z)};
        float& t0 = L.t;
        float& t1 = *reinterpret_cast<float*>(&L.unknown_38);
        t0 = 0;
        t1 = 1.0f;
        const float D[3] = {F(X(L.end.x) - L.start.x), F(X(L.end.y) - L.start.y), F(X(L.end.z) - L.start.z)};
        const float e[3] = {o.ext.x, o.ext.y, o.ext.z};
        for (int i = 0; i < 3; ++i) {
            const float* r = o.rows + 3 * i;
            const float s0 = F(dotr(S, r));
            const float e0 = F(dotr(D, r) + s0);
            if (s0 > e[i] && e0 > e[i]) return false;
            const float ne = F(Fp::neg(X(e[i])));
            // PUE1 0x10037530: these "<" are true for a NaN
            if (nf::lt(s0, ne) && nf::lt(e0, ne)) return false;
            if (!clip) continue;
            const X dd = X(e0) - s0;
            if (!above(fabsx(dd), double(kEps))) continue;
            const X inv = X(1.0f) / dd;
            const float hi = F((X(e[i]) - s0) * inv);
            if (i == 0) {  // the low-side parameter kept unrounded, compared with 0 and 1
                const X lo = (X(ne) - s0) * inv;
                if (s0 > e[i]) {
                    if (hi > 0) t0 = hi;
                } else if (nf::lt(s0, ne)) {
                    if (lo > X(0.0f)) t0 = F(lo);
                }
                if (e0 > e[i]) {
                    if (hi < 1.0f) t1 = hi;
                } else if (Fp::neg(X(e[i])) > X(e0)) {
                    if (nf::lt(lo, X(1.0f))) t1 = F(lo);
                }
            } else {
                const float lo = F((X(ne) - s0) * inv);
                float in = 0.0f, out = 1.0f;
                if (s0 > e[i])
                    in = hi;
                else if (nf::lt(s0, ne))
                    in = lo;
                if (in > t0) t0 = in;
                if (e0 > e[i])
                    out = hi;
                else if (Fp::neg(X(e[i])) > X(e0))
                    out = lo;
                if (nf::lt(out, t1)) t1 = out;
            }
        }
        static constexpr int ka[3] = {1, 0, 0}, kb[3] = {2, 2, 1};
        static constexpr int xa[3] = {2, 2, 1}, xb[3] = {1, 0, 0};
        for (int j = 0; j < 3; ++j) {
            const float* rj = o.rows + 3 * j;
            const X R = (fabsx(dotr(D, o.rows + 3 * ka[j])) * e[xa[j]] + fabsx(dotr(D, o.rows + 3 * kb[j])) * e[xb[j]]) + kEps;
            const X cx = X(D[2]) * rj[1] - X(D[1]) * rj[2];
            const X cy = X(D[0]) * rj[2] - X(D[2]) * rj[0];
            const X cz = X(D[1]) * rj[0] - X(D[0]) * rj[1];
            const X p = (cz * S[2] + cy * S[1]) + cx * S[0];
            if (p > R) return false;
            if (nf::lt(p, Fp::neg(R))) return false;
        }
        return true;
    }

    // The two boxes' axis products c_ij = A_i . B_j, rounded.
    struct BoxPair {
        float T[3], c[3][3], ac[3][3];
        const float *A[3], *B[3];
        const float *ea, *eb;
        X ta(int i) const { return dotr(T, A[i]); }
        X tb(int j) const { return dotr(T, B[j]); }
    };
    static void box_pair(const ObbView& a, const ObbView& b, BoxPair& k) {
        for (int i = 0; i < 3; ++i) k.A[i] = a.rows + 3 * i, k.B[i] = b.rows + 3 * i;
        k.ea = f3(a.ext), k.eb = f3(b.ext);
        k.T[0] = F(X(b.center.x) - a.center.x);
        k.T[1] = F(X(b.center.y) - a.center.y);
        k.T[2] = F(X(b.center.z) - a.center.z);
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) {
                k.c[i][j] = F(dotr(k.B[j], k.A[i]));
                k.ac[i][j] = F(fabsx(X(k.c[i][j])));
            }
    }

    // 0x10037720 PhOBB::GetCollision(PhOBB&): the 15 separating axes.
    static bool obb_obb(const ObbView& a, const ObbView& b) {
        BoxPair k;
        box_pair(a, b, k);
        const float* ea = k.ea;
        const float* eb = k.eb;
        const auto& ac = k.ac;
        const auto& c = k.c;
        // Face axes: the reach sums in the compiled order (PUE1 0x10037c90: five of them
        // in another; every compare true for a NaN).
        auto face = [&](X reach, X t) { return nf::lt(reach, fabsx(t)); };
        if (pue1()) {
            if (face(X(((X(ac[0][2]) * eb[2] + X(ac[0][0]) * eb[0]) + X(ac[0][1]) * eb[1]) + ea[0]), k.ta(0))) return false;
            if (face(X(((X(ac[1][0]) * eb[0] + X(ac[1][1]) * eb[1]) + X(ac[1][2]) * eb[2]) + ea[1]), k.ta(1))) return false;
            if (face(X(((X(ac[2][0]) * eb[0] + X(ac[2][1]) * eb[1]) + X(ac[2][2]) * eb[2]) + ea[2]), k.ta(2))) return false;
            if (face(X(((X(ac[2][0]) * ea[2] + X(ac[1][0]) * ea[1]) + X(ac[0][0]) * ea[0]) + eb[0]), k.tb(0))) return false;
            if (face(X(((X(ac[2][1]) * ea[2] + X(ac[1][1]) * ea[1]) + X(ac[0][1]) * ea[0]) + eb[1]), k.tb(1))) return false;
            if (face(X(((X(ac[2][2]) * ea[2] + X(ac[1][2]) * ea[1]) + X(ac[0][2]) * ea[0]) + eb[2]), k.tb(2))) return false;
        } else {
            if (face(X(((X(ac[0][0]) * eb[0] + X(ac[0][1]) * eb[1]) + X(ac[0][2]) * eb[2]) + ea[0]), k.ta(0))) return false;
            if (face(X(((X(ac[1][0]) * eb[0] + X(ac[1][1]) * eb[1]) + X(ac[1][2]) * eb[2]) + ea[1]), k.ta(1))) return false;
            if (face(X(((X(ac[2][2]) * eb[2] + X(ac[2][0]) * eb[0]) + X(ac[2][1]) * eb[1]) + ea[2]), k.ta(2))) return false;
            if (face(X(((X(ac[0][0]) * ea[0] + X(ac[1][0]) * ea[1]) + X(ac[2][0]) * ea[2]) + eb[0]), k.tb(0))) return false;
            if (face(X(((X(ac[0][1]) * ea[0] + X(ac[1][1]) * ea[1]) + X(ac[2][1]) * ea[2]) + eb[1]), k.tb(1))) return false;
            if (face(X(((X(ac[0][2]) * ea[0] + X(ac[1][2]) * ea[1]) + X(ac[2][2]) * ea[2]) + eb[2]), k.tb(2))) return false;
        }
        // Edge crosses A_i x B_j: |(T.A_p) c_qj - (T.A_q) c_pj| against two
        // pairs of terms, each sum in the compiled order.
        auto apart = [&](int p, int pc, int q, int qc, X r) {
            return nf::lt(r, fabsx(k.ta(p) * c[pc / 3][pc % 3] - k.ta(q) * c[qc / 3][qc % 3]));
        };
        auto t = [&](int ij, int e, const float* ext) { return X(ac[ij / 3][ij % 3]) * ext[e]; };
        if (apart(2, 3, 1, 6, (t(2, 1, eb) + t(1, 2, eb)) + (t(6, 1, ea) + t(3, 2, ea)))) return false;
        if (apart(2, 4, 1, 7, (t(2, 0, eb) + t(0, 2, eb)) + (t(7, 1, ea) + t(4, 2, ea)))) return false;
        if (apart(2, 5, 1, 8, (t(8, 1, ea) + t(5, 2, ea)) + (t(0, 1, eb) + t(1, 0, eb)))) return false;
        if (apart(0, 6, 2, 0, (t(0, 2, ea) + t(6, 0, ea)) + (t(5, 1, eb) + t(4, 2, eb)))) return false;
        if (apart(0, 7, 2, 1, (t(1, 2, ea) + t(7, 0, ea)) + (t(5, 0, eb) + t(3, 2, eb)))) return false;
        if (apart(0, 8, 2, 2, (t(3, 1, eb) + t(4, 0, eb)) + (t(2, 2, ea) + t(8, 0, ea)))) return false;
        if (apart(1, 0, 0, 3, (t(0, 1, ea) + t(3, 0, ea)) + (t(7, 2, eb) + t(8, 1, eb)))) return false;
        if (apart(1, 1, 0, 4, (t(1, 1, ea) + t(4, 0, ea)) + (t(6, 2, eb) + t(8, 0, eb)))) return false;
        if (apart(1, 2, 0, 5, (t(2, 1, ea) + t(5, 0, ea)) + (t(6, 1, eb) + t(7, 0, eb)))) return false;
        return true;
    }

    // One axis of GetCollisionAndFree: overlap s = |pT| - R must be <= 0;
    // if the move v has a component vn along the axis, the distance along v
    // that separates the boxes on it: -s / |vn| when v moves the boxes apart
    // on it, (2R + s) / |vn| otherwise; the smallest goes to +0x10 with the
    // axis (sign by side) as the direction. `odd`: the compiled code of one
    // axis (A2 x B1) tests |pT vn| > 1e-5 and the sign of vn alone, with vn
    // unrounded.
    template <class DirFn>
    static bool free_axis(ObbView& a, float pT, float R, X vn, DirFn dir, bool odd = false) {
        const X s = fabsx(X(pT)) - R;
        const float fs = F(s);
        if (s > X(0.0f)) return false;
        const float fvn = F(vn);
        const X avn = fabsx(vn);
        X t;
        if (!odd) {
            if (!above(avn, 1e-5)) return true;
            if (X(fvn) * pT > X(0.0f))
                t = Fp::neg(X(fs) / avn);
            else
                t = ((X(R) + R) + fs) / avn;
        } else {
            if (!above(fabsx(X(pT) * vn), 1e-5)) return true;
            if (vn > X(0.0f))
                t = Fp::neg(X(fs) / avn);
            else
                t = ((X(R) + R) + fs) / avn;
        }
        if (nf::lt(t, X(a.pen))) {  // PUE1 0x100383a0: true for a NaN
            a.pen = F(t);
            dir(pT > 0);
        }
        return true;
    }
    // A face axis's free direction: the axis, or its negation (rounded).
    static void face_dir(ObbView& a, const float* u, bool positive) {
        if (positive)
            mov96(&a.dir, u);
        else
            a.dir = {F(Fp::neg(X(u[0]))), F(Fp::neg(X(u[1]))), F(Fp::neg(X(u[2])))};
    }
    // v . (-u): ((-u.z) v.z + (-u.y) v.y) + (-u.x) v.x
    static X neg_dot(const float* u, const CcCoord3d& v) {
        return (Fp::neg(X(u[2])) * v.z + Fp::neg(X(u[1])) * v.y) + Fp::neg(X(u[0])) * v.x;
    }
    static X vdot(const float* u, const CcCoord3d& v) { return (X(u[2]) * v.z + X(u[1]) * v.y) + X(u[0]) * v.x; }
    static void set_dir(ObbView& a, X x, X y, X z) { a.dir = {F(x), F(y), F(z)}; }

    // 0x10037e30 PhOBB::GetCollisionAndFree(PhOBB&, v).
    static bool obb_obb_free(ObbView& a, const ObbView& b, const CcCoord3d& v) {
        BoxPair k;
        k.T[0] = F(X(b.center.x) - a.center.x);
        k.T[1] = F(X(b.center.y) - a.center.y);
        k.T[2] = F(X(b.center.z) - a.center.z);
        {
            const X dist = Fp::sqrt((X(k.T[2]) * k.T[2] + X(k.T[1]) * k.T[1]) + X(k.T[0]) * k.T[0]);
            const X la = Fp::sqrt((X(a.ext.x) * a.ext.x + X(a.ext.y) * a.ext.y) + X(a.ext.z) * a.ext.z);
            const X lb = Fp::sqrt((X(b.ext.x) * b.ext.x + X(b.ext.y) * b.ext.y) + X(b.ext.z) * b.ext.z);
            if (nf::lt(la + lb, dist)) return false;
        }
        a.pen = kFltMax;
        for (int i = 0; i < 3; ++i) k.A[i] = a.rows + 3 * i, k.B[i] = b.rows + 3 * i;
        const float* ea = f3(a.ext);
        const float* eb = f3(b.ext);
        float c[3][3], ac[3][3];
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) c[i][j] = F(dotr(k.B[j], k.A[i])), ac[i][j] = F(fabsx(X(c[i][j])));
        const float* A0 = k.A[0];
        const float* A1 = k.A[1];
        const float* A2 = k.A[2];
        const float* B0 = k.B[0];
        const float* B1 = k.B[1];
        const float* B2 = k.B[2];
        auto t = [&](int i, int j, const float* ext, int e) { return X(ac[i][j]) * ext[e]; };
        // Face axes.
        {
            const X r[6] = {(t(0, 0, eb, 0) + t(0, 2, eb, 2)) + t(0, 1, eb, 1), (t(1, 0, eb, 0) + t(1, 2, eb, 2)) + t(1, 1, eb, 1),
                            (t(2, 2, eb, 2) + t(2, 1, eb, 1)) + t(2, 0, eb, 0), (t(1, 0, ea, 1) + t(0, 0, ea, 0)) + t(2, 0, ea, 2),
                            (t(1, 1, ea, 1) + t(0, 1, ea, 0)) + t(2, 1, ea, 2), (t(1, 2, ea, 1) + t(0, 2, ea, 0)) + t(2, 2, ea, 2)};
            // PUE1 0x100383a0: the last four sums group their terms otherwise
            const X r1[6] = {r[0], r[1], (t(2, 2, eb, 2) + t(2, 0, eb, 0)) + t(2, 1, eb, 1),
                             (t(1, 0, ea, 1) + t(2, 0, ea, 2)) + t(0, 0, ea, 0), (t(1, 1, ea, 1) + t(2, 1, ea, 2)) + t(0, 1, ea, 0),
                             (t(1, 2, ea, 1) + t(2, 2, ea, 2)) + t(0, 2, ea, 0)};
            const float* u[6] = {A0, A1, A2, B0, B1, B2};
            const float own[6] = {ea[0], ea[1], ea[2], eb[0], eb[1], eb[2]};
            for (int f = 0; f < 6; ++f) {
                const float pT = F(dotr(k.T, u[f]));
                const float R = F((pue1() ? r1[f] : r[f]) + own[f]);
                if (!free_axis(a, pT, R, neg_dot(u[f], v), [&](bool pos) { face_dir(a, u[f], pos); })) return false;
            }
        }
        // Edge crosses, each written out in the compiled operand order.
        auto ta = [&](const float* u) { return dotr(k.T, u); };
        {  // A0 x B0
            const float pT = F(ta(A2) * c[1][0] - ta(A1) * c[2][0]);
            const float R = F((t(0, 1, eb, 2) + t(0, 2, eb, 1)) + (t(1, 0, ea, 2) + t(2, 0, ea, 1)));
            const X vn = vdot(A1, v) * c[2][0] - vdot(A2, v) * c[1][0];
            if (!free_axis(a, pT, R, vn, [&](bool pos) {
                    if (pos) set_dir(a, X(A0[1]) * B0[2] - X(A0[2]) * B0[1], X(B0[0]) * A0[2] - X(A0[0]) * B0[2], X(A0[0]) * B0[1] - X(B0[0]) * A0[1]);
                    else set_dir(a, X(B0[1]) * A0[2] - X(A0[1]) * B0[2], X(A0[0]) * B0[2] - X(B0[0]) * A0[2], X(B0[0]) * A0[1] - X(A0[0]) * B0[1]);
                }))
                return false;
        }
        {  // A0 x B1
            const float pT = F(ta(A2) * c[1][1] - ta(A1) * c[2][1]);
            const float R = F((t(0, 2, eb, 0) + t(0, 0, eb, 2)) + (t(1, 1, ea, 2) + t(2, 1, ea, 1)));
            const X vn = vdot(A1, v) * c[2][1] - vdot(A2, v) * c[1][1];
            if (!free_axis(a, pT, R, vn, [&](bool pos) {
                    if (pos) set_dir(a, X(B1[2]) * A0[1] - X(A0[2]) * B1[1], X(A0[2]) * B1[0] - X(B1[2]) * A0[0], X(B1[1]) * A0[0] - X(B1[0]) * A0[1]);
                    else set_dir(a, X(B1[1]) * A0[2] - X(B1[2]) * A0[1], X(A0[0]) * B1[2] - X(B1[0]) * A0[2], X(B1[0]) * A0[1] - X(B1[1]) * A0[0]);
                }))
                return false;
        }
        {  // A0 x B2
            const float pT = F(ta(A2) * c[1][2] - ta(A1) * c[2][2]);
            const float R = F((t(0, 1, eb, 0) + t(0, 0, eb, 1)) + (t(1, 2, ea, 2) + t(2, 2, ea, 1)));
            const X vn = vdot(A1, v) * c[2][2] - vdot(A2, v) * c[1][2];
            if (!free_axis(a, pT, R, vn, [&](bool pos) {
                    if (pos) set_dir(a, X(A0[1]) * B2[2] - X(B2[1]) * A0[2], X(B2[0]) * A0[2] - X(A0[0]) * B2[2], X(B2[1]) * A0[0] - X(B2[0]) * A0[1]);
                    else set_dir(a, X(B2[1]) * A0[2] - X(B2[2]) * A0[1], X(A0[0]) * B2[2] - X(B2[0]) * A0[2], X(B2[0]) * A0[1] - X(A0[0]) * B2[1]);
                }))
                return false;
        }
        {  // A1 x B0
            const float pT = F(ta(A0) * c[2][0] - ta(A2) * c[0][0]);
            const float R = F((t(1, 1, eb, 2) + t(1, 2, eb, 1)) + (t(0, 0, ea, 2) + t(2, 0, ea, 0)));
            const X vn = vdot(A2, v) * c[0][0] - vdot(A0, v) * c[2][0];
            if (!free_axis(a, pT, R, vn, [&](bool pos) {
                    if (pos) set_dir(a, X(A1[1]) * B0[2] - X(A1[2]) * B0[1], X(B0[0]) * A1[2] - X(B0[2]) * A1[0], X(A1[0]) * B0[1] - X(A1[1]) * B0[0]);
                    else set_dir(a, X(A1[2]) * B0[1] - X(B0[2]) * A1[1], X(B0[2]) * A1[0] - X(A1[2]) * B0[0], X(A1[1]) * B0[0] - X(A1[0]) * B0[1]);
                }))
                return false;
        }
        {  // A1 x B1
            const float pT = F(ta(A0) * c[2][1] - ta(A2) * c[0][1]);
            const float R = F((t(1, 2, eb, 0) + t(1, 0, eb, 2)) + (t(0, 1, ea, 2) + t(2, 1, ea, 0)));
            const X vn = vdot(A2, v) * c[0][1] - vdot(A0, v) * c[2][1];
            if (!free_axis(a, pT, R, vn, [&](bool pos) {
                    if (pos) set_dir(a, X(A1[1]) * B1[2] - X(A1[2]) * B1[1], X(B1[0]) * A1[2] - X(A1[0]) * B1[2], X(A1[0]) * B1[1] - X(B1[0]) * A1[1]);
                    else set_dir(a, X(B1[1]) * A1[2] - X(A1[1]) * B1[2], X(A1[0]) * B1[2] - X(B1[0]) * A1[2], X(B1[0]) * A1[1] - X(A1[0]) * B1[1]);
                }))
                return false;
        }
        {  // A1 x B2
            const float pT = F(ta(A0) * c[2][2] - ta(A2) * c[0][2]);
            const float R = F((t(1, 1, eb, 0) + t(1, 0, eb, 1)) + (t(0, 2, ea, 2) + t(2, 2, ea, 0)));
            const X vn = vdot(A2, v) * c[0][2] - vdot(A0, v) * c[2][2];
            if (!free_axis(a, pT, R, vn, [&](bool pos) {
                    if (pos) set_dir(a, X(B2[2]) * A1[1] - X(A1[2]) * B2[1], X(A1[2]) * B2[0] - X(B2[2]) * A1[0], X(B2[1]) * A1[0] - X(B2[0]) * A1[1]);
                    else set_dir(a, X(B2[1]) * A1[2] - X(B2[2]) * A1[1], X(A1[0]) * B2[2] - X(B2[0]) * A1[2], X(B2[0]) * A1[1] - X(B2[1]) * A1[0]);
                }))
                return false;
        }
        {  // A2 x B0
            const float pT = F(ta(A1) * c[0][0] - ta(A0) * c[1][0]);
            const float R = F((t(2, 1, eb, 2) + t(2, 2, eb, 1)) + (t(1, 0, ea, 0) + t(0, 0, ea, 1)));
            const X vn = vdot(A0, v) * c[1][0] - vdot(A1, v) * c[0][0];
            if (!free_axis(a, pT, R, vn, [&](bool pos) {
                    if (pos) set_dir(a, X(A2[1]) * B0[2] - X(B0[1]) * A2[2], X(B0[0]) * A2[2] - X(A2[0]) * B0[2], X(B0[1]) * A2[0] - X(B0[0]) * A2[1]);
                    else set_dir(a, X(B0[1]) * A2[2] - X(B0[2]) * A2[1], X(A2[0]) * B0[2] - X(B0[0]) * A2[2], X(B0[0]) * A2[1] - X(A2[0]) * B0[1]);
                }))
                return false;
        }
        {  // A2 x B1 (the odd one)
            const float pT = F(ta(A1) * c[0][1] - ta(A0) * c[1][1]);
            const float R = F((t(2, 0, eb, 2) + t(2, 2, eb, 0)) + (t(1, 1, ea, 0) + t(0, 1, ea, 1)));
            const X vn = vdot(A0, v) * c[1][1] - vdot(A1, v) * c[0][1];
            if (!free_axis(a, pT, R, vn, [&](bool pos) {
                    if (pos) set_dir(a, X(A2[1]) * B1[2] - X(A2[2]) * B1[1], X(B1[0]) * A2[2] - X(B1[2]) * A2[0], X(A2[0]) * B1[1] - X(A2[1]) * B1[0]);
                    else set_dir(a, X(A2[2]) * B1[1] - X(B1[2]) * A2[1], X(B1[2]) * A2[0] - X(A2[2]) * B1[0], X(A2[1]) * B1[0] - X(A2[0]) * B1[1]);
                }, true))
                return false;
        }
        {  // A2 x B2
            const float pT = F(ta(A1) * c[0][2] - ta(A0) * c[1][2]);
            const float R = F((t(2, 0, eb, 1) + t(2, 1, eb, 0)) + (t(1, 2, ea, 0) + t(0, 2, ea, 1)));
            const X vn = vdot(A0, v) * c[1][2] - vdot(A1, v) * c[0][2];
            if (!free_axis(a, pT, R, vn, [&](bool pos) {
                    if (pos) set_dir(a, X(A2[1]) * B2[2] - X(A2[2]) * B2[1], X(B2[0]) * A2[2] - X(A2[0]) * B2[2], X(A2[0]) * B2[1] - X(B2[0]) * A2[1]);
                    else set_dir(a, X(B2[1]) * A2[2] - X(A2[1]) * B2[2], X(A2[0]) * B2[2] - X(B2[0]) * A2[2], X(B2[0]) * A2[1] - X(A2[0]) * B2[1]);
                }))
                return false;
        }
        normalize_xyz(f3(a.dir));
        return true;
    }

    // ---- PhCollidedPolyList ---------------------------------------------

    // 0x10032f10 GetAvgNormal: the normals summed on the x87 stack (each
    // fadds rounds to the precision control), squared length (z^2 + y^2) +
    // x^2 of the unrounded sums; unchanged (the stored sums) when exactly 1.
    // Else 1/sqrt: x from the unrounded factor and sum, y and z from the
    // stored float factor and sums. An empty list gives 0 * inf = NaN.
    static CcCoord3d avg_normal(const CollidedPolyList& l) {
        X x = X(0.0f), y = X(0.0f), z = X(0.0f);
        for (const CollidedPoly* p = l.head; p; p = p->next) {
            x = x + X(p->normal.x);
            y = y + X(p->normal.y);
            z = z + X(p->normal.z);
        }
        const float fx = F(x), fy = F(y), fz = F(z);
        const X len2 = (z * z + y * y) + x * x;
        if (same(len2, X(1.0f))) return {fx, fy, fz};  // PUE1 0x100334d0: also a NaN
        const X inv = X(1.0f) / Fp::sqrt(len2);
        const float finv = F(inv);
        return {F(inv * x), F(X(finv) * fy), F(X(finv) * fz)};
    }

    // 0x10032bb0 GetCollision(a, b): the nearest poly the segment a -> b
    // enters from its front side, t in [0, 1) (from 1.0, strictly nearer).
    // Every poly's +0x80 is cleared, then set on each poly that became the
    // nearest so far. On a hit, +0x10 = its normal (+0x44) and +0x1c = t.
    // A poly: w = a - v0 (rounded), in front (w.n >= 0, NaN passes); the
    // segment crosses the plane: |d.n| / 2 > |d.n / 2 + w.n| (d = b - a,
    // rounded; w.n stored to float); t = -(w.n / d.n); then three edge tests,
    // each rejecting when q has the sign of s and lies beyond it.
    static bool edge_out(X q, float s) {
        return (q > X(0.0f) && q > X(s)) || (nf::lt(q, X(0.0f)) && nf::lt(q, X(s)));  // PUE1: a NaN q is out
    }
    static bool list_segment(CollidedPolyList& l, const CcCoord3d& a, const CcCoord3d& b) {
        const float D[3] = {F(X(b.x) - a.x), F(X(b.y) - a.y), F(X(b.z) - a.z)};
        float best = 1.0f;
        bool hit = false;
        for (CollidedPoly* p = l.head; p; p = p->next) p->hit = false;
        for (CollidedPoly* p = l.head; p; p = p->next) {
            const float w[3] = {F(X(a.x) - p->v0.x), F(X(a.y) - p->v0.y), F(X(a.z) - p->v0.z)};
            const float* n = f3(p->normal);
            // PUE1 0x100331b0: w.z unrounded here; a NaN w.n is behind, t rounded
            const X dw = ((pue1() ? X(a.z) - p->v0.z : X(w[2])) * n[2] + X(w[1]) * n[1]) + X(w[0]) * n[0];
            const float dwf = F(dw);
            if (nf::lt(dw, X(0.0f))) continue;
            const X dd = (X(D[2]) * n[2] + X(D[1]) * n[1]) + X(D[0]) * n[0];
            if (!(fabsx(dd) * X(0.5) > fabsx(X(0.5) * dd + dwf))) continue;
            const X t = pue1() ? X(F(Fp::neg(X(dwf) / dd))) : Fp::neg(X(dwf) / dd);
            if (!nf::lt(t, X(best))) continue;
            const float* e1 = f3(p->e1);
            const float* e12 = f3(p->e12);
            {  // e1 x d against e12
                const X x = X(D[2]) * e1[1] - X(D[1]) * e1[2], y = X(D[0]) * e1[2] - X(D[2]) * e1[0],
                        z = X(D[1]) * e1[0] - X(D[0]) * e1[1];
                const float s = F((z * e12[2] + y * e12[1]) + x * e12[0]);
                if (edge_out((z * w[2] + y * w[1]) + x * w[0], s)) continue;
            }
            {  // e12 x d against e1
                const X x = X(D[2]) * e12[1] - X(D[1]) * e12[2], y = X(D[0]) * e12[2] - X(D[2]) * e12[0],
                        z = X(D[1]) * e12[0] - X(D[0]) * e12[1];
                const float s = F((z * e1[2] + y * e1[1]) + x * e1[0]);
                if (edge_out((z * w[2] + y * w[1]) + x * w[0], s)) continue;
            }
            {  // (e12 - e1) x d, rounded, against e1
                const X ux = X(e12[0]) - e1[0], uy = X(e12[1]) - e1[1], uz = X(e12[2]) - e1[2];
                const float k[3] = {F(uy * D[2] - uz * D[1]), F(uz * D[0] - ux * D[2]), F(ux * D[1] - uy * D[0])};
                const X k2 = pue1() ? ux * D[1] - uy * D[0] : X(k[2]);  // PUE1: z kept
                const float s = F((k2 * e1[2] + X(k[1]) * e1[1]) + X(k[0]) * e1[0]);
                if (edge_out((k2 * w[2] + X(k[1]) * w[1]) + X(k[0]) * w[0], s)) continue;  // 0x10005230
            }
            best = F(t);
            hit = true;
            mov96(&l.normal, &p->normal);
            p->hit = true;
        }
        if (hit) l.t = best;
        return hit;
    }

    // 0x1002f560 GetPlaneCollisionAndFree(box, v): for every poly whose
    // plane (area normal +0x38 through v0) is within the box's reach
    // (box_reach, +1e-6), the distance along v that takes the box off the
    // plane's far side: (reach - dist) / vn towards the normal (vn > 0),
    // (-reach - dist) / vn away from it, vn = -(n.v); FLT_MAX when
    // |vn| <= 1e-5 or the quotient isn't below FLT_MAX. It goes to the poly's
    // +0x84; +0x10 gets the signed normal when computed (else keeps the last
    // one, even a previous call's); the largest and smallest distances with
    // that direction and poly to +0x20/+0x28/+0x40 and +0x24/+0x34/+0x44.
    // Counted polys get +0x80 and +0x0c; returns +0x0c > 0.
    static int list_plane_free(CollidedPolyList& l, const ObbView& o, const CcCoord3d& v) {
        l.poly_max = nullptr, l.poly_min = nullptr;
        l.hits = 0;
        l.free_max = 0.0f, l.free_min = kFltMax;
        for (CollidedPoly* p = l.head; p; p = p->next) {
            p->hit = false;
            const X dx = X(p->v0.x) - o.center.x, dy = X(p->v0.y) - o.center.y, dz = X(p->v0.z) - o.center.z;
            const float* n = f3(p->area_normal);
            const float dist = F((X(n[2]) * dz + X(n[1]) * dy) + X(n[0]) * dx);
            const float reach = F(box_reach(n, o));
            if (X(dist) > X(reach)) continue;
            const float nreach = F(Fp::neg(X(reach)));
            if (nf::lt(X(dist), X(nreach))) continue;  // PUE1 0x1002fb70: true for a NaN
            const X vn = Fp::neg((X(n[1]) * v.y + X(n[2]) * v.z) + X(n[0]) * v.x);
            float f = kFltMax;
            if (above(fabsx(vn), 1e-5)) {
                static volatile float kOne = 1.0f, kMinusOne = -1.0f;  // not folded: n * 1 quietens a NaN
                X k, sg;
                if (vn > X(0.0f))
                    k = (X(reach) - dist) / vn, sg = kOne;
                else
                    k = (X(nreach) - dist) / vn, sg = kMinusOne;
                if (nf::lt(k, X(kFltMax))) {
                    l.normal = {F(X(n[0]) * sg), F(X(n[1]) * sg), F(X(n[2]) * sg)};
                    f = F(k);
                }
            }
            mov32(&p->free, &f);
            if (f > l.free_max) {
                mov32(&l.free_max, &f);
                l.poly_max = p;
                mov96(&l.dir_max, &l.normal);
            }
            if (nf::lt(f, l.free_min)) {
                mov32(&l.free_min, &f);
                l.poly_min = p;
                mov96(&l.dir_min, &l.normal);
            }
            p->hit = true;
            ++l.hits;
        }
        return l.hits > 0;
    }

    // 0x1002cdd0 GetCollision(box, all): the box against every poly by
    // separating axes, as PhOBB::TraceBspNode but compiled differently: the
    // poly's plane first (area normal n = +0x38; dist n.d with d = v0 -
    // centre rounded, reach (|n.A0| ex + |n.A1| ey) + |n.A2| ez + 1e-6 with
    // n.A0 unrounded), then the three box axes (tri_overlaps), then the nine
    // crosses Aj x edge, whose box reaches use the edges' stored (rounded)
    // dot products with the axes and whose offset is the rounded n.Aj.
    // Without `all`: 1 at the first poly that collides. With it: each
    // colliding poly gets +0x80 and counts in +0x0c; if any did, the others
    // are deleted. Returns +0x0c > 0.
    static bool cross_apart(const float* A, const float* E, const float* d, float an, bool plus, float R) {
        const X cx = X(A[1]) * E[2] - X(A[2]) * E[1];
        const X cy = X(A[2]) * E[0] - X(A[0]) * E[2];
        const X cz = X(A[0]) * E[1] - X(A[1]) * E[0];
        const X pp = (cz * d[2] + cy * d[1]) + cx * d[0];
        const float q = F(plus ? X(an) + pp : pp - an);
        if (pp > X(R) && q > R) return true;
        const float nR = F(Fp::neg(X(R)));
        return nf::lt(pp, X(nR)) && nf::lt(q, nR);
    }
    static int list_obb(CollidedPolyList& l, const ObbView& o, bool all) {
        const float* A[3] = {o.rows, o.rows + 3, o.rows + 6};
        const float ex = o.ext.x, ey = o.ext.y, ez = o.ext.z;
        l.hits = 0;
        for (CollidedPoly* p = l.head; p; p = p->next) {
            p->hit = false;
            const float* n = f3(p->area_normal);
            const float d[3] = {F(X(p->v0.x) - o.center.x), F(X(p->v0.y) - o.center.y), F(X(p->v0.z) - o.center.z)};
            const X dn = dotr(n, d);
            // PUE1 0x1002d290: the axes' dot products (z + y) + x from a stored x
            // product, the reach summed (y + z) + x unrounded, a NaN beyond -reach
            const bool zx = pue1();
            auto dotA = [zx](const float* e, const float* a) { return zx ? zyx(a, e) : dotr(e, a); };
            const X a0u = dotA(n, A[0]);
            const float a0 = F(a0u);
            float a1, a2;
            X reach;
            if (zx) {
                const X a1u = dotA(n, A[1]), a2u = dotA(n, A[2]);
                a1 = F(a1u), a2 = F(a2u);
                reach = ((fabsx(a1u) * ey + fabsx(a2u) * ez) + fabsx(a0u) * ex) + kEps;
            } else {
                a2 = F(dotr(n, A[2])), a1 = F(dotr(n, A[1]));
                reach = ((fabsx(a0u) * ex + fabsx(X(a1)) * ey) + fabsx(X(a2)) * ez) + kEps;
            }
            if (dn > reach || nf::lt(dn, Fp::neg(reach))) continue;
            const float* e1 = f3(p->e1);
            const float* e12 = f3(p->e12);
            if (!tri_overlaps(F(dotr(d, A[0])), e1, e12, A[0], ex, zx)) continue;
            if (!tri_overlaps(F(dotr(d, A[1])), e1, e12, A[1], ey, zx)) continue;
            if (!tri_overlaps(F(dotr(d, A[2])), e1, e12, A[2], ez, zx)) continue;
            // the edges' dot products with the axes, as stored (PUE1: with A0
            // unrounded in the A1 crosses' reaches)
            const X e1a0x = dotA(e1, A[0]), e12a0x = dotA(e12, A[0]);
            const float e1a0 = F(e1a0x), e12a0 = F(e12a0x);
            const float e1a1 = F(dotA(e1, A[1])), e12a1 = F(dotA(e12, A[1]));
            const float e1a2 = F(dotA(e1, A[2])), e12a2 = F(dotA(e12, A[2]));
            const float e2[3] = {F(X(e12[0]) - e1[0]), F(X(e12[1]) - e1[1]), F(X(e12[2]) - e1[2])};
            auto e2dot = [&](const float* a) { return (X(e2[0]) * a[0] + X(a[2]) * e2[2]) + X(a[1]) * e2[1]; };
            auto R = [](const X& u, float eu, const X& w, float ew) { return F((u * eu + w * ew) + kEps); };
            // A0 x (e1, e12, e2)
            if (cross_apart(A[0], e1, d, a0, true, R(fabsx(X(e1a1)), ez, fabsx(X(e1a2)), ey))) continue;
            if (cross_apart(A[0], e12, d, a0, false, R(fabsx(X(e12a1)), ez, fabsx(X(e12a2)), ey))) continue;
            const float e2a1 = F(e2dot(A[1])), e2a2 = F(fabsx(e2dot(A[2])));
            if (cross_apart(A[0], e2, d, a0, false, R(fabsx(X(e2a1)), ez, X(e2a2), ey))) continue;
            // A1 x (e1, e12, e2)
            if (cross_apart(A[1], e1, d, a1, true, R(fabsx(zx ? e1a0x : X(e1a0)), ez, fabsx(X(e1a2)), ex))) continue;
            if (cross_apart(A[1], e12, d, a1, false, R(fabsx(zx ? e12a0x : X(e12a0)), ez, fabsx(X(e12a2)), ex))) continue;
            const X e2a0u = fabsx(e2dot(A[0]));
            const float e2a0 = F(e2a0u);
            if (cross_apart(A[1], e2, d, a1, false, R(e2a0u, ez, X(e2a2), ex))) continue;
            // A2 x (e1, e12, e2)
            if (cross_apart(A[2], e1, d, a2, true, R(fabsx(X(e1a1)), ex, fabsx(X(e1a0)), ey))) continue;
            if (cross_apart(A[2], e12, d, a2, false, R(fabsx(X(e12a1)), ex, fabsx(X(e12a0)), ey))) continue;
            if (cross_apart(A[2], e2, d, a2, false, R(fabsx(X(e2a1)), ex, X(e2a0), ey))) continue;
            if (!all) return 1;
            p->hit = true;
            ++l.hits;
        }
        if (all && l.hits)
            for (CollidedPoly *p = l.head, *next; p; p = next) {
                next = p->next;
                if (!p->hit) vdelete(p);
            }
        return l.hits > 0;
    }

    // 0x1002daf0 GetCollisionAndFree(box, all, v): the separating-axis test
    // of GetCollision(box, all), and on each axis the distance along v that
    // separates the box from the poly; the smallest over the axes (from
    // FLT_MAX) goes to the poly's +0x84 and the list's +0x10 has its
    // direction (axis x the side, or the last one set: it is not cleared
    // between polys), copied to the poly's +0x68. Largest and smallest over
    // the polys as GetPlaneCollisionAndFree. With `all` and any poly
    // colliding, the others are deleted. Returns +0x0c > 0.
    //
    // The plane axis is GetPlaneCollisionAndFree's (with d = v0 - centre
    // rounded and the reach of GetCollision(box)); on a box axis, v.axis is
    // rounded and the projections' min may stay unrounded; on a cross, v.axis
    // is unrounded and so is the cross's z for the offset (rounded only for
    // A0 x e2), and A0 x e1 sums v.axis in its own order.
    static void take_free(CollidedPolyList& l, float& best, const X& k, const X& s, const float* c) {
        if (!nf::lt(k, X(best))) return;  // PUE1 0x1002e060: a NaN is taken
        l.normal = {F(X(c[0]) * s), F(X(c[1]) * s), F(X(c[2]) * s)};
        best = F(k);
    }
    static X plus_one() {  // not folded: c * 1 quietens a NaN
        static volatile float k = 1.0f;
        return k;
    }
    static X minus_one() {
        static volatile float k = -1.0f;
        return k;
    }
    static bool box_axis_free(CollidedPolyList& l, float& best, const float* Aj, float Ej, const float* d,
                              const float* e1, const float* e12, const CcCoord3d& v, float& e1a, float& e12a) {
        const float pv0 = F(dotr(d, Aj));
        const X q1 = pue1() ? zyx(Aj, e1) : dotr(e1, Aj);  // PUE1: as list_obb
        e1a = F(q1);
        const float pv1 = F(q1 + pv0);
        const X q2 = pue1() ? zyx(Aj, e12) : dotr(e12, Aj);
        e12a = F(q2);
        const X pv2 = q2 + pv0;
        X mn;
        float mx;
        if (pv0 > pv1) {
            if (X(pv0) > pv2)
                mx = pv0, mn = nf::lt(X(pv1), pv2) ? X(pv1) : pv2;
            else
                mx = F(pv2), mn = pv1;
        } else {
            if (X(pv1) > pv2)
                mx = pv1, mn = nf::lt(pv2, X(pv0)) ? pv2 : X(pv0);
            else
                mx = F(pv2), mn = pv0;
        }
        if (mn > X(Ej)) return false;
        const float nE = F(Fp::neg(X(Ej)));
        if (nf::lt(mx, nE)) return false;
        const X vn = Fp::neg((X(Aj[0]) * v.x + X(Aj[2]) * v.z) + X(Aj[1]) * v.y);
        const float vnf = F(vn);
        if (above(fabsx(vn), 1e-5)) {
            if (vnf > 0.0f)
                take_free(l, best, (X(Ej) - mn) / vnf, plus_one(), Aj);
            else
                take_free(l, best, (X(nE) - mx) / vnf, minus_one(), Aj);
        }
        return true;
    }
    static bool cross_free(CollidedPolyList& l, float& best, const float* Aj, const float* E, const float* d, X aj,
                           bool plus, float R, bool cz_rounded, bool xzy, const CcCoord3d& v) {
        float c[3];
        c[0] = F(X(Aj[1]) * E[2] - X(Aj[2]) * E[1]);
        c[1] = F(X(Aj[2]) * E[0] - X(Aj[0]) * E[2]);
        const X czu = X(Aj[0]) * E[1] - X(Aj[1]) * E[0];
        c[2] = F(czu);
        const X pp = ((cz_rounded ? X(c[2]) : czu) * d[2] + X(c[1]) * d[1]) + X(c[0]) * d[0];
        const float q = F(plus ? aj + pp : pp - aj);
        float mn, mx;
        if (pp > X(q))
            mx = F(pp), mn = q;
        else
            mn = F(pp), mx = q;
        if (mn > R) return false;
        const float nR = F(Fp::neg(X(R)));
        if (nf::lt(mx, nR)) return false;
        const X vn = Fp::neg(xzy ? (X(c[0]) * v.x + X(c[2]) * v.z) + X(c[1]) * v.y
                                 : (X(c[2]) * v.z + X(c[1]) * v.y) + X(c[0]) * v.x);
        if (above(fabsx(vn), 1e-5)) {
            if (vn > X(0.0f))
                take_free(l, best, (X(R) - mn) / vn, plus_one(), c);
            else
                take_free(l, best, (X(nR) - mx) / vn, minus_one(), c);
        }
        return true;
    }
    static int list_free(CollidedPolyList& l, const ObbView& o, bool all, const CcCoord3d& v) {
        const float* A[3] = {o.rows, o.rows + 3, o.rows + 6};
        const float ex = o.ext.x, ey = o.ext.y, ez = o.ext.z;
        l.poly_max = nullptr, l.poly_min = nullptr;
        l.hits = 0;
        l.free_max = 0.0f, l.free_min = kFltMax;
        for (CollidedPoly* p = l.head; p; p = p->next) {
            p->hit = false;
            const float* n = f3(p->area_normal);
            const float d[3] = {F(X(p->v0.x) - o.center.x), F(X(p->v0.y) - o.center.y), F(X(p->v0.z) - o.center.z)};
            const float dist = F(dotr(n, d));
            // PUE1 0x1002e060: the axes' dot products as list_obb's
            const bool zx = pue1();
            float a0, a1, a2, reach;
            X a1u = 0, a2u = 0;  // PUE1: A1's and A2's first crosses add these unrounded
            if (zx) {
                const X a0u = zyx(A[0], n);
                a1u = zyx(A[1], n), a2u = zyx(A[2], n);
                a0 = F(a0u), a1 = F(a1u), a2 = F(a2u);
                reach = F(((fabsx(a1u) * ey + fabsx(a2u) * ez) + fabsx(a0u) * ex) + kEps);
            } else {
                a2 = F(dotr(n, A[2])), a1 = F(dotr(n, A[1]));
                const X a0u = dotr(n, A[0]);
                a0 = F(a0u);
                reach = F(((fabsx(a0u) * ex + fabsx(X(a1)) * ey) + fabsx(X(a2)) * ez) + kEps);
            }
            if (dist > reach) continue;
            const float nreach = F(Fp::neg(X(reach)));
            if (nf::lt(dist, nreach)) continue;
            float best = kFltMax;
            {  // the plane
                const X vn = Fp::neg((X(n[0]) * v.x + X(n[2]) * v.z) + X(n[1]) * v.y);
                if (above(fabsx(vn), 1e-5)) {
                    if (vn > X(0.0f))
                        take_free(l, best, (X(reach) - dist) / vn, plus_one(), n);
                    else
                        take_free(l, best, (X(nreach) - dist) / vn, minus_one(), n);
                }
            }
            const float* e1 = f3(p->e1);
            const float* e12 = f3(p->e12);
            float e1a0, e12a0, e1a1, e12a1, e1a2, e12a2;
            if (!box_axis_free(l, best, A[0], ex, d, e1, e12, v, e1a0, e12a0)) continue;
            if (!box_axis_free(l, best, A[1], ey, d, e1, e12, v, e1a1, e12a1)) continue;
            if (!box_axis_free(l, best, A[2], ez, d, e1, e12, v, e1a2, e12a2)) continue;
            const float e2[3] = {F(X(e12[0]) - e1[0]), F(X(e12[1]) - e1[1]), F(X(e12[2]) - e1[2])};
            auto e2dot = [&](const float* a) { return (X(e2[0]) * a[0] + X(a[2]) * e2[2]) + X(a[1]) * e2[1]; };
            auto R = [](const X& u, float eu, const X& w, float ew) { return F((u * eu + w * ew) + kEps); };
            if (!cross_free(l, best, A[0], e1, d, a0, true, R(fabsx(X(e1a1)), ez, fabsx(X(e1a2)), ey), false, !zx, v)) continue;
            if (!cross_free(l, best, A[0], e12, d, a0, false, R(fabsx(X(e12a1)), ez, fabsx(X(e12a2)), ey), false, false, v))
                continue;
            const float e2a1 = F(e2dot(A[1])), e2a2 = F(fabsx(e2dot(A[2])));
            if (!cross_free(l, best, A[0], e2, d, a0, false, R(fabsx(X(e2a1)), ez, X(e2a2), ey), true, false, v)) continue;
            // PUE1: A0's dot products unrounded here
            const X r1a = fabsx(zx ? zyx(A[0], e1) : X(e1a0)), r12a = fabsx(zx ? zyx(A[0], e12) : X(e12a0));
            if (!cross_free(l, best, A[1], e1, d, zx ? a1u : X(a1), true, R(r1a, ez, fabsx(X(e1a2)), ex), false, false, v)) continue;
            if (!cross_free(l, best, A[1], e12, d, a1, false, R(r12a, ez, fabsx(X(e12a2)), ex), false, false, v))
                continue;
            const X e2a0u = fabsx(e2dot(A[0]));
            const float e2a0 = F(e2a0u);
            if (!cross_free(l, best, A[1], e2, d, a1, false, R(e2a0u, ez, X(e2a2), ex), false, false, v)) continue;
            if (!cross_free(l, best, A[2], e1, d, zx ? a2u : X(a2), true, R(fabsx(X(e1a1)), ex, fabsx(X(e1a0)), ey), false, false, v)) continue;
            if (!cross_free(l, best, A[2], e12, d, a2, false, R(fabsx(X(e12a1)), ex, fabsx(X(e12a0)), ey), false, false, v))
                continue;
            if (!cross_free(l, best, A[2], e2, d, a2, false, R(fabsx(X(e2a1)), ex, X(e2a0), ey), false, false, v)) continue;
            mov32(&p->free, &best);
            mov96(&p->free_dir, &l.normal);
            if (best > l.free_max) {
                mov32(&l.free_max, &best);
                l.poly_max = p;
                mov96(&l.dir_max, &l.normal);
            }
            if (nf::lt(best, l.free_min)) {
                mov32(&l.free_min, &best);
                l.poly_min = p;
                mov96(&l.dir_min, &l.normal);
            }
            p->hit = true;
            ++l.hits;
        }
        if (all && l.hits)
            for (CollidedPoly *p = l.head, *next; p; p = next) {
                next = p->next;
                if (!p->hit) vdelete(p);
            }
        return l.hits > 0;
    }

    // 0x1002f840 GetCollisionAndBestFree(box): for every poly the box
    // overlaps (same 13 separating axes, each compiled with its own rounding),
    // the shortest way out: on each axis the overlap towards either side
    // (cross axes normalised), the smallest over the axes, starting with the
    // plane's (reach - dist) / |n| along n. The poly gets that direction
    // (+0x68), a contact point (+0x74) and +0x80; the list the largest and
    // smallest distances as GetPlaneCollisionAndFree (smallest first) and
    // the count. Returns +0x0c > 0.
    //
    // The contact point depends on the winning axis: the plane, the box
    // corner deepest along n; a box axis, the triangle vertex with the
    // smallest (or, out the negative side, largest) projection; a cross
    // Aj x edge, the point of the triangle edge (from v0) nearest to the box
    // edge along Aj through the corner given by the other two axes.
    // PUE1 0x1002fe50: the same steps, compiled with other roundings. The
    // plane's distance stays unrounded on the x87 stack until an axis beats
    // it (1/|n| is rounded, n summed x, y, z); the dot products with the box
    // axes are zyx's (the x product rounded); A0 x e12 sums its projection
    // x, z, y; the NaN compares that flip are nf::. The contact point rounds
    // y where PT-BR keeps it, and the other way round for x (plane) or t.
    static int list_best_free_pue1(CollidedPolyList& l, const ObbView& o) {
        const float* A[3] = {o.rows, o.rows + 3, o.rows + 6};
        const float E[3] = {o.ext.x, o.ext.y, o.ext.z};
        const float* ctr = f3(o.center);
        l.poly_max = nullptr, l.poly_min = nullptr;
        l.hits = 0;
        l.free_max = 0.0f, l.free_min = kFltMax;
        for (CollidedPoly* p = l.head; p; p = p->next) {
            p->hit = false;
            const float d[3] = {F(X(p->v0.x) - ctr[0]), F(X(p->v0.y) - ctr[1]), F(X(p->v0.z) - ctr[2])};
            const float* n = f3(p->area_normal);
            const float* e1 = f3(p->e1);
            const float* e12 = f3(p->e12);
            const float dist = F((X(n[0]) * d[0] + X(d[2]) * n[2]) + X(d[1]) * n[1]);
            const X a0u = zyx(A[0], n), a1u = zyx(A[1], n), a2u = zyx(A[2], n);
            const float reach = F(((fabsx(a1u) * E[1] + fabsx(a2u) * E[2]) + fabsx(a0u) * E[0]) + kEps);
            if (X(dist) > X(reach)) continue;
            if (Fp::neg(X(reach)) > X(dist)) continue;
            // the plane
            const float inv = F(X(1.0f) / Fp::sqrt((X(n[0]) * n[0] + X(n[1]) * n[1]) + X(n[2]) * n[2]));
            X best = (X(reach) - dist) * inv;
            float dir[3] = {F(X(n[0]) * inv), F(X(n[1]) * inv), F(X(n[2]) * inv)};
            int id = 0, vmin[3] = {0, 0, 0}, vmax[3] = {0, 0, 0};
            bool flip = false;
            auto pv0 = [&](int j) { return F((X(A[j][0]) * d[0] + X(d[2]) * A[j][2]) + X(d[1]) * A[j][1]); };
            auto box = [&](int j, float q0, float q1, float q2) {
                float mn, mx;
                int imn, imx;
                if (q0 > q1) {
                    if (q0 > q2) {
                        mx = q0, imx = 0;
                        if (nf::lt(q1, q2))
                            mn = q1, imn = 1;
                        else
                            mn = q2, imn = 2;
                    } else {
                        mx = q2, imx = 2, mn = q1, imn = 1;
                    }
                } else if (q1 > q2) {
                    mx = q1, imx = 1;
                    if (nf::lt(q2, q0))
                        mn = q2, imn = 2;
                    else
                        mn = q0, imn = 0;
                } else {
                    mx = q2, imx = 2, mn = q0, imn = 0;
                }
                vmin[j] = imn, vmax[j] = imx;
                if (mn > E[j]) return false;
                if (nf::lt(X(mx), Fp::neg(X(E[j])))) return false;
                const float pos = F(X(E[j]) - mn);
                const X neg = X(mx) + E[j];
                if (nf::lt(X(pos), neg)) {
                    if (nf::lt(X(pos), best)) best = pos, mov96(dir, A[j]), id = j + 1, flip = false;
                } else if (nf::lt(neg, best)) {
                    best = F(neg);
                    for (int k = 0; k < 3; ++k) dir[k] = F(X(A[j][k]) * minus_one());
                    id = j + 1, flip = true;
                }
                return true;
            };
            bool out = false;
            for (int j = 0; j < 3 && !out; ++j) {
                const float q0 = pv0(j);
                out = !box(j, q0, F(zyx(A[j], e1) + q0), F(zyx(A[j], e12) + q0));
            }
            if (out) continue;
            // the crosses Aj x edge: their box reaches
            const float e2[3] = {F(X(e12[0]) - e1[0]), F(X(e12[1]) - e1[1]), F(X(e12[2]) - e1[2])};
            auto dot = [](const float* u, const float* e) { return (X(u[2]) * e[2] + X(u[1]) * e[1]) + X(u[0]) * e[0]; };
            auto rv = [](const X& u, float eu, const X& w, float ew) { return F((u * eu + w * ew) + kEps); };
            const float e1a1 = F(zyx(A[1], e1)), e1a2 = F(fabsx(zyx(A[2], e1)));
            const float e12a1 = F(zyx(A[1], e12)), e12a2 = F(fabsx(zyx(A[2], e12)));
            const float e2a1 = F(dot(A[1], e2)), e2a2 = F(fabsx(dot(A[2], e2)));
            const float e1a0 = F(fabsx(zyx(A[0], e1)));
            const X e12a0u = fabsx(zyx(A[0], e12));
            const X e2a0u = fabsx(dot(A[0], e2));
            float cc[13][3];  // the crosses (rounded), by id
            auto cross = [&](int cid, int j, const float* Ev, bool plus, const X& aju, float ajf, float R, bool xzy) {
                float* c = cc[cid];
                c[0] = F(X(A[j][1]) * Ev[2] - X(A[j][2]) * Ev[1]);
                c[1] = F(X(A[j][2]) * Ev[0] - X(A[j][0]) * Ev[2]);
                c[2] = F(X(A[j][0]) * Ev[1] - X(A[j][1]) * Ev[0]);
                const X pp = xzy ? (X(c[0]) * d[0] + X(c[2]) * d[2]) + X(c[1]) * d[1]
                                 : (X(c[2]) * d[2] + X(c[1]) * d[1]) + X(c[0]) * d[0];
                const float q = F(plus ? aju + pp : pp - ajf);
                X mn;
                float mx;
                if (pp > X(q))
                    mx = F(pp), mn = q;
                else
                    mx = q, mn = pp;
                if (mn > X(R)) return false;
                if (Fp::neg(X(R)) > X(mx)) return false;
                const float invf = F(X(1.0f) / Fp::sqrt((X(c[2]) * c[2] + X(c[1]) * c[1]) + X(c[0]) * c[0]));
                const X pos = X(R) - mn;
                const float neg = F(X(mx) + R);
                if (nf::lt(pos, X(neg))) {
                    const X v = pos * invf;
                    if (nf::lt(v, best)) {
                        best = F(v);
                        for (int k = 0; k < 3; ++k) dir[k] = F(X(c[k]) * invf);
                        id = cid, flip = false;
                    }
                } else {
                    const X v = X(neg) * invf;
                    if (nf::lt(v, best)) {
                        best = F(v);
                        const X ni = Fp::neg(X(invf));
                        for (int k = 0; k < 3; ++k) dir[k] = F(X(c[k]) * ni);
                        id = cid, flip = true;
                    }
                }
                return true;
            };
            const float a0f = F(a0u), a1f = F(a1u), a2f = F(a2u);
            if (!cross(4, 0, e1, true, a0u, 0, rv(fabsx(X(e1a1)), E[2], X(e1a2), E[1]), false)) continue;
            if (!cross(5, 0, e12, false, 0, a0f, rv(fabsx(X(e12a1)), E[2], X(e12a2), E[1]), true)) continue;
            if (!cross(6, 0, e2, false, 0, a0f, rv(fabsx(X(e2a1)), E[2], X(e2a2), E[1]), false)) continue;
            if (!cross(7, 1, e1, true, a1u, 0, rv(X(e1a2), E[0], X(e1a0), E[2]), false)) continue;
            if (!cross(8, 1, e12, false, 0, a1f, rv(e12a0u, E[2], X(e12a2), E[0]), false)) continue;
            if (!cross(9, 1, e2, false, 0, a1f, rv(e2a0u, E[2], X(e2a2), E[0]), false)) continue;
            if (!cross(10, 2, e1, true, a2u, 0, rv(fabsx(X(e1a1)), E[0], X(e1a0), E[1]), false)) continue;
            if (!cross(11, 2, e12, false, 0, a2f, rv(fabsx(X(e12a1)), E[0], X(F(e12a0u)), E[1]), false)) continue;
            if (!cross(12, 2, e2, false, 0, a2f, rv(fabsx(X(e2a1)), E[0], X(F(e2a0u)), E[1]), false)) continue;
            // the contact point
            Env::best_axis(id, flip);
            float P[3];
            if (id == 0) {
                X k[3];
                for (int j = 0; j < 3; ++j) {
                    const X sj = (X(A[j][2]) * n[2] + X(A[j][1]) * n[1]) + X(A[j][0]) * n[0];
                    k[j] = X(sj > X(0.0f) ? 1.0f : -1.0f) * E[j];
                }
                for (int m = 0; m < 2; ++m) {
                    const float s0 = F(X(ctr[m]) + F(X(A[0][m]) * k[0]));
                    const float s1 = F(X(s0) + F(X(A[1][m]) * k[1]));
                    P[m] = F(X(s1) + F(X(A[2][m]) * k[2]));
                }
                P[2] = F(((X(ctr[2]) + X(A[0][2]) * k[0]) + X(A[1][2]) * k[1]) + X(A[2][2]) * k[2]);
            } else if (id <= 3) {
                const int v = flip ? vmax[id - 1] : vmin[id - 1];
                const X bx = X(d[0]) + ctr[0];
                const float by = F(X(d[1]) + ctr[1]), bz = F(X(d[2]) + ctr[2]);
                if (v == 0) {
                    P[0] = F(bx), P[1] = by, P[2] = bz;
                } else {
                    const float* ev = v == 1 ? e1 : e12;
                    P[0] = F(X(ev[0]) + bx), P[1] = F(X(ev[1]) + by), P[2] = F(X(ev[2]) + bz);
                }
            } else {
                const int j = (id - 4) / 3;
                const float* Ev = (id - 4) % 3 == 0 ? e1 : (id - 4) % 3 == 1 ? e12 : e2;
                const float* C = cc[id];
                const int ja = j == 0 ? 1 : 0, jb = j == 2 ? 1 : 2;  // the other two axes
                float Q[2][3];
                const int js[2] = {ja, jb};
                for (int t = 0; t < 2; ++t) {
                    const float* Aa = A[js[t]];
                    const X sj = (X(Aa[2]) * C[2] + X(Aa[1]) * C[1]) + X(Aa[0]) * C[0];
                    const bool gt = sj > X(0.0f);
                    const X k = X((gt != flip) ? 1.0f : -1.0f) * E[js[t]];
                    for (int m = 0; m < 3; ++m) Q[t][m] = F(X(Aa[m]) * k);
                }
                const X Bx = X(Q[0][0]) + Q[1][0];
                const float By = F(X(Q[0][1]) + Q[1][1]), Bz = F(X(Q[0][2]) + Q[1][2]);
                const float w[3] = {F(X(d[0]) - Bx), F(X(d[1]) - By), F(X(d[2]) - Bz)};
                const float* Aj = A[j];
                const X mx = X(Aj[2]) * C[1] - X(Aj[1]) * C[2];
                const X my = X(Aj[0]) * C[2] - X(Aj[2]) * C[0];
                const X mz = X(Aj[1]) * C[0] - X(Aj[0]) * C[1];
                const X num = (X(w[2]) * mz + my * w[1]) + mx * w[0];
                const X den = j == 0 ? (X(Ev[2]) * mz + X(Ev[1]) * my) + X(Ev[0]) * mx
                                     : (X(Ev[0]) * mx + mz * Ev[2]) + my * Ev[1];
                const X t = num / den;
                const float T[3] = {F(t * Ev[0]), F(t * Ev[1]), F(t * Ev[2])};
                P[0] = F(((Bx + ctr[0]) + w[0]) - T[0]);
                const float py = F(X(F(X(By) + ctr[1])) + w[1]);
                const float pz = F(X(F(X(Bz) + ctr[2])) + w[2]);
                P[1] = F(X(py) - T[1]);
                P[2] = F(X(pz) - T[2]);
            }
            mov96(&p->contact, P);
            mov96(&p->free_dir, dir);
            if (nf::lt(best, X(l.free_min))) {
                l.free_min = F(best);
                l.poly_min = p;
                mov96(&l.dir_min, dir);
            }
            if (best > X(l.free_max)) {
                l.free_max = F(best);
                l.poly_max = p;
                mov96(&l.dir_max, dir);
            }
            p->hit = true;
            ++l.hits;
        }
        return l.hits > 0;
    }
    static int list_best_free(CollidedPolyList& l, const ObbView& o) {
        if (pue1()) return list_best_free_pue1(l, o);
        const float* A[3] = {o.rows, o.rows + 3, o.rows + 6};
        const float E[3] = {o.ext.x, o.ext.y, o.ext.z};
        const float* ctr = f3(o.center);
        l.poly_max = nullptr, l.poly_min = nullptr;
        l.hits = 0;
        l.free_max = 0.0f, l.free_min = kFltMax;
        for (CollidedPoly* p = l.head; p; p = p->next) {
            p->hit = false;
            const float d[3] = {F(X(p->v0.x) - ctr[0]), F(X(p->v0.y) - ctr[1]), F(X(p->v0.z) - ctr[2])};
            const float* n = f3(p->area_normal);
            const float* e1 = f3(p->e1);
            const float* e12 = f3(p->e12);
            const float dist = F((X(n[0]) * d[0] + X(d[2]) * n[2]) + X(d[1]) * n[1]);
            float pn[3][3];  // F(n_k Aj_k)
            for (int j = 0; j < 3; ++j)
                for (int k = 0; k < 3; ++k) pn[j][k] = F(X(n[k]) * A[j][k]);
            const X a0u = (X(pn[0][1]) + pn[0][2]) + pn[0][0];
            const X a1u = (X(pn[1][1]) + pn[1][2]) + pn[1][0];
            const X a2u = (X(pn[2][1]) + pn[2][2]) + pn[2][0];
            const float reach = F(((fabsx(a1u) * E[1] + fabsx(a2u) * E[2]) + fabsx(a0u) * E[0]) + kEps);
            if (X(dist) > X(reach)) continue;
            if (Fp::neg(X(reach)) > X(dist)) continue;
            // the plane
            const X inv = X(1.0f) / Fp::sqrt((X(n[0]) * n[0] + X(n[2]) * n[2]) + X(n[1]) * n[1]);
            float best = F((X(reach) - dist) * inv);
            float dir[3] = {F(X(n[0]) * inv), F(X(n[1]) * inv), F(X(n[2]) * inv)};
            int id = 0, vmin[3] = {0, 0, 0}, vmax[3] = {0, 0, 0};
            bool flip = false;
            // the box axes: the triangle's projections pv0..pv2
            float pe1[3][3], pe12[3][3];  // F(e_k Aj_k)
            for (int j = 0; j < 3; ++j)
                for (int k = 0; k < 3; ++k) pe1[j][k] = F(X(e1[k]) * A[j][k]), pe12[j][k] = F(X(e12[k]) * A[j][k]);
            auto pv0 = [&](int j) { return F((X(A[j][0]) * d[0] + X(d[2]) * A[j][2]) + X(d[1]) * A[j][1]); };
            auto box = [&](int j, float q0, float q1, float q2) {
                float mn, mx;
                int imn, imx;
                if (q0 > q1) {
                    if (q0 > q2) {
                        mx = q0, imx = 0;
                        if (q1 < q2)
                            mn = q1, imn = 1;
                        else
                            mn = q2, imn = 2;
                    } else {
                        mx = q2, imx = 2, mn = q1, imn = 1;
                    }
                } else if (q1 > q2) {
                    mx = q1, imx = 1;
                    if (q2 < q0)
                        mn = q2, imn = 2;
                    else
                        mn = q0, imn = 0;
                } else {
                    mx = q2, imx = 2, mn = q0, imn = 0;
                }
                vmin[j] = imn, vmax[j] = imx;
                if (mn > E[j]) return false;
                if (X(mx) < Fp::neg(X(E[j]))) return false;
                const float pos = F(X(E[j]) - mn);
                const X neg = X(mx) + E[j];
                if (X(pos) < neg) {
                    if (pos < best) best = pos, mov96(dir, A[j]), id = j + 1, flip = false;
                } else if (neg < X(best)) {
                    best = F(neg);
                    for (int k = 0; k < 3; ++k) dir[k] = F(X(A[j][k]) * minus_one());
                    id = j + 1, flip = true;
                }
                return true;
            };
            {
                const float q0 = pv0(0);
                const float q1 = F(((X(A[0][0]) * e1[0] + pe1[0][1]) + pe1[0][2]) + q0);
                const float q2 = F(((X(A[0][0]) * e12[0] + pe12[0][1]) + pe12[0][2]) + q0);
                if (!box(0, q0, q1, q2)) continue;
            }
            {
                const float q0 = pv0(1);
                const float q1 = F(((X(pe1[1][1]) + pe1[1][2]) + pe1[1][0]) + q0);
                const float q2 = F(((X(pe12[1][1]) + pe12[1][2]) + pe12[1][0]) + q0);
                if (!box(1, q0, q1, q2)) continue;
            }
            {
                const float q0 = pv0(2);
                const float q1 = F(((X(pe1[2][1]) + pe1[2][2]) + pe1[2][0]) + q0);
                const float q2 = F(((X(A[2][0]) * e12[0] + pe12[2][1]) + pe12[2][2]) + q0);
                if (!box(2, q0, q1, q2)) continue;
            }
            // the crosses Aj x edge: their box reaches
            const float e2[3] = {F(X(e12[0]) - e1[0]), F(X(e12[1]) - e1[1]), F(X(e12[2]) - e1[2])};
            auto rv = [](const X& u, float eu, const X& w, float ew) { return F((u * eu + w * ew) + kEps); };
            const float e1a1 = F((X(pe1[1][1]) + pe1[1][2]) + pe1[1][0]);
            const float e1a2 = F(fabsx((X(pe1[2][1]) + pe1[2][2]) + pe1[2][0]));
            const float e12a1 = F((X(pe12[1][1]) + pe12[1][2]) + pe12[1][0]);
            const float e12a2 = F(fabsx((X(pe12[2][0]) + pe12[2][1]) + pe12[2][2]));
            const float e2a1 = F((X(A[1][2]) * e2[2] + X(A[1][1]) * e2[1]) + X(A[1][0]) * e2[0]);
            const float e2a2 = F(fabsx((X(A[2][2]) * e2[2] + X(A[2][1]) * e2[1]) + X(A[2][0]) * e2[0]));
            const float e1a0 = F(fabsx((X(pe1[0][0]) + pe1[0][1]) + pe1[0][2]));
            const X e12a0u = fabsx((X(pe12[0][0]) + pe12[0][1]) + pe12[0][2]);
            const X e2a0u = fabsx((X(A[0][2]) * e2[2] + X(A[0][1]) * e2[1]) + X(A[0][0]) * e2[0]);
            float cc[13][3];  // the crosses (rounded), by id
            auto cross = [&](int cid, int j, const float* Ev, bool plus, const X& aju, float ajf, float R) {
                float* c = cc[cid];
                c[0] = F(X(A[j][1]) * Ev[2] - X(A[j][2]) * Ev[1]);
                c[1] = F(X(A[j][2]) * Ev[0] - X(A[j][0]) * Ev[2]);
                c[2] = F(X(A[j][0]) * Ev[1] - X(A[j][1]) * Ev[0]);
                const X pp = (X(c[2]) * d[2] + X(c[1]) * d[1]) + X(c[0]) * d[0];
                const float q = F(plus ? aju + pp : pp - ajf);
                X mn;
                float mx;
                if (pp > X(q))
                    mx = F(pp), mn = q;
                else
                    mx = q, mn = pp;
                if (mn > X(R)) return false;
                if (Fp::neg(X(R)) > X(mx)) return false;
                const float invf = F(X(1.0f) / Fp::sqrt((X(c[2]) * c[2] + X(c[1]) * c[1]) + X(c[0]) * c[0]));
                const X pos = X(R) - mn;
                const float neg = F(X(mx) + R);
                if (pos < X(neg)) {
                    const X v = pos * invf;
                    if (v < X(best)) {
                        best = F(v);
                        for (int k = 0; k < 3; ++k) dir[k] = F(X(c[k]) * invf);
                        id = cid, flip = false;
                    }
                } else {
                    const X v = X(neg) * invf;
                    if (v < X(best)) {
                        best = F(v);
                        const X ni = Fp::neg(X(invf));
                        for (int k = 0; k < 3; ++k) dir[k] = F(X(c[k]) * ni);
                        id = cid, flip = true;
                    }
                }
                return true;
            };
            const float a0f = F(a0u), a1f = F(a1u), a2f = F(a2u);
            if (!cross(4, 0, e1, true, a0u, 0, rv(fabsx(X(e1a1)), E[2], X(e1a2), E[1]))) continue;
            if (!cross(5, 0, e12, false, 0, a0f, rv(fabsx(X(e12a1)), E[2], X(e12a2), E[1]))) continue;
            if (!cross(6, 0, e2, false, 0, a0f, rv(fabsx(X(e2a1)), E[2], X(e2a2), E[1]))) continue;
            if (!cross(7, 1, e1, true, a1u, 0, rv(X(e1a2), E[0], X(e1a0), E[2]))) continue;
            if (!cross(8, 1, e12, false, 0, a1f, rv(e12a0u, E[2], X(e12a2), E[0]))) continue;
            if (!cross(9, 1, e2, false, 0, a1f, rv(e2a0u, E[2], X(e2a2), E[0]))) continue;
            if (!cross(10, 2, e1, true, a2u, 0, rv(fabsx(X(e1a1)), E[0], X(e1a0), E[1]))) continue;
            if (!cross(11, 2, e12, false, 0, a2f, rv(fabsx(X(e12a1)), E[0], X(F(e12a0u)), E[1]))) continue;
            if (!cross(12, 2, e2, false, 0, a2f, rv(fabsx(X(e2a1)), E[0], X(F(e2a0u)), E[1]))) continue;
            // the contact point
            Env::best_axis(id, flip);
            float P[3];
            if (id == 0) {
                X k[3];
                for (int j = 0; j < 3; ++j) {
                    const X sj = (X(A[j][2]) * n[2] + X(A[j][1]) * n[1]) + X(A[j][0]) * n[0];
                    k[j] = X(sj > X(0.0f) ? 1.0f : -1.0f) * E[j];
                }
                P[0] = F(((X(ctr[0]) + X(A[0][0]) * k[0]) + X(A[1][0]) * k[1]) + X(A[2][0]) * k[2]);
                const float y0 = F(X(ctr[1]) + F(X(A[0][1]) * k[0]));
                P[1] = F((X(y0) + F(X(A[1][1]) * k[1])) + F(X(A[2][1]) * k[2]));
                const float z0 = F(X(ctr[2]) + F(X(A[0][2]) * k[0]));
                const float z1 = F(X(z0) + F(X(A[1][2]) * k[1]));
                P[2] = F(X(z1) + F(X(A[2][2]) * k[2]));
            } else if (id <= 3) {
                const int v = flip ? vmax[id - 1] : vmin[id - 1];
                const X bx = X(d[0]) + ctr[0], by = X(d[1]) + ctr[1];
                const float bz = F(X(d[2]) + ctr[2]);
                if (v == 0) {
                    P[0] = F(bx), P[1] = F(by), P[2] = bz;
                } else {
                    const float* ev = v == 1 ? e1 : e12;
                    P[0] = F(X(ev[0]) + bx), P[1] = F(X(ev[1]) + by), P[2] = F(X(bz) + ev[2]);
                }
            } else {
                const int j = (id - 4) / 3;
                const float* Ev = (id - 4) % 3 == 0 ? e1 : (id - 4) % 3 == 1 ? e12 : e2;
                const float* C = cc[id];
                const int ja = j == 0 ? 1 : 0, jb = j == 2 ? 1 : 2;  // the other two axes
                float Q[2][3];
                const int js[2] = {ja, jb};
                for (int t = 0; t < 2; ++t) {
                    const float* Aa = A[js[t]];
                    const X sj = (X(Aa[2]) * C[2] + X(Aa[1]) * C[1]) + X(Aa[0]) * C[0];
                    const bool gt = sj > X(0.0f);
                    const X k = X((gt != flip) ? 1.0f : -1.0f) * E[js[t]];
                    for (int m = 0; m < 3; ++m) Q[t][m] = F(X(Aa[m]) * k);
                }
                const X Bx = X(Q[0][0]) + Q[1][0], By = X(Q[0][1]) + Q[1][1];
                const float Bz = F(X(Q[0][2]) + Q[1][2]);
                const float w[3] = {F(X(d[0]) - Bx), F(X(d[1]) - By), F(X(d[2]) - Bz)};
                const float* Aj = A[j];
                const X mx = X(Aj[2]) * C[1] - X(Aj[1]) * C[2];
                const X my = X(Aj[0]) * C[2] - X(Aj[2]) * C[0];
                const X mz = X(Aj[1]) * C[0] - X(Aj[0]) * C[1];
                const X num = (X(w[2]) * mz + my * w[1]) + mx * w[0];
                const X den = (X(Ev[0]) * mx + mz * Ev[2]) + my * Ev[1];
                const X t = num / den;
                const float tf = F(t);
                const float T[3] = {F((j == 0 ? X(tf) : t) * Ev[0]), F(X(tf) * Ev[1]), F(X(tf) * Ev[2])};
                const float px = F(F(Bx + ctr[0]) + X(w[0]));
                const float py = F((By + ctr[1]) + w[1]);
                P[0] = F(X(px) - T[0]);
                P[1] = F(X(py) - T[1]);
                P[2] = F(((X(Bz) + ctr[2]) + w[2]) - T[2]);
            }
            mov96(&p->contact, P);
            mov96(&p->free_dir, dir);
            if (best < l.free_min) {
                mov32(&l.free_min, &best);
                l.poly_min = p;
                mov96(&l.dir_min, dir);
            }
            if (best > l.free_max) {
                mov32(&l.free_max, &best);
                l.poly_max = p;
                mov96(&l.dir_max, dir);
            }
            p->hit = true;
            ++l.hits;
        }
        return l.hits > 0;
    }
};

}  // namespace pux::cc
