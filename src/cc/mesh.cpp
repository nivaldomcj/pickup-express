// Cc.dll's CcMaterial, CcVertex, CcPolygon, CcMappingCoords and CcMesh
// (mesh.h), following the original code (docs/cc-replacement.md, "Step
// 4d3"). Addresses below are the original Cc.dll's. Floats are moved as
// dwords; arithmetic in 80-bit long double with the original's grouping.
#include "mesh.h"

#include "ccmath_impl.h"
#include "ccstring.h"
#include "ph.h"
#include "probe.h"
#include "runtime.h"

inline void* operator new(size_t, void* p) noexcept { return p; }

extern "C" {
// Ours (object.cpp, polypaint.cpp), by name.
void __thiscall cc_object_detach_from_mesh(CcObject* o) __asm__("?DetachFromMesh@CcObject@@IAEXXZ");
extern const void* const cc_paint_flat_vftable[] __asm__("??_7CcPolyPaintFlat@@6B@");  // polypaint.cpp
extern const void* const cc_paint_tri_vftable[] __asm__("??_7CcPolyPaintTri@@6B@");
extern const void* const cc_paint_trif_vftable[] __asm__("??_7CcPolyPaintTriF@@6B@");
// Ours (protected).
void* __thiscall cc_blueprint_mesh_ctor(void* self, CcMesh* m, CcWorld* w) __asm__("??0CcBlueprint@@IAE@PAVCcMesh@@PAVCcWorld@@@Z");
}

namespace {
using X = long double;
using Fp = pux::cc::Fpu<X>;
using pux::cc::F;

inline void mov32(void* d, const void* s) {
    *static_cast<volatile unsigned*>(d) = *static_cast<const volatile unsigned*>(s);
}
inline void movn(void* d, const void* s, int n) {
    for (int i = 0; i < n; ++i) mov32(static_cast<unsigned*>(d) + i, static_cast<const unsigned*>(s) + i);
}
inline void mov8(void* d, const void* s) {
    *static_cast<volatile unsigned char*>(d) = *static_cast<const volatile unsigned char*>(s);
}
inline char* at(void* p, unsigned off) { return static_cast<char*>(p) + off; }
inline const char* at(const void* p, unsigned off) { return static_cast<const char*>(p) + off; }

// The mesh fields after the node and the CcLoadableEntity (+0x104 on), with
// the original's byte copies.
void copy_mesh_fields(CcMesh* d, const CcMesh* s) {
    mov32(at(d, 0x104), at(s, 0x104));
    for (unsigned o = 0x108; o < 0x10b; ++o) mov8(at(d, o), at(s, o));
    for (unsigned o = 0x10c; o < 0x134; o += 4) mov32(at(d, o), at(s, o));
    mov8(at(d, 0x134), at(s, 0x134));
    mov32(at(d, 0x138), at(s, 0x138));
    mov32(at(d, 0x13c), at(s, 0x13c));
    mov8(at(d, 0x140), at(s, 0x140));
}

// Index arrays outside build state.
inline CcVertex** varr(CcMesh* m) { return static_cast<CcVertex**>(m->vert_end); }
inline CcPolygon** parr(CcMesh* m) { return static_cast<CcPolygon**>(m->poly_end); }

}  // namespace

// ---- CcMappingCoords, CcVertex, CcPolygon ----------------------------------------------

CcMappingCoords& CcMappingCoords::operator=(const CcMappingCoords& b) {  // 0x10005a90
    CC_PROBE(MappingCoordsAssign);
    movn(uv, b.uv, 6);
    return *this;
}

CcVertex::CcVertex() : x(0), y(0), z(0), next(nullptr), normal(nullptr), extra(nullptr) {  // 0x10013ba0
    CC_PROBE(VertexCtor);
}
CcVertex::~CcVertex() {  // 0x10013bc0
    CC_PROBE(VertexDtor);
    if (CcVertex* n = next) {
        n->~CcVertex();
        ::operator delete(n);
    }
    ::operator delete(normal);
    ::operator delete(extra);
}
CcVertex& CcVertex::operator=(const CcVertex& b) {  // 0x10005a90
    CC_PROBE(VertexAssign);
    movn(this, &b, 6);
    return *this;
}
int CcVertex::AddToMesh(CcMesh& m) {  // 0x10013c00
    CC_PROBE(VertexAddToMesh);
    return m.AddVertex(*this);
}

