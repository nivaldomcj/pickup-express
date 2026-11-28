// Cc.dll's clipping chain (clip.h), following the original's code
// (addresses below; docs/cc-replacement.md, "Step 4.5.1").
#include "clip.h"

#include "ccmath_impl.h"
#include "probe.h"
#include "runtime.h"

extern "C" int __cdecl vsprintf(char* buf, const char* fmt, __builtin_va_list ap);

inline void* operator new(size_t, void* p) noexcept { return p; }

namespace {
using X = long double;
using pux::cc::F;
using Fpu = pux::cc::Fpu<X>;
namespace cam = pux::cc::cam;
// A float copy as the original does it (mov, not fld/fstp, which would quiet
// a signalling NaN).
inline void put(float& d, const float& s) { __builtin_memcpy(&d, &s, 4); }
}  // namespace

// ---- the vertex ------------------------------------------------------------------

// 0x1000d440 (also CcPolyVertexClipD's)
CcPolyVertex::CcPolyVertex() {
    gt.rhw_valid = 0;
    gt.projected = 0;
}
// 0x1000fe90
CcPolyVertex& CcPolyVertex::operator=(const CcPolyVertex& b) {
    __builtin_memcpy(static_cast<void*>(this), &b, sizeof(CcPolyVertex));
    return *this;
}
// 0x1000d7b0: position, rhw (+0xc) and its flag (+0x14) of a CcObjVertex.
void CcPolyVertex::operator=(CcObjVertex* v) {
    const char* const o = reinterpret_cast<const char*>(v);
    put(x, *reinterpret_cast<const float*>(o));
    put(y, *reinterpret_cast<const float*>(o + 4));
    put(z, *reinterpret_cast<const float*>(o + 8));
    put(gt.rhw, *reinterpret_cast<const float*>(o + 0xc));
    gt.rhw_valid = static_cast<unsigned char>(o[0x14]);
}
// 0x1000d700
void CcPolyVertex::Project(CcCamera* c) {
    CC_PROBE(CcPolyVertexProject);
    if (!gt.rhw_valid) {
        // fcomp, test ah 0x41, jp: divides when z > near or unordered
        if (!(z <= cam::f(c, cam::kNear))) gt.rhw = F(X(cam::f(c, cam::kNear)) / z);
        else put(gt.rhw, 1.0f);
    }
    if (gt.has_uv) {
        gt.uw = F(X(gt.u) * gt.rhw);
        gt.vw = F(X(gt.v) * gt.rhw);
    }
    gt.rw = F(X(gt.r) * gt.rhw);
    gt.gw = F(X(gt.g) * gt.rhw);
    gt.bw = F(X(gt.b) * gt.rhw);
    gt.aw = F(X(gt.a) * gt.rhw);
    gt.sx = F(X(gt.rhw) * x * cam::f(c, cam::kFocalOverNear) + cam::f(c, cam::kCentreX));
    put(gt.z, z);
    gt.rhw_valid = 1;
    gt.projected = 1;
    gt.sy = F(X(cam::f(c, cam::kCentreY)) - X(y) * gt.rhw * cam::f(c, cam::kFocalOverNear));
}

CcPolyVertexClipD::CcPolyVertexClipD() {}
// 0x1000ff30
CcPolyVertexClipD& CcPolyVertexClipD::operator=(const CcPolyVertexClipD& b) {
    __builtin_memcpy(static_cast<void*>(this), &b, sizeof(CcPolyVertexClipD));
    return *this;
}

// ---- the stages ------------------------------------------------------------------

// 0x100464e0
CcPolyProcess::CcPolyProcess() : next(nullptr), discard(nullptr) {}
// 0x100047b0
CcPolyProcess::CcPolyProcess(const CcPolyProcess& b) : next(b.next), discard(b.discard) {}
// 0x100047d0 (also CcScreenClip's)
CcPolyProcess& CcPolyProcess::operator=(const CcPolyProcess& b) {
    next = b.next;
    discard = b.discard;
    return *this;
}
// 0x10046500
bool CcPolyProcess::DiscardPoly(CcPolyVertex&, CcPolyVertex&, CcPolyVertex&) { return false; }

