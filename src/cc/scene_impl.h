// The arithmetic of Cc.dll's scene classes that can change the game's state:
// transforms between a node's space and the world (srtnode.cpp, object.cpp),
// bounding boxes and radii, pushing positions out of portals (room.cpp) and
// the vertex normals (mesh.cpp). Templated on the
// value type as ccmath_impl.h is (long double in our Cc.dll; float in the
// native port, measured against the x87 instance by ccdiff's "scene maths"
// test). Addresses are the original Cc.dll's.
#pragma once

#include "ccmath_impl.h"

namespace pux::cc {

template <class X>
struct SceneMath {
    // A float copy as the original does it (mov, not fld/fstp, which would
    // quiet a signalling NaN).
    static void put(float& d, const float& s) {
        *reinterpret_cast<volatile unsigned*>(&d) = *reinterpret_cast<const volatile unsigned*>(&s);
    }
    static X fabsx(X v) {
        if constexpr (sizeof(X) > 8)
            return __builtin_fabsl(v);
        else if constexpr (sizeof(X) == 8)
            return __builtin_fabs(v);
        else
            return __builtin_fabsf(v);
    }

    // 0x100058d0 (also inlined): (d) in the space of s, d being a point minus
    // s's translation: the rows of s's rotation, divided by its scale squared.
    static void to_local(float* out, X dx, X dy, X dz, const CcSRT& s) {
        const float* m = s.m;
        out[0] = F(((dz * m[2] + dy * m[1]) + dx * m[0]) * s.inv_scale2);
        out[1] = F(((dz * m[5] + dy * m[4]) + dx * m[3]) * s.inv_scale2);
        out[2] = F(((dz * m[8] + dy * m[7]) + dx * m[6]) * s.inv_scale2);
    }
    static void to_local(CcCoord3d& p, const CcSRT& s) {
        to_local(&p.x, X(p.x) - s.t.x, X(p.y) - s.t.y, X(p.z) - s.t.z, s);
    }

    // CcPosNode's SetParent and GetWorldRelation (0x1001e660, 0x1001e5c0):
    // local to world, each coordinate stored before the next.
    static void to_world_a(float* out, const float* l, const CcSRT& s) {
        const float* m = s.m;
        out[0] = F(((X(m[6]) * l[2] + X(m[3]) * l[1]) + X(m[0]) * l[0]) + s.t.x);
        out[1] = F(((X(m[1]) * l[0] + X(m[7]) * l[2]) + X(m[4]) * l[1]) + s.t.y);
        out[2] = F(((X(m[2]) * l[0] + X(m[8]) * l[2]) + X(m[5]) * l[1]) + s.t.z);
    }
    // CcPosNode::GetNodeRelation (0x1001e240): the same with other
    // groupings, unrounded.
    static void to_world_b(X* out, const float* p, const CcSRT& s) {
        const float* m = s.m;
        out[0] = ((X(m[3]) * p[1] + X(m[6]) * p[2]) + X(m[0]) * p[0]) + s.t.x;
        out[1] = ((X(m[1]) * p[0] + X(m[4]) * p[1]) + X(m[7]) * p[2]) + s.t.y;
        out[2] = ((X(m[2]) * p[0] + X(m[5]) * p[1]) + X(m[8]) * p[2]) + s.t.z;
    }
    // CcPosNode::RetNodeRelation (0x1001e410): y and z grouped as x is.
    static void to_world_c(X* out, const float* p, const CcSRT& s) {
        const float* m = s.m;
        out[0] = ((X(m[3]) * p[1] + X(m[6]) * p[2]) + X(m[0]) * p[0]) + s.t.x;
        out[1] = ((X(m[4]) * p[1] + X(m[7]) * p[2]) + X(m[1]) * p[0]) + s.t.y;
        out[2] = ((X(m[5]) * p[1] + X(m[8]) * p[2]) + X(m[2]) * p[0]) + s.t.z;
    }

    // GetNodeRelation's step (0x1001e240): p in node's space to world (rounded
    // per coordinate), then into n's space.
    static void node_relation(CcCoord3d& p, const CcSRT& node, const CcSRT& n) {
        X w[3];
        to_world_b(w, &p.x, node);
        if (pue1()) {  // PUE1 0x1001e7e0: z's sum rounded before the translation
            const float* m = node.m;
            w[2] = X(F((X(m[2]) * p.x + X(m[5]) * p.y) + X(m[8]) * p.z)) + node.t.z;
        }
        p.x = F(w[0]);
        p.y = F(w[1]);
        p.z = F(w[2]);
        to_local(p, n);
    }

