// Cc.dll's collision classes (Ph*), layouts and exported members as the
// original (docs/cc-replacement.md, "Step 3.3"). Definitions in ph.cpp,
// arithmetic in ph_impl.h.
//
// They query the scene: rooms, their BSP trees and objects, read through the
// views below (docs/engine-scene.md, "BSP", "Rooms"; written when the scene
// classes were still the original's).
#pragma once

#include "ptr32.h"

#include "ccmath.h"

CC_LAYOUT_BEGIN

class CcRoom;
class CcObjPolygon;
class CcBspNode;
class CcSrtNode;
class PhCollidedPolyList;
class PhOBB;
class PhLine;

namespace pux::cc {

// CcBspNodePoly (0x4c): one whole triangle of a node, for ray tests.
struct BspNodePoly {
    void* vftable;
    Ptr32<BspNodePoly> next;      // +0x04
    CcCoord3d area_normal;  // +0x08  e1 x (v2 - v0)
    CcCoord3d normal;       // +0x14  unit normal
    CcCoord3d v0;           // +0x20
    CcCoord3d e1;           // +0x2c  v1 - v0
    CcCoord3d e2;           // +0x38  v2 - v1
    Ptr32<CcObjPolygon> poly;     // +0x44
    int unknown_48;
};

// CcBspNode (0x28). Plane: (p - point) . normal; neg is the negative side.
struct BspNode {
    void* vftable;
    Ptr32<BspNode> neg;        // +0x04
    Ptr32<BspNode> pos;        // +0x08
    CcCoord3d normal;    // +0x0c
    CcCoord3d point;     // +0x18
    Ptr32<BspNodePoly> polys;  // +0x24
};

// CcBspTree (0xc): rooms hold chains of them.
struct BspTree {
    void* vftable;
    Ptr32<BspTree> next;  // +0x04
    Ptr32<BspNode> root;  // +0x08
};

// The CcRoom fields the collision code reads.
struct RoomView {
    static char* dynamic_objects(CcRoom* r) { return *reinterpret_cast<char**>(reinterpret_cast<char*>(r) + 0x04); }
    static BspTree* static_bsp(CcRoom* r) { return *reinterpret_cast<BspTree**>(reinterpret_cast<char*>(r) + 0x3c); }
    static BspTree* portal_bsp(CcRoom* r) { return *reinterpret_cast<BspTree**>(reinterpret_cast<char*>(r) + 0x40); }
};

// The CcObject fields the collision code reads (a CcSrtNode underneath).
struct ObjectView {
    // The world CcSRT at +0x58: rows = rotation x scale (+0x58), 1/scale^2
    // (+0x80), translation (+0x84). World to object space: m (p - pos) / scale^2.
    static const float* rot(char* o) { return reinterpret_cast<const float*>(o + 0x58); }
    static float inv_scale2(char* o) { return *reinterpret_cast<const float*>(o + 0x80); }
    static const CcCoord3d& pos(char* o) { return *reinterpret_cast<const CcCoord3d*>(o + 0x84); }
    static float scale(char* o) { return *reinterpret_cast<const float*>(o + 0x7c); }
    static char* next_dynamic(char* o) { return *reinterpret_cast<char**>(o + 0x10c); }
    static BspTree* dynamic_bsp(char* o) { return *reinterpret_cast<BspTree**>(o + 0x144); }
    static bool dynamic_bsp_enabled(char* o) { return o[0x164] != 0; }
};

// Views of PhCollidedRoom, PhCollidedPoly and PhCollidedPolyList (the
// classes below) for ph_impl.h and the tests: same layouts, plain structs.
struct CollidedRoom {
    void* vftable;
    Ptr32<CollidedRoom> next;  // +0x04
    Ptr32<CcRoom> room;        // +0x08
    bool processed;      // +0x0c
};
struct CollidedPoly {
    void* vftable;
    Ptr32<CollidedPoly> next;      // +0x04
    Ptr32<CollidedPoly> prev;      // +0x08
    Ptr32<void> list;              // +0x0c  PhCollidedPolyList
    Ptr32<CcObjPolygon> poly;      // +0x10
    CcCoord3d v0;            // +0x14
    CcCoord3d e1;            // +0x20  v1 - v0
    CcCoord3d e12;           // +0x2c  v2 - v0
    CcCoord3d area_normal;   // +0x38
    CcCoord3d normal;        // +0x44  the unit normal, negated (points to the visible side)
    unsigned char rest[0x18];  // +0x50
    CcCoord3d free_dir;      // +0x68  GetCollisionAnd(Best)Free: the direction of the distance
    CcCoord3d contact;       // +0x74  GetCollisionAndBestFree: contact point
    bool hit;                // +0x80  set by the queries for the polys they count
    float free;              // +0x84  Get(Plane)CollisionAndFree: distance to free along v
    int unknown_88;          // +0x88  0 when created
};
struct CollidedPolyList {
    void* vftable;
    Ptr32<CollidedPoly> head;      // +0x04
    int count;               // +0x08
    int hits;                // +0x0c  GetPlaneCollisionAndFree: polys in reach
    CcCoord3d normal;        // +0x10  hit normal / last free direction
    float t;                 // +0x1c  GetCollision(a, b): hit parameter
    float free_max;          // +0x20  GetPlaneCollisionAndFree: largest distance (from 0)
    float free_min;          // +0x24  smallest (from FLT_MAX)
    CcCoord3d dir_max;       // +0x28  their directions
    CcCoord3d dir_min;       // +0x34
    Ptr32<CollidedPoly> poly_max;  // +0x40  and polys
    Ptr32<CollidedPoly> poly_min;  // +0x44
};

// The PhOBB layout (0x6c) as the sphere tests read it.
struct ObbView {
    void* vftable;
    Ptr32<CollidedPolyList> polys;  // +0x04
    Ptr32<CollidedRoom> rooms;      // +0x08
    Ptr32<const float> srt;     // +0x0c
    float pen;            // +0x10
    CcCoord3d dir;        // +0x14
    float rows[9];        // +0x20  axes (rotation x scale rows)
    float scale, inv_scale2;  // +0x44, +0x48
    CcCoord3d ext;        // +0x4c  half extents
    CcCoord3d center;     // +0x58  (a CcPosition with the room at +0x64)
    Ptr32<CcRoom> room;         // +0x64
    bool follow, dynamic; // +0x68, +0x69
};

// Deletes one of the original's objects through its vftable (slot 0, the
// deleting destructor), as the original does.
inline void vdelete(void* p) {
    using Fn = void(__thiscall*)(void*, int);
    (*reinterpret_cast<Fn*>(*reinterpret_cast<void**>(p)))(p, 1);
}

}  // namespace pux::cc

