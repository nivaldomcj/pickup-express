// Cc.dll's BSP classes: CcBspTree, CcBspNode, CcBspNodePoly, CcBspPoly and
// CcBspPolyList, layouts and exported members as the original
// (docs/port/cc-replacement.md, "Step 4.4.1"; docs/engine/engine-scene.md, "BSP").
// Definitions in bsp.cpp.
//
// Each class has one virtual function, its deleting destructor (the
// destructors delete their children and lists through it).
#pragma once

#include "ptr32.h"

#include "ccmath.h"
#include "clip.h"  // CcCallback

CC_LAYOUT_BEGIN

class CcObjPolygon;
class CcPolygon;

// One whole source triangle stored in a node, for ray tests (0x4c).
class CcBspNodePoly {
public:
    CcBspNodePoly();
    CcBspNodePoly(const CcBspNodePoly& b);
    virtual ~CcBspNodePoly();
    CcBspNodePoly& operator=(const CcBspNodePoly& b);

    Ptr32<CcBspNodePoly> next;     // +0x04
    CcCoord3d area;          // +0x08  e1 x (e1 + e2)
    CcCoord3d normal;        // +0x14  unit normal
    CcCoord3d v0;            // +0x20
    CcCoord3d e1;            // +0x2c  v1 - v0
    CcCoord3d e2;            // +0x38  v2 - v1
    Ptr32<CcObjPolygon> objpoly;   // +0x44
    Ptr32<CcPolygon> polygon;      // +0x48
};

// A node: plane (p - point) . normal; neg (+4) is the negative side (0x28).
class CcBspNode {
public:
    CcBspNode();
    CcBspNode(const CcBspNode& b);
    virtual ~CcBspNode();
    CcBspNode& operator=(const CcBspNode& b);

    Ptr32<CcBspNode> neg;          // +0x04
    Ptr32<CcBspNode> pos;          // +0x08
    CcCoord3d normal;        // +0x0c
    CcCoord3d point;         // +0x18
    Ptr32<CcBspNodePoly> polys;    // +0x24
};

// A tree in a room's (or object's) chain of trees (0xc).
class CcBspTree {
public:
    CcBspTree(CcBspTree* next);
    CcBspTree(const CcBspTree& b);
    virtual ~CcBspTree();
    CcBspTree& operator=(const CcBspTree& b);

    Ptr32<CcBspTree> next;   // +0x04
    Ptr32<CcBspNode> root;   // +0x08
};

class CcBspPolyList;

// A build-time polygon: a convex vertex list (split pieces keep the source
// triangle's v0, e1, e2) (0x48).
class CcBspPoly {
public:
    CcBspPoly(CcObjPolygon* p, CcCoord3d& a, CcCoord3d& b, CcCoord3d& c);
    CcBspPoly(CcPolygon* p, CcCoord3d& a, CcCoord3d& b, CcCoord3d& c);
    CcBspPoly(const CcBspPoly& b);
    virtual ~CcBspPoly();
    CcBspPoly& operator=(const CcBspPoly& b);
    void AddToList(CcBspPolyList* l);
    void AddToNode(CcBspNode* n);
    // -1 negative, 0 both sides, 1 positive, 2 in the plane (1e-6 margins).
    int GetSplitSide(CcCoord3d& normal, CcCoord3d& point);
    // false in the plane; else the parts on each side (0 when none or tiny).
    bool Split(CcCoord3d& normal, CcCoord3d& point, CcBspPoly*& neg, CcBspPoly*& pos);

protected:
    CcBspPoly();

public:
    Ptr32<CcBspPoly> next;         // +0x04
    int n;                   // +0x08  vertices
    Ptr32<CcCoord3d> verts;        // +0x0c  operator new
    Ptr32<CcObjPolygon> objpoly;   // +0x10
    Ptr32<CcPolygon> polygon;      // +0x14
    CcCoord3d normal;        // +0x18
    CcCoord3d v0;            // +0x24
    CcCoord3d e1;            // +0x30
    CcCoord3d e2;            // +0x3c
};

class CcBspPolyList {
public:
    CcBspPolyList();
    CcBspPolyList(const CcBspPolyList& b);
    virtual ~CcBspPolyList();
    CcBspPolyList& operator=(const CcBspPolyList& b);
    CcBspNode* CreateBspTree(CcCallback* cb);

    int count;         // +0x04
    Ptr32<CcBspPoly> head;   // +0x08
};

static_assert(sizeof(CcBspNodePoly) == 0x4c + pux::cc::kVptrExtra);
static_assert(sizeof(CcBspNode) == 0x28 + pux::cc::kVptrExtra);
static_assert(sizeof(CcBspTree) == 0xc + pux::cc::kVptrExtra);
static_assert(sizeof(CcBspPoly) == 0x48 + pux::cc::kVptrExtra);
static_assert(sizeof(CcBspPolyList) == 0xc + pux::cc::kVptrExtra);

CC_LAYOUT_END
