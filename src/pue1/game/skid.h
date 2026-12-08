// Skid marks (docs/game/pickup-exe.md "Skid marks (visual)"): Pickup.exe
// 0x4308f0..0x430f30, ported from the assembly. Visual only: they paint
// texture layers with the level's CcProjector and keep no game state.
//
// A skid-mark object (0x54 bytes, one per wheel: wheel +0x48; made by the car's
// constructor as 0x4308f0(level, 0.3f, colour)):
//   +0x00 the level   +0x04 f32 width   +0x08 / +0x0c / +0x10 f32 colour
//   (bytes 2, 1, 0 of the colour word / 255)   +0x14 u8 a mark is open
//   +0x18 CcPosition where the open segment starts   +0x28 CcPosition the
//   last point   +0x38 f32[3] the segment's direction (unit; 0 until known)
//   +0x44 i32 points   +0x48 f32 their intensities' sum   +0x4c f32 the last
//   distance from the start   +0x50 CcTexLayerReference* the open segment's
//   painted layers (repainted at every point)
// A finished segment (0x14 bytes, 0x430f30), in the level's list (level
// +0x1e4, next at +0x00; level +0x1e0 counts them):
//   +0x00 next   +0x04 the level   +0x08 f32 intensity   +0x0c 0
//   +0x10 CcTexLayerReference* its painted layers
// The level's CcProjector is +0x1e8.
#pragma once

#include "cc/ccmath_impl.h"
#include "cc/light.h"
#include "cc/objpoly.h"
#include "cc/srtnode.h"
#include "game/fpu.h"

namespace pux::pue1::game {
struct SkidPlace {};
}  // namespace pux::pue1::game
// A placement new of our own (the 32-bit builds have no <new>).
inline void* operator new(decltype(sizeof 0), void* p, pux::pue1::game::SkidPlace) noexcept { return p; }

