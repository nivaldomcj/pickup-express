// Cc.dll's loaded-scene bookkeeping and blueprints: CcLoadableEntity,
// CcLoadedEntity and its seven record classes, CcLoadedScene, CcBlueprint and
// CcObjectContainer, layouts and exported members as the original
// (docs/port/cc-replacement.md, "Step 4.4.2"). Definitions in loaded.cpp.
//
// A scene loaded from a .ccf keeps a list of records per kind of entity;
// each record points back at the entity's CcLoadableEntity (a 4-byte base at
// a fixed offset of the entity: +0x100 for nodes, meshes and objects, +0x20
// for rooms, +0x10 for materials, +4 for blueprints) and at its name.
#pragma once

#include "ptr32.h"

CC_LAYOUT_BEGIN

class CcName;
class CcWorld;
class CcRoom;
class CcMesh;
class CcObject;
class CcMaterial;
class CcLight;
class CcNull;
class CcNamedSrtNode;
class CcLoadedEntity;
class CcLoadedScene;

class CcLoadableEntity {
public:
    CcLoadableEntity();
    ~CcLoadableEntity();  // deletes the record, unlinked
    CcLoadableEntity& operator=(const CcLoadableEntity& b);

    Ptr32<CcLoadedEntity> entity;
};

// A record of a scene's list (0x18).
class CcLoadedEntity {
public:
    CcLoadedEntity& operator=(const CcLoadedEntity& b);

protected:
    CcLoadedEntity();
    ~CcLoadedEntity();  // unlinked, the entity's pointer cleared
    void Link(Ptr32<CcLoadedEntity>* head);

public:
    Ptr32<CcLoadedEntity> prev;       // +0x00
    Ptr32<Ptr32<CcLoadedEntity>> head;      // +0x04  the scene's list, or 0
    Ptr32<CcLoadableEntity> owner;    // +0x08  the entity's base, or 0
    Ptr32<CcName> name;               // +0x0c  the entity's name
    int reference;              // +0x10  the .ccf reference number
    Ptr32<CcLoadedEntity> next;       // +0x14

    friend class CcLoadableEntity;
    friend class CcLoadedScene;
};

// The records: each constructor puts the record at the head of its list in
// the scene and points the entity at it (deleting the entity's previous one,
// except for materials).
class CcLoadedMaterial : public CcLoadedEntity {
public:
    CcLoadedMaterial(CcLoadedScene* s, CcMaterial* m, int ref);
    ~CcLoadedMaterial();
    CcLoadedMaterial& operator=(const CcLoadedMaterial& b);
};
class CcLoadedMesh : public CcLoadedEntity {
public:
    CcLoadedMesh(CcLoadedScene* s, CcMesh* m, int ref);
    ~CcLoadedMesh();
    CcLoadedMesh& operator=(const CcLoadedMesh& b);
};
class CcLoadedObject : public CcLoadedEntity {
public:
    CcLoadedObject(CcLoadedScene* s, CcObject* o, int ref);
    ~CcLoadedObject();
    CcLoadedObject& operator=(const CcLoadedObject& b);
};
class CcLoadedRoom : public CcLoadedEntity {
public:
    CcLoadedRoom(CcLoadedScene* s, CcRoom* r, int ref);
    ~CcLoadedRoom();
    CcLoadedRoom& operator=(const CcLoadedRoom& b);
};
class CcLoadedNull : public CcLoadedEntity {
public:
    CcLoadedNull(CcLoadedScene* s, CcNull* n, int ref);
    ~CcLoadedNull();
    CcLoadedNull& operator=(const CcLoadedNull& b);
};
class CcLoadedLight : public CcLoadedEntity {
public:
    CcLoadedLight(CcLoadedScene* s, CcLight* l, int ref);
    ~CcLoadedLight();
    CcLoadedLight& operator=(const CcLoadedLight& b);
};
class CcBlueprint;
class CcLoadedBlueprint : public CcLoadedEntity {
public:
    CcLoadedBlueprint(CcLoadedScene* s, CcBlueprint* b, int ref);
    ~CcLoadedBlueprint();
    CcLoadedBlueprint& operator=(const CcLoadedBlueprint& b);
};

// A loaded .ccf (0x2c), in its world's list (world + 0x78).
class CcLoadedScene {
public:
    CcLoadedScene(CcWorld* w, char* name);
    ~CcLoadedScene();  // deletes the records (not the entities)
    CcLoadedScene& operator=(const CcLoadedScene& b);
    void OptimizeMaterials();

    CcMesh* GetNextMesh(CcMesh* m);
    CcObject* GetNextObject(CcObject* o);
    CcMaterial* GetNextMaterial(CcMaterial* m);
    CcRoom* GetNextRoom(CcRoom* r);
    CcNull* GetNextNull(CcNull* n);
    CcLight* GetNextLight(CcLight* l);
    CcBlueprint* GetNextBlueprint(CcBlueprint* b);

