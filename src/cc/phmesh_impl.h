// Cc.dll's PhMesh and PhWorld (with PhPoly::Initialize and the two
// CreatePhysMesh), following the original x87 code operation by operation
// (docs/port/cc-replacement.md, "PhMesh and PhWorld"; addresses are the original
// Cc.dll's). Same conventions as ph_impl.h.
//
// Env, besides ph_impl.h's (world_relation, new_poly_list, new_poly):
//   MeshPoint* new_point()      global operator new + the inlined PhPoint constructor (vftable, next = 0)
//   MeshEdge* new_edge()        same for PhEdge (vftable, next = 0)
//   MeshPoly* new_mesh_poly()   same for PhPoly (vftable, next = 0)
//   MeshView* new_mesh()        global operator new + PhMesh::PhMesh
//   void mesh_note(int what)    test coverage: which contact won / which axis separated (no-op in the DLL)
#pragma once

#include "ph_impl.h"

namespace pux::cc {

template <class X, class Env>
struct MeshColl {
    using Fp = Fpu<X>;
    using CL = Coll<X, Env>;

    static void set_bits(float& f, unsigned b) { *reinterpret_cast<volatile unsigned*>(&f) = b; }
    static X fabsx(X v) { return CL::fabsx(v); }

    // ---- construction -----------------------------------------------------

    // 0x10029480 PhMesh::PhMesh, after the vftable.
    static void mesh_init(MeshView& m) {
        m.next = nullptr;
        set_bits(m.radius, 0);
        m.polys = nullptr, m.edges = nullptr, m.points = nullptr;
        m.node = nullptr;
        Math<X>::rot_reset(*reinterpret_cast<CcMatrixRot*>(m.rot));  // CcMatrixRot::Reset
        set_bits(m.pos.x, 0), set_bits(m.pos.y, 0), set_bits(m.pos.z, 0);
        m.count = 0;
    }

    // 0x100298e0 RefreshSrt (also inlined): the node's world CcSRT (+0x58).
    static void refresh(MeshView& m) {
        if (!m.node) return;
        Env::world_relation(m.node);
        for (int i = 0; i < 14; ++i) mov32(m.rot + i, m.node + 0x58 + 4 * i);
    }

    // 0x100292b0 PhPoly::Initialize(a, b, c). With e1 = b - a, e2 = c - a:
    // u = e2 minus its projection on e1, v = e1 minus its projection on e2,
    // each divided by its squared length (so w . u and w . v are the
    // barycentric coordinates of w = p - a along e2 and e1); the normal is
    // e2 x e1 normalised. e1 and e2.z stay unrounded; e2.x, e2.y are stored.
    static void poly_init(MeshPoly& q, const float* a, const float* b, const float* c) {
        const X e1x = X(b[0]) - a[0], e1y = X(b[1]) - a[1], e1z = X(b[2]) - a[2];
        const float e2x = F(X(c[0]) - a[0]), e2y = F(X(c[1]) - a[1]);
        const X e2z = X(c[2]) - a[2];
        const X dot = (e2z * e1z + X(e2y) * e1y) + X(e2x) * e1x;
        const X k = Fp::keep(dot / ((e1z * e1z + e1y * e1y) + e1x * e1x));
        q.u.x = F(X(e2x) - k * e1x);
        q.u.y = F(X(e2y) - k * e1y);
        q.u.z = F(e2z - k * e1z);
        float inv = F(X(1.0f) / ((X(q.u.x) * q.u.x + X(q.u.y) * q.u.y) + X(q.u.z) * q.u.z));
        q.u.x = F(X(inv) * q.u.x), q.u.y = F(X(inv) * q.u.y), q.u.z = F(X(inv) * q.u.z);
        const X k2 = Fp::keep(dot / ((e2z * e2z + X(e2y) * e2y) + X(e2x) * e2x));
        q.v.x = F(e1x - X(e2x) * k2);
        q.v.y = F(e1y - X(e2y) * k2);
        q.v.z = F(e1z - k2 * e2z);
        // PUE1 (0x10029890) sums v's squares x, y, z
        inv = F(X(1.0f) / (pue1() ? (X(q.v.x) * q.v.x + X(q.v.y) * q.v.y) + X(q.v.z) * q.v.z
                                  : (X(q.v.y) * q.v.y + X(q.v.z) * q.v.z) + X(q.v.x) * q.v.x));
        q.v.x = F(X(inv) * q.v.x), q.v.y = F(X(inv) * q.v.y), q.v.z = F(X(inv) * q.v.z);
        q.normal.x = F(e2z * e1y - X(e2y) * e1z);
        q.normal.y = F(X(e2x) * e1z - e2z * e1x);
        q.normal.z = F(X(e2y) * e1x - X(e2x) * e1y);
        const CcCoord3d& n = q.normal;
        const X ninv = X(1.0f) / Fp::sqrt((X(n.x) * n.x + X(n.y) * n.y) + X(n.z) * n.z);
        q.normal.x = F(ninv * n.x), q.normal.y = F(ninv * n.y), q.normal.z = F(ninv * n.z);
    }

    // 0x10029500 PhMesh::AddPoly(a, b, c) (v: the nine floats). Each vertex
    // reuses the last point of the list that compares equal (float ==, so
    // -0 matches +0 and NaN nothing), else a new point is pushed; the radius
    // grows to the farthest of the three. Edges p0-p1, p1-p2, p2-p0 reuse the
    // last edge joining the two points (either way round), else a new edge
    // is pushed: dir = (b - a) / |b - a|^2 (no square root), len = |dir|.
    // The poly gets the arguments (not the reused points' coordinates).
    static void add_poly(MeshView& m, const float* v) {
        MeshPoint* P[3] = {nullptr, nullptr, nullptr};
        for (MeshPoint* q = m.points; q; q = q->next)
            for (int i = 0; i < 3; ++i)
                // PUE1 0x10029ae0: a NaN matches too
                if (same(q->p.x, v[3 * i]) && same(q->p.y, v[3 * i + 1]) && same(q->p.z, v[3 * i + 2])) P[i] = q;
        for (int i = 0; i < 3; ++i) {
            if (P[i]) continue;
            MeshPoint* q = Env::new_point();
            P[i] = q;
            mov96(&q->p, v + 3 * i);
            q->next = m.points;
            m.points = q;
        }
        for (MeshPoint* q : P) {
            const X len = Fp::sqrt((X(q->p.x) * q->p.x + X(q->p.y) * q->p.y) + X(q->p.z) * q->p.z);
            if (len > X(m.radius)) m.radius = F(len);
        }
        MeshEdge* E[3] = {nullptr, nullptr, nullptr};
        for (MeshEdge* e = m.edges; e; e = e->next)
            for (int i = 0; i < 3; ++i) {
                const MeshPoint *s = P[i], *t = P[(i + 1) % 3];
                if ((e->a == s && e->b == t) || (e->b == s && e->a == t)) E[i] = e;
            }
        for (int i = 0; i < 3; ++i) {
            if (E[i]) continue;
            MeshEdge* e = Env::new_edge();
            E[i] = e;
            e->a = P[i];
            e->b = P[(i + 1) % 3];
            const CcCoord3d &A = e->a->p, &B = e->b->p;
            const float d[3] = {F(X(B.x) - A.x), F(X(B.y) - A.y), F(X(B.z) - A.z)};
            const X inv = X(1.0f) / ((X(d[0]) * d[0] + X(d[1]) * d[1]) + X(d[2]) * d[2]);
            e->dir.x = F(inv * d[0]), e->dir.y = F(inv * d[1]), e->dir.z = F(inv * d[2]);
            const CcCoord3d& D = e->dir;
            e->len = F(Fp::sqrt((X(D.x) * D.x + X(D.y) * D.y) + X(D.z) * D.z));
            e->next = m.edges;
            m.edges = e;
        }
        MeshPoly* q = Env::new_mesh_poly();
        poly_init(*q, v, v + 3, v + 6);
        for (int i = 0; i < 3; ++i) q->e[i] = E[i], q->p[i] = P[i];
        q->next = m.polys;
        m.polys = q;
        ++m.count;
    }

