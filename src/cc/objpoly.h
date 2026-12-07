// Cc.dll's per-polygon render classes: CcObjVertex and CcObjPolygon (an
// object's vertex and polygon), CcProjectorPoly (a polygon lit by a
// projector), CcTexLayer and CcTexLayerPoly (texture layers, decals),
// CcTexLayerReference; layouts and exported members as the original
// (docs/port/cc-replacement.md, "Step 4.5.4.1"; docs/engine/engine-scene.md, "Projectors",
// "Texture layers" and "Clipping"). Definitions in objpoly.cpp.
//
// CcObjPolygon::Render sends one triangle down the camera's clipping chain
// (camera + 0x954) and, on the way, makes a CcProjectorPoly for each projector
// that reaches it and a CcTexLayerPoly for each of its texture layers. Those
// come from two fixed pools (pool.h) and are drawn and freed later, with the
// render list.
#pragma once

#include "ptr32.h"

#include "clip.h"
#include "mesh.h"    // CC_MESHTYPE
#include "object.h"  // CcSortObject, CC_PORTALTYPE

CC_LAYOUT_BEGIN

class CcCamera;
class CcColorFlt;
class CcObject;
class CcPolygon;
class CcProjector;
class CcRenderList;
class CcRoom;
class CcTexLayer;

// The object's copy of a mesh vertex (0x1c), filled by the render path.
class CcObjVertex {
public:
    CcObjVertex(int index);
    ~CcObjVertex();  // deletes shade
    CcObjVertex& operator=(const CcObjVertex& b);  // all 7 dwords
    // oow = near / z (1 if z <= near; NaN divides), visible set.
    void GetOow(CcCamera* c);
    // shade = the mesh vertex's +0x14 set (else 1, 1, 1) when both exist
    // and the mesh vertex has a normal.
    void PrepAsVisible(CcCamera* c, CcObject* o);

    float x, y, z;         // +0x00 camera space
    float oow;             // +0x0c rhw
    int index;             // +0x10 the mesh vertex
    unsigned char visible; // +0x14 oow valid
    unsigned char pad[3];
    Ptr32<float> shade;          // +0x18 3 floats (smooth materials), or 0
};

// The object's polygon (0x1c), sorted by the render list (CcSortObject).
class CcObjPolygon : public CcSortObject {
    friend class CcCamera;
public:
    CcObjPolygon(const CcObjPolygon& b);
    CcObjPolygon& operator=(const CcObjPolygon& b);
    CC_MESHTYPE GetMeshType();      // 2 portal, 1 backdrop, else 0 (the owner's mesh)
    CC_PORTALTYPE GetPortalType();  // the owner's, -1 unless a portal
    CcRoom* GetPortalRoom();
    bool GetObjectVisible();
    CcPolygon* GetMeshPoly();
    CcObject* GetOwnerObject();

protected:
    CcObjPolygon(CcPolygon* p);
    ~CcObjPolygon();  // deletes normal, unlinks the layers (deleting the unreferenced)
    // camera_data is camera + 0xf8 (the device): Begin(material, 3, 3),
    // Render(camera, 0), End().
    void PostSort(void* camera_data) override;
    // The three corners (with their oow) into the chain, for a clipping shape.
    void RenderToShape(CcCamera* c);
    // The triangle into the chain with state mode != 0 (mode 1: no far plane),
    // after the projector and texture-layer polygons.
    void Render(CcCamera* c, int mode);

public:
    Ptr32<CcObject> owner;     // +0x0c
    Ptr32<CcPolygon> poly;     // +0x10 the mesh polygon
    Ptr32<float> normal;       // +0x14 3 floats (smooth materials), or 0
    Ptr32<CcTexLayer> layers;  // +0x18
};