// What both clippers do once they know which corners are outside the stage's
// plane (a, b, c): all inside goes to the next stage, all outside is dropped,
// otherwise the crossing edges are cut (out corner first) into three stack
// vertices and the inside part goes on as one or two triangles, in the
// original's order and winding.
template <class C>
void clip_split(C* s, CcPolyVertex& v1, CcPolyVertex& v2, CcPolyVertex& v3, int stage, bool a, bool b, bool c) {
    if (!a) {
        if (!b && !c) {
            s->ProcessPoly(v1, v2, v3, stage + 1);
            return;
        }
    } else if (b && c) {
        return;
    }
    CcPolyVertex p1, p2, p3;  // cuts of v1-v2, v2-v3, v3-v1
    if (a != b) {
        if (a) s->ClipLine(v1, v2, p1, stage);
        else s->ClipLine(v2, v1, p1, stage);
    }
    if (b != c) {
        if (b) s->ClipLine(v2, v3, p2, stage);
        else s->ClipLine(v3, v2, p2, stage);
    }
    if (c != a) {
        if (c) s->ClipLine(v3, v1, p3, stage);
        else s->ClipLine(v1, v3, p3, stage);
    }
    const int n = stage + 1;
    if (!a) {
        if (!b) {  // v3 out
            s->ProcessPoly(v2, p2, p3, n);
            s->ProcessPoly(v1, v2, p3, n);
        } else if (!c) {  // v2 out
            s->ProcessPoly(v1, p1, p2, n);
            s->ProcessPoly(v3, v1, p2, n);
        } else {  // v2, v3 out
            s->ProcessPoly(v1, p1, p3, n);
        }
    } else if (b) {  // v1, v2 out
        s->ProcessPoly(v3, p3, p2, n);
    } else if (c) {  // v1, v3 out
        s->ProcessPoly(p1, v2, p2, n);
    } else {  // v1 out
        s->ProcessPoly(p1, v2, v3, n);
        s->ProcessPoly(p1, v3, p3, n);
    }
}

// 0x10046510
CcDistClip::CcDistClip(CcCamera* c) : camera(c) {}
// 0x100047f0
CcDistClip::CcDistClip(const CcDistClip& b) : CcPolyProcess(b), camera(b.camera) {}
// 0x10004820 (also CcPolyCounter's)
CcDistClip& CcDistClip::operator=(const CcDistClip& b) {
    next = b.next;
    discard = b.discard;
    camera = b.camera;
    return *this;
}
// 0x10046530
bool CcDistClip::DiscardPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) {
    const float far = cam::f(camera, cam::kFar), near = cam::f(camera, cam::kNear);
    if (a.z > far && b.z > far && c.z > far) return true;
    if (a.z < near && b.z < near && c.z < near) return true;
    return false;
}
// 0x100465c0
void CcDistClip::ProcessPoly(CcPolyVertex& v1, CcPolyVertex& v2, CcPolyVertex& v3, int stage) {
    CC_PROBE(CcDistClipProcessPoly);
    if (discard && discard->DiscardPoly(v1, v2, v3)) return;
    bool a, b, c;
    if (stage == 0) {
        if (!next) return;
        const float far = cam::f(camera, cam::kFar);
        a = v1.z > far, b = v2.z > far, c = v3.z > far;
    } else if (stage == 1) {
        const float near = cam::f(camera, cam::kNear);
        a = v1.z < near, b = v2.z < near, c = v3.z < near;
    } else if (stage == 2) {
        if (!v1.gt.projected) v1.Project(camera);
        if (!v2.gt.projected) v2.Project(camera);
        if (!v3.gt.projected) v3.Project(camera);
        next->ProcessPoly(v1, v2, v3, 0);
        // The original then falls into the corner tests with flags it never
        // set (stack garbage): at most two more calls of stage 3, which only
        // ask discard again and return. Nothing comes of them.
        return;
    } else {
        return;
    }
    clip_split(this, v1, v2, v3, stage, a, b, c);
}
// 0x10046990
void CcDistClip::ClipLine(CcPolyVertex& p1, CcPolyVertex& p2, CcPolyVertex& dst, int stage) {
    const float* plane;
    if (stage == 0) plane = &cam::f(camera, cam::kFar);
    else if (stage == 1) plane = &cam::f(camera, cam::kNear);
    else return;
    const X num = X(p1.z) - *plane;
    put(dst.z, *plane);
    const float t = F(num / (X(p1.z) - p2.z));
    dst.x = F((X(p2.x) - p1.x) * t + p1.x);
    dst.y = F((X(p2.y) - p1.y) * t + p1.y);
    dst.gt.ClipFrom(p1.gt, p2.gt, t);
}

// 0x100053f0
CcClipWnd& CcClipWnd::operator=(const CcClipWnd& b) {
    put(x0, b.x0), put(y0, b.y0), put(x1, b.x1), put(y1, b.y1);
    return *this;
}

// 0x10004840
CcScreenClip::CcScreenClip() {}
// 0x10004860
CcScreenClip::CcScreenClip(const CcScreenClip& b) : CcPolyProcess(b) {}
CcScreenClip& CcScreenClip::operator=(const CcScreenClip& b) {
    next = b.next;
    discard = b.discard;
    return *this;
}

