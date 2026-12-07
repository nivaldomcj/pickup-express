// Cc.dll's scene objects: CcSortObject, CcCustomObject and CcObject, layouts
// and exported members as the original (docs/port/cc-replacement.md, "Step 4.4.4").
// Definitions in object.cpp; CcObject::CreatePhysMesh is in phmesh.cpp.
//
// An object is an instance of a CcMesh (out of build state) in a room. It is
// in three lists: its room's objects, backdrops or portals by the mesh's type
// (room + 8 / + 0xc / + 0x10, doubly linked through +0x104 / +0x108), its
// room's objects with a dynamic BSP (room + 4, singly linked through +0x10c),
// and its mesh's instances (mesh + 0x104, through +0x110 / +0x114). It keeps
// one CcObjVertex per mesh vertex and one CcObjPolygon per mesh polygon (the
// render path's classes, objpoly.h; built inline here, as in the original).
#pragma once

#include "ptr32.h"

#include "loaded.h"
#include "srtnode.h"

CC_LAYOUT_BEGIN

class CcMesh;
class CcBspTree;
class CcBspPolyList;
class CcObjPolygon;
class CcObjVertex;
class CcAffectingLight;
class CcAffectingProjector;
class CcCamera;
class CcLight;
class CcProjector;
class CcRenderList;
class PhMesh;

enum CC_PORTALTYPE {};

// CcSortObject (0xc): something the render path sorts (by a radix sort on
// the key's bytes; engine-scene.md). CcObjPolygon is one.
class CcSortObject {
public:
    CcSortObject();
    CcSortObject(const CcSortObject& b);
    CcSortObject& operator=(const CcSortObject& b);

protected:
    virtual void PostSort(void* camera_data) = 0;  // slot 0

public:
    Ptr32<CcSortObject> sort_next;    // +0x04
    unsigned char key[4];       // +0x08  copied as a dword, then as bytes
};

// CcCustomObject (0x114): a node the application draws itself (in
// PostSort), in its room's list of custom objects (room + 0x18). Pickup.exe
// does not use it.
class CcCustomObject : public CcSrtNode, public CcSortObject {
public:
    CcCustomObject();
    CcCustomObject(const CcCustomObject& b);
    virtual ~CcCustomObject();
    CcCustomObject& operator=(const CcCustomObject& b);
    void AddToRoom(CcRoom* r);
    void DetachFromRoom();

protected:
    // Slot 18, the game's (pure here): RenderRoom calls it with the camera
    // and a clip argument to test the object (name and types unknown).
    virtual bool IsVisible(void* camera, void* clip) = 0;

public:
    Ptr32<CcCustomObject> room_next;  // +0x104
    Ptr32<CcCustomObject> room_prev;  // +0x108
    Ptr32<CcRoom> custom_room;        // +0x10c
    unsigned char unknown_110;
    unsigned char pad_111[3];
};

// CcObject (0x16c).
class CcObject : public CcLoadableEntity, public CcNamedSrtNode {
    friend struct CcNative;  // native/syms.cpp: the export names of protected members
    friend class CcCamera;
public:
    CcObject();
    CcObject(const CcObject& b);
    virtual ~CcObject();
    CcObject& operator=(CcObject& b);

    void SetRoom(CcRoom* r, bool recurse) override;
    void Hide(bool recurse) override;
    void Unhide(bool recurse) override;
    void CreateDynamicBsp(bool recurse) override;
    void EnableDynamicBsp(bool recurse) override;
    void DisableDynamicBsp(bool recurse) override;
    void CreateLoadedEntity(CcLoadedScene* s, int ref) override;
    CcSrtNode* Duplicate(CcSrtNode* parent, bool recurse, char* suffix) override;
    void CalcBox(CcCoord3d& max, CcCoord3d& min, bool recurse) override;
    bool IsObject() override;
    void SetVampireMode(CC_VAMPIREMODE m, bool recurse) override;
    void SetObjectID(unsigned id, bool recurse) override;
    void SetAmbience(CcColorInt c, bool recurse) override;
    using CcSrtNode::CalcBox;