// A triangle in projector space (0x54), on its projector's list (+0x4c).
class CcProjectorPoly {
protected:
    virtual ~CcProjectorPoly();  // slot 0 (the deleting destructor)

public:
    static void* operator new(decltype(sizeof 0) size);  // the pool
    static void operator delete(void* p);
    CcProjectorPoly();
    CcProjectorPoly(const CcProjectorPoly& b);
    CcProjectorPoly& operator=(const CcProjectorPoly& b);  // all but the vftable
    virtual void DeleteAll();  // slot 1: this one and the rest of the list
    // A pooled copy at the head of p's list (this one's next cleared).
    void AddToRenderer(CcProjector* p);
    // Stages 0-5: the corners' w (+0x54) above 1, below 0, then u above 1,
    // below 0, v above 1, below 0; then into the camera's chain, state 0.
    void ClipPolygon(CcCamera* c, CcPolyVertexClipD& a, CcPolyVertexClipD& b, CcPolyVertexClipD& d, int stage);
    // The point of a -> b on the stage's plane into d.
    void ClipLine(CcPolyVertexClipD& a, CcPolyVertexClipD& b, CcPolyVertexClipD& d, int stage);
    // Corners at 0.99 of the positions, uv (u + 1) / 2, alpha and w
    // (1 - w) x intensity, colour col; clipped.
    void Render(CcCamera* c, CcColorFlt& col);

    Ptr32<CcProjectorPoly> next;  // +0x04
    CcCoord3d p[3];         // +0x08 camera space
    CcCoord3d uvw[3];       // +0x2c projector space
    float intensity;        // +0x50
};

// A texture layer's triangle (0x68), on the render list (+0x20).
class CcTexLayerPoly : public CcProjectorPoly {
protected:
    ~CcTexLayerPoly() override;  // slot 0 (the same code as the base's)

public:
    static void* operator new(decltype(sizeof 0) size);  // the pool
    static void operator delete(void* p);
    CcTexLayerPoly();
    CcTexLayerPoly(const CcTexLayerPoly& b);
    CcTexLayerPoly& operator=(const CcTexLayerPoly& b);
    void AddToRenderList(CcRenderList* l);
    // Corners at 0.99 of the positions, uv as they are, w 1 - w, alpha
    // w x intensity, colour rgb; Begin(material, 3, 3), clipped, End().
    void Render(CcCamera* c);

    Ptr32<void> material;   // +0x54 a device material
    float rgbi[4];    // +0x58 r, g, b, intensity
};

// A texture layer of an object polygon (0x48), in its list (polygon + 0x18).
class CcTexLayer {
public:
    CcTexLayer(CcObjPolygon* p);  // at the head of p's list, no references
    CcTexLayer& operator=(const CcTexLayer& b);  // all 18 dwords
    void Release();       // one reference less; at 0 or less AttemptDelete
    void AddReference();

protected:
    ~CcTexLayer();
    void AttemptDelete();  // out of the polygon's list; deleted if unreferenced

public:
    Ptr32<CcTexLayer> next;      // +0x00
    Ptr32<CcTexLayer> prev;      // +0x04
    Ptr32<CcObjPolygon> owner;   // +0x08 or 0
    int refs;              // +0x0c
    Ptr32<void> material;        // +0x10 a device material
    CcCoord3d uvw[3];      // +0x14
    float rgbi[4];         // +0x38 r, g, b, intensity
};

// A list of layers (8): the destructor deletes the rest of the list.
class CcTexLayerReference {
public:
    CcTexLayerReference();
    ~CcTexLayerReference();
    CcTexLayerReference& operator=(const CcTexLayerReference& b);

    Ptr32<CcTexLayerReference> next;  // +0x00
    Ptr32<CcTexLayer> layer;          // +0x04
};

static_assert(sizeof(CcObjVertex) == 0x1c);
static_assert(sizeof(CcObjPolygon) == 0x1c + pux::cc::kVptrExtra);
static_assert(sizeof(CcProjectorPoly) == 0x54 + pux::cc::kVptrExtra);
static_assert(sizeof(CcTexLayerPoly) == 0x68 + pux::cc::kVptrExtra);
static_assert(sizeof(CcTexLayer) == 0x48);
static_assert(sizeof(CcTexLayerReference) == 8);

CC_LAYOUT_END
