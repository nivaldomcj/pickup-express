// Cc.dll's rooms and worlds: CcRoom, CcWorld and CcListVertex, layouts and
// exported members as the original (docs/port/cc-replacement.md, "Step
// 4.4.5.1"). Definitions in room.cpp. The loader (LoadScene, SaveScene), the
// vertex smoothing and painting, and the render functions are still the
// original's.
//
// A world is a room too (its own world pointer is itself, its id 0): it has
// the rooms (+0x58), and the world-wide lists of blueprints, materials, lens
// flares, list vertices and loaded scenes. Worlds are in a global list.
#pragma once

#include "ptr32.h"

#include "ccmath.h"
#include "loaded.h"

CC_LAYOUT_BEGIN

class CcCallback;
class CcBspTree;
class CcLight;
class CcProjector;
class CcLensFlare;
class CcScreenClip;
class CcSprite;
class CcSpriteTemplate;
class CcNull;
class CcObject;
class CcCamera;
class CcCustomObject;
class CcRenderList;
class CcMaterial;
class CcName;
class GtTextureGroup;

// A vertex of the world's smoothing lists (0x20): general (world + 0x70)
// or temporary (world + 0x74).
class CcListVertex {
public:
    CcListVertex(CcWorld* w);  // at the head of the general list
    ~CcListVertex();           // Unlink
    CcListVertex& operator=(const CcListVertex& b);
    void LinktoGeneral();
    void LinktoTemp();

protected:
    friend class CcWorld;
    void Unlink();

public:
    float x, y, z;          // +0x00  world position
    Ptr32<CcListVertex> next;     // +0x0c
    Ptr32<CcListVertex> prev;     // +0x10
    Ptr32<CcWorld> world;         // +0x14
    Ptr32<float> rgb;             // +0x18  the vertex's colour in a textured paint (3 floats), or 0
    Ptr32<unsigned> packed;       // +0x1c  else its colour in a Gouraud paint (0x00rrggbb)
};

// CcRoom (0x50): the object lists (CcObjectContainer at +4), its record
// (CcLoadableEntity at +0x20), the next and previous rooms of its world, the
// lights and projectors, and the static and portal BSPs.
class CcRoom : public CcObjectContainer, public CcLoadableEntity {
    friend class CcCamera;
public:
    CcRoom(CcWorld* w);  // at the head of w's rooms, with w's next id
    CcRoom(const CcRoom& b);
    CcRoom& operator=(CcRoom& b);

    // Slot 0: one tree of the static, collidable objects and portals.
    virtual void CreateStaticBsp(CcCallback* cb);

    CcBspTree* GetStaticBsp();
    CcBspTree* GetPortalBsp();
    CcObject* GetNextObject(CcObject* o);
    CcLight* GetNextLight(CcLight* l);
    CcNull* GetNextNull(CcNull* n);
    CcRoom* GetNextRoom();
    CcRoom* GetPrevRoom();  // the same code as GetNextRoom (the next room)
    CcWorld* GetWorld();
    int GetRoomId();
    void ClearPosFromPortals(CcCoord3d& p, float radius);
    CcRoom* TracePortals(CcCoord3d& from, CcCoord3d& to, float unused);
    void CreateDynamicBsp();
    void CreatePortalBsp();
    void RemoveStaticBsp();
    void Freeze();
    void ListVertices(CcWorld* w);  // paint.cpp
    void ClearPaint();              // paint.cpp
    // loadscene.cpp: the scene file at path (the textures through group),
    // its rooms and instances into this room's world. Flags in the docs.
    CcLoadedScene* LoadScene(char* path, GtTextureGroup* group, int flags, CcCallback* cb);
    int SaveScene(char* path, int unused);  // savescene.cpp; returns 1

protected:
    friend class CcWorld;
    friend class CcRenderList;
    // renderlist.cpp: the visible objects of one list (and their lights and
    // projectors) into l, the visible custom objects into l's sorted list,
    // and the start of a frame (the objects' lights and projectors freed, the
    // lights' and projectors' per-frame values).
    void AddVisibleObjectsToRenderList(CcCamera* c, CcRenderList& l, CcObject* first);
    void AddVisibleCusObjectsToRenderList(CcCamera* c, CcRenderList& l, CcCustomObject* first);
    void AddVisibleSpritesToRenderList(CcCamera* c, CcRenderList& l, CcSprite* first);
    void AddVisibleLights(CcCamera* c, CcScreenClip* clip);  // lens.cpp
    void InitializeForRendering();
    CcRoom();
    ~CcRoom();
    void DeleteMembers();
    void ResetMembers();

public:
    Ptr32<CcRoom> next_room;         // +0x24
    Ptr32<CcRoom> prev_room;         // +0x28
    Ptr32<CcWorld> world;            // +0x2c
    Ptr32<CcLight> lights;           // +0x30
    Ptr32<CcProjector> projectors;   // +0x34
    Ptr32<CcRoom> render_next;       // +0x38  scratch render chain (render path)
    Ptr32<CcBspTree> static_bsp;     // +0x3c
    Ptr32<CcBspTree> portal_bsp;     // +0x40
    int id;                    // +0x44
    unsigned char name_raw[8]; // +0x48  CcName