    // RetNodeRelation's arithmetic (0x1001e410): q (in node's space, or the
    // world's without a node) in n's space; through the node, the world z
    // stays unrounded.
    static void ret_node_relation(float* out, const float* q, const CcSRT* node, const CcSRT& n) {
        const CcCoord3d& t = n.t;
        X dx, dy, dz;
        if (!node) {
            dx = X(q[0]) - t.x;
            dy = X(q[1]) - t.y;
            dz = X(q[2]) - t.z;
        } else {
            X w[3];
            to_world_c(w, q, *node);
            if (pue1()) {  // 0x1001e9b0: dx rounded, the world y not, z's sum rounded
                const float* m = node->m;
                const float wz = F(X(F((X(m[5]) * q[1] + X(m[8]) * q[2]) + X(m[2]) * q[0])) + node->t.z);
                dx = X(F(X(F(w[0])) - t.x));
                dy = w[1] - t.y;
                dz = X(wz) - t.z;
            } else {
                const float wx = F(w[0]), wy = F(w[1]);
                dx = X(wx) - t.x;
                dy = X(wy) - t.y;
                dz = w[2] - t.z;
            }
        }
        to_local(out, dx, dy, dz, n);
    }

    // CcObject::AddToBspList (0x1001dfd0): v in the object's world space, two
    // groupings (the first two corners, the third).
    static void world_ab(float* out, const float* v, const CcSRT& w) {
        const float* m = w.m;
        out[0] = F(((X(v[1]) * m[3] + X(v[2]) * m[6]) + X(v[0]) * m[0]) + w.t.x);
        out[1] = F(((X(v[1]) * m[4] + X(v[2]) * m[7]) + X(v[0]) * m[1]) + w.t.y);
        out[2] = F(X(F1((X(v[1]) * m[5] + X(v[2]) * m[8]) + X(v[0]) * m[2])) + w.t.z);  // PUE1 0x1001e570 stores the sum
    }
    static void world_c(float* out, const float* v, const CcSRT& w) {
        const float* m = w.m;
        if (pue1())  // PUE1: x grouped (x, z), y
            out[0] = F(((X(v[0]) * m[0] + X(v[2]) * m[6]) + X(v[1]) * m[3]) + w.t.x);
        else
            out[0] = F(((X(v[0]) * m[0] + X(v[1]) * m[3]) + X(v[2]) * m[6]) + w.t.x);
        out[1] = F(((X(v[2]) * m[7] + X(v[1]) * m[4]) + X(v[0]) * m[1]) + w.t.y);
        out[2] = F(X(F1((X(v[1]) * m[5] + X(v[2]) * m[8]) + X(v[0]) * m[2])) + w.t.z);
    }

    // CcObject::CalcBox (0x10016c90), one vertex: v in world space widens the
    // box (x compared unrounded, y and z rounded first; each a max or a min).
    static void box_widen(CcCoord3d& mx, CcCoord3d& mn, const float* v, const CcSRT& w) {
        const float* m = w.m;
        const X x = ((X(v[0]) * m[0] + X(m[6]) * v[2]) + X(v[1]) * m[3]) + w.t.x;
        const float y = F(((X(v[1]) * m[4] + X(v[0]) * m[1]) + X(m[7]) * v[2]) + w.t.y);
        const float z = F(((X(v[1]) * m[5] + X(v[0]) * m[2]) + X(m[8]) * v[2]) + w.t.z);
        // PUE1 0x10016fb0: a NaN goes to the minimum
        if (x > X(mx.x)) mx.x = F(x);
        else if (nf::lt(x, X(mn.x))) mn.x = F(x);
        if (X(y) > X(mx.y)) put(mx.y, y);
        else if (nf::lt(X(y), X(mn.y))) put(mn.y, y);
        if (X(z) > X(mx.z)) put(mx.z, z);
        else if (nf::lt(X(z), X(mn.z))) put(mn.z, z);
    }

