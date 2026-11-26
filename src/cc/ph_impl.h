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
#pragma once

#include "ccmath_impl.h"
#include "ph.h"

namespace pux::cc {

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
};

}  // namespace pux::cc
