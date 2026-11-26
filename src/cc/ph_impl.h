// Cc.dll's collision classes, following the original x87 code operation by
// operation (docs/cc-replacement.md, "Step 3c"; addresses are the original
// Cc.dll's). Same conventions as ccmath_impl.h: X is the type of the values
// the original keeps on the x87 stack, F() rounds where it stores a float.
//
// Env supplies the calls into classes we haven't ported (the original's):
//   int portal_type(CcObjPolygon*)      CcObjPolygon::GetPortalType
//   CcRoom* portal_room(CcObjPolygon*)  CcObjPolygon::GetPortalRoom
//   bool object_visible(CcObjPolygon*)  CcObjPolygon::GetObjectVisible
//   void world_relation(char* object)   CcSrtNode::GetWorldRelation
//   long double current_radius(char*)   CcObject::GetCurrentRadius (unrounded ST(0))
//   CollidedPolyList* new_poly_list()   the original's pool operator new + constructor
//   CollidedRoom* new_room(CcRoom*, CollidedRoom** head)   same, pushed at *head
//   CollidedPoly* new_poly(CollidedPolyList*)              same, pushed on the list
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
        const bool crosses = (d0 >= 0) != (d1 >= 0) || (d0 < 0 ? -d0 : d0) < kEps || (d1 < 0 ? -d1 : d1) < kEps;
        if (crosses && tm < L.t) {
            const CcCoord3d& D = L.dir;
            for (BspNodePoly* p = n->polys; p; p = p->next) {
                const CcCoord3d& Q = p->normal;
                if ((X(Q.y) * D.y + X(Q.z) * D.z) + X(Q.x) * D.x < X(0.0f)) continue;
                if (!(Fp::neg((X(sp[2]) * Q.z + X(sp[1]) * Q.y) + X(sp[0]) * Q.x) >= X(-kEps))) continue;
                if (!(Fp::neg((X(ep[2]) * Q.z + X(ep[1]) * Q.y) + X(ep[0]) * Q.x) <= X(kEps))) continue;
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
                    const X y = (X(m[4]) * v.y + X(m[7]) * v.z) + X(m[1]) * v.x;
                    const X z = (X(m[5]) * v.y + X(m[8]) * v.z) + X(m[2]) * v.x;
                    const X x = (X(m[3]) * v.y + X(m[6]) * v.z) + X(m[0]) * v.x;
                    L.normal = {F(x), F(y), F(z)};
                    normalize(L.normal);
                }
                break;
            }
        }
        if (!(tm < tb)) return hit;
        return trace(L, d1 >= 0 ? n->pos : n->neg, tm < ta ? ta : tm, tb) | hit;
    }

    // The start of the segment continued behind a portal: start + t dir, the
    // x product kept unrounded, y and z products stored first (as compiled).
    static CcCoord3d advance(const PhLine& L) {
        const X t = L.t;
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
            const float my = F((X(L.start.y) + L.end.y) * 0.5f);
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
                if (r * r < (dz * dz + dy * dy) + dx * dx) continue;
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
        if (L.dir.x == 0 && L.dir.y == 0 && L.dir.z == 0) return room;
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
        if (len2 == X(1.0f)) return;
        const X inv = X(1.0f) / Fp::sqrt(len2);
        v[0] = F(X(v[0]) * inv), v[1] = F(X(v[1]) * inv), v[2] = F(X(v[2]) * inv);
    }
    // 0x1002c760 and its inlined copies: (x^2 + y^2) + z^2.
    static void normalize_xyz(float* v) {
        const X len2 = (X(v[0]) * v[0] + X(v[1]) * v[1]) + X(v[2]) * v[2];
        if (len2 == X(1.0f)) return;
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
        if (X(r) < dn) return false;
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
            if (pa < X(nr) && pb < nr && pc < nr) return false;
        }
        {  // edge v0 -> v1, tested with v0 and v2 (its products kept unrounded, as compiled)
            const X ex = X(v1.x) - v0.x, ey = X(v1.y) - v0.y, ez = X(v1.z) - v0.z;
            const float fz = F(ez);
            const X num = (ez * A[2] + ey * A[1]) + ex * A[0];
            const X den = (X(fz) * fz + ey * ey) + ex * ex;
            const float k = F(num / den);
            const float px = F(ex * k);
            const X py = ey * k, pz = X(fz) * k;
            float u[3] = {F(X(A[0]) - px), F(X(A[1]) - py), F(X(A[2]) - pz)};
            normalize_zyx(u);
            const X pa = (X(u[2]) * A[2] + X(u[1]) * A[1]) + X(u[0]) * A[0];
            const float pc = F((X(u[2]) * C[2] + X(u[1]) * C[1]) + X(u[0]) * C[0]);
            if (pa > X(r) && pc > r) return false;
            if (pa < X(nr) && pc < nr) return false;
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
            if (pp < nr && pq < X(nr)) return true;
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
        if (X(d) >= Fp::neg(X(s.radius))) hit = sphere_trace(s, n->pos);
        if (d < s.radius) hit |= sphere_trace(s, n->neg);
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
                v[0] = F(x + m[11]), v[1] = F(y + m[12]), v[2] = F(z + m[13]);
                rotate_t(f3(q->e1), m);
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
                if (R * R < (dz * dz + dy * dy) + dx * dx) continue;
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
        if (disc < 0) return false;
        X t = q;
        if (disc > 0) {
            const X h = Fp::sqrt(X(disc)) / A2;
            const float t1 = F(h + q);
            const X t2 = q - h;
            t = X(t1) < t2 ? X(t1) : t2;
        }
        if (t > X(1.0f) || t < X(0.0f)) return false;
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
        if (pen < X(0.0f)) return false;
        s.dir = {F(X(b.center.x) - s.center.x), F(X(b.center.y) - s.center.y), F(X(b.center.z) - s.center.z)};
        X q = pen / s.radius;
        s.pen = F(q);
        if (q < X(0.0f)) s.pen = 0;
        b.dir = {F(X(s.center.x) - b.center.x), F(X(s.center.y) - b.center.y), F(X(s.center.z) - b.center.z)};
        q = pen / b.radius;
        b.pen = F(q);
        if (q < X(0.0f)) b.pen = 0;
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
        if (elen + dist < X(s.radius)) return false;
        bool inside = true;
        for (int i = 0; i < 3; ++i) {
            const float* m = o.rows + 3 * i;
            const X p = (X(d[2]) * m[2] + X(d[1]) * m[1]) + X(d[0]) * m[0];
            const X lo = p - s.radius;
            const float flo = F(lo);
            if (lo > X(e[i])) return false;
            const X hi = p + s.radius;
            const float ne = F(Fp::neg(X(e[i])));
            if (hi < X(ne)) return false;
            inside = inside && hi < X(e[i]) && flo > ne;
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
        if (dist + elen < X(s.radius)) return false;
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
            if (hi < X(ne)) return false;
            const float nm[3] = {F(Fp::neg(X(m[0]))), F(Fp::neg(X(m[1]))), F(Fp::neg(X(m[2])))};
            const X vn = (X(nm[0]) * v.x + X(nm[2]) * v.z) + X(nm[1]) * v.y;
            if (above_1e5(vn < X(0.0f) ? Fp::neg(vn) : vn)) {
                X t;
                if (vn > X(0.0f))
                    t = ((X(s.radius) - P) + e[i]) / vn;
                else
                    t = Fp::neg(((X(e[i]) + P) + s.radius) / vn);
                if (t < X(s.pen)) {
                    s.pen = F(t);
                    mov96(&s.dir, P > 0 ? m : nm);
                }
            }
            inside = inside && hi < X(e[i]) && flo > ne;
        }
        if (inside) return false;
        normalize_xyz(f3(s.dir));
        return true;
    }
};

}  // namespace pux::cc
