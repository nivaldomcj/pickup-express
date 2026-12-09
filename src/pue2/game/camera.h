// The game's camera, ported from the assembly (docs/game/pickup-exe.md,
// "Camera"): GameCamera (a CcCamera with its own vtable; the game's +0x12ec),
// the chase camera of a car 0x438cd0 with its vector helpers 0x439970-
// 0x439ac0, and the small helpers around it. Callees not ported yet:
// pending/present.def.
//
// The game's camera fields:
//   +0x12a8 i32 camera mode (0-6, below)  +0x12ac u8 the look-back flag the
//   camera last applied  +0x12ad u8 look back  +0x12ae u8 overhead camera
//   +0x12b0 f32 zoom (the overhead camera's height; docs/game/vehicle.md)
//   +0x12b4..+0x12bc f32[3] the fixed camera's eye (mode 6)
//   +0x12e0 the car the camera follows  +0x12ec the camera (GameCamera)
// The car's (docs/game/vehicle.md): +0x10 the game, +0x4c game time and +0x50
// the frame's seconds (Task), +0xdc f32 (read by mode 1: unidentified),
// +0xf0 the vehicle record (+0x80, +0x8c box half-extent and centre z,
// +0x9c..+0xa4 centre-of-mass offset), +0x1190 position, +0x123c room; its
// vtable slot 6 gives the position (a CcPosition), slot 8 the rotation (a
// CcMatrixRot, 11 dwords).
#pragma once

#include "cc/camera.h"
#include "cc/ccmath.h"
#include "cc/ccmath_impl.h"
#include "cc/ph.h"
#include "cc/srtnode.h"
#include "game/fpu.h"
#include "game/objects.h"
#include "game/pending.h"