CcPolygon::CcPolygon() : next(nullptr), uv(nullptr), a(0), b(0), c(0), material(nullptr), paint(nullptr) {  // 0x10013d60
    CC_PROBE(PolygonCtor);
}
CcPolygon::~CcPolygon() {  // 0x10013d80
    CC_PROBE(PolygonDtor);
    if (CcPolygon* n = next) {
        n->~CcPolygon();
        ::operator delete(n);
    }
    ::operator delete(uv);
    ::operator delete(paint);
}
CcPolygon& CcPolygon::operator=(const CcPolygon& b) {  // 0x1000d1c0
    CC_PROBE(PolygonAssign);
    movn(this, &b, 8);
    return *this;
}
void CcPolygon::ResetMembers() {  // 0x10013dc0
    CC_PROBE(PolygonResetMembers);
    next = nullptr;
    a = b = c = 0;
    material = nullptr;
    uv = nullptr;
    paint = nullptr;
}
// 0x10013de0 (CcMesh::AddPolygon inlined): moved into a new list node.
int CcPolygon::AddToMesh(CcMesh& m) {
    CC_PROBE(PolygonAddToMesh);
    return m.AddPolygon(*this);
}
void CcPolygon::SetMappingCoord(int i, float u, float v) {  // 0x10013e90
    CC_PROBE(PolygonSetMappingCoord);
    if (!uv) uv = static_cast<CcMappingCoords*>(::operator new(0x18));
    if (i == 0) mov32(&uv->uv[0], &u), mov32(&uv->uv[1], &v);
    else if (i == 1) mov32(&uv->uv[2], &u), mov32(&uv->uv[3], &v);
    else if (i == 2) mov32(&uv->uv[4], &u), mov32(&uv->uv[5], &v);
}
void CcPolygon::SetMappingCoords(float u0, float v0, float u1, float v1, float u2, float v2) {  // 0x10013f00
    CC_PROBE(PolygonSetMappingCoords);
    if (!uv) uv = static_cast<CcMappingCoords*>(::operator new(0x18));
    mov32(&uv->uv[0], &u0), mov32(&uv->uv[1], &v0), mov32(&uv->uv[2], &u1);
    mov32(&uv->uv[3], &v1), mov32(&uv->uv[4], &u2), mov32(&uv->uv[5], &v2);
}
CcMappingCoords* CcPolygon::GetMappingCoords() {  // 0x100359f0
    CC_PROBE(PolygonGetMappingCoords);
    return uv;
}

// ---- CcMaterial (0x60) ------------------------------------------------------------------

