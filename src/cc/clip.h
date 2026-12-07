// Cc.dll's clipping chain: CcPolyProcess and its stages CcDistClip (far and
// near plane, then projection), CcClippingRect (screen rectangle),
// CcRectBuilder (bounding box of what reaches it) and CcPolyCounter, with the
// vertex they pass, CcPolyVertex; layouts and exported members as the original
// (docs/port/cc-replacement.md, "Step 4.5.1"; docs/engine/engine-scene.md, "Clipping").
// Definitions in clip.cpp. Also the step's leftovers: CcCameraStat,
// CcCallback, PhPhysEntity::operator=.
//
// A stage gets a triangle and a stage number: each stage number is one plane,
// a triangle crossing it is split there into one or two, and each part goes
// on with the next number; past the last plane the triangle goes to next
// (stage 0). The device (GtDevice) is the last process of the chain.
#pragma once

#include "ptr32.h"

#include "ccmath.h"

CC_LAYOUT_BEGIN

class CcCamera;
class CcClippingShape;
class CcObjVertex;

// The camera fields the chain reads (CcCamera is step 4.5.7; offsets in
// docs/engine/engine-scene.md, "Class layouts").
namespace pux::cc::cam {
enum : unsigned {
    kFocal = 0x900,         // focal length, pixels
    kFocalOverNear = 0x908, // what Project scales camera x and y with (after rhw = near / z)
    kNear = 0x928,
    kFar = 0x92c,
    kCentreX = 0x934,
    kCentreY = 0x938,
};
// (CcCamera is polymorphic: natively its fields sit kVptrExtra later, after
// the wider vtable pointer; the class is incomplete here, so not field<>.)
inline float& f(CcCamera* c, unsigned off) { return *reinterpret_cast<float*>(reinterpret_cast<char*>(c) + off + kVptrExtra); }
}  // namespace pux::cc::cam

// The device vertex (0x48); definitions in gtformat.cpp (step 4.6.1).
class GtVertex {
public:
    GtVertex();  // clears the five flags
    GtVertex& operator=(const GtVertex& b);  // all 0x48 bytes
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

    Ptr32<CcPolyProcess> next;     // +0x04
    Ptr32<CcPolyProcess> discard;  // +0x08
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

    Ptr32<CcCamera> camera;  // +0x0c

protected:
    // The point of out -> in on the stage's plane into dst (position and the
    // device vertex; screen values are left to Project).
    void ClipLine(CcPolyVertex& out, CcPolyVertex& in, CcPolyVertex& dst, int stage);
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

    Ptr32<CcCamera> camera;  // +0x0c
    Ptr32<CcClipWnd> wnd;    // +0x10
    float left_x, left_z;      // +0x14 unit normals in (x, z) and (y, z)
    float top_y, top_z;        // +0x1c
    float right_x, right_z;    // +0x24
    float bottom_y, bottom_z;  // +0x2c

protected:
    void ClipLine(CcPolyVertex& out, CcPolyVertex& in, CcPolyVertex& dst, int stage);
};

// Clipping shapes (shape.cpp): a convex screen polygon built from triangles
// (AddTri welds corners within 1e-5 and counts how many triangles use each
// edge; Finish walks the outline, the edges used once, into points with
// their 2D edge lines and camera-space planes), clipped against edge by edge
// and, unless no_plane, against a plane in (sx, sy, rhw). Every class here
// comes from a fixed pool with no bounds check (shape.cpp). Nothing in the
// game builds one (docs/engine/engine-scene.md, "Clipping").
class CcCSVertex {  // a welded corner (0x10)
public:
    CcCSVertex();                    // next = 0
    CcCSVertex(CcClippingShape* s);  // pushed on the shape's list, which counts it
    ~CcCSVertex();                   // deletes the rest of the list
    CcCSVertex& operator=(const CcCSVertex& b);
    static void* operator new(decltype(sizeof 0) size);
    static void operator delete(void* p);

    Ptr32<CcCSVertex> next;  // +0x00
    float x, y, z;     // +0x04 sx, sy, rhw
};
class CcCSEdge {  // an edge and how many triangles use it (0x10)
public:
    CcCSEdge();                    // next = 0
    CcCSEdge(CcClippingShape* s);  // pushed on the shape's list, cleared
    ~CcCSEdge();
    CcCSEdge& operator=(const CcCSEdge& b);
    static void* operator new(decltype(sizeof 0) size);
    static void operator delete(void* p);

    Ptr32<CcCSEdge> next;  // +0x00
    Ptr32<CcCSVertex> a;   // +0x04
    Ptr32<CcCSVertex> b;   // +0x08
    int count;       // +0x0c
};
class CcCSPoint {  // an outline point and the edge to the next one (0x28)
public:
    CcCSPoint();                    // next = 0
    CcCSPoint(CcClippingShape* s);  // pushed on the shape's list
    ~CcCSPoint();
    CcCSPoint& operator=(const CcCSPoint& b);
    static void* operator new(decltype(sizeof 0) size);
    static void operator delete(void* p);