    CcMesh* GetMeshByName(char* name);
    CcMesh* GetMeshByName(char* name, char* prefix);
    CcMesh* GetMeshByReference(int ref);
    CcObject* GetObjectByName(char* name);
    CcObject* GetObjectByName(char* name, char* prefix);
    CcObject* GetObjectByReference(int ref);
    CcMaterial* GetMaterialByName(char* name);
    CcMaterial* GetMaterialByName(char* name, char* prefix);
    CcMaterial* GetMaterialByReference(int ref);
    CcRoom* GetRoomByName(char* name);
    CcRoom* GetRoomByName(char* name, char* prefix);
    CcRoom* GetRoomByReference(int ref);
    CcNull* GetNullByName(char* name);
    CcNull* GetNullByName(char* name, char* prefix);
    CcNull* GetNullByReference(int ref);
    CcLight* GetLightByName(char* name);
    CcLight* GetLightByName(char* name, char* prefix);
    CcLight* GetLightByReference(int ref);
    CcBlueprint* GetBlueprintByName(char* name);
    CcBlueprint* GetBlueprintByName(char* name, char* prefix);
    CcBlueprint* GetBlueprintByReference(int ref);
    // nulls, then objects, lights and meshes
    CcNamedSrtNode* GetSrtNodeByName(char* name, char* prefix);
    CcNamedSrtNode* GetSrtNodeByName(char* name);
    CcNamedSrtNode* GetSrtNodeByReference(int ref);

protected:
    CcLoadedEntity* GetEntityByName(CcLoadedEntity* e, char* name);
    CcLoadedEntity* GetEntityByName(CcLoadedEntity* e, char* name, char* prefix);
    CcLoadedEntity* GetEntityByReference(CcLoadedEntity* e, int ref);

public:
    Ptr32<CcLoadedScene> next;          // +0x00
    Ptr32<CcLoadedScene> prev;          // +0x04
    Ptr32<CcWorld> world;               // +0x08
    Ptr32<CcLoadedEntity> meshes;       // +0x0c
    Ptr32<CcLoadedEntity> objects;      // +0x10
    Ptr32<CcLoadedEntity> materials;    // +0x14
    Ptr32<CcLoadedEntity> rooms;        // +0x18
    Ptr32<CcLoadedEntity> nulls;        // +0x1c
    Ptr32<CcLoadedEntity> lights;       // +0x20
    Ptr32<CcLoadedEntity> blueprints;   // +0x24
    Ptr32<char> name;                   // +0x28  _strdup
};

// A template node outside the rooms (0x20), in its world's list (world + 0x5c).
class CcBlueprint {
    friend struct CcNative;  // native/syms.cpp: the export names of protected members
public:
    CcBlueprint(const CcBlueprint& b);
    CcBlueprint& operator=(const CcBlueprint& b);
    void Delete();  // deletes the template node (slot 0)
    CcBlueprint* GetFirst();
    CcBlueprint* GetNext();
    CcBlueprint* GetPrev();
    CcMesh* GetMesh();
    CcNull* GetNull();
    CcLight* GetLight();
    CcNamedSrtNode* GetNode();
    CcName* GetName();
    // A copy of the template in room r (and of its children's blueprints).
    CcNamedSrtNode* MakeInstance(CcRoom* r, bool recurse);

protected:
    CcBlueprint(CcMesh* m, CcWorld* w);
    CcBlueprint(CcNull* n, CcWorld* w);
    CcBlueprint(CcLight* l, CcWorld* w);
    virtual ~CcBlueprint();
    void Link();
    void UnLink();

public:
    CcLoadableEntity loadable;  // +0x04
    Ptr32<CcBlueprint> next;          // +0x08
    Ptr32<CcBlueprint> prev;          // +0x0c
    Ptr32<CcWorld> world;             // +0x10
    Ptr32<CcMesh> mesh;               // +0x14
    Ptr32<CcNull> null;               // +0x18
    Ptr32<CcLight> light;             // +0x1c
};

// Seven object lists of a room (at CcRoom + 4); the destructor deletes the
// objects of six of them (each unlinks itself), the sprites inline.
class CcObjectContainer {
public:
    CcObjectContainer();
    ~CcObjectContainer();
    CcObjectContainer& operator=(const CcObjectContainer& b);

    Ptr32<void> list[7];
};

static_assert(sizeof(CcLoadableEntity) == 4);
static_assert(sizeof(CcLoadedEntity) == 0x18);
static_assert(sizeof(CcLoadedScene) == 0x2c);
static_assert(sizeof(CcBlueprint) == 0x20 + pux::cc::kVptrExtra);
static_assert(sizeof(CcObjectContainer) == 0x1c);

CC_LAYOUT_END