    CcName& name() { return *reinterpret_cast<CcName*>(name_raw); }
};

// CcWorld (0x7c).
class CcWorld : public CcRoom {
public:
    CcWorld();
    CcWorld(const CcWorld& b);
    ~CcWorld();
    CcWorld& operator=(CcWorld& b);

    CcRoom* CreateRoom();
    CcRoom* GetFirstRoom();
    CcMaterial* GetNextMaterial(CcMaterial* m);
    CcBlueprint* GetNextBlueprint(CcBlueprint* b);
    CcRoom* GetRoomByName(CcName& n);
    CcRoom* GetRoomById(int id);
    CcNull* GetNextGlobalNull(CcNull* n);
    CcObject* GetNextGlobalObject(CcObject* o);
    CcNull* GetNullByName(char* name, char* prefix);
    CcObject* GetObjectByName(char* name, char* prefix);
    CcLight* GetLightByName(char* name, char* prefix);  // the rooms' lights only
    void CreateAllStaticBsp(CcCallback* cb);
    void CreateAllPortalBsp();
    void CreateAllDynamicBsp();
    void RemoveAllStaticBsp();
    void FreezeAll();
    CcBlueprint* CreateBox(float sx, float sy, float sz);
    void SmoothAll(CcCallback* cb);               // paint.cpp
    void VertexPaint(bool rebuild, CcCallback* cb);  // paint.cpp

protected:
    // One tree of the static, collidable objects of the world and every room.
    void CreateStaticBsp(CcCallback* cb) override;

public:
    Ptr32<CcWorld> next_world;       // +0x50  the global list of worlds
    Ptr32<CcWorld> prev_world;       // +0x54
    Ptr32<CcRoom> rooms;             // +0x58
    Ptr32<CcBlueprint> blueprints;   // +0x5c
    Ptr32<CcMaterial> materials;     // +0x60
    Ptr32<CcLensFlare> lens_flares;  // +0x64
    Ptr32<CcSpriteTemplate> sprite_templates;  // +0x68  {next, prev, world, CcMaterial*} (sprite.h)
    int next_room_id;          // +0x6c  1 at first
    Ptr32<CcListVertex> list_vertices;  // +0x70
    Ptr32<CcListVertex> temp_vertices;  // +0x74
    Ptr32<CcLoadedScene> scenes;     // +0x78
};

static_assert(sizeof(CcListVertex) == 0x20);
static_assert(sizeof(CcRoom) == 0x50 + pux::cc::kVptrExtra);
static_assert(sizeof(CcWorld) == 0x7c + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(CcRoom, entity) == 0x20 + pux::cc::kVptrExtra && __builtin_offsetof(CcRoom, list) == 4 + pux::cc::kVptrExtra &&
              __builtin_offsetof(CcRoom, name_raw) == 0x48 + pux::cc::kVptrExtra);

CC_LAYOUT_END
