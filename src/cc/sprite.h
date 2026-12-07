// Cc.dll's sprites: CcSprite (a camera-facing quad in its room's list of
// sprites, room + 0x14), CcTempSprite (a sprite that lives for one frame, in
// the render list's list) and CcSpriteTemplate (the material a sprite draws
// with, in its world's list, world + 0x68); layouts and exported members as
// the original (docs/port/cc-replacement.md, "Step 4.5.6"; docs/engine/engine-scene.md,
// "Sorting"). Definitions in sprite.cpp; CcRoom::AddVisibleSpritesToRenderList
// is in renderlist.cpp.
#pragma once

#include "ptr32.h"

#include "gt.h"       // GT_ALPHA
#include "object.h"   // CcSortObject
#include "srtnode.h"  // CcPosNode

CC_LAYOUT_BEGIN

class CcMaterial;
class CcRoom;
class CcWorld;
class GtTexture;


// A sprite's material (0x10): "SpriteTemplate", not Gouraud, blend 1.
class CcSpriteTemplate {
public:
    CcSpriteTemplate(CcWorld* w);  // at the head of w's list
    ~CcSpriteTemplate();           // out of the list, the material deleted
    CcSpriteTemplate& operator=(const CcSpriteTemplate& b);
    void SetTexture(GtTexture* t);
    GtTexture* GetTexture();
    void SetAlphaMode(GT_ALPHA a);  // the material's blend

    Ptr32<CcSpriteTemplate> next;  // +0x00
    Ptr32<CcSpriteTemplate> prev;  // +0x04
    Ptr32<CcWorld> world;          // +0x08
    Ptr32<CcMaterial> material;    // +0x0c
};

// A sprite (0x80): a sort object (drawn by PostSort) and a position node
// (+0xc: its camera-space position is the node's result). Detached (+0x4c)
// until it is in a room.
class CcSprite : public CcSortObject, public CcPosNode {
public:
    CcSprite();
    CcSprite(const CcSprite& b);
    ~CcSprite();
    CcSprite& operator=(const CcSprite& b);

    CcRoom* GetRoom();
    void SetRoom(CcRoom* r);  // the links only (the detached flag is left)
    void SetTemplate(CcSpriteTemplate* t);
    void SetSize(float w, float h);  // half sizes and their radius
    // A copy in r's list (this one is reset); 0 unless this one is detached.
    CcSprite* AddToRoom(CcRoom* r);
    void AttachToRoom(CcRoom* r);

protected:
    friend class CcRoom;
    void ResetMembers();
    void DestroyMembers();  // out of the room (as DetachFromRoom)
    void DetachFromRoom();
    // The quad around the camera-space position, turned by the camera's and
    // the sprite's roll, two triangles down the camera's polygon chain.
    void PostSort(void* camera_data) override;

public:
    Ptr32<CcSprite> room_next;          // +0x30
    Ptr32<CcSprite> room_prev;          // +0x34
    Ptr32<CcRoom> room;                 // +0x38
    Ptr32<CcSpriteTemplate> tmpl;       // +0x3c
    float radius;                 // +0x40 |(half_w, half_h)|
    float half_w, half_h;         // +0x44
    unsigned char detached;       // +0x4c not in a room's list
    unsigned char pad_4d[3];
    float unknown_50[3];          // +0x50
    unsigned char unknown_5c;     // +0x5c
    unsigned char visible;        // +0x5d
    unsigned char pad_5e[2];
    CcCoord3d up;                 // +0x60 (0, 1, 0)
    float rgba[4];                // +0x6c
    float roll;                   // +0x7c
};

// A sprite of one frame (0x84): pushed on a list (the render list's) and put
// in a room; the destructor deletes the rest of the list.
class CcTempSprite : public CcSprite {
public:
    CcTempSprite(Ptr32<CcTempSprite>& list, CcRoom* r);
    CcTempSprite(const CcTempSprite& b);
    ~CcTempSprite();
    CcTempSprite& operator=(const CcTempSprite& b);

    Ptr32<CcTempSprite> next_temp;  // +0x80
};

static_assert(sizeof(CcSpriteTemplate) == 0x10);
static_assert(sizeof(CcSprite) == 0x80 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(CcSprite, room_next) == 0x30 + pux::cc::kVptrExtra && __builtin_offsetof(CcSprite, roll) == 0x7c + pux::cc::kVptrExtra);
static_assert(sizeof(CcTempSprite) == 0x84 + pux::cc::kVptrExtra);

CC_LAYOUT_END