CcMaterial::CcMaterial() {  // 0x1000c990: +0x01-0x03 left as they were
    CC_PROBE(MaterialCtor);
    new (name_raw) CcName;
    ResetMembers();
}
// 0x1000ca00: out of the world's list, the name destroyed twice, the record deleted.
CcMaterial::~CcMaterial() {
    CC_PROBE(MaterialDtor);
    if (next) next->prev = prev;
    if (!prev) {
        if (world) *reinterpret_cast<CcMaterial**>(at(world, 0x60)) = next;
    } else {
        prev->next = next;
    }
    name().~CcName();
    name().~CcName();
}
CcMaterial& CcMaterial::operator=(CcMaterial& b) {  // 0x1000fd80
    CC_PROBE(MaterialAssign);
    movn(this, &b, 11);
    name() = b.name();
    movn(colors, b.colors, 11);
    return *this;
}
// 0x1000ca90: the colours, flags and +0x0c-+0x00 compared as the original
// orders them (floats with !=: a NaN differs).
bool CcMaterial::operator==(CcMaterial& b) {
    CC_PROBE(MaterialEq);
    for (int i = 0; i < 7; ++i)
        if (X(b.colors[i]) != X(colors[i])) return false;
    if (b.unknown_50 != unknown_50) return false;
    if (b.unknown_54 != unknown_54) return false;
    if (X(b.unknown_58) != X(unknown_58)) return false;
    if (X(b.unknown_5c) != X(unknown_5c)) return false;
    if (X(b.unknown_0c) != X(unknown_0c)) return false;
    if (b.unknown_08 != unknown_08) return false;
    if (b.unknown_04 != unknown_04) return false;
    return b.flag == flag;
}
void CcMaterial::ResetMembers() {  // 0x1000cdc0
    CC_PROBE(MaterialResetMembers);
    next = prev = nullptr;
    world = nullptr;
    unknown_20[0] = unknown_20[1] = unknown_20[2] = 0;
    name().Clear();
    for (float& c : colors) c = 1.0f;
    unknown_50 = 0;
    unknown_08 = unknown_04 = 0;
    flag = 0;
    unknown_54 = 0;
    unknown_58 = 1.0f;
    unknown_5c = 0.9f;
    unknown_0c = 0;
}
void CcMaterial::DeleteMembers() {  // 0x1000cfe0: out of the world's list, the name destroyed
    CC_PROBE(MaterialDeleteMembers);
    if (next) next->prev = prev;
    if (prev) prev->next = next;
    else if (world) *reinterpret_cast<CcMaterial**>(at(world, 0x60)) = next;
    name().~CcName();
}
// 0x1000d020: a new material gets this one's fields (its world and links
// too), this one is reset; the new one goes at the head of w's list unless
// it already has a world.
CcMaterial* CcMaterial::AddToWorld(CcWorld* w) {
    CC_PROBE(MaterialAddToWorld);
    CcMaterial* n = new CcMaterial;
    movn(n, this, 11);
    n->name() = name();
    movn(n->colors, colors, 11);
    // ResetMembers inlined (the record pointer is kept)
    next = prev = nullptr;
    world = nullptr;
    unknown_20[0] = unknown_20[1] = unknown_20[2] = 0;
    name().Clear();
    for (float& c : colors) c = 1.0f;
    unknown_58 = 1.0f;
    unknown_50 = 0;
    unknown_08 = unknown_04 = 0;
    flag = 0;
    unknown_54 = 0;
    unknown_5c = 0.9f;
    unknown_0c = 0;
    n->AttachToWorld(w);
    return n;
}
void CcMaterial::AttachToWorld(CcWorld* w) {  // 0x1000d200
    CC_PROBE(MaterialAttachToWorld);
    if (!w || world) return;
    world = w;
    CcMaterial*& head = *reinterpret_cast<CcMaterial**>(at(w, 0x60));
    next = head;
    if (next) next->prev = this;
    *reinterpret_cast<CcMaterial**>(at(world, 0x60)) = this;
    prev = nullptr;
}

// ---- CcMesh (0x144) -------------------------------------------------------------------------