    // ---- CcRoom::ClearPosFromPortals (0x1001c2e0) ----------------------------------
    // For one portal object (world transform s): p in the portal's space (l) and
    // the radius in it (r); false when p is not behind the plane (z <= 0) by less
    // than r. NaNs pass.
    static bool portal_near(float* l, float& r, const CcCoord3d& p, float radius, const CcSRT& s) {
        float q[3];
        __builtin_memcpy(q, &p, 12);
        to_local(l, X(q[0]) - s.t.x, X(q[1]) - s.t.y, X(q[2]) - s.t.z, s);
        r = F(X(radius) / s.scale);
        if (X(l[2]) > X(0.0f)) return false;
        if (Fpu<X>::neg(X(r)) > X(l[2])) return false;
        return true;
    }
    // l (x, y) inside the portal triangle v0 v1 v2 (the original's three edge tests).
    static bool portal_inside(const float* l, const float* v0, const float* v1, const float* v2) {
        const X e0 = X(l[0]) - v0[0], e1 = X(l[1]) - v0[1];
        // PUE1 (0x1001c720): a NaN is outside the first and last edges
        if (nf::lt((X(v1[0]) - v0[0]) * e1, (X(v1[1]) - v0[1]) * e0)) return false;
        if ((X(v2[0]) - v0[0]) * e1 > (X(v2[1]) - v0[1]) * e0) return false;
        const X f0 = X(l[0]) - v1[0], f1 = X(l[1]) - v1[1];
        if (nf::lt((X(v2[0]) - v1[0]) * f1, (X(v2[1]) - v1[1]) * f0)) return false;
        return true;
    }
    // p pushed out along the portal's z axis to the radius.
    static void portal_push(CcCoord3d& p, const float* l, float r, const CcSRT& s) {
        const X k = Fpu<X>::neg(X(l[2]) + r);  // fchs (a NaN's sign flips)
        const float* mm = s.m;
        if (pue1()) {  // x and y rounded, z not
            const float kx = F(k * mm[6]), ky = F(k * mm[7]);
            p.x = F(X(kx) + p.x);
            p.y = F(X(ky) + p.y);
            p.z = F(k * mm[8] + p.z);
            return;
        }
        const float ky = F(k * mm[7]), kz = F(k * mm[8]);
        p.x = F(k * mm[6] + p.x);
        p.y = F(X(ky) + p.y);
        p.z = F(X(kz) + p.z);
    }

    // ---- CcMesh ---------------------------------------------------------------------
    // A vertex's distance from the mesh origin (AddVertex 0x10013700, CalcSphere
    // 0x10013670), unrounded.
    static X vertex_length(const float* v) { return Fpu<X>::sqrt((X(v[2]) * v[2] + X(v[1]) * v[1]) + X(v[0]) * v[0]); }
    // RecalcVertexNormals (0x10013870): a polygon's unit normal, (v1 - v0) x
    // (v2 - v0) with the original's roundings, normalised unless its length
    // squared is exactly 1.
    static void face_normal(float* n, const float* v0, const float* v1, const float* v2) {
        const X ax = X(v1[0]) - v0[0], ay = X(v1[1]) - v0[1], az = X(v1[2]) - v0[2];
        const float bx = F(X(v2[0]) - v0[0]), by = F(X(v2[1]) - v0[1]);
        const X bz = X(v2[2]) - v0[2];
        n[0] = F(X(by) * az - bz * ay);
        n[1] = F(bz * ax - X(bx) * az);
        n[2] = F(X(bx) * ay - X(by) * ax);
        const X l2 = (X(n[2]) * n[2] + X(n[1]) * n[1]) + X(n[0]) * n[0];
        if (nf::ne(l2, X(1.0f))) {  // PUE1 0x10013b00: a NaN left as it is
            const X inv = X(1.0f) / Fpu<X>::sqrt(l2);
            n[0] = F(X(n[0]) * inv);
            n[1] = F(X(n[1]) * inv);
            n[2] = F(inv * n[2]);
        }
    }
    // The vertex's normal: the sum of its polygons' normals, normalised at the end.
    static void normal_add(float* vn, const float* n) {
        vn[0] = F(X(n[0]) + vn[0]);
        vn[1] = F(X(n[1]) + vn[1]);
        vn[2] = F(X(n[2]) + vn[2]);
    }
    static void normal_finish(float* vn) {
        const X l2 = (X(vn[0]) * vn[0] + X(vn[1]) * vn[1]) + X(vn[2]) * vn[2];
        if (nf::ne(l2, X(1.0f))) {
            const X inv = X(1.0f) / Fpu<X>::sqrt(l2);
            vn[0] = F(inv * vn[0]);
            vn[1] = F(inv * vn[1]);
            vn[2] = F(inv * vn[2]);
        }
    }

    // CcSrtNode::CalcBox(half)'s arithmetic: per axis the larger distance from
    // t to the max and the min corner. The x distance to the max corner is
    // compared unrounded.
    static void calc_box_half(CcCoord3d& half, const CcCoord3d& mx, const CcCoord3d& mn, const CcCoord3d& t) {
        const X ax = fabsx(X(mx.x) - t.x);
        const float ay = F(X(mx.y) - t.y), az = F(X(mx.z) - t.z);
        const float bx = F(X(mn.x) - t.x), by = F(X(mn.y) - t.y), bz = F(X(mn.z) - t.z);
        const X bxa = fabsx(X(bx));
        half.x = ax > bxa ? F(ax) : F(bxa);
        const X aya = fabsx(X(ay)), bya = fabsx(X(by));
        half.y = aya > bya ? F(aya) : F(bya);
        const X aza = fabsx(X(az)), bza = fabsx(X(bz));
        half.z = aza > bza ? F(aza) : F(bza);
    }
};

}  // namespace pux::cc