    // The scene CcMesh's polys (+0x11c, linked by their first word) as
    // vertex indices (+0x8, +0xc, +0x10) into its vertex pointers (+0x128),
    // added as (v[+8], v[+0x10], v[+0xc]), floats moved as integers.
    static void add_scene_polys(MeshView& m, char* mesh) {
        const Ptr32<char>* verts = vfield<Ptr32<Ptr32<char>>>(mesh, 0x128);
        for (char* p = vfield<Ptr32<char>>(mesh, 0x11c); p; p = raw_field<Ptr32<char>>(p, 0)) {
            const int* idx = reinterpret_cast<const int*>(p);
            float v[9];
            mov96(v, verts[idx[2]]);
            mov96(v + 3, verts[idx[4]]);
            mov96(v + 6, verts[idx[3]]);
            add_poly(m, v);
        }
    }

    // 0x1001de60 CcMesh::CreatePhysMesh: 0 if +0x108 is set; the SRT from
    // the mesh's +0xa0 (rotation, scale) and +0x94 (translation).
    static MeshView* create_from_mesh(char* mesh) {
        if (vfield<char>(mesh, 0x108)) return nullptr;
        MeshView* m = Env::new_mesh();
        for (int i = 0; i < 11; ++i) mov32(m->rot + i, vat(mesh, 0xa0 + 4 * i));
        mov96(&m->pos, vat(mesh, 0x94));
        add_scene_polys(*m, mesh);
        return m;
    }

    // 0x1001df10 CcObject::CreatePhysMesh(follow): from the object's CcMesh
    // (+0x118), 0 without one; the object's world SRT, and the object as the
    // node to refresh it from when follow is set.
    static MeshView* create_from_object(char* o, bool follow) {
        char* mesh = vfield<Ptr32<char>>(o, 0x118);
        if (!mesh) return nullptr;
        MeshView* m = Env::new_mesh();
        Env::world_relation(o);
        for (int i = 0; i < 14; ++i) mov32(m->rot + i, vat(o, 0x58 + 4 * i));
        if (follow) m->node = o;
        add_scene_polys(*m, mesh);
        return m;
    }

    // ---- queries ----------------------------------------------------------

    // 0x10029910 PhMesh::GetCollision(a, d, world), mesh space: the polys
    // the segment a + t d crosses, nearest t below world->t (strictly). Per
    // poly, with w = a - p0 (stored) and n its normal: the plane must lie
    // between the ends, |w.n + d.n / 2| < |d.n| / 2; t = -(w.n / d.n), the hit
    // h = w + t d (x stored, y and z not; PUE1: y and z stored, x not), inside the triangle by the
    // barycentric tests (NaN passes them). The nearest hit's t and normal go
    // to the world; the normal is then rotated to world space.
    static int mesh_segment(MeshView& m, const CcCoord3d& a, const CcCoord3d& d, WorldView& w) {
        int hit = 0;
        for (MeshPoly* q = m.polys; q; q = q->next) {
            const CcCoord3d& P = q->p[0]->p;
            const CcCoord3d& n = q->normal;
            const float wx = F(X(a.x) - P.x), wy = F(X(a.y) - P.y), wz = F(X(a.z) - P.z);
            const X dn = (X(wz) * n.z + X(wy) * n.y) + X(wx) * n.x;
            const X dv = (X(n.z) * d.z + X(n.y) * d.y) + X(d.x) * n.x;
            if (!(fabsx(dn + X(0.5) * dv) < fabsx(dv) * X(0.5))) continue;
            const float t = F(Fp::neg(dn / dv));
            if (!nf::lt(t, w.t)) continue;  // PUE1 0x10029ef0: true for a NaN
            X hx, hy, hz;
            if (pue1()) {  // PUE1: h.x kept, t d.y and t d.z stored
                const float tby = F(X(t) * d.y), tbz = F(X(t) * d.z);
                hx = X(t) * d.x + wx, hy = X(wy) + tby, hz = X(wz) + tbz;
            } else {
                const X tbx = X(t) * d.x, tby = X(t) * d.y;
                const float tbz = F(X(t) * d.z);
                hx = X(F(tbx + wx)), hy = tby + wy, hz = X(wz) + tbz;
            }
            const X s = (hy * q->u.y + hz * q->u.z) + hx * q->u.x;
            const float sf = F(s);
            if (fabsx(X(0.5) - s) > X(0.5)) continue;
            const X r = (hy * q->v.y + hz * q->v.z) + hx * q->v.x;
            if (fabsx(X(0.5) - r) > X(0.5)) continue;
            if (X(sf) > X(1.0f) - r) continue;
            mov32(&w.t, &t);
            mov96(&w.normal, &q->normal);
            hit = 1;
        }
        if (hit) pue1() ? CL::rotate_t_mid(&w.normal.x, m.rot) : CL::rotate_t(&w.normal.x, m.rot);
        return hit;
    }

    // v = M^T v in place, sums grouped (m1 x + m4 y) + m7 z (PhMesh::GetCollision(p, r)).
    static void rotate_t2(float* v, const float* M) {
        const X y = (X(M[1]) * v[0] + X(M[4]) * v[1]) + X(M[7]) * v[2];
        const X z = (X(M[2]) * v[0] + X(M[5]) * v[1]) + X(M[8]) * v[2];
        const X x = (X(M[3]) * v[1] + X(M[6]) * v[2]) + X(v[0]) * M[0];
        v[0] = F(x), v[1] = F(y), v[2] = F(z);
    }

    // The push out of a sphere for an edge or a point at distance^2 d2 (the
    // offset e, stored): if d2 < r^2 (stored) and r - |e| beats the depth.
    static bool push(MeshView& m, float r, float r2, X d2, const float* e) {
        if (!nf::lt(d2, X(r2))) return false;  // PUE1 0x1002a0f0: true for a NaN
        const float dist = F(Fp::sqrt(d2));
        const X depth = X(r) - dist;
        if (!(depth > X(m.pen))) return false;
        const X inv = X(1.0f) / dist;
        m.pen = F(depth);
        m.dir.x = F(X(e[0]) * inv), m.dir.y = F(X(e[1]) * inv), m.dir.z = F(X(e[2]) * inv);
        return true;
    }