CcMesh::CcMesh() {  // 0x10012950
    CC_PROBE(MeshCtorDefault);
    ResetMembers();
}
CcMesh::CcMesh(const CcMesh& b) : CcLoadableEntity(b), CcNamedSrtNode(b) {  // 0x1000c750
    CC_PROBE(MeshCopyCtorScene);
    copy_mesh_fields(this, &b);
}
CcMesh& CcMesh::operator=(CcMesh& b) {  // 0x1000cb90
    CC_PROBE(MeshAssignScene);
    entity = b.entity;
    CcNamedSrtNode::operator=(b);
    copy_mesh_fields(this, &b);
    return *this;
}
// 0x10012aa0: the members, then the node (name, hierarchy), then the record.
CcMesh::~CcMesh() {
    CC_PROBE(MeshDtorScene);
    DestroyMembers();
}
// 0x100129e0
void CcMesh::ResetMembers() {
    CC_PROBE(MeshResetMembers);
    objects = nullptr;
    build = true;
    backdrop = false;
    portal = false;
    nvertices = 0;
    next_index = 0;
    npolygons = 0;
    polygons = nullptr;
    poly_end = nullptr;
    vertices = nullptr;
    vert_end = nullptr;
    radius = 0;
    name().Clear();
    rot_mode = 0;
    rot.Reset();
    rot.Reset();
    pos.x = pos.y = pos.z = 0;
    blueprint = nullptr;
    vampire = 0;
    lod_enabled = 0;
    lod_max = 3.40282347e38f;
    lod_min = 1.17549435e-38f;
    visible = 1;
}
// 0x10012c10. Outside build state the index arrays are freed, but only
// +0x124 is cleared (twice).
__attribute__((noinline)) void CcMesh::DestroyMembers() {
    CC_PROBE(MeshDestroyMembers);
    while (CcObject* o = *reinterpret_cast<CcObject* volatile*>(&objects)) cc_object_detach_from_mesh(o);
    if (!build) {
        ::operator delete(poly_end);
        poly_end = nullptr;
        ::operator delete(vert_end);
        poly_end = nullptr;
    }
    if (CcPolygon* p = polygons) {
        p->~CcPolygon();
        ::operator delete(p);
    }
    CcVertex* const v = vertices;
    polygons = nullptr;
    if (v) {
        v->~CcVertex();
        ::operator delete(v);
    }
    vertices = nullptr;
    if (blueprint) pux::cc::vdelete(blueprint);
    blueprint = nullptr;
    name().~CcName();
    ResetMembers();
}
CcBlueprint* CcMesh::GetBlueprint() {  // 0x10012d80
    CC_PROBE(MeshGetBlueprint);
    return blueprint;
}
void CcMesh::SetVampireMode(CC_VAMPIREMODE m, bool recurse) {  // 0x10012d90
    CC_PROBE(MeshSetVampireMode);
    vampire = m;
    if (recurse && !unknown_f0)
        for (CcSrtNode* c = child; c; c = c->next) c->SetVampireMode(m, true);
}
CC_VAMPIREMODE CcMesh::GetVampireMode() {  // 0x10012dd0
    CC_PROBE(MeshGetVampireMode);
    return static_cast<CC_VAMPIREMODE>(vampire);
}
void CcMesh::InvertNormals() {  // 0x10012de0: the second and third indices swapped
    CC_PROBE(MeshInvertNormals);
    for (CcPolygon* p = polygons; p; p = p->next) {
        const int t = p->b;
        p->b = p->c;
        p->c = t;
    }
}
void CcMesh::SetPortal() {  // 0x10013500
    CC_PROBE(MeshSetPortal);
    portal = true;
    backdrop = false;
}
void CcMesh::SetBackdrop() {  // 0x10013510
    CC_PROBE(MeshSetBackdrop);
    portal = false;
    backdrop = true;
}
CC_MESHTYPE CcMesh::GetType() {  // 0x10013520: 2 portal, 1 backdrop, 0 plain
    CC_PROBE(MeshGetType);
    return static_cast<CC_MESHTYPE>(portal ? 2 : backdrop ? 1 : 0);
}
// 0x100136e0: in build state only; the vertex's normal and extra pointers
// move to the new node; the radius grows to the vertex's distance.
int CcMesh::AddVertex(CcVertex& v) {
    CC_PROBE(MeshAddVertex);
    if (!build) return 0;
    CcVertex* q = static_cast<CcVertex*>(::operator new(0x18));
    q->next = nullptr;
    q->x = 0, q->y = 0, q->z = 0;
    q->normal = q->extra = nullptr;
    movn(q, &v, 3);
    q->normal = v.normal;
    v.normal = nullptr;
    q->extra = v.extra;
    v.extra = nullptr;
    q->next = nullptr;
    if (vert_end) static_cast<CcVertex*>(vert_end)->next = q;
    else vertices = q;
    vert_end = q;
    const X len = Fp::sqrt((X(v.z) * v.z + X(v.y) * v.y) + X(v.x) * v.x);
    if (len > radius) radius = F(len);
    ++nvertices;
    return next_index++;
}
// 0x100137c0: in build state only; the polygon's pointers and indices move
// to a new node at the tail; its index is the polygon count.
int CcMesh::AddPolygon(CcPolygon& p) {
    CC_PROBE(MeshAddPolygon);
    if (!build) return 0;
    CcPolygon* q = static_cast<CcPolygon*>(::operator new(0x20));
    q->next = nullptr;
    q->a = q->b = q->c = 0;
    q->material = nullptr;
    q->uv = nullptr;
    q->paint = nullptr;
    movn(q, &p, 8);
    p.next = nullptr;
    p.a = p.b = p.c = 0;
    p.material = nullptr;
    p.uv = nullptr;
    p.paint = nullptr;
    q->next = nullptr;
    q->index = npolygons++;
    if (!poly_end) polygons = q;
    else static_cast<CcPolygon*>(poly_end)->next = q;
    poly_end = q;
    return q->index;
}
// 0x10013540. Leaving build state: index arrays of the vertices and polygons
// (nodes past the counts are deleted, and the walk then reads the deleted
// node's link, as the original does), then the vertex normals.
void CcMesh::SetBuildState(bool b) {
    CC_PROBE(MeshSetBuildState);
    if (build == b) return;
    if (!b) {
        poly_end = nullptr;
        vert_end = nullptr;
        if (nvertices > 0) {
            vert_end = ::operator new((unsigned)nvertices << 2);
            int i = 0;
            for (CcVertex* v = vertices; v; v = v->next, ++i) {
                if (i < nvertices) varr(this)[i] = v;
                else {
                    if (CcVertex* n = v->next) {
                        n->~CcVertex();
                        ::operator delete(n);
                    }
                    ::operator delete(v->normal);
                    ::operator delete(v->extra);
                    ::operator delete(v);
                }
            }
        }
        if (npolygons > 0) {
            poly_end = ::operator new((unsigned)npolygons * 4);
            int i = 0;
            for (CcPolygon* p = polygons; p; p = p->next, ++i) {
                if (i < npolygons) parr(this)[i] = p;
                else {
                    if (CcPolygon* n = p->next) {
                        n->~CcPolygon();
                        ::operator delete(n);
                    }
                    ::operator delete(p->uv);
                    ::operator delete(p->paint);
                    ::operator delete(p);
                }
            }
        }
        RecalcVertexNormals();
    }
    build = b;
}
// 0x10013670: the largest vertex distance (rounded when kept).
float CcMesh::CalcSphere() {
    CC_PROBE(MeshCalcSphere);
    X best = 0.0f;
    for (CcVertex* v = vertices; v; v = v->next) {
        float p[3];
        movn(p, v, 3);
        const X s = Fp::sqrt((X(p[2]) * p[2] + X(p[1]) * p[1]) + X(p[0]) * p[0]);
        const float sf = F(s);
        if (s > best) best = sf;
    }
    return F(best);
}
// 0x10013870. Vertex normals: the unit normals of the polygons using the
// vertex whose material is smooth (+0x50 == 1 and flag set), summed and
// normalised. The world transform is brought up to date first (not used).
void CcMesh::RecalcVertexNormals() {
    CC_PROBE(MeshRecalcVertexNormals);
    for (int i = 0; i < nvertices; ++i) {
        ::operator delete(varr(this)[i]->normal);
        varr(this)[i]->normal = nullptr;
    }
    GetWorldRelation();
    for (int i = 0; i < nvertices; ++i) {
        for (CcPolygon* p = polygons; p; p = p->next) {
            if (p->a != i && p->b != i && p->c != i) continue;
            if (p->material->unknown_50 != 1 || !p->material->flag) continue;
            CcVertex** arr = varr(this);
            float v0[3], v1[3], v2[3];
            movn(v0, arr[p->a], 3);
            movn(v1, arr[p->b], 3);
            movn(v2, arr[p->c], 3);
            const X ax = X(v1[0]) - v0[0], ay = X(v1[1]) - v0[1], az = X(v1[2]) - v0[2];
            const float bx = F(X(v2[0]) - v0[0]), by = F(X(v2[1]) - v0[1]);
            const X bz = X(v2[2]) - v0[2];
            float n[3] = {F(X(by) * az - bz * ay), F(bz * ax - X(bx) * az), F(X(bx) * ay - X(by) * ax)};
            const X l2 = (X(n[2]) * n[2] + X(n[1]) * n[1]) + X(n[0]) * n[0];
            if (l2 != X(1.0f)) {
                const X inv = X(1.0f) / Fp::sqrt(l2);
                n[0] = F(X(n[0]) * inv);
                n[1] = F(X(n[1]) * inv);
                n[2] = F(inv * n[2]);
            }
            float*& vn = arr[i]->normal;
            if (!vn) {
                varr(this)[i]->normal = static_cast<float*>(::operator new(0xc));
                movn(varr(this)[i]->normal, n, 3);
            } else {
                vn[0] = F(X(n[0]) + vn[0]);
                float* w = varr(this)[i]->normal;
                w[1] = F(X(n[1]) + w[1]);
                w = varr(this)[i]->normal;
                w[2] = F(X(n[2]) + w[2]);
            }
        }
        if (float* vn = varr(this)[i]->normal) {
            const X l2 = (X(vn[0]) * vn[0] + X(vn[1]) * vn[1]) + X(vn[2]) * vn[2];
            if (l2 != X(1.0f)) {
                const X inv = X(1.0f) / Fp::sqrt(l2);
                vn[0] = F(inv * vn[0]);
                vn[1] = F(inv * vn[1]);
                vn[2] = F(inv * vn[2]);
            }
        }
    }
}
int CcMesh::GetNbVertices() {  // 0x10010c00
    CC_PROBE(MeshGetNbVertices);
    return nvertices;
}
int CcMesh::GetNbPolygons() {  // 0x10013b20
    CC_PROBE(MeshGetNbPolygons);
    return npolygons;
}
CcVertex* CcMesh::GetNextVertex(CcVertex* v) {  // 0x10013b30
    CC_PROBE(MeshGetNextVertex);
    return v ? v->next : vertices;
}
CcVertex* CcMesh::GetVertex(int i) {  // 0x10013b50 (outside build state)
    CC_PROBE(MeshGetVertex);
    return i < nvertices ? varr(this)[i] : nullptr;
}
CcPolygon* CcMesh::GetPolygon(int i) {  // 0x10013b70 (outside build state)
    CC_PROBE(MeshGetPolygon);
    return i < npolygons ? parr(this)[i] : nullptr;
}
float CcMesh::GetRadius() {  // 0x10013b90
    CC_PROBE(MeshGetRadius);
    return radius;
}

