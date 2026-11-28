// Cc.dll's clipping chain: CcPolyProcess and its stages CcDistClip (far and
// near plane, then projection), CcClippingRect (screen rectangle),
// CcRectBuilder (bounding box of what reaches it) and CcPolyCounter, with the
// vertex they pass, CcPolyVertex; layouts and exported members as the original
// (docs/cc-replacement.md, "Step 4.5.1"; docs/engine-scene.md, "Clipping").
// Definitions in clip.cpp. Also the step's leftovers: CcCameraStat,
// CcCallback, PhPhysEntity::operator=.
//
// A stage gets a triangle and a stage number: each stage number is one plane,
// a triangle crossing it is split there into one or two, and each part goes
// on with the next number; past the last plane the triangle goes to next
// (stage 0). The device (GtDevice) is the last process of the chain.
#pragma once

#include "ccmath.h"

class CcCamera;
class CcClippingShape;
class CcObjVertex;

// The camera fields the chain reads (CcCamera is step 4.5.7; offsets in
// docs/engine-scene.md, "Class layouts").
namespace pux::cc::cam {
enum : unsigned {
    kFocal = 0x900,         // focal length, pixels
    kFocalOverNear = 0x908, // what Project scales camera x and y with (after rhw = near / z)
    kNear = 0x928,
    kFar = 0x92c,
    kCentreX = 0x934,
    kCentreY = 0x938,
};
inline float& f(CcCamera* c, unsigned off) { return *reinterpret_cast<float*>(reinterpret_cast<char*>(c) + off); }
}  // namespace pux::cc::cam

// The device vertex (0x48). GtVertex is step 4.6: its two functions here are
// still CcOrig.dll's.
class GtVertex {
public:
    GtVertex();  // clears the five flags
    // Interpolates from a to b at t into this: colour (always copied from a,
    // blended when a.gouraud / a.alpha), uv (a.has_uv), the rhw-scaled set
    // (both projected); the flags come from a (projected: both).
    void ClipFrom(GtVertex& a, GtVertex& b, float t);

    unsigned char gouraud;    // +0x00 interpolate rgb when clipping
    unsigned char alpha;      // +0x01 interpolate alpha
    unsigned char has_uv;     // +0x02
    unsigned char rhw_valid;  // +0x03
    unsigned char projected;  // +0x04 the rhw-scaled set is valid
    unsigned char pad[3];
    float sx, sy;             // +0x08 screen position
    float z;                  // +0x10 camera z
    float r, g, b, a;         // +0x14
    float rw, gw, bw, aw;     // +0x24 colour x rhw
    float u, v;               // +0x34
    float uw, vw;             // +0x3c uv x rhw
    float rhw;                // +0x44
};

// A triangle corner on its way to the device (0x54): camera-space position
// and the device vertex.
class CcPolyVertex {
public:
    CcPolyVertex();  // GtVertex(), then rhw_valid and projected cleared again
    CcPolyVertex& operator=(const CcPolyVertex& b);  // all 0x54 bytes
    void operator=(CcObjVertex* v);  // position, rhw and rhw_valid from a CcObjVertex
    // rhw = near / z (1 if z <= near) unless rhw_valid, the rhw-scaled colour
    // and uv, the screen position; sets rhw_valid and projected.
    void Project(CcCamera* c);

    float x, y, z;  // +0x00 camera space
    GtVertex gt;    // +0x0c
};

// The same with one more dword (0x58); only its constructor and copy exist.
class CcPolyVertexClipD : public CcPolyVertex {
public:
    CcPolyVertexClipD();
    CcPolyVertexClipD& operator=(const CcPolyVertexClipD& b);

    unsigned extra;  // +0x54
};

// A stage of the chain (0xc): next gets what passes, discard (if set) may
// reject a triangle first.
class CcPolyProcess {
public:
    CcPolyProcess();
    CcPolyProcess(const CcPolyProcess& b);
    CcPolyProcess& operator=(const CcPolyProcess& b);
    virtual void ProcessPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c, int stage) = 0;  // slot 0
    virtual bool DiscardPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c);               // slot 1: false

    CcPolyProcess* next;     // +0x04
    CcPolyProcess* discard;  // +0x08
};

// Far plane (stage 0, only with a next), near plane (1), then projection of
// the corners not yet projected (2) and on to next (0x10).
class CcDistClip : public CcPolyProcess {
public:
    CcDistClip(CcCamera* c);
    CcDistClip(const CcDistClip& b);
    CcDistClip& operator=(const CcDistClip& b);
    void ProcessPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c, int stage) override;
    bool DiscardPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) override;  // all beyond far or all before near

    CcCamera* camera;  // +0x0c