// 0x10046a20
CcClippingRect::CcClippingRect(CcCamera* c) : camera(c) {}
// 0x10004880: the planes and the rest copied too
CcClippingRect::CcClippingRect(const CcClippingRect& b) : CcScreenClip(b) {
    __builtin_memcpy(&camera, &b.camera, sizeof(CcClippingRect) - 0xc);
}
// 0x100048e0
CcClippingRect& CcClippingRect::operator=(const CcClippingRect& b) {
    next = b.next;
    discard = b.discard;
    __builtin_memcpy(&camera, &b.camera, sizeof(CcClippingRect) - 0xc);
    return *this;
}
namespace {
// n = (a, d) / |(a, d)|; d kept unrounded (fst) for the length, as the original.
void unit(float& na, float& nd, X d) {
    nd = F(d);
    const X a = na;
    const X r = X(1.0) / Fpu::sqrt(a * a + d * d);
    na = F(r * na);
    nd = F(r * nd);
}
}  // namespace
// 0x10046a40
void CcClippingRect::SetRect(CcClipWnd* w) {
    CC_PROBE(CcClippingRectSetRect);
    wnd = w;
    CcCamera* const c = camera;
    if (!c) return;
    left_x = F(Fpu::neg(cam::f(c, cam::kFocal)));
    unit(left_x, left_z, X(w->x0) - cam::f(c, cam::kCentreX));
    put(top_y, cam::f(c, cam::kFocal));
    unit(top_y, top_z, X(w->y0) - cam::f(c, cam::kCentreY));
    put(right_x, cam::f(c, cam::kFocal));
    unit(right_x, right_z, Fpu::neg(X(w->x1) - cam::f(c, cam::kCentreX)));
    bottom_y = F(Fpu::neg(cam::f(c, cam::kFocal)));
    unit(bottom_y, bottom_z, Fpu::neg(X(w->y1) - cam::f(c, cam::kCentreY)));
}
// 0x10046b50
bool CcClippingRect::IsObjectVisible(CcCoord3d& p, float radius) {
    if (X(left_x) * p.x + X(left_z) * p.z > radius) return false;
    if (X(right_x) * p.x + X(right_z) * p.z > radius) return false;
    if (X(top_y) * p.y + X(top_z) * p.z > radius) return false;
    if (X(bottom_y) * p.y + X(bottom_z) * p.z > radius) return false;
    return true;
}
// 0x10046be0
bool CcClippingRect::IsPointVisible(CcCoord3d& p) {
    if (X(left_x) * p.x + X(left_z) * p.z > 0.0f) return false;
    if (X(right_x) * p.x + X(right_z) * p.z > 0.0f) return false;
    if (X(top_z) * p.z + X(top_y) * p.y > 0.0f) return false;
    if (X(bottom_z) * p.z + X(bottom_y) * p.y > 0.0f) return false;
    return true;
}
// 0x10046c70
void CcClippingRect::CopyPlaneClippingTo(CcClippingShape* s) { reinterpret_cast<unsigned char*>(s)[0x40] = 1; }
// 0x10046c80
bool CcClippingRect::DiscardPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c) {
    const CcClipWnd& w = *wnd;
    if (a.gt.sx < w.x0 && b.gt.sx < w.x0 && c.gt.sx < w.x0) return true;
    if (a.gt.sx > w.x1 && b.gt.sx > w.x1 && c.gt.sx > w.x1) return true;
    if (a.gt.sy < w.y0 && b.gt.sy < w.y0 && c.gt.sy < w.y0) return true;
    if (a.gt.sy > w.y1 && b.gt.sy > w.y1 && c.gt.sy > w.y1) return true;
    return false;
}
// 0x10046d60
void CcClippingRect::ProcessPoly(CcPolyVertex& v1, CcPolyVertex& v2, CcPolyVertex& v3, int stage) {
    CC_PROBE(CcClippingRectProcessPoly);
    if (discard && discard->DiscardPoly(v1, v2, v3)) return;
    const CcClipWnd& w = *wnd;
    bool a, b, c;
    switch (stage) {
    case 0: a = v1.gt.sx < w.x0, b = v2.gt.sx < w.x0, c = v3.gt.sx < w.x0; break;
    case 1: a = v1.gt.sx > w.x1, b = v2.gt.sx > w.x1, c = v3.gt.sx > w.x1; break;
    case 2: a = v1.gt.sy < w.y0, b = v2.gt.sy < w.y0, c = v3.gt.sy < w.y0; break;
    case 3: a = v1.gt.sy > w.y1, b = v2.gt.sy > w.y1, c = v3.gt.sy > w.y1; break;
    default: next->ProcessPoly(v1, v2, v3, 0); return;
    }
    clip_split(this, v1, v2, v3, stage, a, b, c);
}
// 0x10047160
void CcClippingRect::ClipLine(CcPolyVertex& p1, CcPolyVertex& p2, CcPolyVertex& dst, int stage) {
    float t;
    switch (stage) {
    case 0:
    case 1: {
        const float& edge = stage == 0 ? wnd->x0 : wnd->x1;
        t = F((X(p1.gt.sx) - edge) / (X(p1.gt.sx) - p2.gt.sx));
        put(dst.gt.sx, edge);
        dst.gt.sy = F((X(p2.gt.sy) - p1.gt.sy) * t + p1.gt.sy);
        break;
    }
    case 2:
    case 3: {
        const float& edge = stage == 2 ? wnd->y0 : wnd->y1;
        const X num = X(p1.gt.sy) - edge;
        put(dst.gt.sy, edge);
        t = F(num / (X(p1.gt.sy) - p2.gt.sy));
        dst.gt.sx = F((X(p2.gt.sx) - p1.gt.sx) * t + p1.gt.sx);
        break;
    }
    default:
        return;
    }
    dst.gt.z = F((X(p2.gt.z) - p1.gt.z) * t + p1.gt.z);
    dst.gt.rhw = F((X(p2.gt.rhw) - p1.gt.rhw) * t + p1.gt.rhw);
    dst.gt.ClipFrom(p1.gt, p2.gt, t);
}

