// Cc.dll's PhMesh and PhWorld (with PhPoly::Initialize and the two
// CreatePhysMesh), following the original x87 code operation by operation
// (docs/cc-replacement.md, "PhMesh and PhWorld"; addresses are the original
// Cc.dll's). Same conventions as ph_impl.h.
//
// Env, besides ph_impl.h's (world_relation, new_poly_list, new_poly):
//   MeshPoint* new_point()      global operator new + the inlined PhPoint constructor (vftable, next = 0)
//   MeshEdge* new_edge()        same for PhEdge (vftable, next = 0)
//   MeshPoly* new_mesh_poly()   same for PhPoly (vftable, next = 0)
//   MeshView* new_mesh()        global operator new + PhMesh::PhMesh
//   void mesh_note(int what)    test coverage: which kind of contact won (no-op in the DLL)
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
        inv = F(X(1.0f) / ((X(q.v.y) * q.v.y + X(q.v.z) * q.v.z) + X(q.v.x) * q.v.x));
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
                if (q->p.x == v[3 * i] && q->p.y == v[3 * i + 1] && q->p.z == v[3 * i + 2]) P[i] = q;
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
        char* const* verts = *reinterpret_cast<char* const* const*>(mesh + 0x128);
        for (char* p = *reinterpret_cast<char**>(mesh + 0x11c); p; p = *reinterpret_cast<char**>(p)) {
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
        if (mesh[0x108]) return nullptr;
        MeshView* m = Env::new_mesh();
        for (int i = 0; i < 11; ++i) mov32(m->rot + i, mesh + 0xa0 + 4 * i);
        mov96(&m->pos, mesh + 0x94);
        add_scene_polys(*m, mesh);
        return m;
    }

    // 0x1001df10 CcObject::CreatePhysMesh(follow): from the object's CcMesh
    // (+0x118), 0 without one; the object's world SRT, and the object as the
    // node to refresh it from when follow is set.
    static MeshView* create_from_object(char* o, bool follow) {
        char* mesh = *reinterpret_cast<char**>(o + 0x118);
        if (!mesh) return nullptr;
        MeshView* m = Env::new_mesh();
        Env::world_relation(o);
        for (int i = 0; i < 14; ++i) mov32(m->rot + i, o + 0x58 + 4 * i);
        if (follow) m->node = o;
        add_scene_polys(*m, mesh);
        return m;
    }

    // ---- queries ----------------------------------------------------------

    // 0x10029910 PhMesh::GetCollision(a, d, world), mesh space: the polys
    // the segment a + t d crosses, nearest t below world->t (strictly). Per
    // poly, with w = a - p0 (stored) and n its normal: the plane must lie
    // between the ends, |w.n + d.n / 2| < |d.n| / 2; t = -(w.n / d.n), the hit
    // h = w + t d (x stored, y and z not), inside the triangle by the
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
            if (!(t < w.t)) continue;
            const X tbx = X(t) * d.x, tby = X(t) * d.y;
            const float tbz = F(X(t) * d.z);
            const float hx = F(tbx + wx);
            const X hy = tby + wy, hz = X(wz) + tbz;
            const X s = (hy * q->u.y + hz * q->u.z) + X(hx) * q->u.x;
            const float sf = F(s);
            if (fabsx(X(0.5) - s) > X(0.5)) continue;
            const X r = (hy * q->v.y + hz * q->v.z) + X(hx) * q->v.x;
            if (fabsx(X(0.5) - r) > X(0.5)) continue;
            if (X(sf) > X(1.0f) - r) continue;
            mov32(&w.t, &t);
            mov96(&w.normal, &q->normal);
            hit = 1;
        }
        if (hit) CL::rotate_t(&w.normal.x, m.rot);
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
        if (!(d2 < X(r2))) return false;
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
            if (!(fabsx(X(0.5) - k0) <= X(0.5))) continue;
            const X k = Fp::keep(k0 / (X(e->len) * e->len));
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