    // 0x10029b20 PhMesh::GetCollision(p, r): the sphere at p (mesh space),
    // radius r, against faces, then edges, then points; the deepest
    // penetration (from -FLT_MAX) and its direction (rotated to world space)
    // in pen / dir. A face counts when |w.n| <= r and p projects inside it;
    // an edge only if no face it borders ruled it out (the faces clear
    // `active` for the edges whose side p is on, or all three when the plane
    // is out of reach), then within its span; a point always.
    static int mesh_sphere(MeshView& m, const CcCoord3d& p, float r) {
        refresh(m);
        int hit = 0;
        set_bits(m.pen, 0xff7fffffu);
        for (MeshEdge* e = m.edges; e; e = e->next) e->active = true;
        for (MeshPoly* q = m.polys; q; q = q->next) {
            const CcCoord3d& P = q->p[0]->p;
            const CcCoord3d& n = q->normal;
            const float wx = F(X(p.x) - P.x), wy = F(X(p.y) - P.y);
            const X wzx = X(p.z) - P.z;  // kept unrounded for the normal's product
            const float wz = F(wzx);
            const X dn = (wzx * n.z + X(wy) * n.y) + X(wx) * n.x;
            const float dnf = F(dn);
            if (!(X(r) >= fabsx(dn))) {  // also for NaN (the original tests C0 alone)
                q->e[0]->active = false, q->e[1]->active = false, q->e[2]->active = false;
                continue;
            }
            const X s = (X(wz) * q->u.z + X(wy) * q->u.y) + X(wx) * q->u.x;
            const X t = (X(wz) * q->v.z + X(wy) * q->v.y) + X(wx) * q->v.x;
            const bool in_s = !(fabsx(X(0.5) - s) > X(0.5));
            const bool in_t = !(fabsx(X(0.5) - t) > X(0.5));
            const bool in_d = !(s > X(1.0f) - t);
            if (in_s) q->e[0]->active = false;
            if (in_t) q->e[2]->active = false;
            if (in_d) q->e[1]->active = false;
            if (!(in_s && in_t && in_d)) continue;
            if (!(dnf >= 0.0f)) {  // also for NaN
                const X depth = X(dnf) + r;
                if (!(depth > X(m.pen))) continue;
                m.dir.x = F(Fp::neg(X(n.x))), m.dir.y = F(Fp::neg(X(n.y))), m.dir.z = F(Fp::neg(X(n.z)));
                m.pen = F(depth);
                Env::mesh_note(1);
            } else {
                const X depth = X(r) - dnf;
                if (!(depth > X(m.pen))) continue;
                mov96(&m.dir, &n);
                m.pen = F(depth);
                Env::mesh_note(0);
            }
            hit = 1;
        }
        const float r2 = F(X(r) * r);
        for (MeshEdge* e = m.edges; e; e = e->next) {
            if (!e->active) continue;
            const CcCoord3d& A = e->a->p;
            const CcCoord3d& D = e->dir;
            const X wx = X(p.x) - A.x;
            const float wy = F(X(p.y) - A.y);
            const X wzx = X(p.z) - A.z;
            const float wz = F(wzx);
            const X k0 = (wzx * D.z + X(wy) * D.y) + wx * D.x;
            if (!nf::le(fabsx(X(0.5) - k0), X(0.5))) continue;  // PUE1: true for a NaN
            const X k = Fp::keep(k0 / (X(e->len) * e->len));
            if (pue1()) {  // PUE1 0x1002a1f9: x's and y's products stored, z's kept
                const float kdx = F(k * D.x), kdy = F(k * D.y);
                const float o[3] = {F(wx - kdx), F(X(wy) - kdy), F(wzx - k * D.z)};
                const X d2 = (X(o[2]) * o[2] + X(o[1]) * o[1]) + X(o[0]) * o[0];
                if (push(m, r, r2, d2, o)) hit = 1, Env::mesh_note(2);
                continue;
            }
            const X kdx = k * D.x;
            const float kdy = F(k * D.y), kdz = F(k * D.z);
            const X ezx = X(wz) - kdz;
            const float o[3] = {F(wx - kdx), F(X(wy) - kdy), F(ezx)};
            const X d2 = (ezx * o[2] + X(o[1]) * o[1]) + X(o[0]) * o[0];
            if (push(m, r, r2, d2, o)) hit = 1, Env::mesh_note(2);
        }
        for (MeshPoint* pt = m.points; pt; pt = pt->next) {
            const CcCoord3d& A = pt->p;
            const X wzx = X(p.z) - A.z;
            const float o[3] = {F(X(p.x) - A.x), F(X(p.y) - A.y), F(wzx)};
            const X d2 = (wzx * o[2] + X(o[1]) * o[1]) + X(o[0]) * o[0];
            if (push(m, r, r2, d2, o)) hit = 1, Env::mesh_note(3);
        }
        if (hit) rotate_t2(&m.dir.x, m.rot);
        return hit;
    }

    // World point to a mesh's space: m (p - pos) / scale^2, sums grouped
    // (z m[i+2] + y m[i+1]) + x m[i] (the differences unrounded).
    static void to_mesh(const MeshView& m, X dx, X dy, X dz, CcCoord3d& l) {
        const float* M = m.rot;
        l.x = F(((dz * M[2] + dy * M[1]) + dx * M[0]) * m.inv_scale2);
        l.y = F(((dz * M[5] + dy * M[4]) + dx * M[3]) * m.inv_scale2);
        l.z = F(((dz * M[8] + dy * M[7]) + dx * M[6]) * m.inv_scale2);
    }
    // Reach test: |l|^2 < R^2 (strictly; NaN fails).
    static bool in_reach(const CcCoord3d& l, X R) {
        const X d2 = (X(l.z) * l.z + X(l.y) * l.y) + X(l.x) * l.x;
        return R * R > d2;
    }

    // ---- box queries ------------------------------------------------------

    // Test coverage: which axis separated (base + 0: plane, 1-3: box axes,
    // 4-12: crosses U0 x E1 .. U2 x E3), base + 13: overlap.
    static bool sep_note(bool sep, int id) {
        if (sep) Env::mesh_note(id);
        return sep;
    }

    // The box of a CcSRT: centre t, half axes the rows (rotation x scale x
    // half extent), here in mesh space: centre c, unit axes U, half lengths L.
    struct Box {
        CcCoord3d c;
        float U[3][3];
        float L[3];
    };

    // 0x100200e0: a x b, each component rounded.
    static void cross(const float* a, const float* b, float* r) {
        const float x = F(X(a[1]) * b[2] - X(b[1]) * a[2]);
        const float y = F(X(b[0]) * a[2] - X(a[0]) * b[2]);
        const float z = F(X(b[1]) * a[0] - X(a[1]) * b[0]);
        r[0] = x, r[1] = y, r[2] = z;
    }

    // Separated along an axis: every projection beyond +R, or every one
    // beyond -R (strictly; NaN never separates; in PUE1 a NaN is beyond -R).
    static bool beyond3(X a, X b, X c, float R) {
        if (a > X(R) && b > X(R) && c > X(R)) return true;
        const float nR = -R;
        return nf::lt(a, X(nR)) && nf::lt(b, X(nR)) && nf::lt(c, X(nR));
    }
    static bool beyond2(X a, X b, float R) {
        if (a > X(R) && b > X(R)) return true;
        const float nR = -R;
        return nf::lt(a, X(nR)) && nf::lt(b, X(nR));
    }

    // The axes from the SRT's rows: unrounded z of the first two rows, the
    // lengths stored, then each row divided by its length.
    static void box_normalize(Box& B, const float* A0, X a0z, const float* A1, X a1z, const float* A2) {
        const X inv0 = X(1.0f) / B.L[0];
        B.U[0][0] = F(X(A0[0]) * inv0), B.U[0][1] = F(X(A0[1]) * inv0), B.U[0][2] = F(a0z * inv0);
        const X inv1 = X(1.0f) / B.L[1];
        B.U[1][0] = F(X(A1[0]) * inv1), B.U[1][1] = F(X(A1[1]) * inv1), B.U[1][2] = F(a1z * inv1);
        const X inv2 = X(1.0f) / B.L[2];
        B.U[2][0] = F(X(A2[0]) * inv2), B.U[2][1] = F(X(A2[1]) * inv2), B.U[2][2] = F(X(A2[2]) * inv2);
    }

    // 0x1002a350's setup: false when the box's bounding sphere (radius |rows|)
    // misses the mesh's (strictly; NaN goes on).
    static bool box_setup_test(MeshView& m, const CcSRT& s, Box& B) {
        refresh(m);
        to_mesh(m, X(s.t.x) - m.pos.x, X(s.t.y) - m.pos.y, X(s.t.z) - m.pos.z, B.c);
        const CcCoord3d& c = B.c;
        const X D = Fp::sqrt((X(c.z) * c.z + X(c.y) * c.y) + X(c.x) * c.x);
        const float* r = s.m;
        const X S0 = (X(r[0]) * r[0] + X(r[1]) * r[1]) + X(r[2]) * r[2];
        const X S2 = (X(r[6]) * r[6] + X(r[7]) * r[7]) + X(r[8]) * r[8];
        const X S1 = (X(r[3]) * r[3] + X(r[4]) * r[4]) + X(r[5]) * r[5];
        if (Fp::sqrt((S0 + S2) + S1) + m.radius < D) return false;
        const float* M = m.rot;
        const float k = m.inv_scale2;
        float A[3][3];
        X az[2];
        for (int i = 0; i < 3; ++i) {
            const float* v = r + 3 * i;
            A[i][0] = F(((X(v[2]) * M[2] + X(v[1]) * M[1]) + X(v[0]) * M[0]) * k);
            A[i][1] = F(((X(v[0]) * M[3] + X(v[2]) * M[5]) + X(v[1]) * M[4]) * k);
            const X z = ((X(v[1]) * M[7] + X(v[0]) * M[6]) + X(v[2]) * M[8]) * k;
            if (i < 2) az[i] = z;
            else A[2][2] = F(z);
        }
        B.L[0] = F(Fp::sqrt((az[0] * az[0] + X(A[0][1]) * A[0][1]) + X(A[0][0]) * A[0][0]));
        B.L[1] = F(Fp::sqrt((az[1] * az[1] + X(A[1][1]) * A[1][1]) + X(A[1][0]) * A[1][0]));
        B.L[2] = F(Fp::sqrt((X(A[2][2]) * A[2][2] + X(A[2][1]) * A[2][1]) + X(A[2][0]) * A[2][0]));
        box_normalize(B, A[0], az[0], A[1], az[1], A[2]);
        return true;
    }