namespace pux::pue2::game {

namespace camera {
constexpr unsigned kMode = 0x12a8, kBackApplied = 0x12ac, kBack = 0x12ad, kOverhead = 0x12ae, kZoom = 0x12b0, kFixedEye = 0x12b4,
                   kFollowed = 0x12e0, kCamera = 0x12ec;
constexpr unsigned kCarGame = 0x10, kCarTime = 0x4c, kCarDelta = 0x50, kCarRecord = 0xf0, kCarPos = 0x1190, kCarRoom = 0x123c;
constexpr unsigned kSlotPosition = 6, kSlotRotation = 8;
}  // namespace camera

// GameCamera: the game's CcCamera (0x9e4 bytes, nothing added); its vtable's
// slot 0 is 0x412e80.
class GameCamera : public CcCamera {
public:
    ~GameCamera() override {}
};

// 0x412e80: GameCamera's scalar deleting destructor: ~CcCamera (called
// directly, not through the vtable), then freed when flags bit 0 is set.
inline void* gamecamera_delete_0x412e80(void* cam, u32 flags) {
    static_cast<CcCamera*>(cam)->CcCamera::~CcCamera();
    if (flags & 1) ::operator delete(cam);
    return cam;
}

// ---- vector helpers (thiscall on a CcCoord3d) ----

// 0x439970 (v, m): v = the rows of the rotation m applied by column,
// x = (m6 z + m3 y) + m0 x, y = (m7 z + m1 x) + m4 y, z = (m8 z + m2 x) + m5 y,
// in place.
template <class X>
inline void vec_rotate_0x439970(CcCoord3d* v, const CcMatrixRot* r) {
    const float* m = r->m;
    const X y = (X(m[7]) * v->z + X(m[1]) * v->x) + X(m[4]) * v->y;
    const X z = (X(m[8]) * v->z + X(m[2]) * v->x) + X(m[5]) * v->y;
    const X x = (X(m[6]) * v->z + X(m[3]) * v->y) + X(m[0]) * v->x;
    v->x = F(x);
    v->y = F(y);
    v->z = F(z);
}
// 0x4399c0 (v, a): v += a (a + v).
template <class X>
inline void vec_add_0x4399c0(CcCoord3d* v, const CcCoord3d* a) {
    v->x = F(X(a->x) + X(v->x));
    v->y = F(X(a->y) + X(v->y));
    v->z = F(X(a->z) + X(v->z));
}
// 0x4399e0 (v, out, b): out = b + v.
template <class X>
inline CcCoord3d* vec_plus_0x4399e0(const CcCoord3d* v, CcCoord3d* out, const CcCoord3d* b) {
    const float x = F(X(b->x) + X(v->x)), y = F(X(b->y) + X(v->y)), z = F(X(b->z) + X(v->z));
    out->x = x, out->y = y, out->z = z;
    return out;
}
// 0x439a30 (v, out, b): out = v - b.
template <class X>
inline CcCoord3d* vec_minus_0x439a30(const CcCoord3d* v, CcCoord3d* out, const CcCoord3d* b) {
    const float x = F(X(v->x) - X(b->x)), y = F(X(v->y) - X(b->y)), z = F(X(v->z) - X(b->z));
    out->x = x, out->y = y, out->z = z;
    return out;
}
// 0x439a80 (v, out): out = -v (fchs).
template <class X>
inline CcCoord3d* vec_neg_0x439a80(const CcCoord3d* v, CcCoord3d* out) {
    using Fp = pux::cc::Fpu<X>;
    const float x = F(Fp::neg(X(v->x))), y = F(Fp::neg(X(v->y))), z = F(Fp::neg(X(v->z)));
    out->x = x, out->y = y, out->z = z;
    return out;
}
// 0x439ac0 (v, out, s): out = s * v.
template <class X>
inline CcCoord3d* vec_scale_0x439ac0(const CcCoord3d* v, CcCoord3d* out, float s) {
    const float x = F(X(s) * X(v->x)), y = F(X(s) * X(v->y)), z = F(X(s) * X(v->z));
    out->x = x, out->y = y, out->z = z;
    return out;
}

namespace camera_detail {

using pux::cc::Fpu;

// -rec+0x9c..+0xa4 (fld; fchs; fstp each), the centre of mass seen from the
// car's origin.
template <class X>
inline CcCoord3d com_back(u8* rec) {
    CcCoord3d v;
    v.x = F(Fpu<X>::neg(X(at<float>(rec, 0x9c))));
    v.y = F(Fpu<X>::neg(X(at<float>(rec, 0xa0))));
    v.z = F(Fpu<X>::neg(X(at<float>(rec, 0xa4))));
    return v;
}

// Modes 0-2's rotation: the car's with the pitch and roll taken out (m1, m3,
// m5, m7 = 0, m4 = 1), then CcMatrixRot::FastNormalize.
inline void flatten(CcMatrixRot& m) {
    m.m[1] = 0.0f;
    m.m[3] = 0.0f;
    m.m[4] = 1.0f;
    m.m[5] = 0.0f;
    m.m[7] = 0.0f;
    m.FastNormalize();
}

// Modes 0-2's easing of the eye e towards v (0x43a5a8 with rate 10, 0x43a935
// with rate 8): the step d = v - e taken into the car's frame (the transpose
// of m), its x scaled by 0.75 (0x43cc24), back to the world, times the
// frame's seconds and the rate, added to e.
template <class X>
inline void ease(CcCoord3d& e, const CcCoord3d& v, CcMatrixRot& m, float seconds, float rate) {
    CcCoord3d t;
    t.x = F(X(v.x) - X(e.x));
    t.y = F(X(v.y) - X(e.y));
    t.z = F(X(v.z) - X(e.z));
    const CcMatrixRot mt = m.Transpose();
    const float* r = mt.m;
    const float* a = m.m;
    const X a1 = (X(t.z) * r[7] + X(t.y) * r[4]) + X(t.x) * r[1];
    const X a2 = (X(t.z) * r[8] + X(t.y) * r[5]) + X(t.x) * r[2];
    const X a0 = ((X(t.z) * r[6] + X(t.y) * r[3]) + X(t.x) * r[0]) * X(0.75f);
    const float r1 = F((a2 * a[7] + a1 * a[4]) + a0 * a[1]);
    const float r2 = F((X(a[2]) * a0 + a1 * a[5]) + X(a[8]) * a2);
    const X r0 = (X(a[0]) * a0 + a1 * a[3]) + X(a[6]) * a2;
    const X k = seconds;
    t.x = F(k * r0);
    t.y = F(X(r1) * k);
    const X tz = X(r2) * k;
    const X tx = X(t.x) * X(rate);
    t.y = F(X(t.y) * X(rate));
    t.z = F(tz * X(rate));
    e.x = F(tx + X(e.x));
    e.y = F(X(e.y) + X(t.y));
    e.z = F(X(t.z) + X(e.z));
}

}  // namespace camera_detail

// 0x438cd0 (car, snap): the game's camera follows the car (the player's car
// calls it every frame with snap 0, 0x423b80 with 1).
//
// Overhead camera (game +0x12ae): the camera at the car's position (slot 6)
// raised by the zoom (+0x12b0), in its room, looking straight down (axis
// angles -pi/2, 0, 0). Done.
//
// Otherwise from the camera's world position E (eye) and the target L: the
// car's centre (0, 0, rec+0x8c + rec+0x80) less the centre of mass, rotated
// by the car (slot 8) and placed at its position. When the look-back flag
// (+0x12ad) differs from the last applied one (+0x12ac), E is mirrored
// through L in x and z and the flag taken. Else by the camera mode (+0x12a8):
//   0, 1, 2  chase: the car's rotation flattened; the wanted eye V is the
//            centre of mass behind the car at height 5 / 3 / 2 and distance
//            2 / 2 (w + 1) / 5 behind (looking back: 8 / 10 - 2w / 9 in
//            front), w = car +0xdc; E eases towards V (rates 10 / 8 / 8 per
//            second), or jumps there with snap
//   3        E stays
//   4        L at the centre of mass, E 5 units towards -x (world)
//   5        L at the centre of mass, E circling it at 5 units (angle game
//            time x 0.1)
//   6        L at the centre of mass; with snap E = the fixed eye
//            (+0x12b4), else E stays
// With snap the camera is put at L in the car's room and moved to E
// through the portals. Without, a line from L to E (portals followed,
// dynamic objects off) and back from E to L (from the camera's room)
// pulls E to 0.98 of the hit; then the camera is put at the car's position
// and moved to E. Then it points at L (roll 0) and its FOV is 70.
template <class X>
void car_camera_0x438cd0(void* car, bool snap) {
    using namespace camera;
    using namespace camera_detail;
    Game* g = ptr<Game>(car, kCarGame);
    if (at<u8>(g, kOverhead)) {
        CcCamera* cam = ptr<CcCamera>(g, kCamera);
        struct {
            CcCoord3d pos;
            u32 room;
        } p;  // a CcPosition, not constructed
        vcall<void*>(car, kSlotPosition, &p);
        cam->pos = p.pos;
        cam->pos.y = F(X(at<float>(ptr<Game>(car, kCarGame), kZoom)) + X(cam->pos.y));
        cam->SetRoom(pux::cc::ptr_from_bits<CcRoom>(p.room));
        cam->SetAxisRotation();
        cam->axis().Set(-1.57079637f, 0.0f, 0.0f);  // 0xbfc90fdb
        cam->NotifyChange();
        return;
    }
    CcCamera* cam = ptr<CcCamera>(g, kCamera);
    cam->GetWorldRelation();
    CcCoord3d e = cam->world.t;  // the eye
    u8* rec = ptr<u8>(car, kCarRecord);
    CcCoord3d l;  // the target
    l.x = 0.0f;
    l.y = 0.0f;
    l.z = F(X(at<float>(rec, 0x8c)) + X(at<float>(rec, 0x80)));
    CcMatrixRot m;
    vcall<void*>(car, kSlotRotation, &m);
    rec = ptr<u8>(car, kCarRecord);
    const CcCoord3d& pos = at<CcCoord3d>(car, kCarPos);
    l.x = F(X(l.x) - X(at<float>(rec, 0x9c)));
    l.y = F(X(l.y) - X(at<float>(rec, 0xa0)));
    {
        const X lz = X(l.z) - X(at<float>(rec, 0xa4));
        const X y = (X(m.m[7]) * lz + X(m.m[4]) * l.y) + X(m.m[1]) * l.x;
        const float z = F((X(m.m[8]) * lz + X(m.m[2]) * l.x) + X(m.m[5]) * l.y);
        const X x = (X(m.m[6]) * lz + X(m.m[0]) * l.x) + X(m.m[3]) * l.y;
        l.x = F(x + X(pos.x));
        l.y = F(y + X(pos.y));
        l.z = F(X(z) + X(pos.z));
    }
    if (at<u8>(g, kBack) != at<u8>(g, kBackApplied)) {
        CcCoord3d t, r;
        vec_minus_0x439a30<X>(&e, &t, &l);
        t.x = F(Fpu<X>::neg(X(t.x)));
        t.z = F(Fpu<X>::neg(X(t.z)));
        e = *vec_plus_0x4399e0<X>(&l, &r, &t);
        at<u8>(ptr<Game>(car, kCarGame), kBackApplied) = at<u8>(ptr<Game>(car, kCarGame), kBack);
    } else {
        switch (at<u32>(g, kMode)) {
        case 0:
        case 1:
        case 2: {
            const u32 mode = at<u32>(g, kMode);
            flatten(m);
            rec = ptr<u8>(car, kCarRecord);
            CcCoord3d v = com_back<X>(rec);
            const bool back = at<u8>(ptr<Game>(car, kCarGame), kBack) != 0;
            X vz;
            if (mode == 0) {
                v.y = F(X(v.y) + X(5.0f));                              // 0x43c580
                vz = back ? X(v.z) + X(8.0f) : X(v.z) - X(2.0f);        // 0x43c958, 0x43c758
            } else if (mode == 1) {
                v.y = F(X(v.y) + X(3.0f));                              // 0x43c574
                const X w = at<float>(car, 0xdc);
                vz = back ? X(10.0f) - (w + w) + X(v.z)                 // 0x43c55c
                          : X(v.z) - ((w + X(1.0f)) + (w + X(1.0f)));   // 0x43c548
            } else {
                v.y = F(X(v.y) + X(2.0f));                              // 0x43c758
                vz = back ? X(v.z) + X(9.0f) : X(v.z) - X(5.0f);        // 0x43c75c, 0x43c580
            }
            const float* a = m.m;
            const X y = (X(v.x) * a[1] + vz * a[7]) + X(v.y) * a[4];
            // mode 0 adds m5 y before m2 x, modes 1 and 2 after
            const float z = mode == 0 ? F((X(a[8]) * vz + X(v.y) * a[5]) + X(a[2]) * v.x)
                                      : F((X(a[8]) * vz + X(a[2]) * v.x) + X(v.y) * a[5]);
            const X x = (X(a[6]) * vz + X(v.x) * a[0]) + X(v.y) * a[3];
            v.x = F(x + X(pos.x));
            v.y = F(y + X(pos.y));
            v.z = F(X(z) + X(pos.z));
            if (snap) {
                e = v;
                break;
            }
            ease<X>(e, v, m, at<float>(car, kCarDelta), mode == 0 ? 10.0f : 8.0f);  // 0x43c55c, 0x43c958
            goto trace;
        }
        case 3:
            break;
        case 4: {
            const CcCoord3d v = com_back<X>(rec);
            const float* a = m.m;
            const X y = (X(v.z) * a[7] + X(v.y) * a[4]) + X(v.x) * a[1];
            const X z = (X(a[8]) * v.z + X(a[2]) * v.x) + X(v.y) * a[5];
            const X x = (X(a[6]) * v.z + X(v.y) * a[3]) + X(v.x) * a[0];
            l.x = F(x + X(pos.x));
            l.y = F(y + X(pos.y));
            l.z = F(z + X(pos.z));
            e = l;
            e.x = F(X(l.x) - X(5.0f));  // 0x43c580
            break;
        }
        case 5: {
            const CcCoord3d v = com_back<X>(rec);
            const float* a = m.m;
            const X y = (X(v.z) * a[7] + X(v.y) * a[4]) + X(v.x) * a[1];
            const X z = (X(a[8]) * v.z + X(a[2]) * v.x) + X(v.y) * a[5];
            const X x = (X(a[6]) * v.z + X(v.y) * a[3]) + X(v.x) * a[0];
            l.x = F(x);
            l.y = F(y);
            l.z = F(z);
            vec_add_0x4399c0<X>(&l, &pos);
            const X angle = X(at<float>(car, kCarTime)) * X(0.1f);  // 0x43c5c8
            e = l;
            e.x = F(Fpu<X>::trig_mul(X(5.0f), Fpu<X>::sin_t(angle)) + X(l.x));  // 0x43c580
            e.z = F(Fpu<X>::trig_mul(X(5.0f), Fpu<X>::cos_t(angle)) + X(l.z));
            break;
        }
        case 6: {
            CcCoord3d r;
            l = *vec_neg_0x439a80<X>(&at<CcCoord3d>(rec, 0x9c), &r);
            vec_rotate_0x439970<X>(&l, &m);
            vec_add_0x4399c0<X>(&l, &pos);
            if (!snap) goto trace;
            e = at<CcCoord3d>(ptr<Game>(car, kCarGame), kFixedEye);
            break;
        }
        default:
            break;
        }
    }
    if (snap) {
        cam->pos = l;
        cam->SetRoom(ptr<CcRoom>(car, kCarRoom));
        cam->NotifyChange();
        goto place;
    }
trace: {
    PhLine line;
    line.room = ptr<CcRoom>(car, kCarRoom);
    line.start = l;
    line.end = e;
    line.dynamic = false;
    line.follow = true;
    if (line.GetBspCollision()) {
        // E = L + ((E - L) t) 0.98
        CcCoord3d d, s, h;
        vec_scale_0x439ac0<X>(vec_scale_0x439ac0<X>(vec_minus_0x439a30<X>(&e, &d, &l), &s, line.t), &h, 0.98f);  // 0x3f7ae148
        CcCoord3d n;
        e = *vec_plus_0x4399e0<X>(&l, &n, &h);
    } else {
        line.room = cam->GetRoom();
        line.start = e;
        line.end = l;
        if (line.GetBspCollision()) {
            // E = E + ((L - E) t) 0.98
            CcCoord3d d, s, h;
            vec_scale_0x439ac0<X>(vec_scale_0x439ac0<X>(vec_minus_0x439a30<X>(&l, &d, &e), &s, line.t), &h, 0.98f);
            CcCoord3d n;
            e = *vec_plus_0x4399e0<X>(&e, &n, &h);
        }
    }
    cam->pos = pos;
    cam->SetRoom(ptr<CcRoom>(car, kCarRoom));
    cam->NotifyChange();
}
place:
    cam->SetPosAndTracePortals(e, 0.0f);
    cam->NotifyChange();
    cam->SetAxisRotation();
    cam->PointAt(l, 0.0f);
    cam->NotifyChange();
    cam->SetFov(70.0f);  // 0x428c0000
}

// 0x423b80 (game, car): the camera follows the car (+0x12e0) from now on,
// placed at once (0x438cd0 with snap); nothing for no car.
template <class X>
inline void game_follow_car_0x423b80(Game* g, void* car) {
    if (!car) return;
    set_ptr(g, camera::kFollowed, car);
    car_camera_0x438cd0<X>(car, true);
}

// 0x433c60 (car): the car's velocity (slot 11) along its forward axis: in
// the car's frame through the transpose of its rotation (slot 8),
// (v.y mt5 + mt2 v.x) + mt8 v.z, returned in ST0 (docs/game/pickup-exe.md had
// these two as camera matrices).
template <class X>
inline X car_forward_speed_0x433c60(void* car) {
    CcMatrixRot m;
    const CcMatrixRot mt = vcall<CcMatrixRot*>(car, camera::kSlotRotation, &m)->Transpose();
    CcCoord3d v;
    vcall<void*>(car, 11, &v);
    return (X(v.y) * mt.m[5] + X(mt.m[2]) * v.x) + X(mt.m[8]) * v.z;
}
// 0x433cb0 (car): the same along its side axis: (v.z mt6 + v.y mt3) + mt0 v.x.
template <class X>
inline X car_side_speed_0x433cb0(void* car) {
    CcMatrixRot m;
    const CcMatrixRot mt = vcall<CcMatrixRot*>(car, camera::kSlotRotation, &m)->Transpose();
    CcCoord3d v;
    vcall<void*>(car, 11, &v);
    return (X(v.z) * mt.m[6] + X(v.y) * mt.m[3]) + X(mt.m[0]) * v.x;
}

// 0x42d2e0 (town): when the town is the game's current one (+0x12c8), every
// ANIMSF reference's node (list +0x19c, next +0x04; node +0x10, skipped when
// 0) turned to the town's game time (+0x4c) about y: SetAxisRotation, axis
// angle y (+0xd4) = the time, NotifyChange.
inline void town_spin_props_0x42d2e0(void* town) {
    if (ptr<void>(ptr<Game>(town, 0x118), 0x12c8) != town) return;
    for (u8* a = nullptr;;) {
        a = a ? ptr<u8>(a, 0x4) : ptr<u8>(town, 0x19c);
        if (!a) return;
        const u32 t = at<u32>(town, 0x4c);
        CcSrtNode* n = ptr<CcSrtNode>(a, 0x10);
        if (!n) continue;
        n->SetAxisRotation();
        pux::cc::field<u32>(ptr<CcSrtNode>(a, 0x10), 0xd4) = t;
        ptr<CcSrtNode>(a, 0x10)->NotifyChange();
    }
}

}  // namespace pux::pue2::game