class PhCollidedPoly;

// PhCollidedPolyList (0x48): the polygons a PhSphere / PhOBB BSP query
// touched (a doubly linked list, newest first), and the queries on them.
// Objects come from a fixed pool of 32 (operator new / delete; the pools are
// in ph.cpp).
class PhCollidedPolyList {
public:
    PhCollidedPolyList();                                         // head = 0, count = 0
    PhCollidedPolyList(const PhCollidedPolyList& b);              // copies +0x04..+0x44
    virtual ~PhCollidedPolyList();                                // deletes every poly
    PhCollidedPolyList& operator=(const PhCollidedPolyList& b);  // copies +0x04..+0x44
    static void* operator new(decltype(sizeof 0) size);
    static void operator delete(void* p);
    PhCollidedPoly* GetNextPoly(PhCollidedPoly* p);  // the head when p = 0
    CcCoord3d GetAvgNormal();  // normalised sum of the polys' normals
    bool GetCollision(CcCoord3d& a, CcCoord3d& b);  // nearest poly the segment a-b enters
    int GetCollision(PhOBB& b, bool all);  // polys the box touches (all: keep only those)
    int GetCollisionAndFree(PhOBB& b, bool all, CcCoord3d& v);  // and per poly the distance to free along v
    int GetCollisionAndBestFree(PhOBB& b);  // per poly the shortest way out and a contact point
    int GetPlaneCollisionAndFree(PhOBB& b, CcCoord3d& v);  // per poly plane: distance to free the box along v

    Ptr32<PhCollidedPoly> head;      // +0x04
    int count;                 // +0x08
    unsigned char rest[0x3c];  // +0x0c
};