    CC_VAMPIREMODE GetVampireMode();
    void SetPortalRoom(CcRoom* r);
    void SetPortalType(CC_PORTALTYPE t);
    CC_PORTALTYPE GetPortalType();  // -1 unless the mesh is a portal
    CcObjPolygon* GetPolygon(int i);
    CcObjVertex* GetVertex(int i);
    int SetMesh(CcMesh* m);
    CcMesh* GetMesh();
    CcObject* AddToRoom(CcRoom* r);
    CcObject* AddToWorld(CcWorld* w);  // the same code as AddToRoom
    void AttachToRoom(CcRoom* r);
    void AttachToWorld(CcWorld* w);    // the same code as AttachToRoom
    CcBspTree* GetDynamicBsp();        // 0 while disabled
    void AddToBspList(CcBspPolyList* l);
    PhMesh* CreatePhysMesh(bool follow);  // phmesh.cpp
    void ListVertices(CcWorld* w);        // paint.cpp
    // float GetCurrentRadius(): object.cpp, returned unrounded in ST(0).

protected:
    friend class CcRoom;
    // renderlist.cpp: the vertices into camera space, the facing polygons
    // into the list's batches (sorted when transparent or sort_all).
    void AddVisiblePolygonsToRenderList(CcCamera* c, CcRenderList& l, bool sort_all);
    void AddAffectingLights(CcLight* first, CcCamera* c);
    void AddAffectingProjectors(CcProjector* first, CcCamera* c);
    void ResetMembers();
    void DetachFromMesh();
    void DestroyMembers();
    void Link(CcRoom* r);
    void Unlink();

public:
    Ptr32<CcObject> room_next;      // +0x104  the room's list for the mesh's type
    Ptr32<CcObject> room_prev;      // +0x108
    Ptr32<CcObject> bsp_next;       // +0x10c  the room's objects with a dynamic BSP
    Ptr32<CcObject> inst_next;      // +0x110  the mesh's instances
    Ptr32<CcObject> inst_prev;      // +0x114
    Ptr32<CcMesh> mesh;             // +0x118
    Ptr32<CcObject> render_next;    // +0x11c  the render list (render path)
    Ptr32<CcAffectingLight> lights;          // +0x120  this frame's local lights (render path)
    Ptr32<CcAffectingLight> global_lights;   // +0x124  the lights with light + 0x130 set
    Ptr32<CcAffectingProjector> projectors;  // +0x128
    Ptr32<CcRoom> portal_room;      // +0x12c
    int portal_type;          // +0x130  -1 none
    int vampire;              // +0x134  mirror render mode (from the mesh)
    float current_radius;     // +0x138
    Ptr32<Ptr32<CcObjVertex>> vertices;   // +0x13c  one per mesh vertex (0x1c each)
    Ptr32<Ptr32<CcObjPolygon>> polygons;  // +0x140  one per mesh polygon (0x1c each)
    Ptr32<CcBspTree> bsp;           // +0x144
    unsigned char rendered;   // +0x148  passed the culling this frame
    unsigned char lod_enabled;  // +0x149  from the mesh
    unsigned char pad_14a[2];
    float lod_min;            // +0x14c  FLT_MIN
    float lod_max;            // +0x150  FLT_MAX
    float ambience[4];        // +0x154  r, g, b, a (+0x160) of SetAmbience
    bool bsp_enabled;         // +0x164
    bool visible;             // +0x165  Hide / Unhide
    unsigned char is_static;  // +0x166  (.ccf 0xF0B0)
    unsigned char collidable; // +0x167  goes into BSPs (0xF0B1)
    unsigned object_id;       // +0x168
};

static_assert(sizeof(CcSortObject) == 0xc + pux::cc::kVptrExtra);
static_assert(sizeof(CcCustomObject) == 0x114 + 2 * pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(CcCustomObject, room_next) == 0x104 + 2 * pux::cc::kVptrExtra);
static_assert(sizeof(CcObject) == 0x16c + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(CcObject, entity) == 0x100 + pux::cc::kVptrExtra && __builtin_offsetof(CcObject, room_next) == 0x104 + pux::cc::kVptrExtra &&
              __builtin_offsetof(CcObject, object_id) == 0x168 + pux::cc::kVptrExtra);

// CcCustomObject's second vtable pointer (CcSortObject's, at the original 0xf8).
template <>
struct pux::cc::SecondVptr<CcCustomObject> {
    static constexpr unsigned at = 0xf8;
};

CC_LAYOUT_END
