// Cc.dll's camera classes: CcCamera (a scene node that renders its room
// through the portals), CcLensEffect (a light's flare and star on screen
// for one frame, from a fixed pool), CcSplineData (a cubic curve for the
// temporary sprites), CcCameraData (the camera's render state, camera +
// 0xf8); layouts and exported members as the original
// (docs/port/cc-replacement.md, "Step 4.5.7"; docs/engine/engine-scene.md, "Per-frame
// flow" and "Lens flares"). Definitions in camera.cpp and lens.cpp.
#pragma once

#include "ptr32.h"

#include "ccmath.h"
#include "clip.h"
#include "polypaint.h"
#include "renderlist.h"
#include "srtnode.h"

CC_LAYOUT_BEGIN

class CcCamera;
class CcCameraData;
class CcLight;
class CcRenderList;
class CcRoom;
class CcSplineData;
class CcSpriteTemplate;
class CcWorld;
class GtDevice;

// The camera (0x9e4): a node (axis-angle rotation, PointAt) with its room,
// device, projection, window and clip chain (CcDistClip, then the window's
// CcClippingRect, then the device). The fields from +0xf8 to +0x967 are the
// CcCameraData the sort objects get.
class CcCamera : public CcSrtNode {
public:
    CcCamera();
    CcCamera(const CcCamera& b);  // the clips' pointers too
    ~CcCamera() override;         // deletes both clips
    CcCamera& operator=(const CcCamera& b);
    void Reset();                 // no room
    void SetDevice(GtDevice* d);  // gtformat.cpp
    using CcSrtNode::SetRoom;
    void SetRoom(CcRoom* r);      // only a room of a world
    void SetWorld(CcWorld* w);    // the same code
    void PointAt(CcCoord3d& p, float roll);  // pitch and yaw towards p (axis-angle mode only)
    // The point and where the previous frame's camera saw it, as a line
    // fading from colour (opaque) to transparent.
    void RenderPointMB(CcCoord3d& p, int colour);
    // A line (world space if transform, by this frame's camera; near and far
    // clipped and projected if project), clipped to the window, colours
    // ARGB, through Begin(local material, 2, 2) and the device's slot 19.
    void RenderLine(CcCoord3d& a, CcCoord3d& b, int ca, int cb, bool project, bool transform);
    // p to the screen (p written in camera space first); 0 outside near..far.
    int ScalePoint(CcCoord3d& p, float* rhw);
    // The local position; the room follows the portals crossed by the move.
    bool SetPosAndTracePortals(CcCoord3d& p, float unused);
    void SetClippingDist(float near_z, float far_z);
    void SetFov(float degrees);
    int SetCentre(float x, float y);                        // 1
    int SetWindow(float x0, float y0, float x1, float y1);  // 0 for an empty window
    void SetAmbient(CcColorFlt& c);
    void Render(bool with_world);
    CcCameraData* GetCameraData();  // 0 for a null camera

protected:
    int ClipLineToRect(CcCoord3d& a, CcCoord3d& b);  // screen space; 0 when outside
    // Temporary sprites along p .. p + d, halved while a sprite's size does
    // not cover its sight line's distance to the next.
    void CreateTempSprite(CcRenderList& l, CcRoom* r, CcSpriteTemplate* t, CcCoord3d& p, CcCoord3d d, CcColorFltA& c,
                          CcColorFltA dc, float size, float dsize);
    // The same along a spline from t0 (dt halved each level); n is not read.
    bool CreateTempSprite(CcRenderList& l, CcRoom* r, CcSpriteTemplate* t, CcSplineData& s, CcCoord3d& p, float t0,
                          float dt, CcColorFltA& c, CcColorFltA dc, float size, float dsize, int n);
    void RenderRoom(CcRoom* r, CcScreenClip* clip, int backdrops, int depth);
    void mirror_pue1(const float* n, const CcCoord3d& pt);  // RenderRoom's mirror in PUE1
    void RenderLayerPolys(CcRenderList& l);  // texture layers, then the rooms' projectors
    void DrawBatches(CcRenderList& l, int z, int mode);  // camera.cpp (inlined in the original)
    static void InitRooms(CcRoom* r);

public:
    Ptr32<GtDevice> device;            // +0x0f8 (CcCameraData from here)
    CcLinkSort sorter;           // +0x0fc
    float far_corner;            // +0x8fc distance to a far-plane corner
    float focal;                 // +0x900 pixels
    float inv_near;              // +0x904
    float focal_over_near;       // +0x908
    float far_over_near;         // +0x90c
    float half_inv_diag;         // +0x910 0.5 / window diagonal
    float inv_far;               // +0x914
    float width;                 // +0x918 window width
    unsigned char mirror;        // +0x91c winding parity
    unsigned char in_portal;     // +0x91d
    unsigned char in_mirror;     // +0x91e
    unsigned char with_world;    // +0x91f the world room joins the chain
    Ptr32<CcRenderList> render_list;   // +0x920
    float roll;                  // +0x924
    float z_near, z_far;         // +0x928
    float fov;                   // +0x930 degrees
    float cx, cy;                // +0x934 screen centre
    float wnd[4];                // +0x93c CcClipWnd x0, y0, x1, y1
    int frame;                   // +0x94c batch stamp
    Ptr32<CcClippingRect> rect;        // +0x950 the window's clip
    Ptr32<CcDistClip> chain;           // +0x954 the chain's head
    unsigned unknown_958;
    float ambient[3];            // +0x95c
    int polys_drawn;             // +0x968
    unsigned char centre_set;    // +0x96c
    unsigned char window_set;    // +0x96d
    unsigned char prev_valid;    // +0x96e
    unsigned char pad_96f;
    float prev[14];              // +0x970 the last frame's world SRT
    float cur[14];               // +0x9a8 this frame's
    unsigned char lod;           // +0x9e0 the portals' LOD ranges apply
    unsigned char pad_9e1[3];
};