// PhCollidedPoly (0x8c): one triangle in a PhCollidedPolyList, in world
// space (the fields of pux::cc::CollidedPoly). Pool of 2,048, no bounds check.
class PhCollidedPoly {
public:
    PhCollidedPoly();                         // unlinked, poly = 0, +0x88 = 0
    PhCollidedPoly(PhCollidedPolyList* l);    // pushed at the head of l
    PhCollidedPoly(const PhCollidedPoly& b);  // copies everything, links too
    virtual ~PhCollidedPoly();                // unlinks
    PhCollidedPoly& operator=(const PhCollidedPoly& b);  // copies +0x10..+0x88, not the links
    static void* operator new(decltype(sizeof 0) size);
    static void operator delete(void* p);
    PhCollidedPoly* GetNext();
    void SetPolyList(PhCollidedPolyList* l);  // unlinks, then pushes at the head of l

protected:
    void Unlink();

public:
    Ptr32<PhCollidedPoly> next;      // +0x04
    Ptr32<PhCollidedPoly> prev;      // +0x08
    Ptr32<PhCollidedPolyList> list;  // +0x0c
    Ptr32<CcObjPolygon> poly;        // +0x10
    unsigned char data[0x78];  // +0x14..+0x8b (pux::cc::CollidedPoly)
};

// PhCollidedRoom (0x10): a singly linked list of the rooms a BSP query
// reaches through portals, newest first. Pool of 32.
class PhCollidedRoom {
public:
    PhCollidedRoom();                                        // next = room = 0, processed = 0
    PhCollidedRoom(CcRoom* room, PhCollidedRoom*& head);     // pushed at *head
    PhCollidedRoom(const PhCollidedRoom& b);
    virtual ~PhCollidedRoom();  // deletes the rest of the list (next)
    PhCollidedRoom& operator=(const PhCollidedRoom& b);
    static void* operator new(decltype(sizeof 0) size);
    static void operator delete(void* p);
    PhCollidedRoom* GetRoomFromList(CcRoom* room);  // this or a later entry for room, else 0
    PhCollidedRoom* GetUnprocessedRoom();           // this or a later unprocessed entry, else 0

    Ptr32<PhCollidedRoom> next;  // +0x04
    Ptr32<CcRoom> room;          // +0x08
    bool processed;        // +0x0c
};

namespace pux::cc {
void pools_init();  // DLL_PROCESS_ATTACH: the original's static constructors
void pools_exit();  // DLL_PROCESS_DETACH: its atexit destructors
}  // namespace pux::cc

// PhSphere (0x38): a sphere tested against triangles, lines, other spheres,
// OBBs and the BSPs of the rooms it reaches.
class PhSphere {
public:
    PhSphere();  // vftable, polys = rooms = room = 0, follow = dynamic = 1
    PhSphere(const PhSphere& b);  // copies everything (the lists too: shallow)
    virtual ~PhSphere();          // deletes the poly and room lists
    PhSphere& operator=(PhSphere& b);  // lists = 0 (not deleted), copies centre..flags
    bool GetCollision(PhSphere& b);
    bool GetCollision(CcCoord3d& v0, CcCoord3d& v1, CcCoord3d& v2, CcCoord3d& n);
    bool GetCollision(PhLine& l);
    bool GetCollision(PhOBB& b);
    bool GetCollisionAndFree(PhOBB& b, CcCoord3d& v);
    bool GetBspCollision();
    PhCollidedPolyList* GetPolyList();

protected:
    bool TraceBspNode(CcBspNode* node);

public:
    Ptr32<pux::cc::CollidedPolyList> polys;  // +0x04
    Ptr32<pux::cc::CollidedRoom> rooms;      // +0x08  work list during GetBspCollision
    Ptr32<const float> srt;                  // +0x0c  CcSRT of the object whose dynamic BSP is traced
    float pen;                         // +0x10  penetration depth / ratio
    CcCoord3d dir;                     // +0x14  separation direction
    CcCoord3d center;                  // +0x20
    float radius;                      // +0x2c
    Ptr32<CcRoom> room;                      // +0x30
    bool follow;                       // +0x34  follow room portals
    bool dynamic;                      // +0x35  also test the objects' dynamic BSPs
};