// 0x10049440
CcPolyCounter::CcPolyCounter() : count(0) {}
// 0x100053a0
CcPolyCounter::CcPolyCounter(const CcPolyCounter& b) : CcPolyProcess(b), count(b.count) {}
CcPolyCounter& CcPolyCounter::operator=(const CcPolyCounter& b) {
    next = b.next;
    discard = b.discard;
    count = b.count;
    return *this;
}
// 0x10049460
void CcPolyCounter::ProcessPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c, int) {
    ++count;
    if (next) next->ProcessPoly(a, b, c, 0);
}

// 0x10049270
CcRectBuilder::CcRectBuilder(CcCamera* c) {
    box = static_cast<CcClipWnd*>(::operator new(sizeof(CcClipWnd)));
    box->x0 = __builtin_bit_cast(float, 0x7f7fffffu);
    box->x1 = __builtin_bit_cast(float, 0xff7fffffu);
    box->y0 = __builtin_bit_cast(float, 0x7f7fffffu);
    box->y1 = __builtin_bit_cast(float, 0xff7fffffu);
    void* const m = ::operator new(sizeof(CcClippingRect));
    clip = m ? new (m) CcClippingRect(c) : nullptr;
}
// 0x10005340
CcRectBuilder::CcRectBuilder(const CcRectBuilder& b) : CcPolyProcess(b), box(b.box), clip(b.clip) {}
// 0x10005370
CcRectBuilder& CcRectBuilder::operator=(const CcRectBuilder& b) {
    next = b.next;
    discard = b.discard;
    box = b.box;
    clip = b.clip;
    return *this;
}
// 0x100492f0: the rect is freed without a destructor call (it has none)
CcRectBuilder::~CcRectBuilder() {
    ::operator delete(clip);
    ::operator delete(box);
}
// 0x10049310
void CcRectBuilder::ProcessPoly(CcPolyVertex& a, CcPolyVertex& b, CcPolyVertex& c, int) {
    CcPolyVertex* const v[3] = {&a, &b, &c};
    for (CcPolyVertex* p : v) {
        if (p->gt.sx > box->x1) put(box->x1, p->gt.sx);
        if (p->gt.sx < box->x0) put(box->x0, p->gt.sx);
        if (p->gt.sy > box->y1) put(box->y1, p->gt.sy);
        if (p->gt.sy < box->y0) put(box->y0, p->gt.sy);
    }
}
// 0x10049430
void CcRectBuilder::Finnish() { clip->SetRect(box); }

// ---- leftovers -------------------------------------------------------------------

// 0x10020750
CcCameraStat& CcCameraStat::operator=(const CcCameraStat& b) {
    value = b.value;
    return *this;
}
// 0x100097a0
PhPhysEntity& PhPhysEntity::operator=(const PhPhysEntity& b) {
    value = b.value;
    return *this;
}
// 0x10009f10, 0x10009f20, 0x10009f30
CcCallback::CcCallback() {}
CcCallback::CcCallback(const CcCallback&) {}
CcCallback& CcCallback::operator=(const CcCallback&) { return *this; }
// 0x1001e780
void __cdecl CcCallback::Callbackf(float progress, char* fmt, ...) {
    char text[256];
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    vsprintf(text, fmt, ap);
    __builtin_va_end(ap);
    Callback(progress, text);
}
