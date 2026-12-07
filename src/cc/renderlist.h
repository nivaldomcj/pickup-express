// Cc.dll's render list: CcRenderList (what a room pass draws), CcLinkSort
// (the radix sort of the transparent polygons), CcAffectingLight and
// CcAffectingProjector (an object's lights and projectors for the frame);
// layouts and exported members as the original (docs/port/cc-replacement.md,
// "Step 4.5.4.2"; docs/engine/engine-scene.md, "Per-frame flow" and "Sorting").
// Definitions in renderlist.cpp, with the render functions of CcObject and
// CcRoom that fill the list.
#pragma once

#include "ptr32.h"

#include "clip.h"

CC_LAYOUT_BEGIN

class CcLight;
class CcMaterial;
class CcObject;
class CcProjector;
class CcRoom;
class CcSortObject;
class CcTempSprite;
class CcTexLayerPoly;
struct RenderAccess;

// The lists of one camera pass (0x28). The constructor leaves the clip unset.
class CcRenderList {
public:
    CcRenderList();
    // The rendered rooms' objects lose their lights and projectors, their
    // projectors and the layers their polygons, the temporary sprites go.
    ~CcRenderList();
    CcRenderList& operator=(const CcRenderList& b);  // all 10 dwords

    Ptr32<CcObject> objects;           // +0x00 through CcObject + 0x11c
    Ptr32<CcObject> backdrops;         // +0x04
    Ptr32<CcObject> portals;           // +0x08
    Ptr32<CcRoom> rooms;               // +0x0c through CcRoom + 0x38
    Ptr32<void> textures;              // +0x10 the textures with opaque materials this frame (texture + 0x7c)
    Ptr32<CcMaterial> materials;       // +0x14 opaque materials without a texture (material + 0x24)
    Ptr32<CcSortObject> sorted;        // +0x18 transparent polygons, custom objects
    Ptr32<CcScreenClip> clip;          // +0x1c
    Ptr32<CcTexLayerPoly> layer_polys; // +0x20
    Ptr32<CcTempSprite> temp_sprites;  // +0x24
};

// Two arrays of 256 buckets (0x800): Sort deals a list by the key's bytes 8,
// 9, 10, 11 (the first and third pass into the buckets backwards), PostSort
// calls each object's slot 0 in the order the last pass left.
class CcLinkSort {
public:
    CcLinkSort& operator=(const CcLinkSort& b);
    void Sort(CcSortObject* list);
    void PostSort(void* camera_data);

    Ptr32<CcSortObject> a[256];  // +0x000
    Ptr32<CcSortObject> b[256];  // +0x400
};

// A light reaching an object this frame (8), from its pool.
class CcAffectingLight {
public:
    CcAffectingLight();  // both 0
    CcAffectingLight& operator=(const CcAffectingLight& b);

    Ptr32<CcAffectingLight> next;  // +0x00
    Ptr32<CcLight> light;          // +0x04

protected:
    friend class CcObject;
    friend class CcRoom;
    friend class CcRenderList;
    friend struct RenderAccess;  // renderlist.cpp
    static void* operator new(decltype(sizeof 0) size);
    static void operator delete(void* p);
    CcAffectingLight(CcLight* l, CcAffectingLight* n);
    ~CcAffectingLight();  // the rest of the list too
};

// A projector reaching an object this frame (8), from its pool.
class CcAffectingProjector {
public:
    CcAffectingProjector();
    CcAffectingProjector& operator=(const CcAffectingProjector& b);

    Ptr32<CcAffectingProjector> next;  // +0x00
    Ptr32<CcProjector> projector;      // +0x04

protected:
    friend class CcObject;
    friend class CcRoom;
    friend class CcRenderList;
    friend struct RenderAccess;  // renderlist.cpp
    static void* operator new(decltype(sizeof 0) size);
    static void operator delete(void* p);
    CcAffectingProjector(CcProjector* p, CcAffectingProjector* n);
    ~CcAffectingProjector();
};

static_assert(sizeof(CcRenderList) == 0x28);
static_assert(sizeof(CcLinkSort) == 0x800);
static_assert(sizeof(CcAffectingLight) == 8);
static_assert(sizeof(CcAffectingProjector) == 8);

CC_LAYOUT_END