// PhOBB (0x6c): an oriented box (rows = axes x scale at +0x20, half extents
// at +0x4c, centre at +0x58 in a CcPosition with its room at +0x64), tested
// against lines, other boxes and the BSPs of the rooms it reaches. Same list
// fields as PhSphere.
class PhOBB {
public:
    PhOBB();                     // vftable, lists = room = 0, follow = dynamic = 1
    PhOBB(const PhOBB& b);       // copies everything (lists too: shallow)
    virtual ~PhOBB();            // deletes the poly list, then the room list
    PhOBB& operator=(PhOBB& b);  // lists = 0, copies flags, centre + room, axes, extents
    void ClearPolyList();
    bool GetBspCollision();
    bool GetCollision(PhLine& l, bool clip);
    bool GetCollision(PhOBB& b);
    bool GetRoughCollision(PhOBB& b);
    bool GetCollisionAndFree(PhOBB& b, CcCoord3d& v);
    PhCollidedPolyList* GetPolyList();

protected:
    bool TraceBspNode(CcBspNode* node);

public:
    Ptr32<pux::cc::CollidedPolyList> polys;  // +0x04
    Ptr32<pux::cc::CollidedRoom> rooms;      // +0x08
    Ptr32<const float> srt;                  // +0x0c
    float pen;                         // +0x10
    CcCoord3d dir;                     // +0x14
    float rows[9];                     // +0x20
    float scale, inv_scale2;           // +0x44, +0x48
    CcCoord3d ext;                     // +0x4c
    CcCoord3d center;                  // +0x58
    Ptr32<CcRoom> room;                      // +0x64
    bool follow, dynamic;              // +0x68, +0x69
};

// PhLine (0x4c): a segment start -> end tested against a room's BSPs.
// GetBspCollision: first hit in the room's static BSPs (and, with `dynamic`,
// the dynamic BSPs of its objects), following visible room portals when
// `follow` is set. GetPortalBspCollision: the room the end point lies in,
// through the rooms' portal BSPs.
class PhLine {
public:
    PhLine();  // room = 0, follow = dynamic = 1; nothing else is set
    PhLine& operator=(const PhLine& b);
    bool GetBspCollision();
    CcRoom* GetPortalBspCollision();

protected:
    bool TraceBspNode(CcBspNode* node, float t0, float t1);

public:
    CcCoord3d dir;       // +0x00  end - start (set by the queries)
    int unknown_0c;      // +0x0c
    Ptr32<const float> rot;    // +0x10  rotation of the object whose dynamic BSP is traced, else 0
    CcCoord3d start;     // +0x14
    CcCoord3d end;       // +0x20
    Ptr32<CcRoom> room;        // +0x2c
    bool follow;         // +0x30  follow room portals
    bool dynamic;        // +0x31  also test the objects' dynamic BSPs
    float t;             // +0x34  hit parameter along start -> end
    int unknown_38;      // +0x38
    CcCoord3d normal;    // +0x3c  hit node's plane normal (world space)
    Ptr32<CcObjPolygon> poly;  // +0x48  hit polygon
};

// ---- PhMesh and PhWorld ----------------------------------------------------
//
// A mesh of triangles in its own space (PhPoly, sharing PhEdge and PhPoint
// objects), placed by a CcSRT copied from a CcSrtNode, and a list of meshes
// (PhWorld). Built by CcObject::CreatePhysMesh / CcMesh::CreatePhysMesh and
// PhMesh::AddPoly; all of it on the msvcrt heap (global operator new). Nothing
// in Pickup.exe or the rest of Cc.dll calls any of it (docs/cc-replacement.md).

