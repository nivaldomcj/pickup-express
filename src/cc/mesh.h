// Cc.dll's mesh classes: CcMaterial, CcVertex, CcPolygon, CcMappingCoords and
// CcMesh, layouts and exported members as the original
// (docs/port/cc-replacement.md, "Step 4.4.3"). Definitions in mesh.cpp.
//
// A mesh is built in "build state" (+0x108 set): vertices and polygons are
// appended to linked lists (+0x120 / +0x11c, tails at +0x128 / +0x124);
// leaving it (SetBuildState(false)) turns the tails into index arrays and
// computes the vertex normals.
#pragma once

#include "ptr32.h"

#include "loaded.h"
#include "srtnode.h"

CC_LAYOUT_BEGIN

class CcObject;
class PhMesh;

// Three (u, v) pairs (0x18).
class CcMappingCoords {
public:
    CcMappingCoords& operator=(const CcMappingCoords& b);
    float uv[6];
};

class CcMesh;

// A mesh vertex (0x18); the normal (+0x10) is a separate CcCoord3d.
class CcVertex {
public:
    CcVertex();
    ~CcVertex();  // the rest of the list too
    CcVertex& operator=(const CcVertex& b);
    int AddToMesh(CcMesh& m);

    float x, y, z;       // +0x00
    Ptr32<CcVertex> next;      // +0x0c
    Ptr32<float> normal;       // +0x10  CcCoord3d, operator new
    Ptr32<float> extra;        // +0x14  3 floats, operator new
};

// A mesh triangle (0x20).
class CcPolygon {
public:
    CcPolygon();
    ~CcPolygon();  // the rest of the list too
    CcPolygon& operator=(const CcPolygon& b);
    int AddToMesh(CcMesh& m);
    void SetMappingCoord(int i, float u, float v);
    void SetMappingCoords(float u0, float v0, float u1, float v1, float u2, float v2);
    CcMappingCoords* GetMappingCoords();

protected:
    void ResetMembers();

public:
    Ptr32<CcPolygon> next;          // +0x00
    Ptr32<CcMappingCoords> uv;      // +0x04
    int a, b, c;              // +0x08  vertex indices
    Ptr32<class CcMaterial> material;  // +0x14
    Ptr32<void> paint;              // +0x18  CcPolyPaint*
    int index;                // +0x1c
};

// A material (0x60), in its world's list (world + 0x60).
class CcMaterial {
public:
    CcMaterial();
    ~CcMaterial();
    CcMaterial& operator=(CcMaterial& b);
    bool operator==(CcMaterial& b);
    // A copy in world w (this one is reset).
    CcMaterial* AddToWorld(CcWorld* w);
    void AttachToWorld(CcWorld* w);

protected:
    friend struct MaterialAccess;  // projector.cpp: the projector's and the flares' materials
    void ResetMembers();
    void DeleteMembers();

public:
    unsigned char flag;         // +0x00  (+0x01-0x03 unused)
    unsigned char pad_01[3];
    int unknown_04;             // +0x04
    int unknown_08;             // +0x08
    float unknown_0c;           // +0x0c
    CcLoadableEntity loadable;  // +0x10
    Ptr32<CcMaterial> next;           // +0x14
    Ptr32<CcMaterial> prev;           // +0x18
    Ptr32<CcWorld> world;             // +0x1c
    int unknown_20[3];          // +0x20
    unsigned char name_raw[8];  // +0x2c  CcName
    float colors[7];            // +0x34
    int unknown_50;             // +0x50  1: smooth (vertex normals)
    int unknown_54;             // +0x54
    float unknown_58;           // +0x58
    float unknown_5c;           // +0x5c

    CcName& name() { return *reinterpret_cast<CcName*>(name_raw); }
};

enum CC_MESHTYPE {};

// A mesh (0x144): a named node with geometry, a CcLoadableEntity base at
// +0x100 (after the node part, as MSVC lays out bases with vftables first).
class CcMesh : public CcLoadableEntity, public CcNamedSrtNode {
public:
    CcMesh();
    CcMesh(const CcMesh& b);
    virtual ~CcMesh();
    CcMesh& operator=(CcMesh& b);

    CcBlueprint* GetBlueprint() override;
    void SetVampireMode(CC_VAMPIREMODE m, bool recurse) override;
    CC_VAMPIREMODE GetVampireMode();
    void InvertNormals();
    CcMesh* Clone();
    CcMesh* AddToWorld(CcWorld* w);
    void AttachToWorld(CcWorld* w);
    void SetPortal();
    void SetBackdrop();
    CC_MESHTYPE GetType();
    int AddVertex(CcVertex& v);
    int AddPolygon(CcPolygon& p);
    void RecalcVertexNormals();
    int GetNbVertices();
    int GetNbPolygons();
    CcVertex* GetNextVertex(CcVertex* v);
    CcVertex* GetVertex(int i);
    CcPolygon* GetPolygon(int i);
    float GetRadius();
    PhMesh* CreatePhysMesh();  // phmesh.cpp

protected:
    friend class CcObject;  // Duplicate takes a clone out of build state
    friend class CcWorld;   // CreateBox builds a mesh
    void ResetMembers();
    void DestroyMembers();
    void SetBuildState(bool b);
    float CalcSphere();

public:
    Ptr32<CcObject> objects;        // +0x104  instances using the mesh
    bool build;               // +0x108
    bool backdrop;            // +0x109
    bool portal;              // +0x10a
    unsigned char pad_10b;
    int nvertices;            // +0x10c
    int next_index;           // +0x110
    float radius;             // +0x114
    int npolygons;            // +0x118
    Ptr32<CcPolygon> polygons;      // +0x11c
    Ptr32<CcVertex> vertices;       // +0x120
    Ptr32<void> poly_end;           // +0x124  tail (building) or CcPolygon* array
    Ptr32<void> vert_end;           // +0x128  tail (building) or CcVertex* array
    Ptr32<CcBlueprint> blueprint;   // +0x12c
    int vampire;              // +0x130
    unsigned char lod_enabled;  // +0x134
    unsigned char pad_135[3];
    float lod_min;            // +0x138  FLT_MIN
    float lod_max;            // +0x13c  FLT_MAX
    unsigned char visible;      // +0x140  (.ccf 0xF0B2) instances start visible
    unsigned char pad_141[3];
};

static_assert(sizeof(CcMappingCoords) == 0x18);
static_assert(sizeof(CcVertex) == 0x18);
static_assert(sizeof(CcPolygon) == 0x20);
static_assert(sizeof(CcMaterial) == 0x60);
static_assert(sizeof(CcMesh) == 0x144 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(CcMesh, entity) == 0x100 + pux::cc::kVptrExtra && __builtin_offsetof(CcMesh, objects) == 0x104 + pux::cc::kVptrExtra &&
              __builtin_offsetof(CcMesh, visible) == 0x140 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(CcMaterial, loadable) == 0x10 && __builtin_offsetof(CcMaterial, colors) == 0x34);

CC_LAYOUT_END
