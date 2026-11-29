// Cc.dll's PhPoint, PhEdge, PhPoly, PhMesh and PhWorld, and the two
// CreatePhysMesh, exported with the original names (ph.h); arithmetic in
// phmesh_impl.h with 80-bit x87 values. Objects live on the msvcrt heap
// (global operator new / delete), as the original's.
#include "ph.h"
#include "mesh.h"
#include "object.h"

#include "phmesh_impl.h"
#include "probe.h"

extern "C" {
bool __thiscall cc_world_relation(char*) __asm__("?GetWorldRelation@CcSrtNode@@QAE_NXZ");
}

namespace {
using namespace pux::cc;

struct MeshEnv {
    static void world_relation(char* o) { cc_world_relation(o); }
    // The original's inlined `new`: a null from operator new is not checked
    // afterwards, so these never return null in practice.
    static MeshPoint* new_point() { return reinterpret_cast<MeshPoint*>(new PhPoint); }
    static MeshEdge* new_edge() { return reinterpret_cast<MeshEdge*>(new PhEdge); }
    static MeshPoly* new_mesh_poly() { return reinterpret_cast<MeshPoly*>(new PhPoly); }
    static MeshView* new_mesh() { return reinterpret_cast<MeshView*>(new PhMesh); }
    static void mesh_note(int) {}
    static CollidedPolyList* new_poly_list() { return reinterpret_cast<CollidedPolyList*>(new PhCollidedPolyList); }
    static CollidedPoly* new_poly(CollidedPolyList* l) {
        return reinterpret_cast<CollidedPoly*>(new PhCollidedPoly(reinterpret_cast<PhCollidedPolyList*>(l)));
    }
};
using M = MeshColl<pux::cc::Real, MeshEnv>;

MeshView& view(PhMesh* m) { return *reinterpret_cast<MeshView*>(m); }
WorldView& view(PhWorld* w) { return *reinterpret_cast<WorldView*>(w); }

// Dword copies from +4 to the end (floats moved as integers).
template <class T>
void copy_after_vftable(T* dst, const T& src) {
    for (unsigned o = 4; o < sizeof(T); o += 4)
        mov32(reinterpret_cast<char*>(dst) + o, reinterpret_cast<const char*>(&src) + o);
}

// Deletes a list's next object through its vftable, as the destructors do
// (the rest of the list goes with it, recursively).
inline void delete_next(void* p) {
    if (p) vdelete(p);
}
}  // namespace

// ---- PhPoint (0x14) ---------------------------------------------------------

PhPoint::PhPoint() : next(nullptr) { CC_PROBE(PointCtor); }
PhPoint::PhPoint(const PhPoint& b) {
    CC_PROBE(PointCopyCtor);
    copy_after_vftable(this, b);
}
PhPoint::~PhPoint() {
    CC_PROBE(PointDtor);
    delete_next(next);
}
PhPoint& PhPoint::operator=(const PhPoint& b) {
    CC_PROBE(PointAssign);
    copy_after_vftable(this, b);
    return *this;
}

// ---- PhEdge (0x24) ----------------------------------------------------------

PhEdge::PhEdge() : next(nullptr) { CC_PROBE(EdgeCtor); }
// +0x04..+0x18 and +0x20 as dwords, the byte at +0x1c alone.
static void copy_edge(PhEdge* d, const PhEdge& s) {
    for (unsigned o = 4; o < 0x1c; o += 4) mov32(reinterpret_cast<char*>(d) + o, reinterpret_cast<const char*>(&s) + o);
    d->active = s.active;
    d->next = s.next;
}
PhEdge::PhEdge(const PhEdge& b) {
    CC_PROBE(EdgeCopyCtor);
    copy_edge(this, b);
}
PhEdge::~PhEdge() {
    CC_PROBE(EdgeDtor);
    delete_next(next);
}
PhEdge& PhEdge::operator=(const PhEdge& b) {
    CC_PROBE(EdgeAssign);
    copy_edge(this, b);
    return *this;
}

// ---- PhPoly (0x44) ----------------------------------------------------------

