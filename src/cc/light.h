// Cc.dll's lights, projectors and lens flares: CcLight (a point or spot
// light, used to bake the vertex colours), CcProjector (a projected texture,
// the car shadow and the skid marks) and CcLensFlare (a light's flare and
// star materials); layouts and exported members as the original
// (docs/port/cc-replacement.md, "Step 4.5.5"; docs/engine/engine-scene.md, "Lights,
// projectors and lens flares"). Definitions in light.cpp and projector.cpp.
#pragma once

#include "ptr32.h"

#include "ccmath.h"
#include "polypaint.h"  // CcColorFlt
#include "srtnode.h"

CC_LAYOUT_BEGIN

class CcBlueprint;
class CcCamera;
class CcLensEffect;
class CcLoadedScene;
class CcMaterial;
class CcObject;
class CcProjectorPoly;
class CcRoom;
class CcTexLayerReference;
class CcWorld;
class GtTexture;

// A light (0x178): a named node in its room's list of lights (room + 0x30).
// The vftable is CcNull's plus slot 19, GetAttenuationAtDist.
class CcLight : public CcNamedSrtNode {
public:
    CcLight();
    CcLight(const CcLight& b);  // the name pointers copied
    virtual ~CcLight();
    CcLight& operator=(CcLight& b);

    void SetRoom(CcRoom* r, bool recurse) override;
    void Hide(bool recurse) override;    // disabled (+0x14d), the children too
    void Unhide(bool recurse) override;
    void CreateLoadedEntity(CcLoadedScene* s, int ref) override;
    CcSrtNode* Duplicate(CcSrtNode* parent, bool recurse, char* suffix) override;
    bool IsLight() override;
    CcBlueprint* GetBlueprint() override;
    // 1 without a finite range or within the inner radius, else the
    // fall-off (outer - d) / (outer - inner), unrounded in ST(0) (assembly).
    virtual float GetAttenuationAtDist(float d);  // 19

    // A light without a blueprint moves into a new one in r (this one is
    // reset); one with a blueprint is cloned.
    CcLight* AddToRoom(CcRoom* r);
    // At the head of r's list (0 for a template), with the "LightMap"
    // material when it has a light map.
    int AttachToRoom(CcRoom* r);
    void SetLightMap(GtTexture* t);
    CcBlueprint* MakeBlueprint(CcWorld* w);  // only outside rooms
    CcLight* Clone(CcRoom* r);
    // Bakes the light into the frozen objects of r (CcPolyPaint), with BSP
    // shadows when shadows and +0x14f are set.
    void PaintRoom(CcRoom* r, bool shadows);

protected:
    friend class CcObject;
    friend class CcRoom;
    friend class CcWorld;
    void ResetMembers();
    void DetachFromRoom();
    void GetCameraRelation(CcCamera* c);  // position and spot direction in camera space
    // c *= 1 - f * colour for the light's share f at p (normal n).
    void LitPoint(CcCoord3d& p, CcCoord3d& n, CcColorFlt& c);
    void PaintObject(CcObject* o, bool shadows);

public:
    Ptr32<void> entity;            // +0x100 CcLoadableEntity: its CcLoadedEntity, or 0
    Ptr32<CcBlueprint> blueprint;  // +0x104
    Ptr32<CcLight> room_next;      // +0x108 the room's list
    Ptr32<CcLight> room_prev;      // +0x10c
    float inv_range;         // +0x110 1 / (outer - inner)
    float inv_cone;          // +0x114 1 / (outer cone - inner cone)
    CcCoord3d cam_dir;       // +0x118 the spot direction in camera space
    int unknown_124;         // +0x124
    int unknown_128;         // +0x128
    Ptr32<GtTexture> light_map;    // +0x12c
    Ptr32<CcMaterial> material;    // +0x130 "LightMap"
    CcColorFlt color;        // +0x134
    float intensity;         // +0x140
    float inner, outer;      // +0x144 radii (outer FLT_MAX: no range)
    unsigned char baked;     // +0x14c
    unsigned char enabled;   // +0x14d
    unsigned char unknown_14e;
    unsigned char shadows;   // +0x14f casts shadows when painting
    Ptr32<class CcLensFlare> flare;  // +0x150
    float star_size, star_intensity, star_dir_size, flare_intensity;  // +0x154
    CcCoord3d dir;           // +0x164 spot direction
    float cone_inner, cone_outer;  // +0x170 (pi: no cone)
};

// An orthographic projector (200 bytes, not a scene node): a box from origin
// along the rotation's rows (u, v, projection direction), half sizes sx, sy,
// depth. Its material "Projector" lives while it is in a room.
class CcProjector {
    friend struct CcNative;  // native/syms.cpp: the export names of protected members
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

    Ptr32<CcProjector> next;       // +0x00 the room's list
    Ptr32<CcProjector> prev;       // +0x04
    Ptr32<CcRoom> room;            // +0x08
    float inv_sy;            // +0x0c GetCameraRelation, PaintProjection
    float inv_sx;            // +0x10
    float inv_depth;         // +0x14
    float radius;            // +0x18 |(sx, sy)|
    CcCoord3d cam_origin;    // +0x1c camera space
    CcCoord3d cam_axis[3];   // +0x28 u, v, projection direction
    Ptr32<CcProjectorPoly> polys;  // +0x4c this frame's
    unsigned char related;   // +0x50 GetCameraRelation done this frame
    unsigned char pad_51[3];
    int blend;               // +0x54 GT_ALPHA
    Ptr32<GtTexture> texture;      // +0x58
    CcColorFlt color;        // +0x5c
    Ptr32<CcMaterial> material;    // +0x68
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

    Ptr32<CcLensFlare> next;      // +0x00
    Ptr32<CcLensFlare> prev;      // +0x04
    Ptr32<CcWorld> world;         // +0x08
    Ptr32<CcMaterial> flare;      // +0x0c
    Ptr32<CcMaterial> star;       // +0x10
    Ptr32<CcLensEffect> effects;  // +0x14 this frame's (step 4.5.7)
};

static_assert(sizeof(CcLight) == 0x178 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(CcLight, entity) == 0x100 + pux::cc::kVptrExtra && __builtin_offsetof(CcLight, baked) == 0x14c + pux::cc::kVptrExtra &&
              __builtin_offsetof(CcLight, cone_outer) == 0x174 + pux::cc::kVptrExtra);
static_assert(sizeof(CcProjector) == 0xc8);
static_assert(__builtin_offsetof(CcProjector, rot) == 0x7c && __builtin_offsetof(CcProjector, intensity) == 0xc4);
static_assert(sizeof(CcLensFlare) == 0x18);

CC_LAYOUT_END
