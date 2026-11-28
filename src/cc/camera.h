// Cc.dll's camera classes: CcLensEffect (a light's flare and star on screen
// for one frame, from a fixed pool), CcSplineData (a cubic curve for the
// temporary sprites), CcCameraData (the camera's render state, camera +
// 0xf8); layouts and exported members as the original
// (docs/cc-replacement.md, "Step 4.5.7"; docs/engine-scene.md, "Lens
// flares"). Definitions in lens.cpp. CcCamera is step 4.5.7.2.
#pragma once

#include "ccmath.h"

class CcCamera;
class CcLight;
class GtDevice;

// A light's flare and star this frame (0x2c), in its CcLensFlare's list.
class CcLensEffect {
public:
    CcLensEffect();               // light 0xc0decafe, no next
    CcLensEffect(CcLight* l);     // at the head of l's flare's list
    ~CcLensEffect();              // the rest of the list back to the pool
    CcLensEffect& operator=(const CcLensEffect& b);
    static void* operator new(unsigned size);
    static void operator delete(void* p);
    // A stub: 1 when the flare or star is bright enough (no depth read).
    void GetWBufferValue(CcCamera* c);
    void RenderLensFlare(CcCamera* c);  // 15 quads on the line through the screen centre
    void RenderLensStar(CcCamera* c);   // the directional quad, then the round one

    CcLensEffect* next;  // +0x00
    CcLight* light;      // +0x04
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

    GtDevice* device;            // +0x000
    unsigned char rest[0x86c];   // read by offset (step 4.5.7.2)
};

static_assert(sizeof(CcLensEffect) == 0x2c);
static_assert(sizeof(CcSplineData) == 0x30);
static_assert(sizeof(CcCameraData) == 0x870);