    // PUE1 0x1002a900's setup: the centre's z and the bounding test unrounded (a
    // NaN misses), the rows' y and z summed in other orders, the second row's z
    // stored.
    static bool box_setup_test_pue1(MeshView& m, const CcSRT& s, Box& B) { return box_setup_pue1(m, s, B, false); }
    // PUE1 0x1002b9b0's: the same centre and test; the first row's y summed as
    // the second's, and L0, L1 summed (z, y) + x and (z, x) + y.
    static bool box_setup_list_pue1(MeshView& m, const CcSRT& s, Box& B) { return box_setup_pue1(m, s, B, true); }
    static bool box_setup_pue1(MeshView& m, const CcSRT& s, Box& B, bool list) {
        refresh(m);
        const X dx = X(s.t.x) - m.pos.x, dy = X(s.t.y) - m.pos.y, dz = X(s.t.z) - m.pos.z;
        const float* M = m.rot;
        const float k = m.inv_scale2;
        B.c.x = F(((dz * M[2] + dy * M[1]) + dx * M[0]) * k);
        B.c.y = F(((dz * M[5] + dy * M[4]) + dx * M[3]) * k);
        const X cz = ((dz * M[8] + dy * M[7]) + dx * M[6]) * k;
        B.c.z = F(cz);
        const X D = Fp::sqrt((X(B.c.y) * B.c.y + cz * cz) + X(B.c.x) * B.c.x);
        const float* r = s.m;
        const X S0 = (X(r[0]) * r[0] + X(r[1]) * r[1]) + X(r[2]) * r[2];
        const X S1 = (X(r[3]) * r[3] + X(r[4]) * r[4]) + X(r[5]) * r[5];
        const X S2 = (X(r[6]) * r[6] + X(r[7]) * r[7]) + X(r[8]) * r[8];
        if (nf::lt(Fp::sqrt((S2 + S1) + S0) + m.radius, D)) return false;
        float A[3][3];
        for (int i = 0; i < 3; ++i) {
            const float* v = r + 3 * i;
            A[i][0] = F(((X(v[2]) * M[2] + X(v[1]) * M[1]) + X(v[0]) * M[0]) * k);
            A[i][1] = i == 1 || list ? F(((X(v[0]) * M[3] + X(v[2]) * M[5]) + X(v[1]) * M[4]) * k)
                             : F(((X(v[1]) * M[4] + X(v[2]) * M[5]) + X(v[0]) * M[3]) * k);
        }
        const float* v = r;
        const X az0 = ((X(v[2]) * M[8] + X(v[1]) * M[7]) + X(v[0]) * M[6]) * k;
        for (int i = 1; i < 3; ++i) {
            v = r + 3 * i;
            A[i][2] = F(((X(v[1]) * M[7] + X(v[2]) * M[8]) + X(v[0]) * M[6]) * k);
        }
        B.L[0] = F(Fp::sqrt((az0 * az0 + X(A[0][1]) * A[0][1]) + X(A[0][0]) * A[0][0]));
        if (list) {
            B.L[1] = F(Fp::sqrt((X(A[1][2]) * A[1][2] + X(A[1][0]) * A[1][0]) + X(A[1][1]) * A[1][1]));
            B.L[2] = F(Fp::sqrt((X(A[2][0]) * A[2][0] + X(A[2][2]) * A[2][2]) + X(A[2][1]) * A[2][1]));
        } else {
            B.L[1] = F(Fp::sqrt((X(A[1][2]) * A[1][2] + X(A[1][1]) * A[1][1]) + X(A[1][0]) * A[1][0]));
            B.L[2] = F(Fp::sqrt((X(A[2][2]) * A[2][2] + X(A[2][1]) * A[2][1]) + X(A[2][0]) * A[2][0]));
        }
        box_normalize(B, A[0], az0, A[1], X(A[1][2]), A[2]);
        return true;
    }

    // 0x1002b410's setup: the same, compiled with other sum orders.
    static bool box_setup_list(MeshView& m, const CcSRT& s, Box& B) {
        refresh(m);
        to_mesh(m, X(s.t.x) - m.pos.x, X(s.t.y) - m.pos.y, X(s.t.z) - m.pos.z, B.c);
        const CcCoord3d& c = B.c;
        const X D = Fp::sqrt((X(c.x) * c.x + X(c.z) * c.z) + X(c.y) * c.y);
        const float* r = s.m;
        const X S1 = (X(r[3]) * r[3] + X(r[4]) * r[4]) + X(r[5]) * r[5];
        const X S0 = (X(r[0]) * r[0] + X(r[1]) * r[1]) + X(r[2]) * r[2];
        const X S2 = (X(r[6]) * r[6] + X(r[7]) * r[7]) + X(r[8]) * r[8];
        if (Fp::sqrt((S1 + S0) + S2) + m.radius < D) return false;
        const float* M = m.rot;
        const float k = m.inv_scale2;
        float A[3][3];
        X az[2];
        for (int i = 0; i < 3; ++i) {
            const float* v = r + 3 * i;
            A[i][0] = F(((X(v[2]) * M[2] + X(v[1]) * M[1]) + X(v[0]) * M[0]) * k);
            A[i][1] = F(((X(v[2]) * M[5] + X(v[1]) * M[4]) + X(v[0]) * M[3]) * k);
            const X z = ((X(v[2]) * M[8] + X(v[1]) * M[7]) + X(v[0]) * M[6]) * k;
            if (i < 2) az[i] = z;
            else A[2][2] = F(z);
        }
        B.L[0] = F(Fp::sqrt((X(A[0][0]) * A[0][0] + az[0] * az[0]) + X(A[0][1]) * A[0][1]));
        B.L[1] = F(Fp::sqrt((X(A[1][0]) * A[1][0] + az[1] * az[1]) + X(A[1][1]) * A[1][1]));
        B.L[2] = F(Fp::sqrt((X(A[2][0]) * A[2][0] + X(A[2][2]) * A[2][2]) + X(A[2][1]) * A[2][1]));
        box_normalize(B, A[0], az[0], A[1], az[1], A[2]);
        return true;
    }

    // A poly's corners relative to the box: D = p0 - c, E1 = p1 - p0,
    // E2 = p2 - p0 and N = E1 x E2, all rounded.
    struct Tri {
        float D[3], E1[3], E2[3], N[3];
    };
    static void tri(const MeshPoly& q, const Box& B, Tri& T) {
        const CcCoord3d &P0 = q.p[0]->p, &P1 = q.p[1]->p, &P2 = q.p[2]->p;
        T.D[0] = F(X(P0.x) - B.c.x), T.D[1] = F(X(P0.y) - B.c.y), T.D[2] = F(X(P0.z) - B.c.z);
        T.E1[0] = F(X(P1.x) - P0.x), T.E1[1] = F(X(P1.y) - P0.y), T.E1[2] = F(X(P1.z) - P0.z);
        T.E2[0] = F(X(P2.x) - P0.x), T.E2[1] = F(X(P2.y) - P0.y), T.E2[2] = F(X(P2.z) - P0.z);
        const float *a = T.E1, *b = T.E2;
        T.N[0] = F(X(b[2]) * a[1] - X(b[1]) * a[2]);
        T.N[1] = F(X(b[0]) * a[2] - X(b[2]) * a[0]);
        T.N[2] = F(X(b[1]) * a[0] - X(b[0]) * a[1]);
    }
    // u x v unrounded (the inline crosses).
    static void cross_x(const float* u, const float* v, X* r) {
        r[0] = X(u[1]) * v[2] - X(u[2]) * v[1];
        r[1] = X(u[2]) * v[0] - X(v[2]) * u[0];
        r[2] = X(v[1]) * u[0] - X(u[1]) * v[0];
    }
    static X dot_x(const X* c, const float* d) { return (c[2] * d[2] + c[1] * d[1]) + c[0] * d[0]; }