namespace pux::cc {
struct MeshPoint {  // PhPoint (0x14)
    void* vftable;
    CcCoord3d p;      // +0x04
    Ptr32<MeshPoint> next;  // +0x10  the mesh's point list
};
struct MeshEdge {  // PhEdge (0x24)
    void* vftable;
    Ptr32<MeshPoint> a;    // +0x04
    Ptr32<MeshPoint> b;    // +0x08
    CcCoord3d dir;   // +0x0c  (b - a) / |b - a|^2
    float len;       // +0x18  |dir|
    bool active;     // +0x1c  GetCollision(p, r): still to test (not set when created)
    Ptr32<MeshEdge> next;  // +0x20  the mesh's edge list
};
struct MeshPoly {  // PhPoly (0x44)
    void* vftable;
    CcCoord3d normal;  // +0x04  unit normal
    CcCoord3d u;       // +0x10  in-plane axes: (w . u, w . v) are the barycentric
    CcCoord3d v;       // +0x1c  coordinates of w = p - p0 along p0->p2, p0->p1
    Ptr32<MeshEdge> e[3];    // +0x28  p0-p1, p1-p2, p2-p0
    Ptr32<MeshPoint> p[3];   // +0x34
    Ptr32<MeshPoly> next;    // +0x40  the mesh's poly list
};
struct MeshView {  // PhMesh (0x68)
    void* vftable;
    Ptr32<char> node;          // +0x04  CcSrtNode the SRT is refreshed from, or 0
    float rot[9];        // +0x08  a CcSRT: rotation x scale rows,
    float scale;         // +0x2c
    float inv_scale2;    // +0x30
    CcCoord3d pos;       // +0x34  translation
    float radius;        // +0x40  largest vertex distance from the mesh origin
    float pen;           // +0x44  GetCollision(p, r): penetration depth
    CcCoord3d dir;       // +0x48  and direction (world space)
    Ptr32<MeshPoly> polys;     // +0x54
    Ptr32<MeshEdge> edges;     // +0x58
    Ptr32<MeshPoint> points;   // +0x5c
    Ptr32<MeshView> next;      // +0x60  the world's mesh list
    int count;           // +0x64  polys
};
struct WorldView {  // PhWorld (0x20)
    void* vftable;
    Ptr32<MeshView> meshes;  // +0x04
    CcCoord3d normal;  // +0x08  hit normal / push direction
    float t;           // +0x14  hit parameter / penetration depth
    Ptr32<MeshView> hit;     // +0x18  GetCollision(p, r): the mesh
    int unknown_1c;    // +0x1c  0 when created
};
}  // namespace pux::cc

class PhWorld;

class PhPoint {
public:
    PhPoint();                     // next = 0
    PhPoint(const PhPoint& b);     // copies everything (the link too)
    virtual ~PhPoint();            // deletes next (so the rest of the list)
    PhPoint& operator=(const PhPoint& b);

    CcCoord3d p;    // +0x04
    Ptr32<PhPoint> next;  // +0x10
};

class PhEdge {
public:
    PhEdge();                    // next = 0
    PhEdge(const PhEdge& b);     // copies everything but +0x1d..+0x1f
    virtual ~PhEdge();           // deletes next
    PhEdge& operator=(const PhEdge& b);

    Ptr32<PhPoint> pa;     // +0x04
    Ptr32<PhPoint> pb;     // +0x08
    CcCoord3d dir;   // +0x0c
    float len;       // +0x18
    bool active;     // +0x1c
    Ptr32<PhEdge> next;    // +0x20
};

class PhPoly {
public:
    PhPoly();                    // next = 0
    PhPoly(const PhPoly& b);
    virtual ~PhPoly();           // deletes next
    PhPoly& operator=(const PhPoly& b);
    void Initialize(float ax, float ay, float az, float bx, float by, float bz, float cx, float cy, float cz);

    CcCoord3d normal;  // +0x04
    CcCoord3d u, v;    // +0x10, +0x1c
    Ptr32<PhEdge> e[3];      // +0x28
    Ptr32<PhPoint> p[3];     // +0x34
    Ptr32<PhPoly> next;      // +0x40
};

class PhMesh {
public:
    PhMesh();  // node = 0, identity SRT, no polys
    PhMesh(const PhMesh& b);
    virtual ~PhMesh();  // deletes next, then the poly, edge and point lists
    PhMesh& operator=(const PhMesh& b);
    void AddPoly(float ax, float ay, float az, float bx, float by, float bz, float cx, float cy, float cz);
    int GetCollision(CcCoord3d& a, CcCoord3d& d, PhWorld* w);  // segment a + t d (mesh space), nearest t < w->t
    int GetCollision(CcCoord3d& p, float r);                   // sphere (mesh space): deepest penetration
    int GetCollision(CcSRT& box);                              // unit box placed by the SRT (world space)
    void GetCollisionList(CcSRT& box, PhCollidedPolyList* l);  // the polys the box touches, into l

protected:
    void RefreshSrt();  // the SRT from the node, if any

public:
    Ptr32<CcSrtNode> node;   // +0x04
    float rot[9];      // +0x08
    float scale;       // +0x2c
    float inv_scale2;  // +0x30
    CcCoord3d pos;     // +0x34
    float radius;      // +0x40
    float pen;         // +0x44
    CcCoord3d dir;     // +0x48
    Ptr32<PhPoly> polys;     // +0x54
    Ptr32<PhEdge> edges;     // +0x58
    Ptr32<PhPoint> points;   // +0x5c
    Ptr32<PhMesh> next;      // +0x60
    int count;         // +0x64
};

