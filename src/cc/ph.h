// Cc.dll's collision classes (Ph*), layouts and exported members as the
// original (docs/cc-replacement.md, "Step 3c"). Definitions in ph.cpp,
// arithmetic in ph_impl.h.
//
// They query the scene: rooms, their BSP trees and objects, which are still
// the original Cc.dll's (CcOrig.dll's) objects. The scene structures are read
// through the views below (docs/engine-scene.md, "BSP", "Rooms").
#pragma once

#include "ccmath.h"

class CcRoom;
class CcObjPolygon;
class CcBspNode;

namespace pux::cc {

// CcBspNodePoly (0x4c): one whole triangle of a node, for ray tests.
struct BspNodePoly {
    void* vftable;
    BspNodePoly* next;      // +0x04
    CcCoord3d area_normal;  // +0x08  e1 x (v2 - v0)
    CcCoord3d normal;       // +0x14  unit normal
    CcCoord3d v0;           // +0x20
    CcCoord3d e1;           // +0x2c  v1 - v0
    CcCoord3d e2;           // +0x38  v2 - v1
    CcObjPolygon* poly;     // +0x44
    int unknown_48;
};

// CcBspNode (0x28). Plane: (p - point) . normal; neg is the negative side.
struct BspNode {
    void* vftable;
    BspNode* neg;        // +0x04
    BspNode* pos;        // +0x08
    CcCoord3d normal;    // +0x0c
    CcCoord3d point;     // +0x18
    BspNodePoly* polys;  // +0x24
};

// CcBspTree (0xc): rooms hold chains of them.
struct BspTree {
    void* vftable;
    BspTree* next;  // +0x04
    BspNode* root;  // +0x08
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
    static char* next_dynamic(char* o) { return *reinterpret_cast<char**>(o + 0x10c); }
    static BspTree* dynamic_bsp(char* o) { return *reinterpret_cast<BspTree**>(o + 0x144); }
    static bool dynamic_bsp_enabled(char* o) { return o[0x164] != 0; }
};

}  // namespace pux::cc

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
    const float* rot;    // +0x10  rotation of the object whose dynamic BSP is traced, else 0
    CcCoord3d start;     // +0x14
    CcCoord3d end;       // +0x20
    CcRoom* room;        // +0x2c
    bool follow;         // +0x30  follow room portals
    bool dynamic;        // +0x31  also test the objects' dynamic BSPs
    float t;             // +0x34  hit parameter along start -> end
    int unknown_38;      // +0x38
    CcCoord3d normal;    // +0x3c  hit node's plane normal (world space)
    CcObjPolygon* poly;  // +0x48  hit polygon
};

static_assert(sizeof(PhLine) == 0x4c);
static_assert(__builtin_offsetof(PhLine, room) == 0x2c);
static_assert(__builtin_offsetof(PhLine, t) == 0x34);
static_assert(__builtin_offsetof(PhLine, poly) == 0x48);
static_assert(sizeof(pux::cc::BspNodePoly) == 0x4c);
static_assert(sizeof(pux::cc::BspNode) == 0x28);
