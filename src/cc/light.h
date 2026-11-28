// Cc.dll's projectors and lens flares: CcProjector (a projected texture, the
// car shadow and the skid marks) and CcLensFlare (a light's flare and star
// materials); layouts and exported members as the original
// (docs/cc-replacement.md, "Step 4.5.5"; docs/engine-scene.md, "Lights,
// projectors and lens flares"). Definitions in projector.cpp. CcLight is
// step 4.5.5.2.
#pragma once

#include "ccmath.h"
#include "polypaint.h"  // CcColorFlt

class CcCamera;
class CcLensEffect;
class CcMaterial;
class CcObject;
class CcProjectorPoly;
class CcRoom;
class CcTexLayerReference;
class CcWorld;
class GtTexture;

// An orthographic projector (200 bytes, not a scene node): a box from origin
// along the rotation's rows (u, v, projection direction), half sizes sx, sy,
// depth. Its material "Projector" lives while it is in a room.
class CcProjector {
public:
    CcProjector();
    ~CcProjector();  // DetachFromRoom (the same code)
    CcProjector& operator=(const CcProjector& b);  // all 50 dwords

    void SetLighten();  // blend 1 (screen), the default
    void SetPartial();  // 3 (alpha)
    void SetDarken();   // 2 (multiply)
    void SetTexture(GtTexture* t);
    void SetColor(float r, float g, float b);
    // A copy at the head of r's list (this one is reset).
    CcProjector* AddToRoom(CcRoom* r);
    // Out of its room (the material deleted), at the head of r's list, with
    // a new material in r's world.
    void AttachToRoom(CcRoom* r);
    void SetRoom(CcRoom* r);  // moves the links only (no material)
    // Texture layers on the polygons of the BSPs the box reaches (each
    // collided polygon once), pushed on *refs when refs is set.
    void PaintProjection(CcTexLayerReference** refs);

protected:
    friend class CcObject;
    friend class CcRoom;
    void ResetMembers();
    void DetachFromRoom();
    // Origin and axes in camera space, 1 / sizes, the radius in the u/v plane.
    void GetCameraRelation(CcCamera* c);
    // PaintProjection for one object's polygons, in object space (no caller).
    void PaintObject(CcObject* o, CcTexLayerReference** refs);

public:
    CcAxisRot& axis() { return *reinterpret_cast<CcAxisRot*>(axis_raw); }

    CcProjector* next;       // +0x00 the room's list
    CcProjector* prev;       // +0x04
    CcRoom* room;            // +0x08
    float inv_sy;            // +0x0c GetCameraRelation, PaintProjection
    float inv_sx;            // +0x10
    float inv_depth;         // +0x14
    float radius;            // +0x18 |(sx, sy)|
    CcCoord3d cam_origin;    // +0x1c camera space
    CcCoord3d cam_axis[3];   // +0x28 u, v, projection direction
    CcProjectorPoly* polys;  // +0x4c this frame's
    unsigned char related;   // +0x50 GetCameraRelation done this frame
    unsigned char pad_51[3];
    int blend;               // +0x54 GT_ALPHA
    GtTexture* texture;      // +0x58
    CcColorFlt color;        // +0x5c
    CcMaterial* material;    // +0x68
    unsigned char use_axis;  // +0x6c the rotation from the axis angles
    unsigned char enabled;   // +0x6d
    unsigned char pad_6e[2];
    CcCoord3d origin;        // +0x70
    CcMatrixRot rot;         // +0x7c
    unsigned char axis_raw[16];  // +0xa8 CcAxisRot
    float sx, sy, depth;     // +0xb8
    float intensity;         // +0xc4
};

// The materials of one (star, flare) texture pair (0x18), in the world's
// list; the lights with that pair share it.
class CcLensFlare {
public:
    CcLensFlare(CcWorld* w);  // at the head of w's list; materials "LightStar", "LightFlare"
    ~CcLensFlare();           // out of the list, both materials deleted
    CcLensFlare& operator=(const CcLensFlare& b);
    void SetFlareTexture(GtTexture* t);
    void SetStarTexture(GtTexture* t);
    GtTexture* GetFlareTexture();
    GtTexture* GetStarTexture();  // 0 without a flare material
    // w's flare with this pair, else a new one.
    static CcLensFlare* Create(CcWorld* w, GtTexture* star, GtTexture* flare);

    CcLensFlare* next;      // +0x00
    CcLensFlare* prev;      // +0x04
    CcWorld* world;         // +0x08
    CcMaterial* flare;      // +0x0c
    CcMaterial* star;       // +0x10
    CcLensEffect* effects;  // +0x14 this frame's (step 4.5.7)
};

static_assert(sizeof(CcProjector) == 0xc8);
static_assert(__builtin_offsetof(CcProjector, rot) == 0x7c && __builtin_offsetof(CcProjector, intensity) == 0xc4);
static_assert(sizeof(CcLensFlare) == 0x18);