    // 0x1002a350 PhMesh::GetCollision(CcSRT& box): whether the box overlaps a
    // poly, by the 13 separating axes (the poly's normal, the box axes, the
    // box axes crossed with the edges E1, E2, E3 = E2 - E1); 1 at the first.
    static int mesh_box(MeshView& m, const CcSRT& s) {
        if (pue1()) return mesh_box_pue1(m, s);
        Box B;
        if (!box_setup_test(m, s, B)) return 0;
        const float *U0 = B.U[0], *U1 = B.U[1], *U2 = B.U[2];
        const float L0 = B.L[0], L1 = B.L[1], L2 = B.L[2];
        for (MeshPoly* q = m.polys; q; q = q->next) {
            Tri T;
            tri(*q, B, T);
            const float *D = T.D, *E1 = T.E1, *E2 = T.E2, *N = T.N;
            // the plane
            const X dist = (X(N[2]) * D[2] + X(N[1]) * D[1]) + X(N[0]) * D[0];
            const float nU0 = F((X(N[0]) * U0[0] + X(U0[2]) * N[2]) + X(U0[1]) * N[1]);
            const X nU2 = (X(N[0]) * U2[0] + X(U2[2]) * N[2]) + X(U2[1]) * N[1];
            const X nU1 = (X(N[0]) * U1[0] + X(U1[2]) * N[2]) + X(U1[1]) * N[1];
            const X R = (fabsx(nU2) * L2 + fabsx(nU1) * L1) + fabsx(X(nU0)) * L0;
            if (sep_note(dist > R || dist < Fp::neg(R), 4)) continue;
            // box axis 0
            const X p0 = (X(D[0]) * U0[0] + X(U0[2]) * D[2]) + X(U0[1]) * D[1];
            const X e1u0 = (X(E1[0]) * U0[0] + X(U0[2]) * E1[2]) + X(U0[1]) * E1[1];
            const float e1u0f = F(e1u0);
            const float a1 = F(e1u0 + p0);
            const X e2u0 = (X(E2[0]) * U0[0] + X(U0[2]) * E2[2]) + X(U0[1]) * E2[1];
            if (sep_note(beyond3(p0, X(a1), X(F(e2u0 + p0)), L0), 5)) continue;
            // box axis 1
            const X q0 = (X(D[0]) * U1[0] + X(U1[2]) * D[2]) + X(U1[1]) * D[1];
            const X e1u1 = (X(E1[0]) * U1[0] + X(U1[2]) * E1[2]) + X(U1[1]) * E1[1];
            const float e1u1f = F(e1u1);
            const float b1 = F(e1u1 + q0);
            const float y1 = F(X(U1[1]) * E2[1]), z1 = F(X(U1[2]) * E2[2]);
            const X x1 = X(E2[0]) * U1[0];
            const float x1f = F(x1);
            if (sep_note(beyond3(q0, X(b1), X(F(((x1 + z1) + y1) + q0)), L1), 6)) continue;
            // box axis 2
            const X r0 = (X(D[0]) * U2[0] + X(U2[2]) * D[2]) + X(U2[1]) * D[1];
            const X e1u2 = (X(E1[0]) * U2[0] + X(U2[2]) * E1[2]) + X(U2[1]) * E1[1];
            const float e1u2f = F(e1u2);
            const float c1 = F(e1u2 + r0);
            const float y2 = F(X(U2[1]) * E2[1]), z2 = F(X(U2[2]) * E2[2]);
            const X x2 = X(E2[0]) * U2[0];
            const float x2f = F(x2);
            if (sep_note(beyond3(r0, X(c1), X(F(((x2 + z2) + y2) + r0)), L2), 7)) continue;
            // U0 x E1, U0 x E2, U0 x E3: projections q (v0) and q -/+ nU0
            const float ae1u2 = F(fabsx(X(e1u2f)));
            X cr[3];
            {
                const float R1 = F(fabsx(X(e1u1f)) * L2 + X(ae1u2) * L1);
                cross_x(U0, E1, cr);
                const X qq = dot_x(cr, D);
                if (sep_note(beyond2(qq, X(F(X(nU0) + qq)), R1), 8)) continue;
            }
            {
                const float R2 = F(fabsx((X(x1f) + z1) + y1) * L2 + fabsx((X(x2f) + z2) + y2) * L1);
                cross_x(U0, E2, cr);
                const X qq = dot_x(cr, D);
                if (sep_note(beyond2(qq, X(F(qq - nU0)), R2), 9)) continue;
            }
            const float E3[3] = {F(X(E2[0]) - E1[0]), F(X(E2[1]) - E1[1]), F(X(E2[2]) - E1[2])};
            {
                const X a = fabsx((X(E3[0]) * U1[0] + X(U1[2]) * E3[2]) + X(U1[1]) * E3[1]) * L2;
                const float R3 = F(a + fabsx((X(E3[0]) * U2[0] + X(U2[2]) * E3[2]) + X(U2[1]) * E3[1]) * L1);
                cross_x(U0, E3, cr);
                const X qq = dot_x(cr, D);
                if (sep_note(beyond2(qq, X(F(qq - nU0)), R3), 10)) continue;
            }
            // U1 x E1 (stored components), then U1 x E2, U1 x E3 and U2 x E*
            // through the helpers 0x100200e0 (cross) and 0x10005230 (dot).
            {
                const float R4 = F(fabsx(X(e1u0f)) * L2 + X(ae1u2) * L0);
                const float C[3] = {F(X(U1[1]) * E1[2] - X(U1[2]) * E1[1]), F(X(U1[2]) * E1[0] - X(E1[2]) * U1[0]),
                                    F(X(E1[1]) * U1[0] - X(U1[1]) * E1[0])};
                const float qf = F(CL::dot(C, D));
                if (sep_note(beyond2(X(qf), CL::dot(U1, N) + qf, R4), 11)) continue;
            }
            const float* const E[3] = {E1, E2, E3};
            bool sep = false;
            for (int j = 1; j < 3 && !sep; ++j) {  // U1 x E2, U1 x E3
                const float a = F(fabsx(CL::dot(U0, E[j])) * L2);
                const float R = F(fabsx(CL::dot(U2, E[j])) * L0 + a);
                float C[3];
                cross(U1, E[j], C);
                const float qf = F(CL::dot(C, D));
                sep = sep_note(beyond2(X(qf), X(qf) - CL::dot(U1, N), R), 11 + j);
            }
            for (int j = 0; j < 3 && !sep; ++j) {  // U2 x E1, E2, E3
                const float a = F(fabsx(CL::dot(U0, E[j])) * L1);
                const float R = F(fabsx(CL::dot(U1, E[j])) * L0 + a);
                float C[3];
                cross(U2, E[j], C);
                const float qf = F(CL::dot(C, D));
                const X n = CL::dot(U2, N);
                sep = sep_note(beyond2(X(qf), j == 0 ? n + qf : X(qf) - n, R), 14 + j);
            }
            if (!sep) return Env::mesh_note(17), 1;
        }
        return 0;
    }

