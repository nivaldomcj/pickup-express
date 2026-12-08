// The computer drivers, ported from the assembly (docs/game/pickup-exe.md, "AI
// drivers & path finding"): the Driver base (0x40a6c0-0x40ada0), its four
// kinds ThunderRaceAI (0x40aed0-0x40af80), DemoAI (0x40bcf0-0x40be50),
// DeliveryAI (0x40c670-0x40cae0) and FormulaAI (0x40d420-0x40d4b0) with all
// their vtable slots, and the game's creation of the drivers for a race
// (0x41c4a0). The AI graph and path finder they use are in town.h. Callees not
// ported yet: pending/ai.def.
//
// Driver (a Player, player.h; vtable 0x43c604 = {0x40a730 delete, 0x42acf0
// this, 0x4116b0, pure reset, pure think, 0x40ac00, 0x40ada0}):
//   +0x18 = +0x1a = 1 (a computer player, ready)
//   +0x7c next  +0x80 prev (the game's driver list +0x1238)
//   +0x84 the goal (each kind its own values)  +0x88 the manoeuvre: 1 decide,
//   2 drive to the node, 3 turn (full lock, braking), 4 back away (1 s),
//   5 brake (0.8 s)  +0x8c (byte) bumped (slots 5, 6)  +0x90 (3 floats) the
//   way to what it bumped  +0x9c (float) the horn timer (1.0; DeliveryAI 0)
// The kinds (operator new sizes from 0x41c4a0 / 0x41a920):
//   ThunderRaceAI (0xc8, vtable 0x43c630): +0xa0 target node +0xa4 current
//     node +0xa8 next node  +0xac (3 floats) where it last saw the car with
//     the bomb  +0xb8 the car it chases  +0xbc seconds since it saw it
//     (15 at the start)  +0xc0 seconds since it chose +0xb8  +0xc4 manoeuvre
//     timer;  +0x84: 7 chasing (it has the bomb: player +0x48), 8 fleeing,
//     9 wandering to a random node
//   DemoAI (0xc0, vtable 0x43c6ac): +0xa0 target node (a random pickup
//     point's) +0xa4 current +0xa8 next  +0xac (3 floats) the place it was
//     at  +0xb8 seconds near it (> 6: a new target)  +0xbc manoeuvre timer;
//     +0x84: 2 choose a target, 6 going there
//   DeliveryAI (0xb8, vtable 0x43c6d8): +0xa0 the AI graph  +0xa4 target
//     node +0xa8 current +0xac next  +0xb0 (float) brake strength (1, or
//     the network game's setting)  +0xb4 manoeuvre timer;  +0x84: 2 choose,
//     3 to a package, 4 to a drop point, 5 to a fuel point, 6 to a random
//     pickup point
//   FormulaAI (0xb0, vtable 0x43c74c): +0xa0 (3 floats) the point it drives
//     to  +0xac manoeuvre timer;  +0x84 0
//
// The think methods (slot 4; thiscall, the frame time in seconds, ret 4) are
// called once per frame by the modes' frame functions with dt = game
// +0x10f4. docs/dev/replay.md has them add "[esp+0x18c]", their caller's saved
// EDI, to their timers by mistake. They do not: following the stack depth
// through each method (the pushes, and the callees' `ret n`), every frame-
// time read is [entry esp + 4], the argument: ThunderRaceAI 0x40b003,
// 0x40b441 ([esp+0x18c] at depth 0x188: sub esp, 0x178, then ebx, esi, edi
// and the ebp pushed at 0x40afe1, which the note missed), 0x40bd06, 0x40bd7d
// ([esp+0x188] at depth 0x184); DemoAI 0x40c0f1, 0x40c71f, 0x40c79a
// ([esp+0x158] at 0x154); DeliveryAI 0x40ccbf, 0x40d4bc, 0x40d547
// ([esp+0x150] at 0x14c); FormulaAI 0x40dde1 ([esp+0x168] at 0x164) and
// 0x40de4b ([esp+0x15c] at 0x158). No AI function reads above its
// arguments, so the port takes dt, as the original does; the caller's EDI
// that pxrec logs (the dword above dt) is never used by the AI.
//
// The car (+0x44, a Vehicle) is reached as a raw game object: its slots 6
// (position, CcPosition), 8 (rotation, CcMatrixRot), 9 (OBB, a PhOBB built
// in the caller's storage, destroyed by the caller) and 11 (velocity), its
// control setters (0x432710..0x4329c0: src/vehicle/controls.h natively), and
// fields +0xf8 (packages carried), +0x12c (a boost: x1.2 top speed in
// Formula Express), +0x154 (steering), +0x160, +0x1128 (fuel). Its vehicle
// type (player +0x40): +0x48 capacity, +0x68, +0x6c top speed, +0x70, +0x74
// (the speeds over which steering weakens), +0xe4 (steering).
#pragma once

#include "cc/ph.h"
#include "cc/srtnode.h"
#include "game/content.h"
#include "game/crt.h"
#include "game/fpu.h"
#include "game/leaf.h"
#include "game/messages.h"
#include "game/package.h"
#include "game/pending.h"
#include "game/player.h"
#include "game/town.h"

#ifndef PUX_SUBST
#include "vehicle/controls.h"
#include "game/vehicle.h"
#endif