PhPoly::PhPoly() : next(nullptr) { CC_PROBE(PolyCtorMesh); }
PhPoly::PhPoly(const PhPoly& b) {
    CC_PROBE(PolyCopyCtorMesh);
    copy_after_vftable(this, b);
}
PhPoly::~PhPoly() {
    CC_PROBE(PolyDtorMesh);
    delete_next(next);
}
PhPoly& PhPoly::operator=(const PhPoly& b) {
    CC_PROBE(PolyAssignMesh);
    copy_after_vftable(this, b);
    return *this;
}
void PhPoly::Initialize(float ax, float ay, float az, float bx, float by, float bz, float cx, float cy, float cz) {
    CC_PROBE(PolyInitialize);
    const float a[3] = {ax, ay, az}, b[3] = {bx, by, bz}, c[3] = {cx, cy, cz};
    M::poly_init(*reinterpret_cast<MeshPoly*>(this), a, b, c);
}

// ---- PhMesh (0x68) ----------------------------------------------------------

PhMesh::PhMesh() {
    CC_PROBE(MeshCtor);
    M::mesh_init(view(this));
}
PhMesh::PhMesh(const PhMesh& b) {
    CC_PROBE(MeshCopyCtor);
    copy_after_vftable(this, b);
}
// The next mesh (and so the rest of a world's list), then the polys, edges
// and points (each list deleting its own tail).
PhMesh::~PhMesh() {
    CC_PROBE(MeshDtor);
    delete_next(next);
    delete_next(polys);
    delete_next(edges);
    delete_next(points);
}
PhMesh& PhMesh::operator=(const PhMesh& b) {
    CC_PROBE(MeshAssign);
    copy_after_vftable(this, b);
    return *this;
}
void PhMesh::AddPoly(float ax, float ay, float az, float bx, float by, float bz, float cx, float cy, float cz) {
    CC_PROBE(MeshAddPoly);
    const float v[9] = {ax, ay, az, bx, by, bz, cx, cy, cz};
    M::add_poly(view(this), v);
}
void PhMesh::RefreshSrt() {
    CC_PROBE(MeshRefreshSrt);
    M::refresh(view(this));
}
int PhMesh::GetCollision(CcCoord3d& a, CcCoord3d& d, PhWorld* w) {
    CC_PROBE(MeshSegment);
    return M::mesh_segment(view(this), a, d, view(w));
}
int PhMesh::GetCollision(CcCoord3d& p, float r) {
    CC_PROBE(MeshSphere);
    return M::mesh_sphere(view(this), p, r);
}
int PhMesh::GetCollision(CcSRT& box) {
    CC_PROBE(MeshBox);
    return M::mesh_box(view(this), box);
}
void PhMesh::GetCollisionList(CcSRT& box, PhCollidedPolyList* l) {
    CC_PROBE(MeshBoxList);
    M::mesh_box_list(view(this), box, reinterpret_cast<CollidedPolyList*>(l));
}

// ---- PhWorld (0x20) ---------------------------------------------------------

PhWorld::PhWorld() : meshes(nullptr), unknown_1c(0) { CC_PROBE(WorldCtor); }
PhWorld::PhWorld(const PhWorld& b) {
    CC_PROBE(WorldCopyCtor);
    copy_after_vftable(this, b);
}
PhWorld::~PhWorld() {
    CC_PROBE(WorldDtor);
    delete_next(meshes);
}
PhWorld& PhWorld::operator=(const PhWorld& b) {
    CC_PROBE(WorldAssign);
    copy_after_vftable(this, b);
    return *this;
}
void PhWorld::AddMesh(PhMesh* m) {
    CC_PROBE(WorldAddMesh);
    m->next = meshes;
    meshes = m;
}
int PhWorld::GetCollision(CcCoord3d& p, float r) {
    CC_PROBE(WorldSphere);
    return M::world_sphere(view(this), p, r);
}
int PhWorld::GetCollision(CcCoord3d a, CcCoord3d d) {
    CC_PROBE(WorldSegment);
    return M::world_segment(view(this), a, d);
}
int PhWorld::GetCollision(CcSRT& box) {
    CC_PROBE(WorldBox);
    return M::world_box(view(this), box);
}
PhCollidedPolyList* PhWorld::GetCollisionList(CcSRT& box) {
    CC_PROBE(WorldBoxList);
    return reinterpret_cast<PhCollidedPolyList*>(M::world_box_list(view(this), box));
}

// ---- CreatePhysMesh ---------------------------------------------------------

PhMesh* CcMesh::CreatePhysMesh() {
    CC_PROBE(CreatePhysMeshMesh);
    return reinterpret_cast<PhMesh*>(M::create_from_mesh(reinterpret_cast<char*>(this)));
}
PhMesh* CcObject::CreatePhysMesh(bool follow) {
    CC_PROBE(CreatePhysMeshObject);
    return reinterpret_cast<PhMesh*>(M::create_from_object(reinterpret_cast<char*>(this), follow));
}