    // PUE1 0x1002a900: mesh_box as 8447 compiled it. The box axes' dot products
    // with E1 and E2 keep their y and z terms and store the x one (U2's with D
    // and N summed z, y, x), the U1 x E1 cross is inline and unrounded; the
    // axes after it are PT-BR's (the same helpers).
    static int mesh_box_pue1(MeshView& m, const CcSRT& s) {
        Box B;
        if (!box_setup_test_pue1(m, s, B)) return 0;
        const float *U0 = B.U[0], *U1 = B.U[1], *U2 = B.U[2];
        const float L0 = B.L[0], L1 = B.L[1], L2 = B.L[2];
        // u.(z, y, x) with u's x product stored
        auto zyx = [](const float* u, const float* e, float xf) { return (X(u[2]) * e[2] + X(u[1]) * e[1]) + xf; };
        for (MeshPoly* q = m.polys; q; q = q->next) {
            Tri T;
            tri(*q, B, T);
            const float *D = T.D, *E1 = T.E1, *E2 = T.E2, *N = T.N;
            // the plane
            const X dist = (X(N[2]) * D[2] + X(N[1]) * D[1]) + X(N[0]) * D[0];
            const float nU0 = F((X(N[0]) * U0[0] + X(U0[2]) * N[2]) + X(U0[1]) * N[1]);
            const X nU2 = (X(U2[2]) * N[2] + X(U2[1]) * N[1]) + X(N[0]) * U2[0];
            const X nU1 = (X(N[0]) * U1[0] + X(U1[2]) * N[2]) + X(U1[1]) * N[1];
            const X R = (fabsx(nU2) * L2 + fabsx(nU1) * L1) + fabsx(X(nU0)) * L0;
            if (sep_note(dist > R || nf::lt(dist, Fp::neg(R)), 4)) continue;
            // box axis 0
            const X p0 = (X(D[0]) * U0[0] + X(U0[2]) * D[2]) + X(U0[1]) * D[1];
            const X e1u0 = zyx(U0, E1, F(X(E1[0]) * U0[0]));
            const X e2u0 = (X(E2[0]) * U0[0] + X(U0[2]) * E2[2]) + X(U0[1]) * E2[1];
            if (sep_note(beyond3(p0, X(F(e1u0 + p0)), X(F(e2u0 + p0)), L0), 5)) continue;
            // box axis 1
            const X q0 = (X(D[0]) * U1[0] + X(U1[2]) * D[2]) + X(U1[1]) * D[1];
            const X e1u1 = zyx(U1, E1, F(X(E1[0]) * U1[0]));
            const X e2u1 = zyx(U1, E2, F(X(E2[0]) * U1[0]));
            if (sep_note(beyond3(q0, X(F(e1u1 + q0)), X(F(e2u1 + q0)), L1), 6)) continue;
            // box axis 2
            const X r0 = (X(U2[2]) * D[2] + X(U2[1]) * D[1]) + X(D[0]) * U2[0];
            const X e1u2 = zyx(U2, E1, F(X(E1[0]) * U2[0]));
            const X e2u2 = zyx(U2, E2, F(X(E2[0]) * U2[0]));
            if (sep_note(beyond3(r0, X(F(e1u2 + r0)), X(F(e2u2 + r0)), L2), 7)) continue;
            // U0 x E1, U0 x E2, U0 x E3
            const float ae1u2 = F(fabsx(e1u2));
            X cr[3];
            {
                const float R1 = F(fabsx(e1u1) * L2 + X(ae1u2) * L1);
                cross_x(U0, E1, cr);
                const X qq = dot_x(cr, D);
                if (sep_note(beyond2(qq, X(F(X(nU0) + qq)), R1), 8)) continue;
            }
            {
                const float R2 = F(fabsx(e2u1) * L2 + fabsx(e2u2) * L1);
                cross_x(U0, E2, cr);
                const X qq = dot_x(cr, D);
                if (sep_note(beyond2(qq, X(F(qq - nU0)), R2), 9)) continue;
            }
            const float E3[3] = {F(X(E2[0]) - E1[0]), F(X(E2[1]) - E1[1]), F(X(E2[2]) - E1[2])};
            {
                const X a = fabsx((X(U1[2]) * E3[2] + X(U1[1]) * E3[1]) + X(E3[0]) * U1[0]) * L2;
                const float R3 = F(a + fabsx((X(U2[2]) * E3[2] + X(U2[1]) * E3[1]) + X(E3[0]) * U2[0]) * L1);
                cross_x(U0, E3, cr);
                const X qq = dot_x(cr, D);
                if (sep_note(beyond2(qq, X(F(qq - nU0)), R3), 10)) continue;
            }
            // U1 x E1 inline and unrounded
            {
                const float R4 = F(fabsx(e1u0) * L2 + X(ae1u2) * L0);
                const X c0 = X(U1[1]) * E1[2] - X(U1[2]) * E1[1];
                const X c1 = X(U1[2]) * E1[0] - X(E1[2]) * U1[0];
                const X c2 = X(E1[1]) * U1[0] - X(U1[1]) * E1[0];
                const float qf = F((c2 * D[2] + c1 * D[1]) + c0 * D[0]);
                if (sep_note(beyond2(X(qf), CL::dot(U1, N) + qf, R4), 11)) continue;
            }
            const float* const E[3] = {E1, E2, E3};
            bool sep = false;
            for (int j = 1; j < 3 && !sep; ++j) {  // U1 x E2, U1 x E3
                const float a = F(fabsx(CL::dot(U0, E[j])) * L2);
                const float R = F(fabsx(CL::dot(U2, E[j])) * L0 + a);
                float C[3];
                cross(U1, E[j], C);
                const float qf = F(CL::dot(C, D));
                sep = sep_note(beyond2(X(qf), X(qf) - CL::dot(U1, N), R), 11 + j);
            }
            for (int j = 0; j < 3 && !sep; ++j) {  // U2 x E1, E2, E3
                const float a = F(fabsx(CL::dot(U0, E[j])) * L1);
                const float R = F(fabsx(CL::dot(U1, E[j])) * L0 + a);
                float C[3];
                cross(U2, E[j], C);
                const float qf = F(CL::dot(C, D));
                const X n = CL::dot(U2, N);
                sep = sep_note(beyond2(X(qf), j == 0 ? n + qf : X(qf) - n, R), 14 + j);
            }
            if (!sep) return Env::mesh_note(17), 1;
        }
        return 0;
    }

    // 0x1002c7e0: a mesh point to world space, M^T v + translation.
    static void point_to_world(float* v, const float* srt) {
        const X y = (X(srt[7]) * v[2] + X(srt[1]) * v[0]) + X(srt[4]) * v[1];
        const X z = (X(srt[8]) * v[2] + X(srt[2]) * v[0]) + X(srt[5]) * v[1];
        const X x = (X(srt[6]) * v[2] + X(srt[3]) * v[1]) + X(srt[0]) * v[0];
        // PUE1 0x1002cca0: z stored before its translation
        v[0] = F(x + srt[11]), v[1] = F(y + srt[12]), v[2] = F((pue1() ? X(F(z)) : z) + srt[13]);
    }

