// Cc.dll's transform hierarchy: CcPosition, CcOrientation, CcPosNode,
// CcSrtNode, CcNamedSrtNode and CcNull, layouts and exported members as the
// original (docs/port/cc-replacement.md, "Step 4.3"). Definitions in srtnode.cpp.
//
// The virtual functions are declared in the original's vftable order (the
// game's own subclasses and the original's CcObject, CcLight, ... call them by
// slot). MSVC groups overloads and lays them out in reverse declaration
// order, so CalcBox(a, bool) is declared before CalcBox(a, b, bool) to get
// the original's slots 9 (three arguments) and 10.
//
// Members whose types have constructors (CcAxisRot, CcName) are raw storage
// with accessors: the original's copy constructors copy them as dwords and
// never run those constructors.
#pragma once

#include "ptr32.h"

#include "ccmath.h"

CC_LAYOUT_BEGIN

class CcName;
class CcRoom;
class CcWorld;
class CcBlueprint;
class CcLoadedScene;

// Passed by value (one dword) to SetAmbience.
class CcColorInt {
public:
    unsigned value;
};

enum CC_VAMPIREMODE {};

// CcPosition (0x10): a point and the room it is in.
class CcPosition {
public:
    CcPosition();  // sets the room only
    CcPosition& operator=(const CcPosition& b);
    CcCoord3d& operator=(CcCoord3d& p);
    // Moves to p, following the portals crossed on the way (when in a room).
    // The float is not used.
    bool SetPosAndTracePortals(CcCoord3d& p, float unused);

    CcCoord3d pos;  // +0x00
    Ptr32<CcRoom> room;   // +0x0c
};

// CcOrientation (0x3c): a point, its room and a rotation.
class CcOrientation {
public:
    CcOrientation();
    CcOrientation& operator=(CcOrientation& b);
    CcCoord3d& operator=(CcCoord3d& p);
    CcMatrixRot& operator=(CcMatrixRot& r);
    CcPosition& operator=(CcPosition& p);
    CcRoom* operator=(CcRoom* r);

    CcCoord3d pos;    // +0x00
    Ptr32<CcRoom> room;     // +0x0c
    CcMatrixRot rot;  // +0x10
};

class CcSrtNode;

// CcPosNode (0x24): a point attached to a node, without a node's machinery.
class CcPosNode {
public:
    CcPosNode();
    ~CcPosNode();
    CcPosNode& operator=(const CcPosNode& b);
    void NotifyChange();
    void SetParent(CcSrtNode* p);           // keeps the world position
    void GetWorldRelation();                // world = parent's SRT applied to local
    void GetNodeRelation(CcSrtNode* n);     // world position in n's space, cached by hashes
    CcCoord3d RetNodeRelation(CcSrtNode* n, CcCoord3d& p);  // p (in the parent's space) in n's

    Ptr32<CcSrtNode> node;   // +0x00  parent, or 0
    int rel_hash;      // +0x04  n's world hash GetNodeRelation last used (0: none)
    int parent_hash;   // +0x08  the parent's world hash at the last update
    CcCoord3d result;  // +0x0c  world position, or relative to a node
    CcCoord3d local;   // +0x18
};

// CcSrtNode (0xf8): a node of the scene graph with a local transform
// (translation, a rotation given as a matrix, axis angles or a quaternion,
// and a scale) and its world transform, recomputed when a hash of the
// parent's changes.
class CcSrtNode {
public:
    CcSrtNode();
    CcSrtNode(const CcSrtNode& b);
    virtual ~CcSrtNode();                                       // slot 0
    CcSrtNode& operator=(const CcSrtNode& b);

    virtual void SetRoom(CcRoom* r, bool recurse);              // 1
    virtual void Hide(bool recurse);                            // 2
    virtual void Unhide(bool recurse);                          // 3
    virtual void CreateDynamicBsp(bool recurse);                // 4
    virtual void EnableDynamicBsp(bool recurse);                // 5
    virtual void DisableDynamicBsp(bool recurse);               // 6
    virtual void CreateLoadedEntity(CcLoadedScene* s, int ref); // 7
    virtual CcSrtNode* Duplicate(CcSrtNode* parent, bool recurse, char* suffix);  // 8
    virtual void CalcBox(CcCoord3d& half, bool recurse);        // 10
    virtual void CalcBox(CcCoord3d& max, CcCoord3d& min, bool recurse);  // 9
    virtual bool IsObject();                                    // 11
    virtual bool IsNull();                                      // 12
    virtual bool IsLight();                                     // 13
    virtual void SetVampireMode(CC_VAMPIREMODE m, bool recurse);  // 14
    virtual void SetObjectID(unsigned id, bool recurse);        // 15
    virtual void SetAmbience(CcColorInt c, bool recurse);       // 16

