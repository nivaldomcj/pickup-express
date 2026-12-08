// The town (Towns\<t>\<t>-<variant>: its .tcfg, scene, textures and marker
// lists), its scene load and unload, the three marker loaders and the marker
// classes, and the AI graph with its path finder, ported from the assembly
// (docs/game/pickup-exe.md, "Town, scene & markers"; docs/formats/tcfg.md,
// markers.md). Callees not ported yet: pending/town.def.
//
// Town (0x1f0, vtable 0x43cb10 = {0x42c4f0 delete, 0x411930, 0x42d220
// update}; a Task, so an Object first: objects.h):
//   +0x58 backdrop null  +0x5c arrow blueprint (General\Arrow.ccf)
//   +0x60 pyramid blueprint  +0x64 room of the direction markers (mode 1)
//   +0x68, +0x6c direction blueprints (General\direction.ccf, twice)
//   +0x70, +0x74 their instances  +0x78, +0x7c (0x424a00)
//   +0x80..+0x10f nine rectangles of 4 floats (0x428a80: x, y, w, h)
//   +0x110 next town  +0x114 previous town (the game's list +0x1240)
//   +0x118 the game  +0x11c the AI graph (0x18)  +0x120 town id (Country 1,
//   Downtown 2, Chinatown 3, Docks 4, UpnDown 5, else 6)
//   +0x124..+0x147 the .tcfg fields (tcfg.md)  +0x148 (byte) scene loaded
//   +0x14c town name  +0x150 variant  +0x154 "<town>-<variant>"
//   +0x158 credits (all _strdup)  +0x15c CcWorld (0x7c)  +0x160 the scene
//   (CcLoadedScene)  +0x164 GtTextureGroup (Towns\<t>\Textures, Posters,
//   General\Textures, ".")  +0x168 map  +0x16c General\points
//   +0x170 General\turbo  +0x174 GtTextureGroup of the images
//   (Towns\<t>\Images-<variant>)  +0x178 icon256  +0x17c icon128
//   +0x180 preview (GtTextureReference)
//   lists (head, count): +0x184 cars  +0x188 bodies  +0x18c package bodies
//   +0x194/+0x198  +0x19c/+0x1a0 ANIMSF refs  +0x1a4/+0x1a8 spawn points
//   +0x1ac/+0x1b0 pickup points  +0x1b4/+0x1b8 drop points
//   +0x1bc/+0x1c0 AI points  +0x1c4/+0x1c8 fuel points  +0x1cc/+0x1d0
//   +0x1d4  +0x1d8  +0x1dc  +0x1e0/+0x1e4 (count, list)  +0x1e8 projector
//
// AI graph (0x18; 0x40dd00..0x40e1b0):
//   +0x00 owner (the game: its log)  +0x04 capacity (0..0x10000)
//   +0x08 count  +0x0c nodes (count CcNull*; the original reads a node's
//   world position at +0x84 and its name at +0xf8: here world.t and name())  +0x10 adjacency (operator new(count x 0x10
//   + 4): the count, then per node {+0 edges, +4 (byte) done, +8 (float)
//   distance, +0xc previous})  +0x14 next hops (u16 [count][count])
//   edge (0xc): +0 next, +4 to, +8 (float) distance
#pragma once

#include "cc/bsp.h"
#include "cc/camera.h"
#include "cc/ccstring.h"
#include "cc/ccmath_impl.h"
#include "cc/gttexture.h"
#include "cc/light.h"
#include "cc/loaded.h"
#include "cc/objpoly.h"
#include "cc/ph.h"
#include "cc/room.h"
#include "cc/srtnode.h"
#include "game/clock.h"
#include "game/crt.h"
#include "game/exe.h"
#include "game/fpu.h"
#include "game/pending.h"
#include "game/sys.h"
#include "game/entity.h"
#include "game/leaf.h"
#include "game/skid.h"

namespace pux::pue1::game {

// 0x437090 (vehicle.h): the next package a car carries.
inline void* vehicle_next_package_0x437090(void* car, void* prev);


// 0x41fea0 (menu.h): the loading progress, the game's CcCallback slot 0.
template <class X>
void PUX_THISCALL loading_progress_0x41fea0(void* self, float percent, const char* text);


// 0x42ac20 (package.h): an animated prop (boost) placed at a spot.
void* prop_ctor_0x42ac20(void* self, void* type, Game* g, u32 id, void* spot);


// A placement new of our own (the 32-bit builds have no <new>).
struct Place {};
}  // namespace pux::pue1::game
inline void* operator new(decltype(sizeof 0), void* p, pux::pue1::game::Place) noexcept { return p; }