    // 0x1002b410 PhMesh::GetCollisionList(CcSRT& box, list): the same 13 axes
    // (compiled with other roundings: the box axes' products with E1 and E2
    // stored, the U0 and U1 crosses inline, the U2 ones through the
    // helpers), and every overlapping poly is added to the list in world
    // space, as the BSP walks do: v0, e1, e2, e1 x e2, the normal rotated and
    // normalised, and u, v rotated (+0x50, +0x5c). The list's poly pointer
    // (+0x10) stays 0.
    static void mesh_box_list(MeshView& m, const CcSRT& s, CollidedPolyList* list) {
        if (pue1()) return mesh_box_list_pue1(m, s, list);
        Box B;
        if (!box_setup_list(m, s, B)) return;
        const float *U0 = B.U[0], *U1 = B.U[1], *U2 = B.U[2];
        const float L0 = B.L[0], L1 = B.L[1], L2 = B.L[2];
        for (MeshPoly* q = m.polys; q; q = q->next) {
            Tri T;
            tri(*q, B, T);
            const float *D = T.D, *E1 = T.E1, *E2 = T.E2, *N = T.N;
            // the plane; the products for N . U1 and N . U0 stored
            const X dist = (X(N[2]) * D[2] + X(N[1]) * D[1]) + X(N[0]) * D[0];
            const float t0 = F(X(N[0]) * U1[0]), t1 = F(X(U1[2]) * N[2]), t2 = F(X(U1[1]) * N[1]);
            const float t3 = F(X(N[0]) * U0[0]), t4 = F(X(U0[2]) * N[2]), t5 = F(X(U0[1]) * N[1]);
            const X nU2 = (X(U2[2]) * N[2] + X(U2[1]) * N[1]) + X(N[0]) * U2[0];
            const X R = (fabsx(nU2) * L2 + fabsx((X(t2) + t1) + t0) * L1) + fabsx((X(t5) + t4) + t3) * L0;
            if (sep_note(dist > R || dist < Fp::neg(R), 18)) continue;
            // box axes: E1 . U summed (x + y) + z, E2 . U (x + z) + y, products stored
            float ex[3][2], ey[3][2], ez[3][2];  // [axis][E1, E2]
            const float* const U[3] = {U0, U1, U2};
            const float Ls[3] = {L0, L1, L2};
            bool sep = false;
            for (int i = 0; i < 3 && !sep; ++i) {
                const float* u = U[i];
                const X p0 = (X(u[2]) * D[2] + X(u[1]) * D[1]) + X(D[0]) * u[0];
                ez[i][0] = F(X(u[2]) * E1[2]), ey[i][0] = F(X(u[1]) * E1[1]);
                const X x1 = X(E1[0]) * u[0];
                ex[i][0] = F(x1);
                const float a1 = F(((x1 + ey[i][0]) + ez[i][0]) + p0);
                ey[i][1] = F(X(u[1]) * E2[1]), ez[i][1] = F(X(u[2]) * E2[2]);
                const X x2 = X(E2[0]) * u[0];
                ex[i][1] = F(x2);
                sep = sep_note(beyond3(p0, X(a1), X(F(((x2 + ez[i][1]) + ey[i][1]) + p0)), Ls[i]), 19 + i);
            }
            if (sep) continue;
            auto e1u = [&](int i) { return (X(ex[i][0]) + ey[i][0]) + ez[i][0]; };
            auto e2u = [&](int i) { return (X(ex[i][1]) + ez[i][1]) + ey[i][1]; };
            const float ae1u2 = F(fabsx(e1u(2))), ae2u2 = F(fabsx(e2u(2)));
            X cr[3];
            // U0 x E1, E2, E3
            const X nU0 = (X(t5) + t4) + t3;
            const float nU0f = F(nU0);
            {
                const float R1 = F(fabsx(e1u(1)) * L2 + X(ae1u2) * L1);
                cross_x(U0, E1, cr);
                const X qq = dot_x(cr, D);
                if (sep_note(beyond2(qq, X(F(nU0 + qq)), R1), 22)) continue;
            }
            {
                const float R2 = F(fabsx(e2u(1)) * L2 + X(ae2u2) * L1);
                cross_x(U0, E2, cr);
                const X qq = dot_x(cr, D);
                if (sep_note(beyond2(qq, X(F(qq - nU0f)), R2), 23)) continue;
            }
            const float E3[3] = {F(X(E2[0]) - E1[0]), F(X(E2[1]) - E1[1]), F(X(E2[2]) - E1[2])};
            const float ae3u2 = F(fabsx((X(U2[2]) * E3[2] + X(U2[1]) * E3[1]) + X(E3[0]) * U2[0]));
            {
                const float R3 = F(fabsx((X(U1[2]) * E3[2] + X(U1[1]) * E3[1]) + X(E3[0]) * U1[0]) * L2 + X(ae3u2) * L1);
                cross_x(U0, E3, cr);
                const X qq = dot_x(cr, D);
                if (sep_note(beyond2(qq, X(F(qq - nU0f)), R3), 24)) continue;
            }
            // U1 x E1, E2 inline; U1 x E3 through the helpers
            const X nU1 = (X(t2) + t1) + t0;
            const float nU1f = F(nU1);
            {
                const float R4 = F(fabsx(e1u(0)) * L2 + X(ae1u2) * L0);
                cross_x(U1, E1, cr);
                const X qq = dot_x(cr, D);
                if (sep_note(beyond2(qq, X(F(nU1 + qq)), R4), 25)) continue;
            }
            {
                const float R5 = F(fabsx(e2u(0)) * L2 + X(ae2u2) * L0);
                cross_x(U1, E2, cr);
                const X qq = dot_x(cr, D);
                if (sep_note(beyond2(qq, X(F(qq - nU1f)), R5), 26)) continue;
            }
            {
                const float R6 = F(fabsx((X(U0[2]) * E3[2] + X(U0[1]) * E3[1]) + X(E3[0]) * U0[0]) * L2 + X(ae3u2) * L0);
                float C[3];
                cross(U1, E3, C);
                const float qf = F(CL::dot(C, D));
                if (sep_note(beyond2(X(qf), X(qf) - CL::dot(U1, N), R6), 27)) continue;
            }
            const float* const E[3] = {E1, E2, E3};
            for (int j = 0; j < 3 && !sep; ++j) {  // U2 x E1, E2, E3
                const float a = F(fabsx(CL::dot(U0, E[j])) * L1);
                const float R = F(fabsx(CL::dot(U1, E[j])) * L0 + a);
                float C[3];
                cross(U2, E[j], C);
                const float qf = F(CL::dot(C, D));
                const X n = CL::dot(U2, N);
                sep = sep_note(beyond2(X(qf), j == 0 ? n + qf : X(qf) - n, R), 28 + j);
            }
            if (sep) continue;
            add_world_poly(m, *q, list);
        }
    }
    // The poly, in world space, added to the list.
    static void add_world_poly(MeshView& m, MeshPoly& pq, CollidedPolyList* list) {
        {
            MeshPoly* q = &pq;
            Env::mesh_note(31);
            CollidedPoly* cp = Env::new_poly(list);
            float V[3][3];
            for (int j = 0; j < 3; ++j) mov96(V[j], &q->p[j]->p), point_to_world(V[j], m.rot);
            float* w = reinterpret_cast<float*>(cp);
            mov96(w + 5, V[0]);  // +0x14
            for (int k = 0; k < 3; ++k) w[8 + k] = F(X(V[1][k]) - V[0][k]);   // +0x20
            for (int k = 0; k < 3; ++k) w[11 + k] = F(X(V[2][k]) - V[0][k]);  // +0x2c
            cross(w + 8, w + 11, w + 14);                                       // +0x38
            mov96(w + 17, &q->normal);                                          // +0x44
            CL::rotate_t(w + 17, m.rot);
            CL::normalize_xyz(w + 17);
            mov96(w + 20, &q->u);  // +0x50
            mov96(w + 23, &q->v);  // +0x5c
            CL::rotate_t(w + 20, m.rot);
            CL::rotate_t(w + 23, m.rot);
        }
    }