    void NotifyChange();
    void CalcHashValue();
    bool GetWorldRelation();
    bool GetNodeRelation(CcSrtNode* n);
    void SetParent(CcSrtNode* p);  // keeps the world transform
    void DeleteHierarchy();
    CcRoom* TraceRoomFromRoot();
    void SetMatrixRotation();
    void SetAxisRotation();
    void SetQuatRotation();
    void GetRotation(CcMatrixRot& r);
    CcRoom* GetRoom();

protected:
    virtual void NewParent(CcSrtNode* p);                       // 17
    void LinkAsChildOf(CcSrtNode* p);
    void UnlinkFromHierarchy();  // children to the parent, then out of it
    void UnlinkFromParent();
    void UnlinkFromChildren();   // children become roots, keeping their world transform

public:
    CcAxisRot& axis() { return *reinterpret_cast<CcAxisRot*>(axis_raw); }

    Ptr32<CcSrtNode> parent;      // +0x04
    Ptr32<CcSrtNode> child;       // +0x08  first child
    Ptr32<CcSrtNode> next;        // +0x0c  next sibling
    Ptr32<CcSrtNode> prev;        // +0x10  previous sibling
    int rel_hash;           // +0x14  world hash of the node GetNodeRelation last used
    int parent_hash;        // +0x18  the parent's world hash at the last update
    int world_hash;         // +0x1c  0: world transform out of date
    CcSRT relative;         // +0x20  GetNodeRelation's result
    CcSRT world;            // +0x58
    int rot_mode;           // +0x90  0 matrix, 1 axis angles, 2 quaternion
    CcCoord3d pos;          // +0x94  local translation
    CcMatrixRot rot;        // +0xa0  local rotation (mode 0)
    float scale;            // +0xcc  scale of modes 1 and 2
    unsigned char axis_raw[16];  // +0xd0  CcAxisRot (mode 1)
    CcQuaternion quat;      // +0xe0  (mode 2)
    bool unknown_f0;        // +0xf0  set by the constructor; Hide, Unhide and
                            //        SetVampireMode recurse only when clear
    Ptr32<CcRoom> room;           // +0xf4
};

// CcNamedSrtNode (0x100): a node with a CcName.
class CcNamedSrtNode : public CcSrtNode {
public:
    CcNamedSrtNode();
    CcNamedSrtNode(const CcNamedSrtNode& b);  // copies the name pointers
    virtual ~CcNamedSrtNode();
    CcNamedSrtNode& operator=(CcNamedSrtNode& b);
    virtual CcBlueprint* GetBlueprint();      // 18
    CcNamedSrtNode* GetByName(char* name);    // depth first
    void ClearNames();

    CcName& name() { return *reinterpret_cast<CcName*>(name_raw); }

    unsigned char name_raw[8];  // +0xf8  CcName
};

// CcNull (0x118): a named node that can sit in a room's list of nulls.
class CcNull : public CcNamedSrtNode {
public:
    CcNull();
    CcNull(const CcNull& b);
    virtual ~CcNull();
    CcNull& operator=(CcNull& b);

    void SetRoom(CcRoom* r, bool recurse) override;
    void Hide(bool recurse) override;
    void Unhide(bool recurse) override;
    void CreateLoadedEntity(CcLoadedScene* s, int ref) override;
    CcSrtNode* Duplicate(CcSrtNode* parent, bool recurse, char* suffix) override;
    bool IsNull() override;
    CcBlueprint* GetBlueprint() override;

    CcNull* AddToRoom(CcRoom* r);
    int AttachToRoom(CcRoom* r);
    CcBlueprint* MakeBlueprint(CcWorld* w);
    CcNull* Clone(CcRoom* r);

protected:
    void ResetMembers();
    void DetachFromRoom();

public:
    Ptr32<void> entity;           // +0x100  CcLoadableEntity: its CcLoadedEntity, or 0
    Ptr32<CcNull> room_next;      // +0x104  the room's list of nulls
    Ptr32<CcNull> room_prev;      // +0x108
    Ptr32<CcBlueprint> blueprint; // +0x10c
    unsigned user_size;     // +0x110
    Ptr32<void> user_data;        // +0x114  user_size bytes, copied by Clone and Duplicate
};

static_assert(sizeof(CcPosition) == 0x10);
static_assert(sizeof(CcOrientation) == 0x3c);
static_assert(sizeof(CcPosNode) == 0x24);
static_assert(sizeof(CcSrtNode) == 0xf8 + pux::cc::kVptrExtra);
static_assert(sizeof(CcNamedSrtNode) == 0x100 + pux::cc::kVptrExtra);
static_assert(sizeof(CcNull) == 0x118 + pux::cc::kVptrExtra);

CC_LAYOUT_END