class PhWorld {
public:
    PhWorld();  // no meshes, +0x1c = 0
    PhWorld(const PhWorld& b);
    virtual ~PhWorld();  // deletes the meshes
    PhWorld& operator=(const PhWorld& b);
    void AddMesh(PhMesh* m);  // pushed at the head
    int GetCollision(CcCoord3d& p, float r);
    int GetCollision(CcSRT& box);
    int GetCollision(CcCoord3d a, CcCoord3d d);
    PhCollidedPolyList* GetCollisionList(CcSRT& box);  // 0 when nothing is touched

    Ptr32<PhMesh> meshes;    // +0x04
    CcCoord3d normal;  // +0x08
    float t;           // +0x14
    Ptr32<PhMesh> hit;       // +0x18
    int unknown_1c;    // +0x1c
};

// CcMesh::CreatePhysMesh and CcObject::CreatePhysMesh are declared in mesh.h
// and object.h.
class CcMesh;
class CcObject;

static_assert(sizeof(pux::cc::MeshPoint) == 0x14 + pux::cc::kVptrExtra && sizeof(PhPoint) == 0x14 + pux::cc::kVptrExtra);
static_assert(sizeof(pux::cc::MeshEdge) == 0x24 + pux::cc::kVptrExtra && sizeof(PhEdge) == 0x24 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(pux::cc::MeshEdge, active) == 0x1c + pux::cc::kVptrExtra && __builtin_offsetof(PhEdge, next) == 0x20 + pux::cc::kVptrExtra);
static_assert(sizeof(pux::cc::MeshPoly) == 0x44 + pux::cc::kVptrExtra && sizeof(PhPoly) == 0x44 + pux::cc::kVptrExtra);
static_assert(sizeof(pux::cc::MeshView) == 0x68 + pux::cc::kVptrExtra && sizeof(PhMesh) == 0x68 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(pux::cc::MeshView, pen) == 0x44 + pux::cc::kVptrExtra && __builtin_offsetof(PhMesh, count) == 0x64 + pux::cc::kVptrExtra);
static_assert(sizeof(pux::cc::WorldView) == 0x20 + pux::cc::kVptrExtra && sizeof(PhWorld) == 0x20 + pux::cc::kVptrExtra);

static_assert(sizeof(PhLine) == 0x4c);
static_assert(__builtin_offsetof(PhLine, room) == 0x2c);
static_assert(__builtin_offsetof(PhLine, t) == 0x34);
static_assert(__builtin_offsetof(PhLine, poly) == 0x48);
static_assert(sizeof(pux::cc::BspNodePoly) == 0x4c + pux::cc::kVptrExtra);
static_assert(sizeof(pux::cc::BspNode) == 0x28 + pux::cc::kVptrExtra);
static_assert(sizeof(PhSphere) == 0x38 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(PhSphere, center) == 0x20 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(PhSphere, dynamic) == 0x35 + pux::cc::kVptrExtra);
static_assert(sizeof(pux::cc::CollidedPoly) == 0x8c + pux::cc::kVptrExtra);
static_assert(sizeof(pux::cc::ObbView) == 0x6c + pux::cc::kVptrExtra);
static_assert(sizeof(PhOBB) == 0x6c + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(PhOBB, rows) == 0x20 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(PhOBB, center) == 0x58 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(PhOBB, dynamic) == 0x69 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(pux::cc::ObbView, center) == 0x58 + pux::cc::kVptrExtra);
static_assert(sizeof(PhCollidedPolyList) == 0x48 + pux::cc::kVptrExtra);
static_assert(sizeof(pux::cc::CollidedPolyList) == 0x48 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(pux::cc::CollidedPolyList, poly_min) == 0x44 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(pux::cc::CollidedPoly, free) == 0x84 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(pux::cc::CollidedPoly, free_dir) == 0x68 + pux::cc::kVptrExtra);
static_assert(sizeof(PhCollidedPoly) == 0x8c + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(PhCollidedPoly, poly) == 0x10 + pux::cc::kVptrExtra);
static_assert(sizeof(PhCollidedRoom) == 0x10 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(PhCollidedRoom, processed) == 0x0c + pux::cc::kVptrExtra);

CC_LAYOUT_END