    // PUE1 0x1002b9b0: mesh_box_list as 8447 compiled it: the box axes' dot
    // products with E1 and E2 summed (z + y) + x with x's product stored, N . U0
    // and N . U1 stored (the plane's reach adds U1's last), the U0 and U1 cross
    // tests from the stored ones.
    static void mesh_box_list_pue1(MeshView& m, const CcSRT& s, CollidedPolyList* list) {
        Box B;
        if (!box_setup_list_pue1(m, s, B)) return;
        const float *U0 = B.U[0], *U1 = B.U[1], *U2 = B.U[2];
        const float L0 = B.L[0], L1 = B.L[1], L2 = B.L[2];
        auto zyx = [](const float* u, const float* e) {
            return (X(u[2]) * e[2] + X(u[1]) * e[1]) + F(X(e[0]) * u[0]);
        };
        for (MeshPoly* q = m.polys; q; q = q->next) {
            Tri T;
            tri(*q, B, T);
            const float *D = T.D, *E1 = T.E1, *E2 = T.E2, *N = T.N;
            const X dist = (X(N[2]) * D[2] + X(N[1]) * D[1]) + X(N[0]) * D[0];
            const float nU1 = F((X(U1[2]) * N[2] + X(U1[1]) * N[1]) + X(N[0]) * U1[0]);
            const float nU0 = F((X(U0[2]) * N[2] + X(U0[1]) * N[1]) + X(N[0]) * U0[0]);
            const X nU2 = (X(U2[2]) * N[2] + X(U2[1]) * N[1]) + X(N[0]) * U2[0];
            const X R = (fabsx(nU2) * L2 + fabsx(X(nU0)) * L0) + fabsx(X(nU1)) * L1;
            if (sep_note(dist > R || nf::lt(dist, Fp::neg(R)), 18)) continue;
            const float* const U[3] = {U0, U1, U2};
            const float Ls[3] = {L0, L1, L2};
            bool sep = false;
            for (int i = 0; i < 3 && !sep; ++i) {
                const float* u = U[i];
                const X p0 = (X(u[2]) * D[2] + X(u[1]) * D[1]) + X(D[0]) * u[0];
                sep = sep_note(beyond3(p0, X(F(zyx(u, E1) + p0)), X(F(zyx(u, E2) + p0)), Ls[i]), 19 + i);
            }
            if (sep) continue;
            const float ae1u2 = F(fabsx(zyx(U2, E1))), ae2u2 = F(fabsx(zyx(U2, E2)));
            X cr[3];
            {
                const float R1 = F(fabsx(zyx(U1, E1)) * L2 + X(ae1u2) * L1);
                cross_x(U0, E1, cr);
                const X qq = dot_x(cr, D);
                if (sep_note(beyond2(qq, X(F(X(nU0) + qq)), R1), 22)) continue;
            }
            {
                const float R2 = F(fabsx(zyx(U1, E2)) * L2 + X(ae2u2) * L1);
                cross_x(U0, E2, cr);
                const X qq = dot_x(cr, D);
                if (sep_note(beyond2(qq, X(F(qq - nU0)), R2), 23)) continue;
            }
            const float E3[3] = {F(X(E2[0]) - E1[0]), F(X(E2[1]) - E1[1]), F(X(E2[2]) - E1[2])};
            const float ae3u2 = F(fabsx((X(U2[2]) * E3[2] + X(U2[1]) * E3[1]) + X(E3[0]) * U2[0]));
            {
                const float R3 = F(fabsx((X(U1[2]) * E3[2] + X(U1[1]) * E3[1]) + X(E3[0]) * U1[0]) * L2 + X(ae3u2) * L1);
                cross_x(U0, E3, cr);
                const X qq = dot_x(cr, D);
                if (sep_note(beyond2(qq, X(F(qq - nU0)), R3), 24)) continue;
            }
            {
                const float R4 = F(fabsx(zyx(U0, E1)) * L2 + X(ae1u2) * L0);
                cross_x(U1, E1, cr);
                const X qq = dot_x(cr, D);
                if (sep_note(beyond2(qq, X(F(X(nU1) + qq)), R4), 25)) continue;
            }
            {
                const float R5 = F(fabsx(zyx(U0, E2)) * L2 + X(ae2u2) * L0);
                cross_x(U1, E2, cr);
                const X qq = dot_x(cr, D);
                if (sep_note(beyond2(qq, X(F(qq - nU1)), R5), 26)) continue;
            }
            {
                const float R6 = F(fabsx((X(U0[2]) * E3[2] + X(U0[1]) * E3[1]) + X(E3[0]) * U0[0]) * L2 + X(ae3u2) * L0);
                float C[3];
                cross(U1, E3, C);
                const float qf = F(CL::dot(C, D));
                if (sep_note(beyond2(X(qf), X(qf) - CL::dot(U1, N), R6), 27)) continue;
            }
            const float* const E[3] = {E1, E2, E3};
            for (int j = 0; j < 3 && !sep; ++j) {  // U2 x E1, E2, E3
                const float a = F(fabsx(CL::dot(U0, E[j])) * L1);
                const float R = F(fabsx(CL::dot(U1, E[j])) * L0 + a);
                float C[3];
                cross(U2, E[j], C);
                const float qf = F(CL::dot(C, D));
                const X n = CL::dot(U2, N);
                sep = sep_note(beyond2(X(qf), j == 0 ? n + qf : X(qf) - n, R), 28 + j);
            }
            if (sep) continue;
            add_world_poly(m, *q, list);
        }
    }

    // 0x1002b3d0 PhWorld::GetCollision(CcSRT&): 1 at the first mesh the box overlaps.
    static int world_box(WorldView& w, const CcSRT& s) {
        for (MeshView* m = w.meshes; m; m = m->next)
            if (mesh_box(*m, s)) return 1;
        return 0;
    }

    // 0x1002c840 PhWorld::GetCollisionList(CcSRT&): a new list with every
    // mesh's overlapping polys; deleted (and 0 returned) if it stays empty.
    static CollidedPolyList* world_box_list(WorldView& w, const CcSRT& s) {
        CollidedPolyList* l = Env::new_poly_list();
        for (MeshView* m = w.meshes; m; m = m->next) mesh_box_list(*m, s, l);
        if (l->head) return l;
        vdelete(l);
        return nullptr;
    }

    // 0x1002a200 PhWorld::GetCollision(p, r): every mesh whose sphere (radius
    // + r, with the SRT it had before) reaches p is tested with p in its space;
    // the deepest (from -FLT_MAX, strictly) gives the mesh, depth and direction.
    static int world_sphere(WorldView& w, const CcCoord3d& p, float r) {
        if (!w.meshes) return 0;
        bool ret = false;
        set_bits(w.t, 0xff7fffffu);
        for (MeshView* m = w.meshes; m; m = m->next) {
            CcCoord3d l;
            to_mesh(*m, X(p.x) - m->pos.x, X(p.y) - m->pos.y, X(p.z) - m->pos.z, l);
            if (!in_reach(l, X(r) + m->radius)) continue;
            if (!mesh_sphere(*m, l, r)) continue;
            if (!(X(m->pen) > X(w.t))) continue;
            w.hit = m;
            mov32(&w.t, &m->pen);
            ret = true;
            mov96(&w.normal, &m->dir);
        }
        return ret;
    }

    // 0x1002a020 PhWorld::GetCollision(a, d) (by value): the segment a + t d
    // against every mesh whose sphere (radius + |d|) reaches a, nearest t
    // from FLT_MAX; each mesh's SRT is refreshed first. The direction goes to
    // mesh space with the same matrix and 1/scale^2, sums grouped
    // (d.y m[i+1] + d.z m[i+2]) + d.x m[i].
    static int world_segment(WorldView& w, CcCoord3d a, CcCoord3d d) {
        if (!w.meshes) return 0;
        bool ret = false;
        set_bits(w.t, 0x7f7fffffu);
        const float dl = F(Fp::sqrt((X(d.y) * d.y + X(d.z) * d.z) + X(d.x) * d.x));
        for (MeshView* m = w.meshes; m; m = m->next) {
            refresh(*m);
            CcCoord3d l, ld;
            to_mesh(*m, X(a.x) - m->pos.x, X(a.y) - m->pos.y, X(a.z) - m->pos.z, l);
            const float* M = m->rot;
            ld.x = F(((X(d.y) * M[1] + X(d.z) * M[2]) + X(d.x) * M[0]) * m->inv_scale2);
            ld.y = F(((X(d.y) * M[4] + X(d.z) * M[5]) + X(d.x) * M[3]) * m->inv_scale2);
            ld.z = F(((X(d.y) * M[7] + X(d.z) * M[8]) + X(d.x) * M[6]) * m->inv_scale2);
            if (!in_reach(l, X(dl) + m->radius)) continue;
            if (mesh_segment(*m, l, ld, w)) ret = true;
        }
        return ret;
    }
};

}  // namespace pux::cc