namespace pux::pue1::game {

// operator new(sizeof(T)) and T's constructor unless it failed, as the
// original's `new` (sizeof(T) is the original's in the 32-bit builds).
template <class T, class... A>
inline T* cc_new(A... a) {
    void* p = ::operator new(sizeof(T));
    return p ? new (p, Place{}) T(a...) : nullptr;
}
// A Cc object's destructor, then operator delete.
template <class T>
inline void cc_delete(T* p) {
    p->T::~T();  // the exact class's destructor, as the original calls it
    ::operator delete(p);
}

// The vtable an object gets: the original's (at its address) in the
// substitution build, ours natively (an array in the original's slot order).
inline void* const* vtable_of([[maybe_unused]] void* const* ours, [[maybe_unused]] u32 orig) {
#ifdef PUX_SUBST
    return reinterpret_cast<void* const*>(orig);
#else
    return ours;
#endif
}

// A string of the exe for a Cc call that takes char* (it does not write it).
inline char* xstr(u32 addr) { return const_cast<char*>(exe::str(addr)); }

constexpr float kFltMax = 3.40282346638528859812e+38f;  // 0x43c550 (0x7f7fffff)

// ---- the AI graph and path finder (0x40dd00..0x40e1b0) ----------------------

namespace aigraph {
constexpr unsigned kOwner = 0x00, kCapacity = 0x04, kCount = 0x08, kNodes = 0x0c, kAdj = 0x10, kHops = 0x14;
constexpr unsigned kSize = 0x18, kAdjSize = 0x10, kEdgeSize = 0x0c;
// Signed indices, as the original's address arithmetic (0x40deb0 lets a
// negative one through).
inline u8* adj(void* g, int32_t i) { return ptr<u8>(g, kAdj) + i * int32_t(kAdjSize); }
inline CcNull* node(void* g, int32_t i) { return ptr<CcNull>(ptr<u8>(g, kNodes) + i * 4, 0); }
// A node's world position (the original's node +0x84) and name (+0xf8): C++
// members, as natively a Cc node's fields move by the 64-bit vptr.
inline CcCoord3d& pos(void* g, int32_t i) { return node(g, i)->world.t; }
}  // namespace aigraph

// 0x40dd00 (owner, capacity): capacity clamped to 0..0x10000, the node array
// (capacity words, zeroed), count 0, no adjacency, no table.
inline void* aigraph_ctor_0x40dd00(void* g, void* owner, int32_t capacity) {
    set_ptr(g, aigraph::kOwner, owner);
    at<int32_t>(g, aigraph::kCapacity) = capacity;
    if (capacity < 0) at<int32_t>(g, aigraph::kCapacity) = 0;
    if (at<int32_t>(g, aigraph::kCapacity) > 0x10000) at<int32_t>(g, aigraph::kCapacity) = 0x10000;
    set_ptr(g, aigraph::kNodes, ::operator new(unsigned(at<int32_t>(g, aigraph::kCapacity)) << 2));
    for (int32_t i = 0; i < at<int32_t>(g, aigraph::kCapacity); ++i) at<u32>(ptr<u8>(g, aigraph::kNodes), unsigned(i) * 4) = 0;
    at<u32>(g, aigraph::kCount) = 0;
    at<u32>(g, aigraph::kAdj) = 0;
    at<u32>(g, aigraph::kHops) = 0;
    return g;
}

// 0x40dd70: frees the table, every node's edges and the adjacency array
// (operator delete of its count word), then the node array.
inline void aigraph_free_0x40dd70(void* g) {
    ::operator delete(ptr<void>(g, aigraph::kHops));
    at<u32>(g, aigraph::kHops) = 0;
    if (at<u32>(g, aigraph::kAdj)) {
        for (int32_t i = 0; i < at<int32_t>(g, aigraph::kCount); ++i) {
            for (u8* e = ptr<u8>(aigraph::adj(g, i), 0); e;) {
                u8* next = ptr<u8>(e, 0);
                ::operator delete(e);
                e = next;
            }
        }
        if (u8* a = ptr<u8>(g, aigraph::kAdj)) ::operator delete(a - 4);  // delete[]: the count word
        at<u32>(g, aigraph::kAdj) = 0;
    }
    ::operator delete(ptr<void>(g, aigraph::kNodes));
    at<u32>(g, aigraph::kNodes) = 0;
}

// 0x40de00 (node): appended while the adjacency is not made (no bound check
// against the capacity, as the original).
inline void aigraph_add_0x40de00(void* g, CcNull* node) {
    if (at<u32>(g, aigraph::kAdj)) return;
    set_ptr(ptr<u8>(g, aigraph::kNodes), unsigned(at<int32_t>(g, aigraph::kCount)) * 4, node);
    ++at<int32_t>(g, aigraph::kCount);
}

// 0x40de20 (i): node i, or 0 when i >= count (signed; a negative i is read).
inline CcNull* aigraph_node_0x40de20(void* g, int32_t i) {
    if (!(i < at<int32_t>(g, aigraph::kCount))) return nullptr;
    return aigraph::node(g, i);
}

// 0x40de40 (i): node i's world position (+0x84), or 0 when i >= count.
inline CcCoord3d* aigraph_pos_0x40de40(void* g, int32_t i) {
    if (!(i < at<int32_t>(g, aigraph::kCount))) return nullptr;
    return &aigraph::pos(g, i);
}

// 0x40de60: the adjacency array, once: operator new(count x 0x10 + 4), the
// count first, each node's edge list empty (only that word is set).
inline void aigraph_alloc_0x40de60(void* g) {
    if (at<u32>(g, aigraph::kAdj)) return;
    const int32_t n = at<int32_t>(g, aigraph::kCount);
    u8* p = static_cast<u8*>(::operator new(unsigned(n) * 0x10u + 4u));
    if (!p) {
        at<u32>(g, aigraph::kAdj) = 0;
        return;
    }
    at<int32_t>(p, 0) = n;
    for (int32_t i = 0; i < n; ++i) at<u32>(p + 4 + i * 0x10, 0) = 0;
    set_ptr(g, aigraph::kAdj, p + 4);
}

// 0x40deb0 (i, j): an edge i -> j with the distance between the two nodes'
// positions, appended to i's list. Nothing without the adjacency, for
// i or j >= count, or i == j (signed compares).
template <class X>
inline void aigraph_link_0x40deb0(void* g, int32_t i, int32_t j) {
    if (!at<u32>(g, aigraph::kAdj)) return;
    const int32_t n = at<int32_t>(g, aigraph::kCount);
    if (i >= n || j >= n || i == j) return;
    const CcCoord3d& a = aigraph::pos(g, i);
    const CcCoord3d& b = aigraph::pos(g, j);
    const X dx = X(a.x) - X(b.x);
    const X dy = X(a.y) - X(b.y);
    const X dz = X(a.z) - X(b.z);
    const float d = F(pux::cc::Fpu<X>::sqrt(dz * dz + dy * dy + dx * dx));
    u8* tail = aigraph::adj(g, i);  // the entry's first word is the head: a "next" as the edges'
    while (u8* e = ptr<u8>(tail, 0)) tail = e;
    u8* e = static_cast<u8*>(::operator new(aigraph::kEdgeSize));
    if (!e) {
        at<u32>(tail, 0) = 0;
        return;
    }
    at<u32>(e, 0) = 0;
    at<float>(e, 8) = d;
    at<int32_t>(e, 4) = j;
    set_ptr(tail, 0, e);
}

// 0x40df60 (start): Dijkstra from the node whose distance the caller set:
// the node done, each edge to a node not done lowers that node's distance
// (and sets its previous) when strictly shorter; then the nearest node not
// done (strictly below the best so far, from FLT_MAX) is next, until none is
// below FLT_MAX.
template <class X>
inline void pathfinder_relax_0x40df60(void* g, int32_t start) {
    int32_t best = start, cur = start;
    for (;;) {
        u8* a = aigraph::adj(g, cur);
        at<u8>(a, 4) = 1;
        const float d = at<float>(a, 8);
        for (u8* e = ptr<u8>(a, 0); e; e = ptr<u8>(e, 0)) {
            u8* n = aigraph::adj(g, at<int32_t>(e, 4));
            if (at<u8>(n, 4)) continue;
            const X t = X(d) + X(at<float>(e, 8));
            if (!(t >= X(at<float>(n, 8)))) {  // PUE1: fcom; test ah, 1; je: below or NaN stores (PT-BR: jp, below only)
                at<float>(n, 8) = F(t);
                at<int32_t>(aigraph::adj(g, at<int32_t>(e, 4)), 0xc) = cur;
            }
        }
        const int32_t n = at<int32_t>(g, aigraph::kCount);
        if (n <= 0) return;
        float min = kFltMax;
        for (int32_t i = 0; i < n; ++i) {
            u8* b = aigraph::adj(g, i);
            if (min > at<float>(b, 8) && !at<u8>(b, 4)) {  // and 0x4100: neither below, equal nor unordered
                min = at<float>(b, 8);
                best = i;
            }
        }
        if (fpu::eq_or_unordered(min, kFltMax)) return;  // PUE1: test ah, 0x40; jne: equal or NaN (PT-BR: jnp, a NaN goes on)
        cur = best;
    }
}

// 0x40e020: the next-hop table (u16 [count][count], made once), logged;
// from each node a full Dijkstra (every node not done, at FLT_MAX, its own
// previous; the start at 0), every node not reached logged ("Sök från"), and
// false after the first start that left one. Else each target's hop: back
// through the previous nodes to the one whose previous is the start.
template <class X>
inline bool pathfinder_build_0x40e020(void* g) {
    if (!at<u32>(g, aigraph::kHops)) {
        const int32_t n = at<int32_t>(g, aigraph::kCount);
        set_ptr(g, aigraph::kHops, ::operator new(unsigned(n * n) * 2u));
    }
    sys::log(ptr<void>(g, aigraph::kOwner), exe::str(0x440418), at<int32_t>(g, aigraph::kCount));  // "PathFinder: m_nPositions: %d"
    for (int32_t src = 0; src < at<int32_t>(g, aigraph::kCount); ++src) {
        for (int32_t i = 0; i < at<int32_t>(g, aigraph::kCount); ++i) {
            at<u8>(aigraph::adj(g, i), 4) = 0;
            at<u32>(aigraph::adj(g, i), 8) = 0x7f7fffff;
            at<int32_t>(aigraph::adj(g, i), 0xc) = i;
        }
        at<u32>(aigraph::adj(g, src), 8) = 0;
        pathfinder_relax_0x40df60<X>(g, src);
        bool missing = false;
        for (int32_t j = 0; j < at<int32_t>(g, aigraph::kCount); ++j) {
            if (at<u8>(aigraph::adj(g, j), 4)) continue;
            char* to = aigraph::node(g, j)->name().GetName();
            char* from = aigraph::node(g, src)->name().GetName();
            sys::log(ptr<void>(g, aigraph::kOwner), exe::str(0x4403f4), src, from, j, to);  // "Sök från: %d (%s) till: %d (%s)\n"
            missing = true;
        }
        if (missing) return false;
        for (int32_t j = 0; j < at<int32_t>(g, aigraph::kCount); ++j) {
            int32_t k = j;
            while (at<int32_t>(aigraph::adj(g, k), 0xc) != src) k = at<int32_t>(aigraph::adj(g, k), 0xc);
            at<uint16_t>(ptr<u8>(g, aigraph::kHops), unsigned(at<int32_t>(g, aigraph::kCount) * src + j) * 2) = uint16_t(k);
        }
    }
    return true;
}

// 0x40e170 (i, j): the next node from i toward j, or -1 out of range.
inline int32_t pathfinder_next_0x40e170(void* g, int32_t i, int32_t j) {
    const int32_t n = at<int32_t>(g, aigraph::kCount);
    if (i < 0 || i >= n || j < 0 || j >= n) return -1;
    return at<uint16_t>(ptr<u8>(g, aigraph::kHops), unsigned(n * i + j) * 2);
}

// 0x40e1b0 (point): the node nearest to it (squared distance strictly below
// the best, from FLT_MAX), or -1.
template <class X>
inline int32_t pathfinder_nearest_0x40e1b0(void* g, const CcCoord3d* p) {
    int32_t best = -1;
    float min = kFltMax;
    for (int32_t i = 0; i < at<int32_t>(g, aigraph::kCount); ++i) {
        const CcCoord3d& q = aigraph::pos(g, i);
        const X dx = X(p->x) - X(q.x);
        const X dy = X(p->y) - X(q.y);
        const X dz = X(p->z) - X(q.z);
        const X d = dz * dz + dy * dy + dx * dx;
        if (!(d >= X(min))) {  // PUE1: test ah, 1; je: below or NaN (PT-BR: jp)
            min = F(d);
            best = i;
        }
    }
    return best;
}

// ---- the town (0x42bfa0..0x42d220, 0x424a00, 0x428a80, 0x428aa0) -----------

namespace town {
constexpr unsigned kSize = 0x1f0, kNext = 0x110, kPrev = 0x114, kGame = 0x118, kGraph = 0x11c, kId = 0x120, kLoaded = 0x148,
                   kName = 0x14c, kVariant = 0x150, kFullName = 0x154, kCredits = 0x158, kWorld = 0x15c, kScene = 0x160,
                   kTextures = 0x164, kImages = 0x174;
constexpr unsigned kCars = 0x184, kBodies = 0x188, kPackages = 0x18c, kAnims = 0x19c, kSpawns = 0x1a4, kPickups = 0x1ac,
                   kDrops = 0x1b4, kAiPoints = 0x1bc, kFuels = 0x1c4;
}  // namespace town
namespace game {
constexpr unsigned kTowns = 0x1238, kMode = 0x2a0, kTown = 0x12bc, kDevice = 0x12d8, kCamera = 0x12dc, kSettings = 0x78;
}

// 0x42bfa0 (game, town, variant): the Town constructor (town.cpp).
void* town_ctor_0x42bfa0(void* t, Game* g, const char* name, const char* variant);
// 0x42c510: the destructor body (town.cpp).
void town_dtor_0x42c510(void* t);
// 0x42c4f0 (flags): the scalar deleting destructor (slot 0).
void* PUX_THISCALL town_delete_0x42c4f0(void* t, u32 flags);
// 0x42cb90: unloads the scene, markers and textures (town.cpp).
void obj_0x42cb90(void* t);

// TOWN-SECTION

// ---- markers and their loaders (0x42ebd0..0x431cde) --------------------------
//
// A town's gameplay points are scene nulls with a user-data magic
// (docs/formats/markers.md). The marker objects (raw, original layout):
//
//   Marker base (vtable 0x43cb50 = {0x4300f0 delete, 0x42f650 -> 5.0f}):
//     +0x00 vtable  +0x04 the null (CcNull*)  +0x08 next  +0x0c previous
//   SpawnPoint  0x14, 0x43cb34 {0x430200, 0x42f650}: +0x10 town; list town+0x1a4
//   FuelPoint   0x14, 0x43cb3c {0x4308a0, 0x42f650}: +0x10 town; list +0x1c4
//   AiPoint     0x20, 0x43cb44 {0x430850, 0x42f650}: +0x10 next and +0x14
//               previous in the Formula Express ring (first town+0x1dc),
//               +0x18 first prop near it (props chained by their +0xf0),
//               +0x1c town; list +0x1bc
//   PickupPoint 0x1c, 0x43cb58 {0x4303c0, 0x42f650}: +0x10 town, +0x14 allow
//               list, +0x18 deny list (_strdup, lower case); list +0x1ac
//   DropPoint   0x24, 0x43cb60 {0x430600, 0x42f650}: +0x10 town, +0x14 (float)
//               the arrow's bobbing phase, +0x18 the arrow (an instance of
//               the town's +0x5c, General\Arrow.ccf), +0x1c, +0x20 lists;
//               list +0x1b4
//   AnimRef     0x14, 0x43cb4c {0x4301b0} (no base): +0x04 next, +0x08
//               previous, +0x0c town, +0x10 the ANIMSF object or null;
//               list +0x19c
// Spawn, fuel and AI points (and the AnimRefs) are built inline by the
// loaders. A null's position is its world translation (node +0x84 in the
// original: world.t), its rotation the first 11 dwords of its world SRT
// (+0x58); an instance's are pos (+0x94) and rot (+0xa0).

namespace marker {
constexpr unsigned kNode = 0x04, kNext = 0x08, kPrev = 0x0c, kTown = 0x10;
constexpr unsigned kAiRingNext = 0x10, kAiRingPrev = 0x14, kAiProps = 0x18, kAiTown = 0x1c;
constexpr unsigned kPickAllow = 0x14, kPickDeny = 0x18;
constexpr unsigned kDropPhase = 0x14, kDropArrow = 0x18, kDropAllow = 0x1c, kDropDeny = 0x20;
constexpr unsigned kAnimNext = 0x04, kAnimPrev = 0x08, kAnimTown = 0x0c, kAnimNode = 0x10;
constexpr unsigned kSpawnSize = 0x14, kFuelSize = 0x14, kAiSize = 0x20, kPickupSize = 0x1c, kDropSize = 0x24, kAnimSize = 0x14;
// The user-data magics, read big-endian (MSVC multi-character constants).
constexpr u32 kAIP0 = 0x41495030, kDRP0 = 0x44525030, kDRP1 = 0x44525031, kFUEL = 0x4655454c, kPKP0 = 0x504b5030,
              kPKP1 = 0x504b5031, kSPWN = 0x5350574e;
constexpr unsigned kTownRing = 0x1dc, kTownAiCount = 0x1c0, kTownProps = 0x194, kTownPyramid = 0x60, kTownArrow = 0x5c;
constexpr unsigned kGameDebugMarkers = 0x12b0;  // byte: the pyramid markers (markers.md)
}  // namespace marker

// The rep movsd of 11 dwords from a null's world SRT (+0x58: rotation, scale,
// 1/scale²) to an instance's local rotation (+0xa0).
inline void marker_copy_rot(CcMatrixRot& to, CcSrtNode* from) {
    const u32* s = reinterpret_cast<const u32*>(&from->world);
    u32* d = reinterpret_cast<u32*>(&to);
    for (int i = 0; i < 11; ++i) d[i] = s[i];
}

// ---- the marker classes ------------------------------------------------------

// 0x42f650: Marker slot 1 (every marker kind): fld dword [0x43c568] = 5.0.
inline float PUX_THISCALL marker_slot1_0x42f650(void*) { return 5.0f; }

// 0x4300f0 (flags): Marker's scalar deleting destructor: its own vtable,
// operator delete with flag 1.
inline void* PUX_THISCALL marker_delete_0x4300f0(void* m, u32 flags);
inline void* const kMarkerVtable[] = {slot(&marker_delete_0x4300f0),
                                      slot(&marker_slot1_0x42f650)};
inline void* PUX_THISCALL marker_delete_0x4300f0(void* m, u32 flags) {
    set_vtable(m, vtable_of(kMarkerVtable, 0x43cb50));
    if (flags & 1) ::operator delete(m);
    return m;
}

// A marker out of its town's list `head` (next +8, previous +0xc, town at
// `town_off`), as each kind's destructor does inline.
inline void marker_unlink(void* m, unsigned town_off, unsigned head) {
    if (u8* n = ptr<u8>(m, marker::kNext)) at<u32>(n, marker::kPrev) = at<u32>(m, marker::kPrev);
    if (u8* p = ptr<u8>(m, marker::kPrev))
        at<u32>(p, marker::kNext) = at<u32>(m, marker::kNext);
    else
        at<u32>(ptr<u8>(m, town_off), head) = at<u32>(m, marker::kNext);
}
// The base's vtable, then operator delete with flag 1 (the end of each kind's
// scalar deleting destructor).
inline void* marker_base_delete(void* m, u32 flags) {
    set_vtable(m, vtable_of(kMarkerVtable, 0x43cb50));
    if (flags & 1) ::operator delete(m);
    return m;
}

// 0x4301b0 (flags): AnimRef's scalar deleting destructor: out of the town's
// list +0x19c (next +4, previous +8, town +0xc).
inline void* PUX_THISCALL animref_delete_0x4301b0(void* a, u32 flags);
inline void* const kAnimRefVtable[] = {slot(&animref_delete_0x4301b0)};
inline void* PUX_THISCALL animref_delete_0x4301b0(void* a, u32 flags) {
    set_vtable(a, vtable_of(kAnimRefVtable, 0x43cb4c));
    if (u8* n = ptr<u8>(a, marker::kAnimNext)) at<u32>(n, marker::kAnimPrev) = at<u32>(a, marker::kAnimPrev);
    if (u8* p = ptr<u8>(a, marker::kAnimPrev))
        at<u32>(p, marker::kAnimNext) = at<u32>(a, marker::kAnimNext);
    else
        at<u32>(ptr<u8>(a, marker::kAnimTown), town::kAnims) = at<u32>(a, marker::kAnimNext);
    if (flags & 1) ::operator delete(a);
    return a;
}

// 0x430200 (flags): SpawnPoint's scalar deleting destructor (list +0x1a4).
inline void* PUX_THISCALL spawnpoint_delete_0x430200(void* m, u32 flags);
inline void* const kSpawnPointVtable[] = {slot(&spawnpoint_delete_0x430200),
                                          slot(&marker_slot1_0x42f650)};
inline void* PUX_THISCALL spawnpoint_delete_0x430200(void* m, u32 flags) {
    set_vtable(m, vtable_of(kSpawnPointVtable, 0x43cb34));
    marker_unlink(m, marker::kTown, town::kSpawns);
    return marker_base_delete(m, flags);
}

// 0x430850 (flags): AiPoint's scalar deleting destructor (list +0x1bc; its
// town at +0x1c).
inline void* PUX_THISCALL aipoint_delete_0x430850(void* m, u32 flags);
inline void* const kAiPointVtable[] = {slot(&aipoint_delete_0x430850),
                                       slot(&marker_slot1_0x42f650)};
inline void* PUX_THISCALL aipoint_delete_0x430850(void* m, u32 flags) {
    set_vtable(m, vtable_of(kAiPointVtable, 0x43cb44));
    marker_unlink(m, marker::kAiTown, town::kAiPoints);
    return marker_base_delete(m, flags);
}

// 0x4308a0 (flags): FuelPoint's scalar deleting destructor (list +0x1c4).
inline void* PUX_THISCALL fuelpoint_delete_0x4308a0(void* m, u32 flags);
inline void* const kFuelPointVtable[] = {slot(&fuelpoint_delete_0x4308a0),
                                         slot(&marker_slot1_0x42f650)};
inline void* PUX_THISCALL fuelpoint_delete_0x4308a0(void* m, u32 flags) {
    set_vtable(m, vtable_of(kFuelPointVtable, 0x43cb3c));
    marker_unlink(m, marker::kTown, town::kFuels);
    return marker_base_delete(m, flags);
}

// 0x4303c0 (flags): PickupPoint's scalar deleting destructor (list +0x1ac;
// both lists freed).
inline void* PUX_THISCALL pickuppoint_delete_0x4303c0(void* m, u32 flags);
inline void* const kPickupPointVtable[] = {slot(&pickuppoint_delete_0x4303c0),
                                           slot(&marker_slot1_0x42f650)};
inline void* PUX_THISCALL pickuppoint_delete_0x4303c0(void* m, u32 flags) {
    set_vtable(m, vtable_of(kPickupPointVtable, 0x43cb58));
    marker_unlink(m, marker::kTown, town::kPickups);
    if (void* l = ptr<void>(m, marker::kPickAllow)) crt::free(l);
    if (void* l = ptr<void>(m, marker::kPickDeny)) crt::free(l);
    return marker_base_delete(m, flags);
}

// 0x430330 (town, null, allow, deny): PickupPoint's constructor: first in
// the town's list +0x1ac; each list given is _strdup'd and lowered.
inline void* pickuppoint_ctor_0x430330(void* m, void* t, CcNull* n, const char* allow, const char* deny) {
    set_ptr(m, marker::kNode, n);
    set_vtable(m, vtable_of(kPickupPointVtable, 0x43cb58));
    set_ptr(m, marker::kTown, t);
    at<u32>(m, marker::kNext) = at<u32>(t, town::kPickups);
    if (u8* h = ptr<u8>(m, marker::kNext)) set_ptr(h, marker::kPrev, m);
    at<u32>(m, marker::kPrev) = 0;
    set_ptr(ptr<u8>(m, marker::kTown), town::kPickups, m);
    at<u32>(m, marker::kPickAllow) = 0;
    at<u32>(m, marker::kPickDeny) = 0;
    if (allow) {
        char* s = crt::strdup(allow);
        set_ptr(m, marker::kPickAllow, s);
        crt::strlwr(s);
    }
    if (deny) {
        char* s = crt::strdup(deny);
        set_ptr(m, marker::kPickDeny, s);
        crt::strlwr(s);
    }
    return m;
}

// 0x430620: DropPoint's destructor body: out of the list +0x1b4, the arrow
// deleted (DeleteHierarchy), the lists freed, the base's vtable.
inline void* PUX_THISCALL droppoint_delete_0x430600(void* m, u32 flags);
inline void* const kDropPointVtable[] = {slot(&droppoint_delete_0x430600),
                                         slot(&marker_slot1_0x42f650)};
inline void droppoint_dtor_0x430620(void* m) {
    set_vtable(m, vtable_of(kDropPointVtable, 0x43cb60));
    marker_unlink(m, marker::kTown, town::kDrops);
    if (CcNamedSrtNode* a = ptr<CcNamedSrtNode>(m, marker::kDropArrow)) a->DeleteHierarchy();
    if (void* l = ptr<void>(m, marker::kDropAllow)) crt::free(l);
    if (void* l = ptr<void>(m, marker::kDropDeny)) crt::free(l);
    set_vtable(m, vtable_of(kMarkerVtable, 0x43cb50));
}
// 0x430600 (flags): DropPoint's scalar deleting destructor.
inline void* PUX_THISCALL droppoint_delete_0x430600(void* m, u32 flags) {
    droppoint_dtor_0x430620(m);
    if (flags & 1) ::operator delete(m);
    return m;
}

// 0x430510 (town, null, allow, deny): DropPoint's constructor: first in the
// town's list +0x1b4; with the town's arrow blueprint (+0x5c), an instance in
// the null's room (hidden) at the null's position and rotation; the lists as
// PickupPoint's.
inline void* droppoint_ctor_0x430510(void* m, void* t, CcNull* n, const char* allow, const char* deny) {
    set_ptr(m, marker::kNode, n);
    set_vtable(m, vtable_of(kDropPointVtable, 0x43cb60));
    set_ptr(m, marker::kTown, t);
    at<u32>(m, marker::kNext) = at<u32>(t, town::kDrops);
    if (u8* h = ptr<u8>(m, marker::kNext)) set_ptr(h, marker::kPrev, m);
    at<u32>(m, marker::kPrev) = 0;
    set_ptr(ptr<u8>(m, marker::kTown), town::kDrops, m);
    at<u32>(m, marker::kDropPhase) = 0;
    at<u32>(m, marker::kDropAllow) = 0;
    at<u32>(m, marker::kDropDeny) = 0;
    if (ptr<CcBlueprint>(ptr<u8>(m, marker::kTown), marker::kTownArrow)) {
        CcRoom* r = ptr<CcNull>(m, marker::kNode)->GetRoom();
        CcNamedSrtNode* a = ptr<CcBlueprint>(ptr<u8>(m, marker::kTown), marker::kTownArrow)->MakeInstance(r, true);
        set_ptr(m, marker::kDropArrow, a);
        a->Hide(true);
        a->pos = ptr<CcNull>(m, marker::kNode)->world.t;
        marker_copy_rot(ptr<CcNamedSrtNode>(m, marker::kDropArrow)->rot, ptr<CcNull>(m, marker::kNode));
        ptr<CcNamedSrtNode>(m, marker::kDropArrow)->NotifyChange();
    }
    if (allow) {
        char* s = crt::strdup(allow);
        set_ptr(m, marker::kDropAllow, s);
        crt::strlwr(s);
    }
    if (deny) {
        char* s = crt::strdup(deny);
        set_ptr(m, marker::kDropDeny, s);
        crt::strlwr(s);
    }
    return m;
}

// 0x430690 (out): a drop point's position: its null's world translation,
// or (0, 0, 0) without a null (returned by the hidden pointer).
inline float* droppoint_pos_0x430690(void* m, float* out) {
    float x = 0, y = 0, z = 0;
    if (CcNull* n = ptr<CcNull>(m, marker::kNode)) x = n->world.t.x, y = n->world.t.y, z = n->world.t.z;
    out[0] = x, out[1] = y, out[2] = z;
    return out;
}

// 0x4306f0: shows the arrow (Unhide, recursive), if any.
inline void droppoint_show_0x4306f0(void* m) {
    if (CcNamedSrtNode* a = ptr<CcNamedSrtNode>(m, marker::kDropArrow)) a->Unhide(true);
}
// 0x430700: hides the arrow (Hide, recursive), if any.
inline void droppoint_hide_0x430700(void* m) {
    if (CcNamedSrtNode* a = ptr<CcNamedSrtNode>(m, marker::kDropArrow)) a->Hide(true);
}

// 0x430710 (dt): the arrow spins (RotateByYAxis(dt + dt)) and bobs: its y =
// sin(phase x 3.5) x 0.5 + the null's y + 1; then phase += dt.
template <class X>
inline void droppoint_animate_0x430710(void* m, float dt) {
    using Fp = pux::cc::Fpu<X>;
    CcNamedSrtNode* a = ptr<CcNamedSrtNode>(m, marker::kDropArrow);
    if (!a) return;
    a->rot.RotateByYAxis(F(X(dt) + X(dt)));
    const typename Fp::Trig s = Fp::sin_t(X(at<float>(m, marker::kDropPhase)) * X(3.5f));  // 0x43cb68
    const X y = Fp::trig_mul(X(0.5f), s) + X(ptr<CcNull>(m, marker::kNode)->world.t.y) + X(1.0f);  // 0x43c50c, 0x43c530
    ptr<CcNamedSrtNode>(m, marker::kDropArrow)->pos.y = F(y);
    ptr<CcNamedSrtNode>(m, marker::kDropArrow)->NotifyChange();
    at<float>(m, marker::kDropPhase) = F(X(dt) + X(at<float>(m, marker::kDropPhase)));
}

// 0x430250: a spawn point's distance to the nearest car of its town (list
// +0x184, next +0xe8; a car's position from its slot 6, by a hidden
// pointer): 0 without a null, FLT_MAX without cars; the squared distances
// compared as floats, the square root returned unrounded (ST(0)).
template <class X>
inline X spawnpoint_distance_0x430250(void* m) {
    float min = kFltMax;
    CcNull* n = ptr<CcNull>(m, marker::kNode);
    if (!n) return X(0.0f);  // 0x43c500
    if (!at<u32>(ptr<u8>(m, marker::kTown), town::kCars)) return X(kFltMax);  // 0x43c550
    const float px = n->world.t.x, py = n->world.t.y, pz = n->world.t.z;
    for (u8* c = nullptr;;) {
        c = c ? ptr<u8>(c, 0xe8) : ptr<u8>(ptr<u8>(m, marker::kTown), town::kCars);
        if (!c) break;
        float tmp[3];
        const float* q = vcall<float*>(c, 6, tmp);
        const float qx = q[0], qy = q[1], qz = q[2];
        const X dx = X(qx) - X(px);
        const X dy = X(qy) - X(py);
        const X dz = X(qz) - X(pz);
        const X d = dz * dz + dy * dy + dx * dx;
        if (d < X(min)) min = F(d);  // test ah, 5; jp: only "below" stores
    }
    return pux::cc::Fpu<X>::sqrt(X(min));
}

// ---- what the loaders do inline ---------------------------------------------

// A marker's links as first of the town's list `head` (+8 next, +0xc
// previous); the town is read back from the marker's `town_off`.
inline void marker_link_first(void* m, unsigned town_off, unsigned head) {
    u8* t = ptr<u8>(m, town_off);
    at<u32>(m, marker::kNext) = at<u32>(t, head);
    if (u8* h = ptr<u8>(m, marker::kNext)) set_ptr(h, marker::kPrev, m);
    at<u32>(m, marker::kPrev) = 0;
    set_ptr(ptr<u8>(m, town_off), head, m);
}

// An AnimRef (0x14) of an ANIMSF object or null, first in the town's +0x19c.
inline void marker_new_animref(void* t, void* node) {
    u8* a = static_cast<u8*>(::operator new(marker::kAnimSize));
    if (!a) return;
    set_vtable(a, vtable_of(kAnimRefVtable, 0x43cb4c));
    set_ptr(a, marker::kAnimTown, t);
    at<u32>(a, marker::kAnimNext) = at<u32>(t, town::kAnims);
    if (u8* h = ptr<u8>(a, marker::kAnimNext)) set_ptr(h, marker::kAnimPrev, a);
    at<u32>(a, marker::kAnimPrev) = 0;
    set_ptr(ptr<u8>(a, marker::kAnimTown), town::kAnims, a);
    set_ptr(a, marker::kAnimNode, node);
}

// A SpawnPoint (0x14), first in the town's +0x1a4.
inline void marker_new_spawn(void* t, CcNull* n) {
    u8* m = static_cast<u8*>(::operator new(marker::kSpawnSize));
    if (!m) return;
    set_vtable(m, vtable_of(kSpawnPointVtable, 0x43cb34));
    set_ptr(m, marker::kNode, n);
    set_ptr(m, marker::kTown, t);
    marker_link_first(m, marker::kTown, town::kSpawns);
}

// A FuelPoint (0x14), first in the town's +0x1c4.
inline void marker_new_fuel(void* t, CcNull* n) {
    u8* m = static_cast<u8*>(::operator new(marker::kFuelSize));
    if (!m) return;
    set_vtable(m, vtable_of(kFuelPointVtable, 0x43cb3c));
    set_ptr(m, marker::kNode, n);
    set_ptr(m, marker::kTown, t);
    marker_link_first(m, marker::kTown, town::kFuels);
}

// An AiPoint (0x20), first in the town's +0x1bc, out of the ring.
inline void marker_new_aipoint(void* t, CcNull* n) {
    u8* m = static_cast<u8*>(::operator new(marker::kAiSize));
    if (!m) return;
    set_ptr(m, marker::kNode, n);
    set_vtable(m, vtable_of(kAiPointVtable, 0x43cb44));
    set_ptr(m, marker::kAiTown, t);
    marker_link_first(m, marker::kAiTown, town::kAiPoints);
    at<u32>(m, marker::kAiRingNext) = 0;
    at<u32>(m, marker::kAiRingPrev) = 0;
    at<u32>(m, marker::kAiProps) = 0;
}

// Whether a marker of the list `head` has a null of that name (_stricmp; a
// marker without a null gives _stricmp a null name, as the original).
inline bool marker_has_name(void* t, unsigned head, const char* name) {
    for (u8* m = ptr<u8>(t, head); m; m = ptr<u8>(m, marker::kNext)) {
        CcNull* n = ptr<CcNull>(m, marker::kNode);
        const char* s = n ? n->name().GetName() : nullptr;
        if (!crt::stricmp(s, name)) return true;
    }
    return false;
}
// The duplicate check of the Delivery and Thunder loaders: logs the format
// at `fmt` with the null's name when the list has it already.
inline bool marker_duplicate(void* t, unsigned head, CcNull* n, u32 fmt) {
    if (!marker_has_name(t, head, n->name().GetName())) return false;
    sys::log(ptr<void>(t, town::kGame), exe::str(fmt), n->name().GetName());
    return true;
}

// With the game's debug flag (+0x12c0) and the town's pyramid blueprint
// (+0x60): a pyramid at the null (its room, position and rotation).
inline void marker_pyramid(void* t, CcNull* n) {
    if (!at<u8>(ptr<u8>(t, town::kGame), marker::kGameDebugMarkers)) return;
    if (!ptr<CcBlueprint>(t, marker::kTownPyramid)) return;
    CcRoom* r = n->GetRoom();
    CcNamedSrtNode* p = ptr<CcBlueprint>(t, marker::kTownPyramid)->MakeInstance(r, true);
    p->SetMatrixRotation();
    p->pos = n->world.t;
    marker_copy_rot(p->rot, n);
    p->NotifyChange();
}

// The magic of a null's user data (four signed chars, big-endian; movsx as
// the original), or 0 when there is none (size below 4, signed, or no data).
inline bool marker_magic(CcNull* n, u32* magic) {
    if (int32_t(n->user_size) < 4) return false;
    const int8_t* b = static_cast<const int8_t*>(static_cast<void*>(n->user_data));
    if (!b) return false;
    *magic = ((((u32(int32_t(b[0])) << 8) | u32(int32_t(b[1]))) << 8 | u32(int32_t(b[2]))) << 8) | u32(int32_t(b[3]));
    return true;
}

// Name starts with "ANIMSF" (0x442558; _strnicmp, 6).
inline bool marker_is_animsf(CcNamedSrtNode* n) { return !crt::strnicmp(n->name().GetName(), exe::str(0x442558), 6); }

// The scene's ANIMSF objects as AnimRefs (each loader's first loop).
inline void marker_anim_objects(void* t) {
    CcLoadedScene* s = ptr<CcLoadedScene>(t, town::kScene);
    for (CcObject* o = s->GetNextObject(nullptr); o; o = ptr<CcLoadedScene>(t, town::kScene)->GetNextObject(o))
        if (marker_is_animsf(o)) marker_new_animref(t, o);
}


// The links of the Delivery and Thunder graphs (inline in both): every
// ordered pair of nodes whose PhLine (portals followed, dynamic objects off)
// hits nothing either way, and whose slope dy / distance is strictly between
// -0.5 and 0.5, gets an edge i -> j; else, for two names that differ,
// "warning: angle too high from <j> to: <i>" to the debug output. Then the
// next-hop table, whose result the loader returns.
template <class X>
inline bool marker_link_graph(void* t) {
    aigraph_alloc_0x40de60(ptr<void>(t, town::kGraph));
    for (int32_t i = 0; i < at<int32_t>(ptr<u8>(t, town::kGraph), aigraph::kCount); ++i) {
        CcNull* ni = aigraph_node_0x40de20(ptr<void>(t, town::kGraph), i);
        for (int32_t j = 0; j < at<int32_t>(ptr<u8>(t, town::kGraph), aigraph::kCount); ++j) {
            CcNull* nj = aigraph_node_0x40de20(ptr<void>(t, town::kGraph), j);
            PhLine line;
            line.start = ni->world.t;
            line.room = ni->GetRoom();
            line.end = nj->world.t;
            line.follow = true;
            line.dynamic = false;
            if (line.GetBspCollision()) continue;
            line.start = nj->world.t;
            line.room = nj->GetRoom();
            line.follow = true;
            line.dynamic = false;
            line.end = ni->world.t;
            if (line.GetBspCollision()) continue;
            const CcCoord3d& a = nj->world.t;
            const CcCoord3d& b = ni->world.t;
            const float dx = F(X(a.x) - X(b.x));
            const float dy = F(X(a.y) - X(b.y));
            const float dz = F(X(a.z) - X(b.z));
            const X sum = X(dz) * X(dz) + X(dy) * X(dy) + X(dx) * X(dx);
            X s;
            if (sum == X(1.0f))  // fcom [0x43c530]; test ah, 0x44; jnp: equal (a NaN takes the root)
                s = X(dy);
            else
                s = X(1.0f) / pux::cc::Fpu<X>::sqrt(sum) * X(dy);
            if (s < X(0.5f) && s > X(-0.5f)) {  // 0x43c50c, 0x43c69c
                aigraph_link_0x40deb0<X>(ptr<void>(t, town::kGraph), i, j);
                continue;
            }
            char* from = ni->name().GetName();
            char* to = nj->name().GetName();
            if (!crt::strcmp(to, from)) continue;
            char buf[256];
            crt::sprintf(buf, exe::str(0x44381c), nj->name().GetName(), ni->name().GetName());  // "warning: angle too high from %s to: %s\n"
            crt::output_debug_string(buf);
        }
    }
    return pathfinder_build_0x40e020<X>(ptr<void>(t, town::kGraph));
}

// The nulls of the scene, counted (the graph's capacity).
inline int32_t marker_count_nulls(void* t) {
    int32_t n = 0;
    for (CcNull* x = ptr<CcLoadedScene>(t, town::kScene)->GetNextNull(nullptr); x;
         x = ptr<CcLoadedScene>(t, town::kScene)->GetNextNull(x))
        ++n;
    return n;
}
// A new AI graph (0x18) for the game, of that capacity, at the town's +0x11c.
inline void marker_new_graph(void* t, int32_t capacity) {
    void* g = ::operator new(aigraph::kSize);
    if (g) g = aigraph_ctor_0x40dd00(g, ptr<void>(t, town::kGame), capacity);
    set_ptr(t, town::kGraph, g);
}

// ---- the loaders -------------------------------------------------------------

// The town.pnt lists of a PKP1 point (Delivery Express): Towns\<t>\town.pnt
// (0x443954, "r"); if it opens, the lists come only from it: after the line
// "pickup <null name>", an "\tallow " line whose tags (strstr) append fixed
// package lists (the exe's: "el", "mat", "bil", "mcdonalds", "marker") to
// list 1, and a "\tdisallow " line (this one or the next) copied as list 2.
// Points not in the file get no lists. Without the file, the lists of the
// null's data (flag +4, text +5; flag +0x105, text +0x106). The buffers are
// on the original's stack (0x617c bytes); static here (a 32-bit frame over a
// page would call _chkstk).
inline void marker_pickup_lists(void* t, CcNull* n, const char** allow, const char** deny) {
    static char line[0x2000], allow_buf[0x2000], deny_buf[0x2000];
    const u8* data = static_cast<const u8*>(static_cast<void*>(n->user_data));
    *allow = nullptr;
    *deny = nullptr;
    crt::sprintf(line, exe::str(0x443954), ptr<char>(t, town::kName));  // "Towns\%s\town.pnt"
    crt::File* f = crt::fopen(line, exe::str(0x4435a8));                 // "r"
    if (!f) {
        if (data[4]) *allow = reinterpret_cast<const char*>(data + 5);
        if (data[0x105]) *deny = reinterpret_cast<const char*>(data + 0x106);
        return;
    }
    crt::fgets(line, 0x2000, f);
    while (!crt::feof(f)) {
        if (!crt::strncmp(exe::str(0x44394c), line, 7)) {  // "pickup "
            if (crt::strchr(line, '\r')) *crt::strchr(line, '\r') = 0;
            if (crt::strchr(line, '\n')) *crt::strchr(line, '\n') = 0;
            if (!crt::strcmp(line + 7, n->name().GetName())) {
                crt::memset(allow_buf, 0, 0x2000);
                crt::fgets(line, 0x2000, f);
                if (!crt::strncmp(exe::str(0x443944), line, 7)) {  // "\tallow "
                    // tag (strstr in the rest of the line) -> list appended
                    if (crt::strstr(line + 7, exe::str(0x443940))) crt::strcat(allow_buf, exe::str(0x443900));
                    if (crt::strstr(line + 7, exe::str(0x4438f8))) crt::strcat(allow_buf, exe::str(0x4438cc));
                    if (crt::strstr(line + 7, exe::str(0x4424a8))) crt::strcat(allow_buf, exe::str(0x4438b0));
                    if (crt::strstr(line + 7, exe::str(0x4438a4))) crt::strcat(allow_buf, exe::str(0x443868));
                    if (crt::strstr(line + 7, exe::str(0x443860))) crt::strcat(allow_buf, exe::str(0x443850));
                    *allow = allow_buf;
                }
                if (crt::strncmp(exe::str(0x44394c), line, 7)) {  // not the next "pickup "
                    crt::memset(deny_buf, 0, 0x2000);
                    if (crt::strncmp(exe::str(0x443844), line, 7)) crt::fgets(line, 0x2000, f);  // "\tdisallow "
                    if (!crt::strncmp(exe::str(0x443844), line, 7)) {
                        crt::strcpy(deny_buf, line + 7);
                        *deny = deny_buf;
                    }
                }
                break;
            }
        }
        crt::fgets(line, 0x2000, f);
    }
    crt::fclose(f);
}

// 0x42ebd0: the Delivery Express markers (and the attract demo's): the
// ANIMSF objects and nulls as AnimRefs; a graph sized for every null; per
// null by magic: DRP1 / DRP0 drop points (DRP0 with the data's lists), AIP0
// AI points, FUEL fuel points, PKP0 / PKP1 pickup points (PKP1 with the
// town.pnt or data lists), each also a graph node (and a debug pyramid);
// SPWN spawn points (not in the graph); duplicates by name logged and
// skipped. Then the graph's links and next-hop table, whose result it
// returns.
template <class X>
bool town_markers_delivery_0x42ebd0(void* t) {
    marker_anim_objects(t);
    marker_new_graph(t, marker_count_nulls(t));
    for (CcNull* n = ptr<CcLoadedScene>(t, town::kScene)->GetNextNull(nullptr); n;
         n = ptr<CcLoadedScene>(t, town::kScene)->GetNextNull(n)) {
        n->GetWorldRelation();
        if (marker_is_animsf(n)) {
            marker_new_animref(t, n);
            continue;
        }
        u32 magic;
        if (!marker_magic(n, &magic)) continue;
        const u8* data = static_cast<const u8*>(static_cast<void*>(n->user_data));
        switch (magic) {
        case marker::kDRP1:
            if (marker_duplicate(t, town::kDrops, n, 0x442534)) continue;  // "Warning: Duplicate Drop point: %s"
            if (void* m = ::operator new(marker::kDropSize)) droppoint_ctor_0x430510(m, t, n, nullptr, nullptr);
            break;
        case marker::kDRP0: {
            if (marker_duplicate(t, town::kDrops, n, 0x442534)) continue;
            const char* allow = data[4] ? reinterpret_cast<const char*>(data + 5) : nullptr;
            const char* deny = data[0x105] ? reinterpret_cast<const char*>(data + 0x106) : nullptr;
            if (void* m = ::operator new(marker::kDropSize)) droppoint_ctor_0x430510(m, t, n, allow, deny);
            break;
        }
        case marker::kAIP0:
            if (marker_duplicate(t, town::kAiPoints, n, 0x442514)) continue;  // "... AI point: %s"
            marker_new_aipoint(t, n);
            break;
        case marker::kFUEL:
            if (marker_duplicate(t, town::kFuels, n, 0x4424f0)) continue;  // "... Fuel point: %s"
            marker_new_fuel(t, n);
            break;
        case marker::kSPWN:
            if (marker_duplicate(t, town::kSpawns, n, 0x4424cc)) continue;  // "... Spawn point: %s"
            marker_new_spawn(t, n);
            continue;  // not a graph node
        case marker::kPKP1: {
            if (marker_duplicate(t, town::kPickups, n, 0x4424a8)) continue;  // "... Pickup point: %s"
            const char *allow, *deny;
            marker_pickup_lists(t, n, &allow, &deny);
            if (void* m = ::operator new(marker::kPickupSize)) pickuppoint_ctor_0x430330(m, t, n, allow, deny);
            break;
        }
        case marker::kPKP0:
            if (marker_duplicate(t, town::kPickups, n, 0x4424a8)) continue;
            if (void* m = ::operator new(marker::kPickupSize)) pickuppoint_ctor_0x430330(m, t, n, nullptr, nullptr);
            break;
        default:
            continue;
        }
        aigraph_add_0x40de00(ptr<void>(t, town::kGraph), n);
        marker_pyramid(t, n);
    }
    return marker_link_graph<X>(t);
}

// 0x42f660: the Formula Express markers: ANIMSF AnimRefs; AIP0 AI points
// (with debug pyramids); for PKP0 / PKP1 a random package type (rand() %
// the game's count, 0x41c350 / 0x41c380) as a prop (0x42ac20, 0x100 bytes)
// at the null (position, room, rotation, no velocity), with a pyramid; SPWN
// spawn points. Then the AI points in a ring (+0x10 next, +0x14 previous,
// first town+0x1dc): from the first spawn point's null, each time the
// nearest AI point not in the ring yet. Then each prop of the town's list
// +0x194 (next +0xe8; position from its slot 7) nearer to a ring point than
// the previous ring point is, and on its side (x/z dot product > 0), is
// chained to that point (+0x18, then the props' +0xf0). True.
template <class X>
bool town_markers_formula_0x42f660(void* t) {
    marker_anim_objects(t);
    for (CcNull* n = ptr<CcLoadedScene>(t, town::kScene)->GetNextNull(nullptr); n;
         n = ptr<CcLoadedScene>(t, town::kScene)->GetNextNull(n)) {
        n->GetWorldRelation();
        if (marker_is_animsf(n)) {
            marker_new_animref(t, n);
            continue;
        }
        u32 magic;
        if (!marker_magic(n, &magic)) continue;
        if (magic > marker::kPKP1) {
            if (magic == marker::kSPWN) marker_new_spawn(t, n);
        } else if (magic >= marker::kPKP0) {
            // the prop's place (0x48 bytes on the stack: CcPosition, rotation, velocity)
            struct {
                CcPosition p;
                CcMatrixRot rot;
                CcCoord3d vel;
            } place;
            place.p = n->world.t;
            place.p.room = n->GetRoom();
            marker_copy_rot(place.rot, n);
            place.vel.x = 0, place.vel.y = 0, place.vel.z = 0;
            const int32_t count = game_count_package_types_0x41c350(ptr<Game>(t, town::kGame));
            void* type = game_package_type_0x41c380(ptr<Game>(t, town::kGame), crt::rand() % count);
            if (void* p = ::operator new(0x100)) prop_ctor_0x42ac20(p, type, ptr<Game>(t, town::kGame), 0, &place);
            marker_pyramid(t, n);
        } else if (magic == marker::kAIP0) {
            marker_new_aipoint(t, n);
            marker_pyramid(t, n);
        }
    }
    // the ring
    CcNull* sn = ptr<CcNull>(ptr<u8>(t, town::kSpawns), marker::kNode);  // the first spawn point (none: a crash, as the original)
    const CcCoord3d* ref = sn ? &sn->world.t : nullptr;
    u8* prev = nullptr;
    for (int32_t k = 0;; ++k) {
        if (!at<int32_t>(t, marker::kTownAiCount))  // the count, made once (0x42d0f0 inline)
            for (u8* p = ptr<u8>(t, town::kAiPoints); p; p = ptr<u8>(p, marker::kNext)) ++at<int32_t>(t, marker::kTownAiCount);
        if (!(k < at<int32_t>(t, marker::kTownAiCount))) break;
        u8* best = nullptr;
        float min = kFltMax;
        for (u8* p = ptr<u8>(t, town::kAiPoints); p; p = ptr<u8>(p, marker::kNext)) {
            bool in_ring = false;
            for (u8* q = ptr<u8>(t, marker::kTownRing); q; q = ptr<u8>(q, marker::kAiRingNext))
                if (q == p) {
                    in_ring = true;
                    break;
                }
            if (in_ring) continue;
            CcNull* pn = ptr<CcNull>(p, marker::kNode);
            const CcCoord3d* a = pn ? &pn->world.t : nullptr;
            const X dx = X(a->x) - X(ref->x);
            const X dy = X(a->y) - X(ref->y);
            const X dz = X(a->z) - X(ref->z);
            const X d = dz * dz + dy * dy + dx * dx;
            if (d < X(min)) {
                min = F(d);
                best = p;
            }
        }
        if (prev)
            set_ptr(prev, marker::kAiRingNext, best);
        else
            set_ptr(t, marker::kTownRing, best);
        set_ptr(best, marker::kAiRingPrev, prev);  // none found: a crash, as the original
        prev = best;
        CcNull* bn = ptr<CcNull>(best, marker::kNode);
        ref = bn ? &bn->world.t : nullptr;
    }
    if (prev) {
        at<u32>(prev, marker::kAiRingNext) = at<u32>(t, marker::kTownRing);
        set_ptr(ptr<u8>(t, marker::kTownRing), marker::kAiRingPrev, prev);
    }
    // the props near each ring point
    u8* cur = ptr<u8>(t, marker::kTownRing);
    do {
        // a place as for the props, filled and not used (as the original)
        struct {
            CcPosition p;
            CcMatrixRot rot;
            CcCoord3d vel;
        } place;
        if (CcNull* cn = ptr<CcNull>(cur, marker::kNode)) {
            place.p = cn->world.t;
            place.p.room = ptr<CcNull>(cur, marker::kNode)->GetRoom();
            marker_copy_rot(place.rot, ptr<CcNull>(cur, marker::kNode));
            place.vel.x = 0, place.vel.y = 0, place.vel.z = 0;
        }
        (void)place;
        CcNull* cn = ptr<CcNull>(cur, marker::kNode);
        const CcCoord3d* c = cn ? &cn->world.t : nullptr;
        CcNull* pn = ptr<CcNull>(ptr<u8>(cur, marker::kAiRingPrev), marker::kNode);
        const CcCoord3d* pp = pn ? &pn->world.t : nullptr;
        const float dx = F(X(pp->x) - X(c->x));
        const X dy = X(pp->y) - X(c->y);
        const X dzx = X(pp->z) - X(c->z);
        const float dz = F(dzx);  // fst: the product takes the unrounded one
        const float len2 = F(dzx * X(dz) + dy * dy + X(dx) * X(dx));
        for (u8* it = nullptr;;) {
            it = it ? ptr<u8>(it, 0xe8) : ptr<u8>(t, marker::kTownProps);
            if (!it) break;
            const float* q = vcall<float*>(it, 7);
            const X bx = X(q[0]) - X(c->x);
            const X by = X(q[1]) - X(c->y);
            const X bzx = X(q[2]) - X(c->z);
            const float bz = F(bzx);
            const X d = bzx * X(bz) + by * by + bx * bx;
            if (!(d < X(len2))) continue;  // test ah, 5; jp
            const X dot = X(bz) * X(dz) + bx * X(dx);
            if (!(dot > X(0.0f))) continue;  // and 0x4100: below, equal or unordered
            if (u8* l = ptr<u8>(cur, marker::kAiProps)) {
                while (ptr<u8>(l, 0xf0)) l = ptr<u8>(l, 0xf0);
                set_ptr(l, 0xf0, it);
            } else {
                set_ptr(cur, marker::kAiProps, it);
            }
        }
        cur = ptr<u8>(cur, marker::kAiRingNext);
    } while (cur != ptr<u8>(t, marker::kTownRing));
    return true;
}

// 0x42fca0: the Thunder Race markers: ANIMSF AnimRefs; a graph sized for
// every null, with each AIP0 null as a node (no marker object; a debug
// pyramid); SPWN spawn points (duplicates logged and skipped). Then the
// graph's links and table, whose result it returns.
template <class X>
bool town_markers_thunder_0x42fca0(void* t) {
    marker_anim_objects(t);
    marker_new_graph(t, marker_count_nulls(t));
    for (CcNull* n = ptr<CcLoadedScene>(t, town::kScene)->GetNextNull(nullptr); n;
         n = ptr<CcLoadedScene>(t, town::kScene)->GetNextNull(n)) {
        n->GetWorldRelation();
        if (marker_is_animsf(n)) {
            marker_new_animref(t, n);
            continue;
        }
        u32 magic;
        if (!marker_magic(n, &magic)) continue;
        if (magic == marker::kAIP0) {
            aigraph_add_0x40de00(ptr<void>(t, town::kGraph), n);
            marker_pyramid(t, n);
        } else if (magic == marker::kSPWN) {
            if (marker_duplicate(t, town::kSpawns, n, 0x4424cc)) continue;
            marker_new_spawn(t, n);
        }
    }
    return marker_link_graph<X>(t);
}


// The marker loaders (below "TOWN-SECTION"), declared for the scene load.
template <class X>
bool town_markers_delivery_0x42ebd0(void* t);
template <class X>
bool town_markers_formula_0x42f660(void* t);
template <class X>
bool town_markers_thunder_0x42fca0(void* t);

// ---- the town: scene load, per-frame update, game helpers -------------------

// 0x428a80 (a, b, c, d): four floats at +0, +4, +8, +0xc (a rectangle).
inline void rect_set_0x428a80(void* r, float a, float b, float c, float d) {
    at<float>(r, 0x0) = a;
    at<float>(r, 0x4) = b;
    at<float>(r, 0x8) = c;
    at<float>(r, 0xc) = d;
}

// 0x428aa0 (sx, sy): +0 and +8 times sx, +4 and +0xc times sy.
template <class X>
inline void rect_scale_0x428aa0(void* r, float sx, float sy) {
    at<float>(r, 0x0) = F(X(sx) * X(at<float>(r, 0x0)));
    at<float>(r, 0x4) = F(X(sy) * X(at<float>(r, 0x4)));
    at<float>(r, 0x8) = F(X(sx) * X(at<float>(r, 0x8)));
    at<float>(r, 0xc) = F(X(sy) * X(at<float>(r, 0xc)));
}

// 0x42c5d0: loads the scene once (+0x148): Towns\<t>\<t>-<v>.ccf into the
// world (the game's CcCallback, game + 4, gets the progress), the backdrop
// null of Towns\<t>\Backdrop.ccf, the first blueprints of General\Arrow.ccf,
// pyramid.ccf and direction.ccf (twice), the map, points and turbo
// textures, the nine HUD rectangles (halved with their textures when the
// setting 0x40f330 is below 1), then by game mode: 1 a room with the two
// direction instances (hidden) and the Delivery markers, 4 the Delivery
// markers, 2 Formula, 3 Thunder Race (false if they fail). Then the
// camera's far distance (+0x13c), a partial grey projector added to the
// world (+0x1e8, disabled), and the scene's rooms and static BSP nodes
// written to the debug output.
template <class X>
inline bool town_load_0x42c5d0(void* t) {
    if (at<u8>(t, town::kLoaded)) return true;
    Game* const g = ptr<Game>(t, town::kGame);
    CcWorld* const world = ptr<CcWorld>(t, town::kWorld);
    GtTextureGroup* const tg = ptr<GtTextureGroup>(t, town::kTextures);
    char path[0x100];
    crt::sprintf(path, exe::str(0x442494), ptr<char>(t, town::kName), ptr<char>(t, town::kName), ptr<char>(t, town::kVariant));
    // The game object's CcCallback base (+4): its slot 0 is the loading progress
    // (0x41fea0, `this` = game + 4). Natively a C++ CcCallback has an 8-byte
    // vtable pointer and cannot live at +4 of the raw game object, so an adapter
    // forwards to the same handler.
#ifdef PUX_SUBST
    CcCallback* const cb = g ? reinterpret_cast<CcCallback*>(reinterpret_cast<u8*>(g) + 4) : nullptr;
#else
    struct Progress final : CcCallback {
        u8* self = nullptr;
        void Callback(float progress, char* text) override { loading_progress_0x41fea0<pux::cc::Real>(self, progress, text); }
    };
    static Progress adapter;
    adapter.self = g ? reinterpret_cast<u8*>(g) + 4 : nullptr;
    CcCallback* const cb = g ? &adapter : nullptr;
#endif
    CcLoadedScene* const scene = world->LoadScene(path, ptr<GtTextureGroup>(t, town::kTextures), 0, cb);
    set_ptr(t, town::kScene, scene);
    if (!scene) return false;
    crt::sprintf(path, exe::str(0x44247c), ptr<char>(t, town::kName));
    if (CcLoadedScene* s = ptr<CcWorld>(t, town::kWorld)->LoadScene(path, ptr<GtTextureGroup>(t, town::kTextures), 0, nullptr)) {
        set_ptr(t, 0x58, s->GetNullByName(xstr(0x442470)));
        cc_delete(s);
    }
    // General\Arrow.ccf, pyramid.ccf, direction.ccf twice: blueprints only (0x2000)
    const struct {
        u32 file;
        unsigned field;
    } kBlueprints[] = {{0x44245c, 0x5c}, {0x442448, 0x60}, {0x442430, 0x68}, {0x442430, 0x6c}};
    for (const auto& b : kBlueprints)
        if (CcLoadedScene* s = ptr<CcWorld>(t, town::kWorld)->LoadScene(xstr(b.file), ptr<GtTextureGroup>(t, town::kTextures), 0x2000, nullptr)) {
            set_ptr(t, b.field, s->GetNextBlueprint(nullptr));
            cc_delete(s);
        }
    set_ptr(t, 0x168, tg->LoadTexture(xstr(0x442400), ptr<char>(t, town::kName), ptr<char>(t, town::kVariant)));
    set_ptr(t, 0x16c, ptr<GtTextureGroup>(t, town::kTextures)->LoadTexture(xstr(0x4423f0)));
    set_ptr(t, 0x170, ptr<GtTextureGroup>(t, town::kTextures)->LoadTexture(xstr(0x4423e0)));
    // the HUD rectangles (immediates of the code)
    rect_set_0x428a80(&at<u8>(t, 0x80), 0.0f, 16.0f, 8.0f, 8.0f);
    rect_set_0x428a80(&at<u8>(t, 0x90), 8.0f, 0.0f, 8.0f, 8.0f);
    rect_set_0x428a80(&at<u8>(t, 0xa0), 33.0f, 3.0f, 30.0f, 29.0f);
    rect_set_0x428a80(&at<u8>(t, 0xb0), 105.0f, 6.0f, 11.0f, 11.0f);
    rect_set_0x428a80(&at<u8>(t, 0xc0), 72.0f, 3.0f, 23.0f, 27.0f);
    rect_set_0x428a80(&at<u8>(t, 0xd0), 113.0f, 51.0f, 77.0f, 77.0f);
    rect_set_0x428a80(&at<u8>(t, 0xe0), 193.0f, 66.0f, 62.0f, 62.0f);
    rect_set_0x428a80(&at<u8>(t, 0xf0), 142.0f, 22.0f, 31.0f, 18.0f);
    rect_set_0x428a80(&at<u8>(t, 0x100), 193.0f, 1.0f, 62.0f, 62.0f);
    if (at<u32>(g, 0x54) < 1) {
        const unsigned kTextureFields[] = {0x168, 0x16c, 0x170};
        for (unsigned f : kTextureFields)
            if (GtTexture* tex = ptr<GtTextureReference>(t, f)->GetTexture()) tex->Scale(0.5f);  // slot 2
        for (unsigned r = 0x80; r <= 0x100; r += 0x10) rect_scale_0x428aa0<X>(&at<u8>(t, r), 0.5f, 0.5f);
    }
    switch (at<int32_t>(ptr<u8>(t, town::kGame), game::kMode)) {  // jump table 0x42dbcc
    case 1:
        set_ptr(t, 0x64, cc_new<CcRoom>(ptr<CcWorld>(t, town::kWorld)));
        if (CcBlueprint* b = ptr<CcBlueprint>(t, 0x68)) set_ptr(t, 0x70, b->MakeInstance(ptr<CcRoom>(t, 0x64), true));
        if (CcNamedSrtNode* n = ptr<CcNamedSrtNode>(t, 0x70)) n->Hide(true);  // slot 2
        if (CcBlueprint* b = ptr<CcBlueprint>(t, 0x6c)) set_ptr(t, 0x74, b->MakeInstance(ptr<CcRoom>(t, 0x64), true));
        if (CcNamedSrtNode* n = ptr<CcNamedSrtNode>(t, 0x74)) n->Hide(true);
        [[fallthrough]];
    case 4:
        if (!town_markers_delivery_0x42ebd0<X>(t)) return false;
        break;
    case 2:
        if (!town_markers_formula_0x42f660<X>(t)) return false;
        break;
    case 3:
        if (!town_markers_thunder_0x42fca0<X>(t)) return false;
        break;
    default:
        break;
    }
    ptr<CcCamera>(ptr<u8>(t, town::kGame), game::kCamera)->SetClippingDist(0.01f, at<float>(t, 0x13c));  // 0x3c23d70a
    {
        CcProjector proj;
        proj.use_axis = 1;
        proj.enabled = 1;
        proj.SetColor(0.5f, 0.5f, 0.5f);
        proj.SetPartial();
        CcProjector* p = proj.AddToRoom(ptr<CcWorld>(t, town::kWorld));
        set_ptr(t, 0x1e8, p);
        p->enabled = 0;
    }
    crt::output_debug_string(exe::str(0x443760));  // "Bsp tree:\n"
    char line[0x100];
    for (CcRoom* r = ptr<CcLoadedScene>(t, town::kScene)->GetNextRoom(nullptr); r;
         r = ptr<CcLoadedScene>(t, town::kScene)->GetNextRoom(r)) {
        // "room: %s\n" with the name and (unused) prefix words of the room's CcName
        crt::sprintf(line, exe::str(0x443754), static_cast<char*>(r->name().name), static_cast<char*>(r->name().prefix));
        crt::output_debug_string(line);
        for (CcBspTree* b = r->static_bsp; b; b = b->next) {
            CcBspNode* n = b->root;
            const CcCoord3d p = n->point, nn = n->normal;  // copied to the stack first, as the original
            crt::sprintf(line, exe::str(0x443734), double(p.x), double(p.y), double(p.z));  // "bsp node pos ..."
            crt::output_debug_string(line);
            crt::sprintf(line, exe::str(0x443714), double(nn.x), double(nn.y), double(nn.z));  // "bsp node normal ..."
            crt::output_debug_string(line);
        }
    }
    at<u8>(t, town::kLoaded) = 1;
    return true;
}

// 0x42d220, Town slot 2 (the task's update), the current town only: when the
// list +0x1e4 (skid marks: +0 next, +4 town, +8 width, +0xc age, +0x10
// CcTexLayerReference chain) holds more than 100, the first (n - 100) age
// faster (by (2 - i / (n - 100)) x delta x 100,000 ticks, the next 20 by
// (1 - k x 0.05) x delta x 100,000, ftol): one at 1,000,000 or more is
// unlinked (0x431130), its layers released and freed; else, above 0, its
// layers' +0x44 get half of width - age x 1e-5 / (10 / width). Then the
// tutorial steps (+0x78, timer +0x7c in ticks, the task's last delta +0x40
// added while a step waits) on the player's car (game +0x12e0): 1 until the
// car's +0x160, 2 and 3 after 5 s each, 4 until a carried package (0x437090)
// whose type's +0x11 is clear, 5 until the car's body +0x4c is not 0, 6
// while the car's +0x1128 is below 10.
template <class X>
inline void PUX_THISCALL town_update_0x42d220(void* t) {
    u8* const g = ptr<u8>(t, town::kGame);
    if (ptr<void>(g, game::kTown) != t) return;
    const int32_t count = at<int32_t>(t, 0x1e0);
    if (count > 100) {
        u8* e = ptr<u8>(t, 0x1e4);
        int32_t i = 0;
        const int32_t m = count - 100;
        int32_t k = -m;
        while (e) {
            u8* const next = ptr<u8>(e, 0);
            i64 add = 0;
            if (i < m)
                add = static_cast<i64>((X(2.0f) - X(i) / X(m)) * X(at<float>(t, task::kDelta)) * X(100000.0));  // 0x43c740, 0x43c510; _ftol
            else if (k < 20)
                add = static_cast<i64>((X(1.0f) - X(k) * X(0.05f)) * X(at<float>(t, task::kDelta)) * X(100000.0));  // 0x43c530, 0x43cb20
            const float age = F(X(add) + X(at<float>(e, 0xc)));  // fild qword: add is exact
            at<float>(e, 0xc) = age;
            if (!(age >= 1000000.0f)) {  // 0x43cb1c; C0 (below, or a NaN)
                if (age > 0.0f) {        // 0x43c500; neither below, equal nor unordered
                    const X w = X(at<float>(e, 8));
                    const float v = F(w - (X(age) * X(9.999999747378752e-06f)) / (X(10.0f) / w));  // 0x43c748, 0x43c544
                    for (CcTexLayerReference* r = ptr<CcTexLayerReference>(e, 0x10); r; r = r->next)
                        if (CcTexLayer* l = r->layer) l->rgbi[3] = F(X(v) * X(0.5f));  // +0x44; 0x43c50c
                }
            } else {
                skidseg_unlink_0x431130(e);
                for (CcTexLayerReference* r = ptr<CcTexLayerReference>(e, 0x10); r; r = r->next) static_cast<CcTexLayer*>(r->layer)->Release();
                if (CcTexLayerReference* r = ptr<CcTexLayerReference>(e, 0x10)) cc_delete(r);
                at<u32>(e, 0x10) = 0;
                ::operator delete(e);
            }
            ++i;
            ++k;
            e = next;
        }
    }
    u8* car;
    switch (at<int32_t>(t, 0x78)) {  // jump table 0x42e574
    case 1:
        if (!(car = ptr<u8>(g, 0x12d4))) return;
        if (at<u8>(car, 0x160)) {
            at<int32_t>(t, 0x7c) = 0;
            at<int32_t>(t, 0x78) = 2;
            return;
        }
        break;
    case 2:
    case 3:
        if (at<int32_t>(t, 0x7c) > 500000) {
            at<int32_t>(t, 0x7c) = 0;
            at<int32_t>(t, 0x78) = at<int32_t>(t, 0x78) + 1;
            return;
        }
        break;
    case 4: {
        if (!(car = ptr<u8>(g, 0x12d4))) return;
        bool any = false;
        u8* p = static_cast<u8*>(vehicle_next_package_0x437090(car, nullptr));
        if (!p) break;
        do {
            if (!at<u8>(ptr<u8>(p, 0x114), 0x11)) any = true;
            p = static_cast<u8*>(vehicle_next_package_0x437090(car, p));
        } while (p);
        if (!any) break;
        at<int32_t>(t, 0x7c) = 0;
        at<int32_t>(t, 0x78) = 5;
        return;
    }
    case 5:
        if (!(car = ptr<u8>(g, 0x12d4))) return;
        if (!(at<float>(ptr<u8>(car, 0xf4), 0x4c) == 0.0f)) {  // test ah, 0x44; jnp: only "equal" waits
            at<int32_t>(t, 0x7c) = 0;
            at<int32_t>(t, 0x78) = 6;
            return;
        }
        break;
    case 6:
        if (!(car = ptr<u8>(g, 0x12d4))) return;
        if (!(at<float>(car, 0x1128) < 10.0f)) return;  // 0x43c544; test ah, 5; jp
        break;
    default:
        return;
    }
    at<int32_t>(t, 0x7c) = at<int32_t>(t, 0x7c) + at<int32_t>(t, task::kLastDelta);
}

// The Town's vtable natively (0x43cb10's slots).
#ifdef PUX_SUBST
inline void* const* const kTownVtable = nullptr;
#else
inline void* const kTownVtable[] = {slot(&town_delete_0x42c4f0), slot(&nop_0x411930),
                                    slot(&town_update_0x42d220<pux::cc::Real>)};
#endif

// 0x424a00 (game): loads the selected town (+0x12c8): the clock reset, the
// scene (unloaded again if it fails: false), the tutorial step +0x78 = 1
// when the setting 0x40f3b0 is on in Delivery Express (the setting then
// cleared), +0x7c = 0, the camera's rotation mode set and changed.
template <class X>
inline bool game_load_town_0x424a00(Game* g) {
    if (!at<u32>(g, game::kTown)) return false;
    clock_reset(g);
    if (!town_load_0x42c5d0<X>(ptr<void>(g, game::kTown))) {
        obj_0x42cb90(ptr<void>(g, game::kTown));
        return false;
    }
    at<u32>(ptr<u8>(g, game::kTown), 0x78) = 0;
    if (config_get_31_0x40f3b0(ptr<void>(g, game::kSettings)) && at<int32_t>(g, game::kMode) == 1) {
        at<u32>(ptr<u8>(g, game::kTown), 0x78) = 1;
        config_set_31_0x40f3c0(ptr<void>(g, game::kSettings), 0);
    }
    at<u32>(ptr<u8>(g, game::kTown), 0x7c) = 0;
    ptr<CcCamera>(g, game::kCamera)->SetMatrixRotation();
    ptr<CcCamera>(g, game::kCamera)->NotifyChange();
    return true;
}

}  // namespace pux::pue1::game