namespace pux::pue1::game {

namespace skid {
constexpr unsigned kLevel = 0x00, kWidth = 0x04, kColour = 0x08, kOpen = 0x14, kStart = 0x18, kPoint = 0x28, kDir = 0x38,
                   kPoints = 0x44, kSum = 0x48, kLastDist = 0x4c, kRefs = 0x50;
constexpr unsigned kSize = 0x54, kSegSize = 0x14;
constexpr unsigned kLevelSegCount = 0x1e0, kLevelSegs = 0x1e4, kLevelProjector = 0x1e8;
}  // namespace skid

namespace skid_detail {

inline void copy_words(void* d, const void* s, unsigned n) {
    for (unsigned i = 0; i < n; ++i) static_cast<u32*>(d)[i] = static_cast<const u32*>(s)[i];
}

// CcTexLayer::Release on every layer of the list at obj+off, then the list
// deleted (its head's destructor deletes the rest), the field cleared.
inline void release_refs(void* obj, unsigned off) {
    for (CcTexLayerReference* r = ptr<CcTexLayerReference>(obj, off); r; r = r->next) r->layer->Release();
    if (CcTexLayerReference* r = ptr<CcTexLayerReference>(obj, off)) {
        r->~CcTexLayerReference();
        ::operator delete(r);
    }
    at<u32>(obj, off) = 0;
}

// CcProjector::PaintProjection(&obj+off): through a native pointer, since the
// field is a 32-bit word (the same pointer in the 32-bit builds).
inline void paint_into(CcProjector* pr, void* obj, unsigned off) {
    CcTexLayerReference* refs = ptr<CcTexLayerReference>(obj, off);
    pr->PaintProjection(&refs);
    set_ptr(obj, off, refs);
}

// The projector over the segment from `a` to `b` (0x430f30 and 0x4309c0, the
// same sequence): a box centred between them, along their direction (axis
// angles from it, x less pi/2), sx = width / 2, sy = length / 2, depth 5, the
// mark's colour, in `room`.
template <class X>
inline void aim(CcProjector* pr, void* mark, const float* a, const float* b, CcRoom* room, float intensity_) {
    const X dx = X(b[0]) - X(a[0]);
    const float fdx = F(dx);
    const X dy = X(b[1]) - X(a[1]);
    const float fdy = F(dy);
    const X dz = X(b[2]) - X(a[2]);
    const float fdz = F(dz);
    CcCoord3d mid;
    // PUE1 (0x430cc3.., 0x430fca..): x's product stays in the register, y's and z's
    // are of the stored differences, rounded to float before the add (PT-BR kept
    // x's rounded, y's from the register and z's unrounded).
    mid.x = F(dx * X(0.5f) + X(a[0]));  // 0x43c50c
    mid.y = F(X(a[1]) + X(F(X(fdy) * X(0.5f))));
    mid.z = F(X(a[2]) + X(F(X(fdz) * X(0.5f))));
    pr->intensity = intensity_;
    CcCoord3d d;
    d.x = fdx;
    d.y = fdy;
    d.z = fdz;
    pr->axis().FromDirection(d);
    pr->axis().x = F(X(pr->axis().x) - X(1.57079637f));  // 0x43cb6c
    pr->origin = mid;
    pr->sx = F(X(at<float>(mark, skid::kWidth)) * X(0.5f));
    pr->depth = 5.0f;  // 0x40a00000 (an immediate)
    const X fx = fdx, fy = fdy, fz = fdz;
    pr->sy = F(pux::cc::Fpu<X>::sqrt((fz * fz + fy * fy) + fx * fx) * X(0.5f));
    pr->SetRoom(room);
    pr->SetColor(at<float>(mark, skid::kColour), at<float>(mark, skid::kColour + 4), at<float>(mark, skid::kColour + 8));
}

}  // namespace skid_detail

// 0x4308f0 (level, width, colour word): an empty mark.
template <class X>
inline void* skid_ctor_0x4308f0(void* self, void* level, float width, u32 colour) {
    using namespace skid;
    new (&at<u8>(self, kStart), SkidPlace{}) CcPosition;
    new (&at<u8>(self, kPoint), SkidPlace{}) CcPosition;
    set_ptr(self, kLevel, level);
    at<float>(self, kWidth) = width;
    at<float>(self, kColour) = F(X(int32_t((colour >> 16) & 0xff)) * X(0.00392156886f));  // 0x43c974 (1/255)
    at<float>(self, kColour + 4) = F(X(int32_t((colour >> 8) & 0xff)) * X(0.00392156886f));
    at<float>(self, kColour + 8) = F(X(int32_t(colour & 0xff)) * X(0.00392156886f));
    at<u8>(self, kOpen) = 0;
    static const unsigned kZeroed[] = {0x18, 0x1c, 0x20, 0x24, 0x38, 0x3c, 0x40, 0x44, 0x4c, 0x48, 0x50};
    for (unsigned o : kZeroed) at<u32>(self, o) = 0;
    return self;
}

// 0x430f30 (segment: mark, point a, intensity): a finished segment from `a`
// to the mark's start: the projector aimed (room: the start's), intensity
// intensity / 2, its layers painted into the segment's +0x10; appended to the
// level's list. Returns the segment.
template <class X>
inline void* skidseg_ctor_0x430f30(void* seg, void* mark, const void* a, float intensity) {
    using namespace skid;
    u8* level = ptr<u8>(mark, kLevel);
    set_ptr(seg, 0x04, level);
    at<float>(seg, 0x08) = intensity;
    at<u32>(seg, 0x0c) = 0;
    at<u32>(seg, 0x10) = 0;
    CcProjector* pr = ptr<CcProjector>(level, kLevelProjector);
    skid_detail::aim<X>(pr, mark, static_cast<const float*>(a), &at<float>(mark, kStart), ptr<CcRoom>(mark, kStart + 0x0c),
                        F(X(intensity) * X(0.5f)));
    skid_detail::paint_into(pr, seg, 0x10);
    u8* lv = ptr<u8>(seg, 0x04);
    if (u8* e = ptr<u8>(lv, kLevelSegs)) {
        while (u8* n = ptr<u8>(e, 0x00)) e = n;
        set_ptr(e, 0x00, seg);
    } else {
        set_ptr(lv, kLevelSegs, seg);
    }
    at<u32>(seg, 0x00) = 0;
    ++at<int32_t>(ptr<u8>(seg, 0x04), kLevelSegCount);
    return seg;
}

// 0x431130: a segment out of its level's list (+0x1e4; it must be in it: the
// search has no end test, as the original), the level's count lowered.
inline void skidseg_unlink_0x431130(void* seg) {
    using namespace skid;
    u8* lv = ptr<u8>(seg, 0x04);
    u8* e = ptr<u8>(lv, kLevelSegs);
    if (e == seg) {
        at<u32>(lv, kLevelSegs) = at<u32>(seg, 0x00);
    } else {
        while (ptr<u8>(e, 0x00) != seg) e = ptr<u8>(e, 0x00);
        at<u32>(e, 0x00) = at<u32>(seg, 0x00);
    }
    --at<int32_t>(ptr<u8>(seg, 0x04), kLevelSegCount);
}

// 0x4309c0 (point, intensity clamped to 0..1): a point of the mark.
//   First point: the start; one point of that intensity.
//   Else the direction start -> point (normalised unless its square is
//   exactly 1); the first such sets the mark's direction. The open segment's
//   layers are released; a new segment starts (new_segment) when the
//   direction turned (|dir - new| > 0.1) after 0.5 m, after 5 m, or when the
//   point comes back towards the start (closer than the last point) after
//   0.1 m. Else the open segment is repainted from the start to the point,
//   with the average intensity / 2 (the sum taken first).
//   new_segment: the sum and count take this point; with a positive average a
//   finished segment (0x430f30) from the point; the point becomes the start,
//   the direction the new one, the sums 0.
template <class X>
void skid_paint_0x4309c0(void* self, const void* p, float w) {
    using namespace skid;
    using namespace skid_detail;
    using Fp = pux::cc::Fpu<X>;
    if (w > 1.0f) {  // 0x43c530
        w = 1.0f;
    } else if (!(w >= 0.0f)) {  // 0x43c500; PUE1: below or NaN
        w = 0.0f;
    }
    copy_words(&at<u8>(self, kPoint), p, 4);
    if (!at<u8>(self, kOpen)) {
        copy_words(&at<u8>(self, kStart), p, 4);
        at<u32>(self, kDir) = 0;
        at<u32>(self, kDir + 4) = 0;
        at<u32>(self, kDir + 8) = 0;
        at<u8>(self, kOpen) = 1;
        at<int32_t>(self, kPoints) = 1;
        at<float>(self, kSum) = w;
        at<u32>(self, kLastDist) = 0;
        return;
    }
    const float* q = static_cast<const float*>(p);
    const float* s = &at<float>(self, kStart);
    float n[3];
    n[0] = F(X(s[0]) - X(q[0]));
    n[1] = F(X(s[1]) - X(q[1]));
    n[2] = F(X(s[2]) - X(q[2]));
    {
        const X sq = (X(n[2]) * X(n[2]) + X(n[1]) * X(n[1])) + X(n[0]) * X(n[0]);
        if (!fpu::eq_or_unordered(sq, X(1.0f))) {  // PUE1: test ah, 0x40; je: equal or NaN skips
            const X inv = X(1.0f) / Fp::sqrt(sq);
            n[0] = F(X(n[0]) * inv);
            n[1] = F(X(n[1]) * inv);
            n[2] = F(X(n[2]) * inv);
        }
    }
    float* dir = &at<float>(self, kDir);
    if (fpu::eq_or_unordered(dir[0], 0.0f) && fpu::eq_or_unordered(dir[1], 0.0f) && fpu::eq_or_unordered(dir[2], 0.0f)) {  // PUE1: test ah, 0x40
        copy_words(dir, n, 3);
        return;
    }
    const X ex = X(dir[0]) - X(n[0]), ey = X(dir[1]) - X(n[1]), ez = X(dir[2]) - X(n[2]);
    const float turn = F(Fp::sqrt((ez * ez + ey * ey) + ex * ex));
    const X ax = X(s[0]) - X(q[0]), ay = X(s[1]) - X(q[1]), az = X(s[2]) - X(q[2]);
    const float dist = F(Fp::sqrt((az * az + ay * ay) + ax * ax));
    release_refs(self, kRefs);
    if (turn > 0.1f && dist > 0.5f) goto new_segment;  // 0x43c5b0, 0x43c50c
    if (dist > 5.0f) goto new_segment;                 // 0x43c568
    if (!(dist >= at<float>(self, kLastDist)) && dist > 0.1f) goto new_segment;  // PUE1: below or NaN
    {
        CcProjector* pr = ptr<CcProjector>(ptr<u8>(self, kLevel), kLevelProjector);
        const X sum = X(w) + X(at<float>(self, kSum));
        at<float>(self, kSum) = F(sum);
        aim<X>(pr, self, s, q, ptr<CcRoom>(self, kStart + 0x0c), F(sum * X(0.5f) / X(at<int32_t>(self, kPoints))));
        paint_into(pr, self, kRefs);
        at<float>(self, kLastDist) = dist;
        ++at<int32_t>(self, kPoints);
        return;
    }
new_segment : {
    const X sum = X(w) + X(at<float>(self, kSum));
    const int32_t count = at<int32_t>(self, kPoints) + 1;
    at<int32_t>(self, kPoints) = count;
    at<float>(self, kSum) = F(sum);
    if (sum / X(count) > X(0.0f)) {  // 0x43c500
        if (void* seg = ::operator new(kSegSize))
            skidseg_ctor_0x430f30<X>(seg, self, p, F(X(at<float>(self, kSum)) / X(at<int32_t>(self, kPoints))));
    }
    copy_words(&at<u8>(self, kStart), p, 4);
    copy_words(dir, n, 3);
    at<u32>(self, kPoints) = 0;
    at<u32>(self, kSum) = 0;
    at<u32>(self, kLastDist) = 0;
}
}

// 0x4309a0 (point): with a mark open, a point at the average intensity.
template <class X>
inline void skid_add_0x4309a0(void* self, const void* p) {
    if (at<u8>(self, skid::kOpen))
        skid_paint_0x4309c0<X>(self, p, F(X(at<float>(self, skid::kSum)) / X(at<int32_t>(self, skid::kPoints))));
}

// 0x430e90 (flags): a CcTexLayerReference's scalar deleting destructor (the
// level frees its segment list with it: the destructor deletes the rest of
// the list through +0x00).
inline void* skidseg_delete_0x430e90(void* self, u32 flags) {
    static_cast<CcTexLayerReference*>(self)->~CcTexLayerReference();
    if (flags & 1) ::operator delete(self);
    return self;
}

// 0x430eb0: ends the mark: the open segment's layers released (PT-BR: unless
// its last point is its start) and, with a positive average, a finished segment
// from the last point (0x430f30). The mark closes.
template <class X>
void skid_end_0x430eb0(void* self) {
    using namespace skid;
    if (at<u8>(self, kOpen)) {  // (PUE1 has no PT-BR test "last point is the start")
        skid_detail::release_refs(self, kRefs);
        if (X(at<float>(self, kSum)) / X(at<int32_t>(self, kPoints)) > X(0.0f)) {  // 0x43c500
            if (void* seg = ::operator new(kSegSize))
                skidseg_ctor_0x430f30<X>(seg, self, &at<u8>(self, kPoint),
                                         F(X(at<float>(self, kSum)) / X(at<int32_t>(self, kPoints))));
        }
    }
    at<u8>(self, kOpen) = 0;
}

}  // namespace pux::pue1::game