    Ptr32<CcCSPoint> next;   // +0x00
    float x, y, z;     // +0x04 sx, sy, rhw
    float a, b, c;     // +0x10 edge line: a sx + b sy - c > 0 is outside
    float nx, ny, nz;  // +0x1c camera-space plane through the eye
};

class CcClippingShape : public CcScreenClip {  // 0x44
public:
    CcClippingShape(CcCamera* c);
    CcClippingShape();  // leaves the camera, the count and the flag
    CcClippingShape(const CcClippingShape& b);
    ~CcClippingShape();  // frees the points, corners and edges
    CcClippingShape& operator=(const CcClippingShape& b);
    static void* operator new(decltype(sizeof 0) size);
    static void operator delete(void* p);
    // stage 0 = the plane (or the first edge when no_plane), else the point
    // whose edge comes next; past the last edge on to next (stage 0)
    void ProcessPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c, int stage) override;
    bool IsObjectVisible(CcCoord3d& centre, float radius) override;
    bool IsPointVisible(CcCoord3d& p) override;
    void CopyPlaneClippingTo(CcClippingShape* s) override;  // its flag and both planes
    void AddTri(CcCoord3d& a, CcCoord3d& b, CcCoord3d& c);   // screen points (sx, sy, rhw)
    void Finish(CcCoord3d& normal, CcCoord3d& point);       // camera-space plane

protected:
    CcCSVertex* GetVertex(CcCoord3d& p);  // the nearest within 1e-5, or a new one
    CcCSEdge* GetEdge(CcCSVertex* a, CcCSVertex* b);  // either way round, or a new one
    CcCSVertex* GetFirstVertex();         // b of the first outline edge
    CcCSVertex* GetNextVertex(CcCSVertex* v);  // a of the outline edge ending at v
    void ClipLine(CcPolyVertex& out, CcPolyVertex& in, CcPolyVertex& dst, float t);
    friend class CcShapeBuilder;

public:
    Ptr32<CcCamera> camera;      // +0x0c
    Ptr32<CcCSVertex> verts;     // +0x10
    Ptr32<CcCSEdge> edges;       // +0x14
    Ptr32<CcCSPoint> points;     // +0x18
    float pa, pb, pc, pd;  // +0x1c plane in (sx, sy, rhw): pa sx + pb sy + pc rhw - pd > 0 is outside
    float na, nb, nc, nd;  // +0x2c camera-space plane: n . p - nd < 0 is outside
    int nverts;            // +0x3c corners made (never decremented)
    unsigned char no_plane;  // +0x40 skip the plane (CcClippingRect::CopyPlaneClippingTo sets it)
};

// Builds a CcClippingShape from the triangles it gets (0x10).
class CcShapeBuilder : public CcPolyProcess {
public:
    CcShapeBuilder(CcCamera* c);  // a new shape from the pool
    CcShapeBuilder(const CcShapeBuilder& b);
    CcShapeBuilder& operator=(const CcShapeBuilder& b);
    ~CcShapeBuilder();  // deletes the shape
    void ProcessPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c, int stage) override;

    Ptr32<CcClippingShape> shape;  // +0x0c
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

    Ptr32<CcClipWnd> box;        // +0x0c starts inverted (x0, y0 = FLT_MAX; x1, y1 = -FLT_MAX)
    Ptr32<CcClippingRect> clip;  // +0x10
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
static_assert(sizeof(CcPolyProcess) == 0xc + pux::cc::kVptrExtra);
static_assert(sizeof(CcDistClip) == 0x10 + pux::cc::kVptrExtra);
static_assert(sizeof(CcScreenClip) == 0xc + pux::cc::kVptrExtra);
static_assert(sizeof(CcClippingRect) == 0x34 + pux::cc::kVptrExtra);
static_assert(sizeof(CcPolyCounter) == 0x10 + pux::cc::kVptrExtra);
static_assert(sizeof(CcRectBuilder) == 0x14 + pux::cc::kVptrExtra);
static_assert(sizeof(CcCallback) == 4 + pux::cc::kVptrExtra);
static_assert(sizeof(CcCSVertex) == 0x10);
static_assert(sizeof(CcCSEdge) == 0x10);
static_assert(sizeof(CcCSPoint) == 0x28);
static_assert(sizeof(CcClippingShape) == 0x44 + pux::cc::kVptrExtra);
static_assert(sizeof(CcShapeBuilder) == 0x10 + pux::cc::kVptrExtra);

CC_LAYOUT_END