// 0x10012e00. A new mesh with this one's transforms, name, flags and copies
// of the vertices (with their normal and extra data) and polygons (mapping
// coordinates and paint objects, rebuilt by type: flat 1, Gouraud 3,
// textured 4; others dropped), then out of build state. Not the record, the
// instances nor the blueprint.
CcMesh* CcMesh::Clone() {
    CC_PROBE(MeshClone);
    CcMesh* n = new CcMesh;
    movn(n->axis_raw, axis_raw, 4);
    n->backdrop = backdrop;
    n->unknown_f0 = unknown_f0;
    n->portal = portal;
    n->vampire = vampire;
    n->parent_hash = parent_hash;
    n->rel_hash = rel_hash;
    n->world_hash = world_hash;
    movn(&n->rot, &rot, 11);
    n->name() = name();
    movn(&n->relative, &relative, 14);
    movn(&n->pos, &pos, 3);
    movn(&n->quat, &quat, 4);
    mov32(&n->radius, &radius);
    n->rot_mode = rot_mode;
    mov32(&n->scale, &scale);
    movn(&n->world, &world, 14);
    for (CcVertex* v = vertices; v; v = v->next) {
        CcVertex t;
        if (v->extra) {
            t.extra = static_cast<float*>(::operator new(0xc));
            movn(t.extra, v->extra, 3);
        }
        if (v->normal) {
            t.normal = static_cast<float*>(::operator new(0xc));
            movn(t.normal, v->normal, 3);
        }
        mov32(&t.x, &v->x);
        mov32(&t.z, &v->z);
        mov32(&t.y, &v->y);
        n->AddVertex(t);
    }
    for (CcPolygon* p = polygons; p; p = p->next) {
        unsigned t[8];  // a CcPolygon on the stack
        t[0] = 0;
        t[2] = (unsigned)p->a, t[7] = (unsigned)p->index, t[3] = (unsigned)p->b;
        t[5] = reinterpret_cast<unsigned>(p->material), t[4] = (unsigned)p->c;
        void* uvc = nullptr;
        void* pc = nullptr;
        t[1] = 0, t[6] = 0;
        if (p->uv) {
            uvc = ::operator new(0x18);
            movn(uvc, p->uv, 6);
            t[1] = reinterpret_cast<unsigned>(uvc);
        }
        if (unsigned* src = static_cast<unsigned*>(p->paint)) {
            using GetType = int(__thiscall*)(void*);
            const int type = (*reinterpret_cast<GetType*>(*reinterpret_cast<char**>(src) + 8))(src);
            unsigned* q = nullptr;
            if (type == 1) {
                q = static_cast<unsigned*>(::operator new(8));
                q[0] = reinterpret_cast<unsigned>(cc_paint_flat_vftable);
                q[1] = src[1];
            } else if (type == 3) {
                q = static_cast<unsigned*>(::operator new(0x10));
                q[0] = reinterpret_cast<unsigned>(cc_paint_tri_vftable);
                for (int k = 1; k < 4; ++k) q[k] = src[k];
            } else if (type == 4) {
                q = static_cast<unsigned*>(::operator new(0x34));
                q[0] = reinterpret_cast<unsigned>(cc_paint_trif_vftable);
                for (int k = 1; k < 13; ++k) q[k] = src[k];
            }
            if (type == 1 || type == 3 || type == 4) pc = q, t[6] = reinterpret_cast<unsigned>(q);
        }
        if (n->build) {  // AddPolygon inlined
            unsigned* q = static_cast<unsigned*>(::operator new(0x20));
            q[0] = 0, q[2] = 0, q[3] = 0, q[4] = 0, q[5] = 0, q[1] = 0, q[6] = 0;
            for (int k = 0; k < 8; ++k) q[k] = t[k];
            pc = nullptr;
            uvc = nullptr;
            q[0] = 0;
            q[7] = (unsigned)n->npolygons;
            ++n->npolygons;
            if (!n->poly_end) n->polygons = reinterpret_cast<CcPolygon*>(q);
            else static_cast<CcPolygon*>(n->poly_end)->next = reinterpret_cast<CcPolygon*>(q);
            n->poly_end = q;
        }
        ::operator delete(uvc);
        ::operator delete(pc);
    }
    n->visible = visible;
    n->lod_enabled = lod_enabled;
    mov32(&n->lod_max, &lod_max);
    mov32(&n->lod_min, &lod_min);
    n->SetBuildState(false);
    return n;
}
// 0x100132b0: a new mesh takes over this one's node, record pointer and
// geometry (this one is reset), leaves build state and gets a blueprint in w.
CcMesh* CcMesh::AddToWorld(CcWorld* w) {
    CC_PROBE(MeshAddToWorld);
    CcMesh* n = new CcMesh;
    n->entity = entity;
    static_cast<CcSrtNode&>(*n) = *this;
    n->name() = name();
    copy_mesh_fields(n, this);
    ResetMembers();
    n->SetBuildState(false);
    void* m = ::operator new(0x20);
    n->blueprint = m ? static_cast<CcBlueprint*>(cc_blueprint_mesh_ctor(m, n, w)) : nullptr;
    return n;
}
void CcMesh::AttachToWorld(CcWorld* w) {  // 0x100134c0
    CC_PROBE(MeshAttachToWorld);
    SetBuildState(false);
    void* m = ::operator new(0x20);
    blueprint = m ? static_cast<CcBlueprint*>(cc_blueprint_mesh_ctor(m, this, w)) : nullptr;
}