// A light's flare and star this frame (0x2c), in its CcLensFlare's list.
class CcLensEffect {
public:
    CcLensEffect();               // light 0xc0decafe, no next
    CcLensEffect(CcLight* l);     // at the head of l's flare's list
    ~CcLensEffect();              // the rest of the list back to the pool
    CcLensEffect& operator=(const CcLensEffect& b);
    static void* operator new(decltype(sizeof 0) size);
    static void operator delete(void* p);
    // A stub: 1 when the flare or star is bright enough (no depth read).
    void GetWBufferValue(CcCamera* c);
    void RenderLensFlare(CcCamera* c);  // 15 quads on the line through the screen centre
    void RenderLensStar(CcCamera* c);   // the directional quad, then the round one

    Ptr32<CcLensEffect> next;  // +0x00
    Ptr32<CcLight> light;      // +0x04
    CcCoord3d pos;       // +0x08 camera space
    float sx, sy;        // +0x14 screen
    float rhw;           // +0x1c near / z
    float wbuffer;       // +0x20 the sampled depth (GetWBufferValue)
    float fade;          // +0x24
    unsigned char hidden;  // +0x28 not in the main screen clip
    unsigned char pad[3];
};

// p(t) = p0 + a t + b t^2 + c t^3 (0x30): the Hermite curve from p0 to p1
// with tangents t0 and t1 (a = t0).
class CcSplineData {
public:
    CcSplineData(CcCoord3d& p0, CcCoord3d& p1, CcCoord3d& t0, CcCoord3d& t1);
    CcSplineData& operator=(const CcSplineData& b);
    CcCoord3d GetPos(float t);

    CcCoord3d p0;  // +0x00
    CcCoord3d a;   // +0x0c
    CcCoord3d b;   // +0x18
    CcCoord3d c;   // +0x24
};

// The camera's render state (0x870 at camera + 0xf8; the device first).
class CcCameraData {
public:
    CcCameraData();  // nothing set
    CcCameraData& operator=(const CcCameraData& b);  // all 0x21c dwords

    Ptr32<GtDevice> device;            // +0x000
    unsigned char rest[0x86c];   // read by offset (step 4.5.7.2)
};

static_assert(sizeof(CcCamera) == 0x9e4 + pux::cc::kVptrExtra);
static_assert(__builtin_offsetof(CcCamera, far_corner) == 0x8fc + pux::cc::kVptrExtra && __builtin_offsetof(CcCamera, render_list) == 0x920 + pux::cc::kVptrExtra &&
              __builtin_offsetof(CcCamera, ambient) == 0x95c + pux::cc::kVptrExtra && __builtin_offsetof(CcCamera, prev) == 0x970 + pux::cc::kVptrExtra &&
              __builtin_offsetof(CcCamera, lod) == 0x9e0 + pux::cc::kVptrExtra);
static_assert(sizeof(CcLensEffect) == 0x2c);
static_assert(sizeof(CcSplineData) == 0x30);
static_assert(sizeof(CcCameraData) == 0x870);

CC_LAYOUT_END