namespace pux::pue1::game {

namespace ai {
constexpr unsigned kNext = 0x7c, kPrev = 0x80, kGoal = 0x84, kMove = 0x88, kBumped = 0x8c, kAway = 0x90, kHorn = 0x9c;
constexpr unsigned kGameDrivers = 0x1230, kGameMaxDrivers = 0x1170;
constexpr unsigned kDeliverySize = 0xb8, kFormulaSize = 0xb0, kThunderSize = 0xc8, kDemoSize = 0xc0;
}  // namespace ai

namespace vt {
#ifdef PUX_SUBST
inline void* const* driver() { return at_addr(0x43c604); }
inline void* const* thunderai() { return at_addr(0x43c630); }
inline void* const* demoai() { return at_addr(0x43c6ac); }
inline void* const* deliveryai() { return at_addr(0x43c6d8); }
inline void* const* formulaai() { return at_addr(0x43c74c); }
#else
extern void* const kDriver[7];
extern void* const kThunderAi[7];
extern void* const kDemoAi[7];
extern void* const kDeliveryAi[7];
extern void* const kFormulaAi[7];
inline void* const* driver() { return kDriver; }
inline void* const* thunderai() { return kThunderAi; }
inline void* const* demoai() { return kDemoAi; }
inline void* const* deliveryai() { return kDeliveryAi; }
inline void* const* formulaai() { return kFormulaAi; }
#endif
}  // namespace vt

namespace ai_detail {
inline Game* game_of(void* d) { return ptr<Game>(d, player::kGame); }
inline u8* car(void* d) { return ptr<u8>(d, player::kCar); }
inline u8* vtype_of(void* d) { return ptr<u8>(d, player::kVehicleType); }
inline u8* town_of(void* d) { return ptr<u8>(game_of(d), body::kGameTown); }
inline void* graph_of(void* d) { return ptr<void>(town_of(d), town::kGraph); }
inline float& f(void* o, unsigned off) { return at<float>(o, off); }

// The car's control setters (0x432710..0x4328f0) and its horn (0x4329c0).
// Natively the vehicle port's (src/vehicle/controls.h); its horn only sets
// the flag (the original's also plays the horn unless the car's horn sound
// is already listed, and tells the network).
#ifdef PUX_SUBST
inline void set(u32 addr, void* car, float v) { orig<void(PUX_THISCALL*)(void*, float)>(addr)(car, v); }
inline void throttle(void* c, float v) { set(0x432710, c, v); }
inline void brake(void* c, float v) { set(0x432760, c, v); }
inline void left(void* c, float v) { set(0x4327b0, c, v); }
inline void right(void* c, float v) { set(0x432800, c, v); }
inline void clear(void* c) { orig<void(PUX_THISCALL*)(void*)>(0x4328f0)(c); }
inline void horn(void* c, bool on) { orig<void(PUX_THISCALL*)(void*, u32)>(0x4329c0)(c, on ? 1u : 0u); }
#else
inline pux::pue1::vehicle::Car& car_of(void* c) { return *static_cast<pux::pue1::vehicle::Car*>(c); }
inline void throttle(void* c, float v) { pux::pue1::vehicle::set_throttle(car_of(c), v); }
inline void brake(void* c, float v) { pux::pue1::vehicle::set_brake(car_of(c), v); }
inline void left(void* c, float v) { pux::pue1::vehicle::set_left(car_of(c), v); }
inline void right(void* c, float v) { pux::pue1::vehicle::set_right(car_of(c), v); }
inline void clear(void* c) { pux::pue1::vehicle::clear_controls(car_of(c)); }
inline void horn(void* c, bool on) { vehicle_horn_0x4329c0(c, on); }  // message 3 too (7.4: net4's host)
#endif

template <class X>
inline X fabs(X v) { return v < X(0.0f) ? pux::cc::Fpu<X>::neg(v) : v; }  // fabs (only compared)

// What every think method reads from its car first (inlined in each): the
// box (slot 9), the forward axis (the rotation's third row, slot 8 +0x18),
// the speed along it (velocity, slot 11), the position (slot 6) lowered by
// the box's half height (and raised by 0.5 m in three kinds), and that
// position moved ahead by the box's half length through the rooms' portals
// (CcPosition::SetPosAndTracePortals).
struct Sense {
    alignas(8) u8 obb_buf[sizeof(PhOBB)];  // slot 9's PhOBB (not constructed here)
    PhOBB* obb;
    float fx, fy, fz;  // forward
    float speed;
    alignas(4) u8 pos_buf[sizeof(CcPosition)];    // the car's position, y lowered (not constructed)
    alignas(4) u8 ahead_buf[sizeof(CcPosition)];  // its copy, moved ahead
    CcPosition& pos() { return *reinterpret_cast<CcPosition*>(pos_buf); }
    CcPosition& ahead() { return *reinterpret_cast<CcPosition*>(ahead_buf); }
    void done() { obb->PhOBB::~PhOBB(); }  // ~PhOBB (0x43c1b0), at every exit after slot 9
};

// `half`: PT-BR's y = (y - ext.y) + 0.5 (all but DeliveryAI); PUE1 adds none. `xfirst`: the speed
// summed as (vx fx + vy fy) + vz fz (ThunderRaceAI), else (vy fy + vz fz) +
// vx fx.
template <class X>
inline void sense(void* car, Sense& s, bool half, bool xfirst) {
    s.obb = vcall<PhOBB*>(car, 9, reinterpret_cast<PhOBB*>(s.obb_buf));
    alignas(4) u8 rot[sizeof(CcMatrixRot)];
    const CcMatrixRot* r = vcall<CcMatrixRot*>(car, 8, reinterpret_cast<CcMatrixRot*>(rot));
    s.fx = r->m[6], s.fy = r->m[7], s.fz = r->m[8];
    alignas(4) u8 vel[sizeof(CcCoord3d)];
    const CcCoord3d* v = vcall<CcCoord3d*>(car, 11, reinterpret_cast<CcCoord3d*>(vel));
    if (xfirst)
        s.speed = F((X(v->x) * X(s.fx) + X(v->y) * X(s.fy)) + X(v->z) * X(s.fz));
    else
        s.speed = F((X(v->y) * X(s.fy) + X(v->z) * X(s.fz)) + X(v->x) * X(s.fx));
    vcall<CcPosition*>(car, 6, &s.pos());
    CcPosition& p = s.pos();
    const X y = X(p.pos.y) - X(s.obb->ext.y);
    (void)half;  // PUE1 adds no 0.5 in any AI (PT-BR: all but DeliveryAI)
    p.pos.y = F(y);
    CcPosition& a = s.ahead();
    a.pos = p.pos;
    a.room = p.room;
    const X ez = X(s.obb->ext.z);
    const X ax = X(s.fx) * ez, by = X(s.fy) * ez;
    const float cz = F(X(s.fz) * ez);
    CcCoord3d to;
    to.x = F(X(p.pos.x) + ax);
    to.y = F(by + X(p.pos.y));
    to.z = F(X(p.pos.z) + X(cz));
    a.SetPosAndTracePortals(to, 0.0f);
}

// (PT-BR's "gentle" slope test before skipping to the next node: PUE1 has
// none, only the line of sight.)

// A segment from `a` (its room) to `to`, portals followed, no dynamic BSPs:
// true if it hits nothing.
inline bool clear_line(const CcPosition& a, const CcCoord3d& to) {
    PhLine line;
    line.start = a.pos;
    line.room = a.room;
    line.end = to;
    line.follow = true;
    line.dynamic = false;
    return !line.GetBspCollision();
}

// The turn toward a point (dx, dz) with forward (fx, fz): the cosine of the
// angle between them, and left = dx fz < fx dz. Inlined with small
// differences of order; each kind writes its own.

// The target speed's clamp to the car's top speed `max`, then throttle
// (diff > 1.111: diff x 0.18) or brake (diff < -1.111: 0.1 - diff x 0.216)
// (DemoAI, ThunderRaceAI, FormulaAI). The factors are the exe's floats, one
// ulp below the nearest floats to 0.18 and 0.216: 0x43c680 = 0x3e3851eb
// (0.17999999), 0x43c678 = 0x3e5d2f1a (0.21599999); `0.18f` and `0.216f`
// (0x3e3851ec, 0x3e5d2f1b) made the throttle and brake one ulp high.
template <class X>
inline void speed_to(void* car, X tgt, float max, float speed) {
    if (tgt > X(max)) tgt = X(max);  // fcom; and 0x4100; jne
    const X diff = tgt - X(speed);
    if (diff > X(1.1111112f))  // 0x43c684
        throttle(car, F(diff * X(0.17999999f)));  // 0x43c680 (0x3e3851eb)
    else if (!(diff >= X(-1.1111112f)))  // 0x43c67c; PUE1: below or NaN brakes
        brake(car, F(X(0.1f) - diff * X(0.21599999f)));  // 0x43c5b0, 0x43c678 (0x3e5d2f1a)
}

// The steering (DemoAI, ThunderRaceAI, FormulaAI): below the cosine `limit`
// a cubic in it (at least 0, negative to the left), lessened by the vehicle
// type's +0xe4 (weaker above the speed +0x70, down to 0.3 at +0x74) against
// the car's +0x154; < 0 steers left by -2x, else right by 2x (0 with no
// steering factor).
template <class X>
inline void steer(void* car, u8* vt, float cosine, bool to_left, float speed, X limit) {
    X a = X(0.0f);  // 0x43c500
    if (!(X(cosine) >= limit)) {  // PUE1: below or NaN
        const X c = X(cosine);
        a = ((c * X(-464.14001f) + X(1281.33f)) * c - X(1180.84f)) * c + X(363.67801f);  // 0x43c668, 0x43c664, 0x43c660, 0x43c65c
        if (!(a >= X(0.0f))) a = X(0.0f);
        if (to_left) a = pux::cc::Fpu<X>::neg(a);  // fchs
    }
    X e = X(at<float>(vt, 0xe4));
    if (X(speed) > X(at<float>(vt, 0x70))) {  // fcomp; and 0x4100; jne
        X k = X(1.0f) - (X(speed) - X(at<float>(vt, 0x70))) / (X(at<float>(vt, 0x74)) - X(at<float>(vt, 0x70)));
        if (!(k >= X(0.3f))) k = X(0.3f);  // 0x43c620
        e = e * k;
    }
    float s = 0.0f;
    if (!fpu::eq_or_unordered(e, X(0.0f))) {  // PUE1: test ah, 0x40: equal or NaN skips
        s = F((a - (X(1.0f) - e) * X(at<float>(car, 0x154))) / e);
        if (!(s >= 0.0f)) {
            left(car, F(X(s) * X(-2.0f)));  // 0x43c658
            return;
        }
    }
    right(car, F(X(s) + X(s)));
}

// The polynomial target speed for the leg from node a to node b against the
// forward axis (DemoAI, ThunderRaceAI): 8.33 if it turns back (dot < 0),
// else 27.78 r^2 + 8.33 with r = dot^2 / ((ez^2 + ex^2) hl).
template <class X>
inline X leg_speed(const CcCoord3d& a, const CcCoord3d& b, float fx, float fz, float hl) {
    const X ex = X(b.x) - X(a.x), ez = X(b.z) - X(a.z);
    const X dot = X(fz) * ez + ex * X(fx);
    if (!(dot >= X(0.0f))) return X(8.333334f);  // 0x43c694; PUE1: below or NaN
    const X r = dot * dot / ((ez * ez + ex * ex) * X(hl));
    return r * r * X(27.777779f) + X(8.333334f);  // 0x43c690, 0x43c694
}
}  // namespace ai_detail

// ---- Driver --------------------------------------------------------------------

// 0x40a6c0 (game): a Player (0x42afc0, no name, the first free id), a
// computer (+0x18) and ready (+0x1a), at the head of the game's driver list
// +0x1238; +0x8c 0, +0x9c 1.0, +0x84 = +0x88 = 0.
inline void* driver_ctor_0x40a6c0(void* d, Game* g) {
    player_ctor(d, g, nullptr, 0);
    u8* gg = ptr<u8>(d, player::kGame);
    set_vtable(d, vt::driver());
    at<u8>(d, 0x1a) = 1;
    at<u8>(d, 0x18) = 1;
    const u32 head = at<u32>(gg, ai::kGameDrivers);
    at<u32>(d, ai::kNext) = head;
    if (head) set_ptr(ptr<u8>(d, ai::kNext), ai::kPrev, d);
    at<u32>(d, ai::kPrev) = 0;
    set_ptr(ptr<u8>(d, player::kGame), ai::kGameDrivers, d);
    at<u8>(d, ai::kBumped) = 0;
    at<u32>(d, ai::kHorn) = 0x3f800000;  // 1.0
    at<u32>(d, ai::kGoal) = 0;
    at<u32>(d, ai::kMove) = 0;
    return d;
}

// 0x40a790: the destructor body: out of the driver list, then the Player's
// (0x42b1a0).
inline void driver_dtor_0x40a790(void* d) {
    set_vtable(d, vt::driver());
    if (u8* n = ptr<u8>(d, ai::kNext)) at<u32>(n, ai::kPrev) = at<u32>(d, ai::kPrev);
    if (u8* p = ptr<u8>(d, ai::kPrev))
        at<u32>(p, ai::kNext) = at<u32>(d, ai::kNext);
    else
        at<u32>(ptr<u8>(d, player::kGame), ai::kGameDrivers) = at<u32>(d, ai::kNext);
    player_dtor(d);
}
// 0x40a730 (slot 0): the scalar deleting destructor (the dtor inlined).
inline void* PUX_THISCALL driver_vdelete_0x40a730(void* d, u32 flags) {
    driver_dtor_0x40a790(d);
    if (flags & 1) ::operator delete(d);
    return d;
}

namespace ai_detail {
// Another player (not d) has this character (+0x3c) or vehicle type (+0x40).
inline bool taken(void* d, unsigned off, void* what) {
    Game* g = game_of(d);
    for (u8* p = game_next_player_0x41c110(g, nullptr); p; p = game_next_player_0x41c110(game_of(d), p)) {
        if (p == d) continue;
        if (ptr<void>(p, off) == what) return true;
    }
    return false;
}
inline bool vtype_free(void* d, u8* t) {
    return vehicletype_loaded_0x431510(t) && !at<u8>(t, 0x11) && !taken(d, player::kVehicleType, t);
}
}  // namespace ai_detail

// 0x40a7d0: the characters no other player has.
inline int32_t driver_free_characters_0x40a7d0(void* d) {
    int32_t n = 0;
    for (u8* c = game_next_character_0x41c180(ai_detail::game_of(d), nullptr); c; c = game_next_character_0x41c180(ai_detail::game_of(d), c))
        if (!ai_detail::taken(d, player::kCharacter, c)) ++n;
    return n;
}
// 0x40a830 (n): the n-th of them, or 0.
inline u8* driver_free_character_0x40a830(void* d, int32_t n) {
    for (u8* c = game_next_character_0x41c180(ai_detail::game_of(d), nullptr); c; c = game_next_character_0x41c180(ai_detail::game_of(d), c)) {
        if (ai_detail::taken(d, player::kCharacter, c)) continue;
        if (n-- == 0) return c;
    }
    return nullptr;
}
// 0x40a8a0: the vehicle types loaded (0x431510), not flagged (+0x11, the
// bus?) and no other player's.
inline int32_t driver_free_vehicle_types_0x40a8a0(void* d) {
    int32_t n = 0;
    for (u8* t = game_next_vehicle_type_0x41c1a0(ai_detail::game_of(d), nullptr); t; t = game_next_vehicle_type_0x41c1a0(ai_detail::game_of(d), t))
        if (ai_detail::vtype_free(d, t)) ++n;
    return n;
}
// 0x40a910 (n): the n-th of them, or 0.
inline u8* driver_free_vehicle_type_0x40a910(void* d, int32_t n) {
    for (u8* t = game_next_vehicle_type_0x41c1a0(ai_detail::game_of(d), nullptr); t; t = game_next_vehicle_type_0x41c1a0(ai_detail::game_of(d), t)) {
        if (!ai_detail::vtype_free(d, t)) continue;
        if (n-- == 0) return t;
    }
    return nullptr;
}

// 0x40a990: the driver's character and vehicle type, when it has none or
// shares one with another player: a random free one (rand % count), else a
// random one of all; the character's name (+0xc) becomes the driver's
// (+0x28, freed and _strdup'ed). (The counting and picking loops of
// 0x40a7d0..0x40a910 inlined.)
inline void driver_setup_0x40a990(void* d) {
    using namespace ai_detail;
    if (taken(d, player::kCharacter, ptr<void>(d, player::kCharacter)) || !at<u32>(d, player::kCharacter)) {
        const int32_t n = driver_free_characters_0x40a7d0(d);
        u8* c;
        if (n) {
            const int32_t r = crt::rand() % n;
            c = driver_free_character_0x40a830(d, r);
            set_ptr(d, player::kCharacter, c);
        } else {
            const int32_t cnt = int32_t(game_count_characters_0x41c230(game_of(d)));
            const int32_t r = crt::rand() % cnt;
            c = game_character_0x41c250(game_of(d), r);
            set_ptr(d, player::kCharacter, c);
        }
        crt::free(ptr<void>(d, player::kName));
        set_ptr(d, player::kName, crt::strdup(ptr<char>(ptr<u8>(d, player::kCharacter), 0xc)));
    }
    if (!taken(d, player::kVehicleType, ptr<void>(d, player::kVehicleType)) && at<u32>(d, player::kVehicleType)) return;
    const int32_t n = driver_free_vehicle_types_0x40a8a0(d);
    if (n) {
        const int32_t r = crt::rand() % n;
        set_ptr(d, player::kVehicleType, driver_free_vehicle_type_0x40a910(d, r));
    } else {
        const int32_t cnt = int32_t(game_count_vehicle_types_0x41c2c0(game_of(d)));
        const int32_t r = crt::rand() % cnt;
        set_ptr(d, player::kVehicleType, game_vehicle_type_0x41c2e0(game_of(d), r));
    }
}

// 0x40ac00 (slot 5, an object): unless already bumped, when the car is
// nearly stopped (|v . forward| < 5.6) and the object's point (+0x74..+0x7c)
// lies more ahead or behind than aside (in the car's frame, the box's half
// length less 0.3 against its half width): bumped (+0x8c), the way to it in
// +0x90, and the manoeuvre back to 1 (decide).
template <class X>
void PUX_THISCALL driver_bump_0x40ac00(void* d, void* o) {
    using namespace ai_detail;
    if (at<u8>(d, ai::kBumped)) return;
    alignas(4) u8 vb[sizeof(CcCoord3d)];
    const CcCoord3d* v = vcall<CcCoord3d*>(car(d), 11, reinterpret_cast<CcCoord3d*>(vb));
    alignas(4) u8 rb[sizeof(CcMatrixRot)];
    CcMatrixRot* r = vcall<CcMatrixRot*>(car(d), 8, reinterpret_cast<CcMatrixRot*>(rb));
    const X fwd = (X(v->z) * X(r->m[8]) + X(v->y) * X(r->m[7])) + X(r->m[6]) * X(v->x);
    if (fabs(fwd) >= X(5.6f)) return;  // 0x43c624; PUE1: test ah, 1; je: below or NaN go on (PT-BR jp: below only)
    alignas(4) u8 pb[sizeof(CcPosition)];
    const CcPosition* p = vcall<CcPosition*>(car(d), 6, reinterpret_cast<CcPosition*>(pb));
    const float dx = F(X(at<float>(o, 0x74)) - X(p->pos.x));
    const float dy = F(X(at<float>(o, 0x78)) - X(p->pos.y));
    const float dz = F(X(at<float>(o, 0x7c)) - X(p->pos.z));
    f(d, 0x90) = dx, f(d, 0x94) = dy, f(d, 0x98) = dz;
    alignas(8) u8 ob[sizeof(PhOBB)];
    PhOBB* obb = vcall<PhOBB*>(car(d), 9, reinterpret_cast<PhOBB*>(ob));
    const CcCoord3d ext = obb->ext;
    obb->PhOBB::~PhOBB();
    r->Invert();
    const float* m = r->m;
    const X lz = (X(dy) * X(m[5]) + X(m[2]) * X(dx)) + X(m[8]) * X(dz);
    const X lx = (X(dy) * X(m[3]) + X(m[0]) * X(dx)) + X(m[6]) * X(dz);
    const X side = fabs(lz * X(ext.x));
    const X ahead = fabs((X(ext.z) - X(0.3f)) * lx);  // 0x43c620
    if (ahead >= side) return;  // fcompp; PUE1: test ah, 1; je: below or NaN go on
    at<u8>(d, ai::kBumped) = 1;
    at<u32>(d, ai::kMove) = 1;
}

// 0x40ada0 (slot 6, another body): unless already bumped, the way to it in
// +0x90; closing on it slower than 1.389 (5 km/h): bumped, manoeuvre 1;
// faster than 4.167 with the horn timer at 0: the horn (0x4329c0), and the
// timer set to rand / 1,000,000 (an integer division: always 0) x 1e-5 + 5.
template <class X>
void PUX_THISCALL driver_touch_0x40ada0(void* d, void* o) {
    using namespace ai_detail;
    if (at<u8>(d, ai::kBumped)) return;
    alignas(4) u8 vb[sizeof(CcCoord3d)];
    const CcCoord3d* v = vcall<CcCoord3d*>(car(d), 11, reinterpret_cast<CcCoord3d*>(vb));
    alignas(4) u8 pb[sizeof(CcPosition)];
    const CcPosition* p = vcall<CcPosition*>(car(d), 6, reinterpret_cast<CcPosition*>(pb));
    alignas(4) u8 qb[sizeof(CcPosition)];
    const CcPosition* q = vcall<CcPosition*>(o, 6, reinterpret_cast<CcPosition*>(qb));
    f(d, 0x90) = F(X(q->pos.x) - X(p->pos.x));
    f(d, 0x94) = F(X(q->pos.y) - X(p->pos.y));
    f(d, 0x98) = F(X(q->pos.z) - X(p->pos.z));
    const X s = (X(v->y) * X(f(d, 0x94)) + X(v->z) * X(f(d, 0x98))) + X(v->x) * X(f(d, 0x90));
    if (!(s >= X(1.3888890f))) {  // 0x43c62c; PUE1: test ah, 1; je: slower or NaN (PT-BR: jp)
        at<u8>(d, ai::kBumped) = 1;
        at<u32>(d, ai::kMove) = 1;
        return;
    }
    if (!(s > X(4.166667f))) return;  // 0x43c628
    if (!fpu::eq_or_unordered(f(d, ai::kHorn), 0.0f)) return;  // PUE1: test ah, 0x40 (PT-BR: 0x44; jp)
    horn(car(d), true);
    const int32_t r = crt::rand();
    const i64 q64 = i64(r) / 1000000;  // _alldiv (0x43b970)
    f(d, ai::kHorn) = F(X(q64) * X(1e-5) + X(5.0f));  // 0x43c528 (double), 0x43c568
}

// ---- ThunderRaceAI ---------------------------------------------------------------

// 0x40af50 (slot 3): reset: +0x84 2, +0x88 1, +0xbc 15, +0xc0 = +0xc4 = 0.
inline void PUX_THISCALL thunderai_reset_0x40af50(void* d) {
    at<u32>(d, ai::kGoal) = 2;
    at<u32>(d, ai::kMove) = 1;
    at<u32>(d, 0xbc) = 0x41700000;  // 15.0
    at<u32>(d, 0xc0) = 0;
    at<u32>(d, 0xc4) = 0;
}
// 0x40aed0 (game). (+0xa0..+0xb8 are not set: +0xb8 is compared before it
// is first written, 0x40b0c6.)
inline void* thunderai_ctor_0x40aed0(void* d, Game* g) {
    driver_ctor_0x40a6c0(d, g);
    set_vtable(d, vt::thunderai());
    at<u32>(d, 0xc0) = 0;
    at<u32>(d, 0xc4) = 0;
    at<u32>(d, ai::kGoal) = 2;
    at<u32>(d, ai::kMove) = 1;
    at<u32>(d, 0xbc) = 0x41700000;  // 15.0
    return d;
}
// 0x40af20 (slot 0).
inline void* PUX_THISCALL thunderai_vdelete_0x40af20(void* d, u32 flags) {
    set_vtable(d, vt::thunderai());
    driver_dtor_0x40a790(d);
    if (flags & 1) ::operator delete(d);
    return d;
}

// 0x40af80 (slot 4, dt): Thunder Race. Every frame: controls cleared, the
// sense (ahead point), the node nearest it (+0xa4; asked twice if -1). With
// the bomb (player +0x48): every 3 s the nearest other car (a computer
// driver's at 1.5x the distance) becomes the quarry (+0xb8); the route to
// the node nearest it, skipping a node when the next is in sight and not
// steep; straight at the car when it is in sight. Without: the car with the
// bomb (0x42ced0) seen from the car's position resets +0xbc and its place
// (+0xac); for 15 s after, flee: from the current node the neighbour whose
// direction best opposes the bomb's and agrees with the forward axis; then
// wander to random nodes. Then the drive (DemoAI's manoeuvres; timers +0xc4).
template <class X>
void PUX_THISCALL thunderai_think_0x40af80(void* d, float dt) {
    using namespace ai_detail;
    if (!car(d)) return;
    clear(car(d));
    u8* tw = town_of(d);
    void* gr = ptr<void>(tw, town::kGraph);
    if (!at<u32>(gr, aigraph::kCount)) return;
    Sense s;
    sense<X>(car(d), s, true, true);
    CcPosition& ah = s.ahead();
    at<int32_t>(d, 0xa4) = pathfinder_nearest_0x40e1b0<X>(gr, &ah.pos);
    // (PUE1 asks once: no PT-BR second try when -1)
    float dx, dy, dz;  // the way, each a float (v178, v174, v170)
    auto toward = [&](const CcCoord3d& p) {
        dx = F(X(p.x) - X(ah.pos.x));
        dy = F(X(p.y) - X(ah.pos.y));
        dz = F(X(p.z) - X(ah.pos.z));
    };
    if (at<u32>(d, 0x48)) {
        if (at<u32>(d, ai::kGoal) != 7) at<u32>(d, 0xc0) = 0x40c00000;  // 6.0
        const X t = X(dt) + X(f(d, 0xc0));
        at<u32>(d, ai::kGoal) = 7;
        f(d, 0xc0) = F(t);
        if (t > X(3.0f)) {  // 0x43c55c
            float best = kFltMax;
            u8* quarry = nullptr;
            for (u8* c = town_next_car_0x42d140(tw, nullptr); c; c = town_next_car_0x42d140(tw, c)) {
                if (c == car(d)) continue;
                alignas(4) u8 qb[sizeof(CcPosition)];
                const CcPosition* q = vcall<CcPosition*>(c, 6, reinterpret_cast<CcPosition*>(qb));
                const X ex = X(q->pos.x) - X(ah.pos.x), ey = X(q->pos.y) - X(ah.pos.y), ez = X(q->pos.z) - X(ah.pos.z);
                X d2 = (ez * ez + ey * ey) + ex * ex;
                if (at<u8>(ptr<u8>(c, 0xf4), 0x18)) d2 = d2 * X(2.25f);  // 0x43c6a8
                if (!(d2 >= X(best))) {
                    best = F(d2);
                    quarry = c;
                }
            }
            if (ptr<u8>(d, 0xb8) != quarry) {
                set_ptr(d, 0xb8, quarry);
                at<u32>(d, 0xc0) = 0;
            }
        }
        {
            alignas(4) u8 qb[sizeof(CcPosition)];
            const CcPosition* q = vcall<CcPosition*>(ptr<u8>(d, 0xb8), 6, reinterpret_cast<CcPosition*>(qb));
            at<int32_t>(d, 0xa0) = pathfinder_nearest_0x40e1b0<X>(gr, &q->pos);
        }
        at<int32_t>(d, 0xa8) = pathfinder_next_0x40e170(gr, at<int32_t>(d, 0xa4), at<int32_t>(d, 0xa0));
        if (at<int32_t>(d, 0xa4) != at<int32_t>(d, 0xa8)) {
            if (clear_line(ah, *aigraph_pos_0x40de40(gr, at<int32_t>(d, 0xa8)))) {
                at<int32_t>(d, 0xa4) = at<int32_t>(d, 0xa8);
                at<int32_t>(d, 0xa8) = pathfinder_next_0x40e170(gr, at<int32_t>(d, 0xa8), at<int32_t>(d, 0xa0));
            }
        }
        alignas(4) u8 qb[sizeof(CcPosition)];
        const CcPosition* q = vcall<CcPosition*>(ptr<u8>(d, 0xb8), 6, reinterpret_cast<CcPosition*>(qb));
        if (clear_line(ah, q->pos)) {
            alignas(4) u8 q2b[sizeof(CcPosition)];
            toward(vcall<CcPosition*>(ptr<u8>(d, 0xb8), 6, reinterpret_cast<CcPosition*>(q2b))->pos);
        } else {
            toward(*aigraph_pos_0x40de40(gr, at<int32_t>(d, 0xa4)));
        }
    } else {
        if (u8* b = town_find_car_0x42ced0(tw)) {
            // From the car's own (lowered) position and room.
            alignas(4) u8 qb[sizeof(CcPosition)];
            const CcPosition* q = vcall<CcPosition*>(b, 6, reinterpret_cast<CcPosition*>(qb));
            if (clear_line(s.pos(), q->pos)) {
                alignas(4) u8 q2b[sizeof(CcPosition)];
                const CcPosition* q2 = vcall<CcPosition*>(b, 6, reinterpret_cast<CcPosition*>(q2b));
                at<u32>(d, 0xbc) = 0;
                at<CcCoord3d>(d, 0xac) = q2->pos;
            }
        }
        const X t = X(dt) + X(f(d, 0xbc));
        f(d, 0xbc) = F(t);
        if (!(t >= X(15.0f))) {  // 0x43c6a4; PUE1: below or NaN flees
            at<u32>(d, ai::kGoal) = 8;
            const CcCoord3d& p = *aigraph_pos_0x40de40(gr, at<int32_t>(d, 0xa4));
            float ax = F(X(p.x) - X(f(d, 0xac)));
            float ay = F(X(p.y) - X(f(d, 0xb0)));
            float az = F(X(p.z) - X(f(d, 0xb4)));
            {
                const X l = (X(az) * X(az) + X(ay) * X(ay)) + X(ax) * X(ax);
                if (!fpu::eq_or_unordered(l, X(1.0f))) {  // PUE1: test ah, 0x40: equal or NaN skips
                    const X inv = X(1.0f) / pux::cc::Fpu<X>::sqrt(l);
                    ax = F(X(ax) * inv);
                    ay = F(X(ay) * inv);
                    az = F(X(az) * inv);
                }
            }
            float best = 0.0f;
            for (u8* e = ptr<u8>(aigraph::adj(gr, at<int32_t>(d, 0xa4)), 0); e; e = ptr<u8>(e, 0)) {
                const CcCoord3d& q = *aigraph_pos_0x40de40(gr, at<int32_t>(e, 4));
                float ux = F(X(q.x) - X(p.x));
                float uy = F(X(q.y) - X(p.y));
                const float uz = F(X(q.z) - X(p.z));
                const X l = (X(uz) * X(uz) + X(uy) * X(uy)) + X(ux) * X(ux);
                X nz;
                if (fpu::eq_or_unordered(l, X(1.0f))) {
                    nz = X(uz);
                } else {
                    const X inv = X(1.0f) / pux::cc::Fpu<X>::sqrt(l);
                    ux = F(X(ux) * inv);
                    uy = F(X(uy) * inv);
                    nz = inv * X(uz);
                }
                const X away = ((X(az) * nz + X(uy) * X(ay)) + X(ux) * X(ax));
                const X k = away + away;
                const X fw = (X(ux) * X(s.fx) + X(uy) * X(s.fy)) + nz * X(s.fz);
                const X score = (k + fw) + X(4.0f);  // 0x43c508
                if (score > X(best)) {
                    at<int32_t>(d, 0xa8) = at<int32_t>(e, 4);
                    best = F(score);
                }
            }
            if (clear_line(ah, *aigraph_pos_0x40de40(gr, at<int32_t>(d, 0xa8))))
                at<int32_t>(d, 0xa4) = at<int32_t>(d, 0xa8);
        } else {
            if (at<u32>(d, ai::kGoal) != 9 || at<int32_t>(d, 0xa4) == at<int32_t>(d, 0xa0)) {
                const int32_t n = at<int32_t>(gr, aigraph::kCount);
                at<int32_t>(d, 0xa0) = crt::rand() % n;
            }
            at<u32>(d, ai::kGoal) = 9;
            at<int32_t>(d, 0xa8) = pathfinder_next_0x40e170(gr, at<int32_t>(d, 0xa4), at<int32_t>(d, 0xa0));
            if (clear_line(ah, *aigraph_pos_0x40de40(gr, at<int32_t>(d, 0xa8)))) {
                at<int32_t>(d, 0xa4) = at<int32_t>(d, 0xa8);
                at<int32_t>(d, 0xa8) = pathfinder_next_0x40e170(gr, at<int32_t>(d, 0xa8), at<int32_t>(d, 0xa0));
            }
        }
        toward(*aigraph_pos_0x40de40(gr, at<int32_t>(d, 0xa4)));
    }

    // 0x40b940: the turn.
    const float dist = F(pux::cc::Fpu<X>::sqrt((X(dy) * X(dy) + X(dz) * X(dz)) + X(dx) * X(dx)));
    const float hl = F(X(s.fz) * X(s.fz) + X(s.fx) * X(s.fx));
    const X dot = X(s.fz) * X(dz) + X(s.fx) * X(dx);
    const float cosine = F(dot / pux::cc::Fpu<X>::sqrt((X(dz) * X(dz) + X(dx) * X(dx)) * X(hl)));
    bool lft = !(X(s.fz) * X(dx) >= X(dz) * X(s.fx));  // PUE1: below or NaN
    u8* vt = vtype_of(d);
    if (at<u32>(d, ai::kMove) == 1) {
        if (at<u8>(d, ai::kBumped)) {
            at<u8>(d, ai::kBumped) = 0;
            const X b = (X(s.fy) * X(f(d, 0x94)) + X(s.fz) * X(f(d, 0x98))) + X(s.fx) * X(f(d, 0x90));
            if (!(b >= X(0.0f)))
                at<u32>(d, ai::kMove) = 2;
            else
                at<u32>(d, ai::kMove) = cosine > 0.8f ? 4 : 3;  // 0x43c6a0
        } else {
            at<u32>(d, ai::kMove) = cosine > -0.5f ? 2 : 3;  // 0x43c69c
        }
    }
    if (at<u32>(d, ai::kMove) == 2) {
        X tgt;
        if (at<int32_t>(d, 0xa4) == at<int32_t>(d, 0xa0) || at<int32_t>(d, 0xa4) == at<int32_t>(d, 0xa8))
            tgt = X(22.222223f);  // 0x43c698
        else
            tgt = leg_speed<X>(*aigraph_pos_0x40de40(gr, at<int32_t>(d, 0xa4)), *aigraph_pos_0x40de40(gr, at<int32_t>(d, 0xa8)), s.fx,
                               s.fz, hl);
        tgt = tgt + (X(dist) * X(0.022222223f) + X(0.8333334f)) * X(dist);  // 0x43c68c, 0x43c688
        speed_to<X>(car(d), tgt, at<float>(vt, 0x6c), s.speed);
        steer<X>(car(d), vt, cosine, lft, s.speed, X(0.996));  // 0x43c670 (double)
    }
    if (at<u32>(d, ai::kMove) == 3) {
        if (X(cosine) > X(0.8)) {  // 0x43c650 (double)
            at<u32>(d, ai::kMove) = 2;
        } else {
            brake(car(d), 1.0f);
            if (!(s.speed >= 0.0f)) lft = !lft;
            if (lft) left(car(d), 1.0f);
            else right(car(d), 1.0f);
        }
    }
    if (at<u32>(d, ai::kMove) == 4) {
        const X t = X(dt) + X(f(d, 0xc4));
        f(d, 0xc4) = F(t);
        if (t > X(1.0f)) {
            at<u32>(d, 0xc4) = 0;
            at<u32>(d, ai::kMove) = 5;
        } else {
            brake(car(d), 0.8f);  // 0x3f4ccccd
            if (!(s.speed >= 0.0f)) lft = !lft;
            if (lft) right(car(d), 1.0f);
            else left(car(d), 1.0f);
        }
    }
    if (at<u32>(d, ai::kMove) == 5) {
        const X t = X(dt) + X(f(d, 0xc4));
        f(d, 0xc4) = F(t);
        if (t > X(0.8f)) {  // 0x43c6a0
            at<u32>(d, 0xc4) = 0;
            at<u32>(d, ai::kMove) = 2;
        } else {
            brake(car(d), 0.8f);
        }
    }
    s.done();
}

// ---- DemoAI ------------------------------------------------------------------------

// 0x40bd60 (slot 3): reset: +0x84 2, +0x88 1, +0xb8 = +0xbc = 0.
inline void PUX_THISCALL demoai_reset_0x40bd60(void* d) {
    at<u32>(d, ai::kGoal) = 2;
    at<u32>(d, ai::kMove) = 1;
    at<u32>(d, 0xb8) = 0;
    at<u32>(d, 0xbc) = 0;
}
// 0x40bcf0 (game). (+0xac..+0xb4, the place it was at, are not set: the
// first think compares the car's position with them, 0x40c088.)
inline void* demoai_ctor_0x40bcf0(void* d, Game* g) {
    driver_ctor_0x40a6c0(d, g);
    set_vtable(d, vt::demoai());
    at<u32>(d, 0xb8) = 0;
    at<u32>(d, 0xbc) = 0;
    at<u32>(d, ai::kGoal) = 2;
    at<u32>(d, ai::kMove) = 1;
    return d;
}
// 0x40bd30 (slot 0).
inline void* PUX_THISCALL demoai_vdelete_0x40bd30(void* d, u32 flags) {
    set_vtable(d, vt::demoai());
    driver_dtor_0x40a790(d);
    if (flags & 1) ::operator delete(d);
    return d;
}
// 0x40bd90: a random free character (its name the driver's) and vehicle
// type, else random ones of all (0x40a7d0..0x40a910).
inline void demoai_setup_0x40bd90(void* d) {
    using namespace ai_detail;
    const int32_t n = driver_free_characters_0x40a7d0(d);
    if (n) {
        const int32_t r = crt::rand() % n;
        set_ptr(d, player::kCharacter, driver_free_character_0x40a830(d, r));
    } else {
        const int32_t cnt = int32_t(game_count_characters_0x41c230(game_of(d)));
        const int32_t r = crt::rand() % cnt;
        set_ptr(d, player::kCharacter, game_character_0x41c250(game_of(d), r));
    }
    crt::free(ptr<void>(d, player::kName));
    set_ptr(d, player::kName, crt::strdup(ptr<char>(ptr<u8>(d, player::kCharacter), 0xc)));
    const int32_t m = driver_free_vehicle_types_0x40a8a0(d);
    if (m) {
        const int32_t r = crt::rand() % m;
        set_ptr(d, player::kVehicleType, driver_free_vehicle_type_0x40a910(d, r));
    } else {
        const int32_t cnt = int32_t(game_count_vehicle_types_0x41c2c0(game_of(d)));
        const int32_t r = crt::rand() % cnt;
        set_ptr(d, player::kVehicleType, game_vehicle_type_0x41c2e0(game_of(d), r));
    }
}

// 0x40be50 (slot 4, dt): the attract demo: drives to the node nearest a
// random pickup point (+0x84 2: choose, 6: going), a new one on arrival or
// after 6 s within 7 m of one place (+0xac, +0xb8); the route skips a node
// when the next is in sight and not steep. Manoeuvre timer +0xbc.
template <class X>
void PUX_THISCALL demoai_think_0x40be50(void* d, float dt) {
    using namespace ai_detail;
    if (!car(d)) return;
    clear(car(d));
    void* gr = graph_of(d);
    if (!at<u32>(gr, aigraph::kCount)) return;
    Sense s;
    sense<X>(car(d), s, true, false);
    const CcPosition& p = s.pos();
    CcPosition& ah = s.ahead();
    {
        const X ex = X(p.pos.x) - X(f(d, 0xac)), ey = X(p.pos.y) - X(f(d, 0xb0)), ez = X(p.pos.z) - X(f(d, 0xb4));
        if ((ez * ez + ey * ey) + ex * ex > X(49.0f)) {  // 0x43c6d4
            f(d, 0xac) = p.pos.x;
            f(d, 0xb0) = p.pos.y;
            at<u32>(d, 0xb8) = 0;
            f(d, 0xb4) = p.pos.z;
        } else {
            f(d, 0xb8) = F(X(dt) + X(f(d, 0xb8)));
        }
    }
    if (f(d, 0xb8) > 6.0f) {  // 0x43c6d0
        at<u32>(d, 0xb8) = 0;
        at<u32>(d, ai::kGoal) = 2;
    }
    if (at<u32>(d, ai::kGoal) == 6 && at<int32_t>(d, 0xa4) == at<int32_t>(d, 0xa0)) at<u32>(d, ai::kGoal) = 2;
    if (at<u32>(d, ai::kGoal) == 2) {
        u8* tw = town_of(d);
        const int32_t n = int32_t(town_count_pickups_0x42cfd0(tw));
        if (n) {
            at<u32>(d, ai::kGoal) = 6;
            const int32_t r = crt::rand() % n;
            at<int32_t>(d, 0xa0) = pathfinder_nearest_0x40e1b0<X>(ptr<void>(tw, town::kGraph), marker_pos_0x4301a0(town_pickup_0x42d000(tw, r)));
        }
    }
    at<int32_t>(d, 0xa4) = pathfinder_nearest_0x40e1b0<X>(gr, &ah.pos);
    // (PUE1 asks once: no PT-BR second try when -1)
    at<int32_t>(d, 0xa8) = pathfinder_next_0x40e170(gr, at<int32_t>(d, 0xa4), at<int32_t>(d, 0xa0));
    if (clear_line(ah, *aigraph_pos_0x40de40(gr, at<int32_t>(d, 0xa8)))) {
        at<int32_t>(d, 0xa4) = at<int32_t>(d, 0xa8);
        at<int32_t>(d, 0xa8) = pathfinder_next_0x40e170(gr, at<int32_t>(d, 0xa8), at<int32_t>(d, 0xa0));
    }
    // 0x40c335: the turn toward the current node.
    const CcCoord3d& q = *aigraph_pos_0x40de40(gr, at<int32_t>(d, 0xa4));
    const X dx = X(q.x) - X(ah.pos.x), dy = X(q.y) - X(ah.pos.y), dz = X(q.z) - X(ah.pos.z);
    bool lft = true;
    // PUE1 (0x40c1b0..), as DeliveryAI's turn: dz stored as a float (fst), and dz * F(dz)
    // and dx * dx too (PT-BR keeps all three unrounded).
    const float dzf = F(dz);
    const float zz = F(dz * X(dzf)), xx = F(dx * dx);
    const float dist = F(pux::cc::Fpu<X>::sqrt((dy * dy + X(xx)) + X(zz)));
    const float hl = F(X(s.fz) * X(s.fz) + X(s.fx) * X(s.fx));
    const X dot = X(dzf) * X(s.fz) + dx * X(s.fx);
    const float cosine = F(dot / pux::cc::Fpu<X>::sqrt((X(xx) + X(zz)) * X(hl)));
    if (dx * X(s.fz) >= X(dzf) * X(s.fx)) lft = false;  // PUE1: test ah, 1; jne: below or NaN keeps left
    u8* vt = vtype_of(d);
    if (at<u32>(d, ai::kMove) == 1) {
        if (at<u8>(d, ai::kBumped)) {
            at<u8>(d, ai::kBumped) = 0;
            const X b = (X(s.fy) * X(f(d, 0x94)) + X(s.fz) * X(f(d, 0x98))) + X(s.fx) * X(f(d, 0x90));
            if (!(b >= X(0.0f)))
                at<u32>(d, ai::kMove) = 2;
            else
                at<u32>(d, ai::kMove) = cosine > 0.8f ? 4 : 3;
        } else {
            at<u32>(d, ai::kMove) = cosine > -0.5f ? 2 : 3;
        }
    }
    if (at<u32>(d, ai::kMove) == 2) {
        X tgt;
        if (at<int32_t>(d, 0xa4) == at<int32_t>(d, 0xa0) || at<int32_t>(d, 0xa4) == at<int32_t>(d, 0xa8))
            tgt = X(22.222223f);  // 0x43c698
        else
            tgt = leg_speed<X>(*aigraph_pos_0x40de40(gr, at<int32_t>(d, 0xa4)), *aigraph_pos_0x40de40(gr, at<int32_t>(d, 0xa8)), s.fx,
                               s.fz, hl);
        tgt = tgt + (X(dist) * X(0.022222223f) + X(0.8333334f)) * X(dist);
        speed_to<X>(car(d), tgt, at<float>(vt, 0x6c), s.speed);
        steer<X>(car(d), vt, cosine, lft, s.speed, X(0.99));  // 0x43c6c8 (double)
    }
    if (at<u32>(d, ai::kMove) == 3) {
        if (X(cosine) > X(0.8)) {  // 0x43c650 (double)
            at<u32>(d, ai::kMove) = 2;
        } else {
            brake(car(d), 1.0f);
            if (!(s.speed >= 0.0f)) lft = !lft;  // kept
            if (lft) left(car(d), 1.0f);
            else right(car(d), 1.0f);
        }
    }
    if (at<u32>(d, ai::kMove) == 4) {
        const X t = X(dt) + X(f(d, 0xbc));
        f(d, 0xbc) = F(t);
        if (t > X(1.0f)) {
            at<u32>(d, 0xbc) = 0;
            at<u32>(d, ai::kMove) = 5;
        } else {
            brake(car(d), 0.8f);
            const bool l = !(s.speed >= 0.0f) ? !lft : lft;  // not kept
            if (l) right(car(d), 1.0f);
            else left(car(d), 1.0f);
        }
    }
    if (at<u32>(d, ai::kMove) == 5) {
        const X t = X(dt) + X(f(d, 0xbc));
        f(d, 0xbc) = F(t);
        if (t > X(0.8f)) {
            at<u32>(d, 0xbc) = 0;
            at<u32>(d, ai::kMove) = 2;
        } else {
            brake(car(d), 0.8f);
        }
    }
    s.done();
}

// ---- DeliveryAI ----------------------------------------------------------------------

// 0x40c720 (slot 3): reset: nodes -1, timers 0, +0x84 2, +0x88 1, the brake
// strength 1.0 or, when +0x2a4 is 3, the setting game +0x1228 -> +0x28 ->
// +0x2c.
inline void PUX_THISCALL deliveryai_reset_0x40c720(void* d) {
    at<int32_t>(d, 0xa4) = -1;
    at<int32_t>(d, 0xa8) = -1;
    at<int32_t>(d, 0xac) = -1;
    at<u32>(d, ai::kGoal) = 2;
    at<u32>(d, 0xb4) = 0;
    at<u32>(d, ai::kHorn) = 0;
    u8* g = ptr<u8>(d, player::kGame);
    at<u32>(d, ai::kMove) = 1;
    at<u32>(d, 0xb0) = 0x3f800000;  // 1.0
    if (at<u32>(g, 0x2a4) == 3) at<u32>(d, 0xb0) = at<u32>(exe::ptr<u8>(at<u32>(ptr<u8>(g, 0x1220), 0x28)), 0x2c);  // (+0x28: an address in .data)
}
// 0x40c670 (game): the same fields as the reset.
inline void* deliveryai_ctor_0x40c670(void* d, Game* g) {
    driver_ctor_0x40a6c0(d, g);
    set_vtable(d, vt::deliveryai());
    at<int32_t>(d, 0xa4) = -1;
    at<int32_t>(d, 0xa8) = -1;
    at<int32_t>(d, 0xac) = -1;
    at<u32>(d, 0xb4) = 0;
    at<u32>(d, ai::kHorn) = 0;
    u8* gg = ptr<u8>(d, player::kGame);
    at<u32>(d, ai::kGoal) = 2;
    at<u32>(d, ai::kMove) = 1;
    at<u32>(d, 0xb0) = 0x3f800000;
    if (at<u32>(gg, 0x2a4) == 3) at<u32>(d, 0xb0) = at<u32>(exe::ptr<u8>(at<u32>(ptr<u8>(gg, 0x1220), 0x28)), 0x2c);
    return d;
}
// 0x40c6f0 (slot 0).
inline void* PUX_THISCALL deliveryai_vdelete_0x40c6f0(void* d, u32 flags) {
    set_vtable(d, vt::deliveryai());
    driver_dtor_0x40a790(d);
    if (flags & 1) ::operator delete(d);
    return d;
}
// 0x40cac0: a new choice of target, unless going to refuel (+0x84 5)
// (on a package collected or delivered: package.h).
inline void deliveryai_retarget_0x40cac0(void* d) {
    if (at<u32>(d, ai::kGoal) != 5) at<u32>(d, ai::kGoal) = 2;
}

// 0x40c780 (point, &target, &best): the nearest package lying in the town
// (no carrier +0xf8) of the kind the car takes (its type's +0x11 equal to
// the car's +0x160), by squared distance strictly below *best: *best, and
// *target its position (slot 7); true if one was.
template <class X>
bool deliveryai_nearest_package_0x40c780(void* d, const CcCoord3d* p, CcCoord3d** target, float* best) {
    using namespace ai_detail;
    bool found = false;
    for (u8* k = town_next_package_0x42d200(town_of(d), nullptr); k; k = town_next_package_0x42d200(town_of(d), k)) {
        if (at<u32>(k, 0xf8)) continue;
        const bool special = at<u8>(ptr<u8>(k, 0x114), 0x11) != 0;
        if (at<u8>(car(d), 0x160) ? special : !special) continue;
        CcCoord3d* q = vcall<CcCoord3d*>(k, 7);
        const X ex = X(q->x) - X(p->x), ey = X(q->y) - X(p->y), ez = X(q->z) - X(p->z);
        const X d2 = (ez * ez + ey * ey) + ex * ex;
        if (!(d2 >= X(*best))) {  // PUE1: test ah, 1; je: below or NaN (PT-BR: jp)
            found = true;
            *best = F(d2);
            *target = q;
        }
    }
    return found;
}

// 0x40c860 (point): the node of the next target (pathfinder 0x40e1b0): with
// fuel <= 20, money >= 100 and more than 40 s left (+0x1110), the nearest
// fuel point (+0x84 5), taken at once when the fuel is below 5; else the
// nearest drop point of the undelivered packages it carries (4); else, not
// full and more than 30 s left, the nearest package (3, 0x40c780); else a
// random pickup point (6). Nearest: squared distances below the best so far.
template <class X>
int32_t deliveryai_choose_target_0x40c860(void* d, const CcCoord3d* p) {
    using namespace ai_detail;
    float best = kFltMax;
    CcCoord3d* target = nullptr;
    u8* tw = town_of(d);
    Game* g = game_of(d);
    auto nearer = [&](CcCoord3d* q) {
        const X ex = X(q->x) - X(p->x), ey = X(q->y) - X(p->y), ez = X(q->z) - X(p->z);
        const X d2 = (ez * ez + ey * ey) + ex * ex;
        if (!(d2 >= X(best))) {  // fcom; PUE1: test ah, 1; je: below or NaN (PT-BR jp: below)
            best = F(d2);
            target = q;
            return true;
        }
        return false;
    };
    const i64 time_left = at<i64>(g, 0x1110);  // the race time left (ticks)
    // 0x43c6f8, 0x43c6f4; PUE1: fuel: test ah, 0x41; je (greater skips); money: test ah, 1;
    // jne (below or NaN skips)
    if (!(f(car(d), 0x1128) > 20.0f) && f(d, player::kMoney) >= 100.0f && time_left >= 4000000) {
        bool found = false;
        for (u8* fp = town_next_fuel_0x42d1e0(tw, nullptr); fp; fp = town_next_fuel_0x42d1e0(town_of(d), fp))
            if (nearer(marker_pos_0x4301a0(fp))) found = true;
        if (found) at<u32>(d, ai::kGoal) = 5;
        if (!(f(car(d), 0x1128) >= 5.0f) && target) return pathfinder_nearest_0x40e1b0<X>(ptr<void>(d, 0xa0), target);  // 0x43c568; PUE1: test ah, 1; je: below or NaN
    }
    if (at<u32>(car(d), 0xf8)) {
        bool found = false;
        for (u8* k = static_cast<u8*>(vehicle_next_package_0x437090(car(d), nullptr)); k; k = static_cast<u8*>(vehicle_next_package_0x437090(car(d), k))) {
            if (package_since_delivery_0x42a350<X>(k) > X(0.0f)) continue;  // fcomp; and 0x4100; je
            if (nearer(marker_pos_0x4301a0(ptr<u8>(k, 0x10c)))) found = true;
        }
        if (found) at<u32>(d, ai::kGoal) = 4;
    }
    if (at<u32>(car(d), 0xf8) != at<u32>(vtype_of(d), 0x48) && at<i64>(g, 0x1110) > 3000000) {
        if (deliveryai_nearest_package_0x40c780<X>(d, p, &target, &best)) at<u32>(d, ai::kGoal) = 3;
    }
    if (!target) {
        const int32_t n = int32_t(town_count_pickups_0x42cfd0(tw));
        const int32_t r = crt::rand() % n;
        target = marker_pos_0x4301a0(town_pickup_0x42d000(tw, r));
        at<u32>(d, ai::kGoal) = 6;
    }
    return pathfinder_nearest_0x40e1b0<X>(ptr<void>(d, 0xa0), target);
}

// 0x40cae0 (slot 4, dt): Delivery Express. The horn timer runs down; the
// goal is given up when reached (6: within 3 m of the node) or no longer
// sensible (5: enough fuel for the time left, or no money); a new one is
// chosen (0x40c860) when 2. The route on the AI graph from the node nearest
// the ahead point (+0xa8) toward the target node (+0xa4), skipping the next
// node (+0xac) when it is in sight. The drive: a target speed from the
// leg's turn and the distance (fuel: slow on the last node), throttle and
// brake in steps, steering in steps of the cosine to the node.
template <class X>
void PUX_THISCALL deliveryai_think_0x40cae0(void* d, float dt) {
    using namespace ai_detail;
    if (!car(d)) return;
    clear(car(d));
    set_ptr(d, 0xa0, graph_of(d));
    void* gr = ptr<void>(d, 0xa0);
    if (!at<u32>(gr, aigraph::kCount)) return;
    {
        const X t = X(f(d, ai::kHorn)) - X(dt);
        f(d, ai::kHorn) = F(t);
        if (!(t >= X(0.0f))) at<u32>(d, ai::kHorn) = 0;
    }
    Sense s;
    sense<X>(car(d), s, false, false);
    const CcPosition& p = s.pos();
    CcPosition& ah = s.ahead();
    u8* g = reinterpret_cast<u8*>(game_of(d));
    if (at<u32>(d, ai::kGoal) == 5) {
        X need = X(at<i64>(g, 0x1110)) * X(at<float>(vtype_of(d), 0x6c)) * X(at<float>(vtype_of(d), 0x68)) * X(9.9999997e-06f);  // 0x43c748
        if (need > X(100.0f)) need = X(100.0f);  // 0x43c6f4
        if (!(need > X(f(car(d), 0x1128))) || fpu::eq_or_unordered(X(f(d, player::kMoney)), X(0.0f)))  /* PUE1: NaN on both */ at<u32>(d, ai::kGoal) = 2;
    } else {
        if (!(f(car(d), 0x1128) >= 5.0f) && !(f(car(d), 0x1128) > 20.0f) && f(d, player::kMoney) >= 100.0f && at<i64>(g, 0x1110) >= 4000000)
            at<u32>(d, ai::kGoal) = 2;
    }
    if (at<u32>(d, ai::kGoal) == 6) {
        const CcCoord3d& q = *aigraph_pos_0x40de40(gr, at<int32_t>(d, 0xa4));
        const X ex = X(p.pos.x) - X(q.x), ey = X(p.pos.y) - X(q.y), ez = X(p.pos.z) - X(q.z);
        if (!((ez * ez + ey * ey) + ex * ex >= X(9.0f))) at<u32>(d, ai::kGoal) = 2;  // 0x43c744
    }
    if (at<u32>(d, ai::kGoal) == 2) {
        at<int32_t>(d, 0xa4) = deliveryai_choose_target_0x40c860<X>(d, &ah.pos);
        at<u32>(d, ai::kMove) = 1;
    }
    at<int32_t>(d, 0xa8) = pathfinder_nearest_0x40e1b0<X>(ptr<void>(d, 0xa0), &ah.pos);
    at<int32_t>(d, 0xac) = pathfinder_next_0x40e170(ptr<void>(d, 0xa0), at<int32_t>(d, 0xa8), at<int32_t>(d, 0xa4));
    if (clear_line(ah, *aigraph_pos_0x40de40(ptr<void>(d, 0xa0), at<int32_t>(d, 0xac)))) {
        at<int32_t>(d, 0xa8) = at<int32_t>(d, 0xac);
        at<int32_t>(d, 0xac) = pathfinder_next_0x40e170(ptr<void>(d, 0xa0), at<int32_t>(d, 0xac), at<int32_t>(d, 0xa4));
    }
    // 0x40d005: the turn toward the current node.
    const CcCoord3d& q = *aigraph_pos_0x40de40(ptr<void>(d, 0xa0), at<int32_t>(d, 0xa8));
    const X dx = X(q.x) - X(ah.pos.x), dy = X(q.y) - X(ah.pos.y), dz = X(q.z) - X(ah.pos.z);
    bool lft = true;
    // PUE1 (0x40ced0..): dz stored as a float (fst), and dz * F(dz) and dx * dx too.
    const float dzf = F(dz);
    const float zz = F(dz * X(dzf)), xx = F(dx * dx);
    const float dist = F(pux::cc::Fpu<X>::sqrt((dy * dy + X(xx)) + X(zz)));
    const float hl = F(X(s.fz) * X(s.fz) + X(s.fx) * X(s.fx));
    const X dot = X(dzf) * X(s.fz) + dx * X(s.fx);
    const float cosine = F(dot / pux::cc::Fpu<X>::sqrt((X(xx) + X(zz)) * X(hl)));
    if (dx * X(s.fz) >= X(dzf) * X(s.fx)) lft = false;  // PUE1: test ah, 1; jne: below or NaN keeps left
    if (at<u32>(d, ai::kMove) == 1) {
        if (at<u8>(d, ai::kBumped)) {
            at<u8>(d, ai::kBumped) = 0;
            const X b = (X(s.fy) * X(f(d, 0x94)) + X(s.fz) * X(f(d, 0x98))) + X(s.fx) * X(f(d, 0x90));
            if (!(b >= X(0.0f)))
                at<u32>(d, ai::kMove) = 2;
            else
                at<u32>(d, ai::kMove) = cosine > 0.8f ? 4 : 3;
        } else {
            at<u32>(d, ai::kMove) = cosine > -0.5f ? 2 : 3;
        }
    }
    if (at<u32>(d, ai::kMove) == 2) {
        X tgt;
        if (at<int32_t>(d, 0xa8) == at<int32_t>(d, 0xa4)) {
            if (at<u32>(d, ai::kGoal) == 5) {
                if (!(dist >= 5.0f))
                    tgt = X(0.0f);
                else if (!(dist >= 10.0f))  // 0x43c544
                    tgt = X(2.0f);      // 0x43c740
                else
                    tgt = X(8.3f);  // 0x43c738
            } else {
                tgt = X(13.9f);  // 0x43c73c
            }
        } else {
            const CcCoord3d& a = *aigraph_pos_0x40de40(ptr<void>(d, 0xa0), at<int32_t>(d, 0xa8));
            const CcCoord3d& b = *aigraph_pos_0x40de40(ptr<void>(d, 0xa0), at<int32_t>(d, 0xac));
            const X ex = X(b.x) - X(a.x), ez = X(b.z) - X(a.z);
            const X dot2 = X(s.fz) * ez + ex * X(s.fx);
            if (!(dot2 >= X(0.0f))) {
                tgt = X(8.3f);
            } else {
                const X r = dot2 * dot2 / ((ez * ez + ex * ex) * X(hl));
                tgt = r * r * X(27.8f) + X(8.3f);  // 0x43c734, 0x43c738
            }
        }
        tgt = tgt + (X(dist) * X(0.022f) + X(0.83f)) * X(dist);  // 0x43c730, 0x43c72c
        const float max = F(X(at<float>(vtype_of(d), 0x6c)) * X(f(d, 0xb0)));
        if (tgt > X(max)) tgt = X(max);
        const X diff = tgt - X(s.speed);
        const float df = F(diff);
        if (diff > X(8.3f))
            throttle(car(d), 1.0f);
        else if (df > 5.6f)  // 0x43c624
            throttle(car(d), 0.75f);
        else if (df > 2.8f)  // 0x43d748
            throttle(car(d), 0.5f);
        else if (df > 1.4f)  // 0x43d744
            throttle(car(d), 0.25f);
        else if (!(df >= -4.2f))  // 0x43c624
            brake(car(d), 1.0f);
        else if (!(df >= -1.9f))  // 0x43c71c
            brake(car(d), 0.75f);
        else if (!(df >= -0.83f))  // 0x43c718
            brake(car(d), 0.5f);
        float st;
        if (X(cosine) > X(0.996))  // 0x43c670 (double)
            st = 0.0f;
        else if (X(cosine) > X(0.985))  // 0x43c710
            st = 0.4f;
        else if (X(cosine) > X(0.927))  // 0x43c708
            st = 0.6f;
        else
            st = X(cosine) > X(0.829) ? 0.8f : 1.0f;  // 0x43c700
        if (at<int32_t>(d, 0xa8) != at<int32_t>(d, 0xa4) && s.speed > 10.0f && s.speed > dist)
            st = F(X(dist) / (X(s.speed) + X(1.0f)) * X(st));
        if (!(s.speed >= 0.0f)) lft = !lft;
        if (lft) left(car(d), st);
        else right(car(d), st);
    }
    if (at<u32>(d, ai::kMove) == 3) {
        if (X(cosine) > X(0.8)) {  // 0x43c650 (double)
            at<u32>(d, ai::kMove) = 2;
        } else {
            brake(car(d), f(d, 0xb0));
            if (!(s.speed >= 0.0f)) lft = !lft;
            if (lft) left(car(d), 1.0f);
            else right(car(d), 1.0f);
        }
    }
    if (at<u32>(d, ai::kMove) == 4) {
        const X t = X(dt) + X(f(d, 0xb4));
        f(d, 0xb4) = F(t);
        if (t > X(1.0f)) {
            at<u32>(d, 0xb4) = 0;
            at<u32>(d, ai::kMove) = 5;
        } else {
            brake(car(d), F(X(f(d, 0xb0)) * X(0.8f)));  // 0x43c6a0
            const bool l = !(s.speed >= 0.0f) ? !lft : lft;
            if (l) right(car(d), 1.0f);
            else left(car(d), 1.0f);
        }
    }
    if (at<u32>(d, ai::kMove) == 5) {
        const X t = X(dt) + X(f(d, 0xb4));
        f(d, 0xb4) = F(t);
        if (t > X(0.8f)) {
            at<u32>(d, 0xb4) = 0;
            at<u32>(d, ai::kMove) = 2;
            s.done();
            return;
        }
        brake(car(d), F(X(f(d, 0xb0)) * X(0.8f)));
    }
    s.done();
}

// ---- FormulaAI -----------------------------------------------------------------------

// 0x40d490 (slot 3): reset: +0x88 1, +0x84 = +0xac = 0.
inline void PUX_THISCALL formulaai_reset_0x40d490(void* d) {
    at<u32>(d, ai::kMove) = 1;
    at<u32>(d, ai::kGoal) = 0;
    at<u32>(d, 0xac) = 0;
}
// 0x40d420 (game).
inline void* formulaai_ctor_0x40d420(void* d, Game* g) {
    driver_ctor_0x40a6c0(d, g);
    set_vtable(d, vt::formulaai());
    at<u32>(d, ai::kGoal) = 0;
    at<u32>(d, 0xac) = 0;
    at<u32>(d, ai::kMove) = 1;
    return d;
}
// 0x40d460 (slot 0).
inline void* PUX_THISCALL formulaai_vdelete_0x40d460(void* d, u32 flags) {
    set_vtable(d, vt::formulaai());
    driver_dtor_0x40a790(d);
    if (flags & 1) ::operator delete(d);
    return d;
}

namespace ai_detail {
// FormulaAI's pick among a checkpoint's AI points (+0x18, next +0xf0; skipped
// when +0xf4 is set; position: slot 6): ahead of the car (dot > 0), within
// the cone cos^2 > `cone`, nearest by squared distance below *best.
template <class X>
inline void formula_points(u8* cp, const CcPosition& p, float fx, float fz, X cone, float& best, u8*& pick) {
    for (u8* m = ptr<u8>(cp, 0x18); m; m = ptr<u8>(m, 0xf0)) {
        if (at<u8>(m, 0xf4)) continue;
        alignas(4) u8 qb[sizeof(CcPosition)];
        const CcPosition* q = vcall<CcPosition*>(m, 6, reinterpret_cast<CcPosition*>(qb));
        const X dx = X(q->pos.x) - X(p.pos.x);
        const float dy = F(X(q->pos.y) - X(p.pos.y));
        const X dz = X(q->pos.z) - X(p.pos.z);
        const X dotx = X(fz) * dz + dx * X(fx);
        const float dot = F(dotx);  // fst
        if (!(dotx > X(0.0f))) continue;  // fcomp 0; and 0x4100; jne
        const X h = dz * dz + dx * dx;
        if (!(X(dot) * X(dot) / ((X(fz) * X(fz) + X(fx) * X(fx)) * h) > cone)) continue;
        const X d2 = h + X(dy) * X(dy);
        if (!(d2 >= X(best))) {  // PUE1: test ah, 1; je: below or NaN
            best = F(d2);
            pick = m;
        }
    }
}
}  // namespace ai_detail

// 0x40d4b0 (slot 4, dt): Formula Express. Toward the nearest AI point of
// the player's last checkpoint (+0x70) in a 0.97 cone, else (the next
// checkpoint +0x10 in sight from the car) of the next one in a 0.99 cone,
// else that checkpoint; the point kept in +0xa0. The drive: 36.1 m/s, or
// (sight of the next checkpoint blocked) a speed from the turn between the
// two checkpoints and the distance; the top speed x1.2 with +0x12c.
template <class X>
void PUX_THISCALL formulaai_think_0x40d4b0(void* d, float dt) {
    using namespace ai_detail;
    if (!car(d)) return;
    clear(car(d));
    Sense s;
    sense<X>(car(d), s, true, false);
    const CcPosition& p = s.pos();
    CcPosition& ah = s.ahead();
    float best = kFltMax;
    u8* pick = nullptr;
    formula_points<X>(ptr<u8>(d, 0x70), p, s.fx, s.fz, X(0.97), best, pick);  // 0x43c770 (double)
    u8* cp = ptr<u8>(d, 0x70);
    if (clear_line(p, *marker_pos_0x4301a0(ptr<u8>(ptr<u8>(d, 0x70), 0x10)))) {
        cp = ptr<u8>(ptr<u8>(d, 0x70), 0x10);
        formula_points<X>(cp, p, s.fx, s.fz, X(0.99), best, pick);  // 0x43c6c8 (double)
    }
    {
        alignas(4) u8 qb[sizeof(CcPosition)];
        const CcCoord3d* to = pick ? &vcall<CcPosition*>(pick, 6, reinterpret_cast<CcPosition*>(qb))->pos : marker_pos_0x4301a0(cp);
        at<CcCoord3d>(d, 0xa0) = *to;
    }
    bool lft = true;
    const X dx = X(f(d, 0xa0)) - X(ah.pos.x), dy = X(f(d, 0xa4)) - X(ah.pos.y), dz = X(f(d, 0xa8)) - X(ah.pos.z);
    // PUE1 (0x40d875..), as DeliveryAI's turn: dz stored as a float (fst), and dz * F(dz)
    // and dx * dx too (PT-BR keeps all three unrounded).
    const float dzf = F(dz);
    const float zz = F(dz * X(dzf)), xx = F(dx * dx);
    const float dist = F(pux::cc::Fpu<X>::sqrt((dy * dy + X(xx)) + X(zz)));
    const float hl = F(X(s.fz) * X(s.fz) + X(s.fx) * X(s.fx));
    const X dot = X(dzf) * X(s.fz) + dx * X(s.fx);
    const float cosine = F(dot / pux::cc::Fpu<X>::sqrt((X(xx) + X(zz)) * X(hl)));
    if (dx * X(s.fz) >= X(dzf) * X(s.fx)) lft = false;  // PUE1: below or NaN keeps left
    if (!(s.speed >= 0.0f)) lft = !lft;
    u8* vt = vtype_of(d);
    if (at<u32>(d, ai::kMove) == 1) {
        if (at<u8>(d, ai::kBumped)) {
            at<u8>(d, ai::kBumped) = 0;
            const X b = (X(s.fy) * X(f(d, 0x94)) + X(s.fz) * X(f(d, 0x98))) + X(s.fx) * X(f(d, 0x90));
            if (!(b >= X(0.0f)))
                at<u32>(d, ai::kMove) = 2;
            else
                at<u32>(d, ai::kMove) = cosine > 0.8f ? 4 : 3;
        } else {
            at<u32>(d, ai::kMove) = cosine > -0.5f ? 2 : 3;
        }
    }
    if (at<u32>(d, ai::kMove) == 2) {
        X tgt = X(36.111111f);  // 0x43c76c
        if (cp == ptr<u8>(d, 0x70)) {
            const CcCoord3d& a = *marker_pos_0x4301a0(ptr<u8>(d, 0x70));
            const CcCoord3d& b = *marker_pos_0x4301a0(ptr<u8>(ptr<u8>(d, 0x70), 0x10));
            const float ex = F(X(b.x) - X(a.x));
            const float ez = F(X(b.z) - X(a.z));
            tgt = X(8.333334f);  // 0x43c694
            const X dot2x = X(ez) * X(s.fz) + X(ex) * X(s.fx);
            const float dot2 = F(dot2x);  // fst
            if (dot2x > X(0.0f)) {
                const X r = X(dot2) * X(dot2) / ((X(ez) * X(ez) + X(ex) * X(ex)) * X(hl));
                tgt = r * r * X(27.777779f) + X(8.333334f);  // 0x43c690, 0x43c694
            }
            tgt = tgt + (X(dist) * X(0.022222223f) + X(0.8333334f)) * X(dist);  // 0x43c68c, 0x43c688
        }
        float max = at<float>(vt, 0x6c);
        if (at<u32>(car(d), 0x12c)) max = F(X(max) * X(1.2f));  // 0x43c768
        speed_to<X>(car(d), tgt, max, s.speed);
        steer<X>(car(d), vt, cosine, lft, s.speed, X(0.996));  // 0x43c670 (double)
    }
    if (at<u32>(d, ai::kMove) == 3) {
        if (X(cosine) > X(0.8)) {  // 0x43c650 (double)
            at<u32>(d, ai::kMove) = 2;
        } else {
            brake(car(d), 1.0f);
            if (lft) left(car(d), 1.0f);
            else right(car(d), 1.0f);
        }
    }
    if (at<u32>(d, ai::kMove) == 4) {
        const X t = X(dt) + X(f(d, 0xac));
        f(d, 0xac) = F(t);
        if (t > X(1.0f)) {
            at<u32>(d, 0xac) = 0;
            at<u32>(d, ai::kMove) = 5;
        } else {
            brake(car(d), 0.8f);
            if (lft) right(car(d), 1.0f);
            else left(car(d), 1.0f);
        }
    }
    if (at<u32>(d, ai::kMove) == 5) {
        const X t = X(dt) + X(f(d, 0xac));
        f(d, 0xac) = F(t);
        if (t > X(0.8f)) {
            at<u32>(d, 0xac) = 0;
            at<u32>(d, ai::kMove) = 2;
            s.done();
            return;
        }
        brake(car(d), 0.8f);
    }
    s.done();
}

// ---- the drivers of a race ----------------------------------------------------

// 0x41c4a0: the game's computer drivers for the race (not on a network
// client: +0x2a4 2 without +0x10ac). Drivers above the wanted number (+0x1170)
// or players above 6 are deleted, the first of the list each time (message 6
// to every human); the rest get a character and vehicle type (0x40a990)
// shared (0x42b7a0); new drivers of the mode's kind (1 DeliveryAI, 2
// FormulaAI, 3 ThunderRaceAI) are added up to the number and 6 players,
// each set up and announced (message 4 with its info to every human). The
// number is then the drivers counted.
inline void game_create_drivers_0x41c4a0(Game* g) {
    if (at<u32>(g, 0x2a4) == 2 && !at<u8>(g, 0x10ac)) return;
    auto drivers = [g] {
        int32_t n = 0;
        for (u8* p = ptr<u8>(g, ai::kGameDrivers); p; p = ptr<u8>(p, ai::kNext)) ++n;
        return n;
    };
    auto players = [g] {
        int32_t n = 0;
        for (u8* p = ptr<u8>(g, player::kGamePlayers); p; p = ptr<u8>(p, player::kNext)) ++n;
        return n;
    };
    while (drivers() > at<int32_t>(g, ai::kGameMaxDrivers) || players() > 6) {
        u8* d = ptr<u8>(g, ai::kGameDrivers);
        if (!d) break;
        u8 m[0x7c];
        msg_init(m, 0, 6);
        at<u32>(m, 0xc) = 0x7c;
        at<u32>(m, 0x18) = at<u32>(d, player::kId);
        for (u8* h = ptr<u8>(g, player::kGameHumans); h; h = ptr<u8>(h, player::kHumanNext)) msg_send_to_0x40fd40(m, g, h, 1);
        vcall<void*>(d, 0, 1);
    }
    for (u8* d = ptr<u8>(g, ai::kGameDrivers); d; d = ptr<u8>(d, ai::kNext)) {
        driver_setup_0x40a990(d);
        player_broadcast(d);
    }
    for (;;) {
        if (drivers() >= at<int32_t>(g, ai::kGameMaxDrivers)) break;
        if (players() >= 6) break;
        void* d;
        const u32 mode = at<u32>(g, 0x2a0);
        if (mode == 1) {
            void* o = ::operator new(ai::kDeliverySize);
            d = o ? deliveryai_ctor_0x40c670(o, g) : nullptr;
        } else if (mode == 2) {
            void* o = ::operator new(ai::kFormulaSize);
            d = o ? formulaai_ctor_0x40d420(o, g) : nullptr;
        } else if (mode == 3) {
            void* o = ::operator new(ai::kThunderSize);
            d = o ? thunderai_ctor_0x40aed0(o, g) : nullptr;
        } else {
            break;
        }
        driver_setup_0x40a990(d);
        u8 m[0x7c];
        msg_init(m, 0, 4);
        at<u32>(m, 0xc) = 0x7c;
        msg_player_info_0x40fe60(m, d);
        for (u8* h = ptr<u8>(g, player::kGameHumans); h; h = ptr<u8>(h, player::kHumanNext)) msg_send_to_0x40fd40(m, g, h, 1);
    }
    at<int32_t>(g, ai::kGameMaxDrivers) = drivers();
}

}  // namespace pux::pue1::game