protected:
    // The point of out -> in on the stage's plane into dst (position and the
    // device vertex; screen values are left to Project).
    void ClipLine(CcPolyVertex& out, CcPolyVertex& in, CcPolyVertex& dst, int stage);
    template <class C>
    friend void clip_split(C*, CcPolyVertex&, CcPolyVertex&, CcPolyVertex&, int, bool, bool, bool);
};

class CcClipWnd {
public:
    CcClipWnd& operator=(const CcClipWnd& b);

    float x0, y0, x1, y1;
};

// A clip region for objects and polygons (0xc): what CcClippingRect and
// CcClippingShape share.
class CcScreenClip : public CcPolyProcess {
public:
    CcScreenClip();
    CcScreenClip(const CcScreenClip& b);
    CcScreenClip& operator=(const CcScreenClip& b);
    virtual bool IsObjectVisible(CcCoord3d& centre, float radius) = 0;  // slot 2, camera space
    virtual bool IsPointVisible(CcCoord3d& p) = 0;                      // slot 3
    virtual void CopyPlaneClippingTo(CcClippingShape* s) = 0;           // slot 4
};

// A screen rectangle (0x34): x0 (stage 0), x1 (1), y0 (2), y1 (3), then next;
// and the four camera-space side planes through the eye for objects.
class CcClippingRect : public CcScreenClip {
public:
    CcClippingRect(CcCamera* c);
    CcClippingRect(const CcClippingRect& b);
    CcClippingRect& operator=(const CcClippingRect& b);
    void ProcessPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c, int stage) override;
    bool DiscardPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) override;  // all beyond one side
    bool IsObjectVisible(CcCoord3d& centre, float radius) override;
    bool IsPointVisible(CcCoord3d& p) override;
    void CopyPlaneClippingTo(CcClippingShape* s) override;  // sets its plane clipping flag (+0x40)
    void SetRect(CcClipWnd* w);  // keeps w; the planes need a camera

    CcCamera* camera;  // +0x0c
    CcClipWnd* wnd;    // +0x10
    float left_x, left_z;      // +0x14 unit normals in (x, z) and (y, z)
    float top_y, top_z;        // +0x1c
    float right_x, right_z;    // +0x24
    float bottom_y, bottom_z;  // +0x2c

protected:
    void ClipLine(CcPolyVertex& out, CcPolyVertex& in, CcPolyVertex& dst, int stage);
    template <class C>
    friend void clip_split(C*, CcPolyVertex&, CcPolyVertex&, CcPolyVertex&, int, bool, bool, bool);
};

// Counts what reaches it and passes it on (stage 0) if it has a next (0x10).
class CcPolyCounter : public CcPolyProcess {
public:
    CcPolyCounter();
    CcPolyCounter(const CcPolyCounter& b);
    CcPolyCounter& operator=(const CcPolyCounter& b);
    void ProcessPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c, int stage) override;

    int count;  // +0x0c
};

// Grows a screen box over the corners it gets (0x14); Finnish makes its
// CcClippingRect from the box. Both are operator new'd by the constructor.
class CcRectBuilder : public CcPolyProcess {
public:
    CcRectBuilder(CcCamera* c);
    CcRectBuilder(const CcRectBuilder& b);
    CcRectBuilder& operator=(const CcRectBuilder& b);
    ~CcRectBuilder();
    void ProcessPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c, int stage) override;
    void Finnish();

    CcClipWnd* box;        // +0x0c starts inverted (x0, y0 = FLT_MAX; x1, y1 = -FLT_MAX)
    CcClippingRect* clip;  // +0x10
};

// Only the copy is exported; the layout is not known beyond one dword.
class CcCameraStat {
public:
    CcCameraStat& operator=(const CcCameraStat& b);

    unsigned value;
};

// Only the copy is exported (one byte).
class PhPhysEntity {
public:
    PhPhysEntity& operator=(const PhPhysEntity& b);

    unsigned char value;
};

// A progress sink (LoadScene, CreateStaticBsp): Callbackf formats the message
// and hands it to the derived class.
class CcCallback {
public:
    CcCallback();
    CcCallback(const CcCallback& b);
    CcCallback& operator=(const CcCallback& b);
    virtual void Callback(float progress, char* text) = 0;  // slot 0 (not exported)
    void __cdecl Callbackf(float progress, char* fmt, ...);
};

static_assert(sizeof(GtVertex) == 0x48);
static_assert(sizeof(CcPolyVertex) == 0x54);
static_assert(sizeof(CcPolyVertexClipD) == 0x58);
static_assert(sizeof(CcPolyProcess) == 0xc);
static_assert(sizeof(CcDistClip) == 0x10);
static_assert(sizeof(CcScreenClip) == 0xc);
static_assert(sizeof(CcClippingRect) == 0x34);
static_assert(sizeof(CcPolyCounter) == 0x10);
static_assert(sizeof(CcRectBuilder) == 0x14);
static_assert(sizeof(CcCallback) == 4);
