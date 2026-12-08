// Leaf helpers of Pickup.exe (docs/game/pickup-exe.md, "Suggested porting order"
// step 1), ported from the assembly: the game object's requests, list walks,
// rankings and content lookups (0x41bd50-0x41c440), the town's list helpers
// (0x42ce80-0x42d200), the marker accessors (0x430110-0x4301a0) and the
// pickup/drop allow and deny tests, the player getters (0x42b430-0x42b520),
// the settings object's getters/setters (0x40f330-0x40f3c0) and its lock test
// (0x40ef50). They call nothing of the executable but each other.
//
// The lists are the original's intrusive ones: a head word in the owner and a
// next word in each element. The original walks them with an inlined
// "p = p ? p->next : head" step, kept here (leaf_detail::step).
#pragma once

#include "cc/ccstring.h"
#include "cc/room.h"
#include "cc/srtnode.h"
#include "game/crt.h"
#include "game/exe.h"
#include "game/fpu.h"
#include "game/objects.h"

namespace pux::pue1::game {

namespace leaf_detail {
// The inlined list step: the owner's head (word at `head`) when p is 0, else
// p's next word (at `next`).
template <class O>
inline u8* step(O* owner, unsigned head, u8* p, unsigned next) {
    return p ? ptr<u8>(p, next) : ptr<u8>(owner, head);
}
// The 32-bit word the original keeps for a pointer.
inline u32 bits(const void* p) { return p ? pux::cc::ptr_bits(const_cast<void*>(p)) : 0u; }
// The idx-th element (0-based, signed compare: a negative index gives the
// first) of a list: the loop "p = step; if !p stop; i = n++; while i < idx".
template <class O>
inline u8* nth(O* owner, unsigned head, unsigned next, int32_t idx) {
    u8* p = nullptr;
    int32_t n = 0;
    for (;;) {
        p = step(owner, head, p, next);
        if (!p) return nullptr;
        const int32_t i = n++;
        if (!(i < idx)) return p;
    }
}
template <class O>
inline u32 count(O* owner, unsigned head, unsigned next) {
    u32 n = 0;
    for (u8* p = step(owner, head, nullptr, next); p; p = step(owner, head, p, next)) ++n;
    return n;
}
// The town's counts cached in a word (0 = not counted yet): counted with an
// increment of the word itself per element, as the original does.
inline u32 cached_count(void* t, unsigned head, unsigned next, unsigned cache) {
    if (!at<u32>(t, cache))
        for (u8* p = step(t, head, nullptr, next); p; p = step(t, head, p, next)) ++at<u32>(t, cache);
    return at<u32>(t, cache);
}
// A selection sort of the game's player list (+0x1230, next +0x4) into a
// second list through each player's +0xc (next) / +0x10 (prev), +0x1b marking
// the players already placed: the inlined prologue of 0x41bda0 & co., which
// clears the three fields of every player.
inline void sort_clear(Game* g) {
    for (u8* p = step(g, 0x1228, nullptr, 0x4); p; p = step(g, 0x1228, p, 0x4)) {
        at<u32>(p, 0xc) = 0;
        at<u32>(p, 0x10) = 0;
        at<u8>(p, 0x1b) = 0;
    }
}
// Appends the chosen player to the sorted list (head, tail).
inline void sort_append(u8* best, u8*& head, u8*& tail) {
    at<u8>(best, 0x1b) = 1;
    set_ptr(best, 0x10, tail);
    at<u32>(best, 0xc) = 0;
    if (tail) set_ptr(tail, 0xc, best);
    tail = best;
    if (!head) head = best;
}
// The 0x40-byte local copy of a package type's name (+0x14), lower-cased, of
// the allow/deny tests (the original's inlined strcpy: no bound).
inline bool listed(const char* list, void* type, bool found_means) {
    char buf[0x40];
    const char* s = ptr<char>(type, 0x14);
    char* d = buf;
    while ((*d++ = *s++)) {
    }
    crt::strlwr(buf);
    return (crt::strstr(list, buf) != nullptr) == found_means;
}
}  // namespace leaf_detail

// ---- the game object (0x41bd50-0x41c440) ---------------------------------------------------

// 0x41bd50: request state s (+0x284), applied at the next frame (frame.h).
inline void game_request_state_0x41bd50(Game* g, u32 s) { at<u32>(g, 0x284) = s; }
// 0x41bd60: request sub-state +0x288 = s, re-entering the current state.
inline void game_request_sub_0x41bd60(Game* g, u32 s) {
    at<u32>(g, 0x284) = at<u32>(g, 0x294);
    at<u32>(g, 0x288) = s;
}
// 0x41bd80: request sub-state +0x28c = s, re-entering the current state.
inline void game_request_sub2_0x41bd80(Game* g, u32 s) {
    at<u32>(g, 0x284) = at<u32>(g, 0x294);
    at<u32>(g, 0x28c) = s;
}

// 0x41bda0: the players sorted by the float +0x4c, highest first; returns the
// head (sorted list: leaf_detail::sort_clear). Each pass takes the last player
// not placed with +0x4c >= the best so far, starting from -1.0 (0x43c778):
// players below -1.0 are left out; ties go to the later one. PUE1 (10.4.5):
// `test ah, 0x41; je` where PT-BR has `jp`, so a NaN +0x4c is taken (and,
// as the best, makes every later one taken too); PT-BR leaves it out.
inline u8* game_rank_0x41bda0(Game* g) {
    using namespace leaf_detail;
    sort_clear(g);
    u8 *head = nullptr, *tail = nullptr;
    for (;;) {
        float best = -1.0f;  // 0x43c778
        u8* pick = nullptr;
        for (u8* p = step(g, 0x1228, nullptr, 0x4); p; p = step(g, 0x1228, p, 0x4)) {
            if (at<u8>(p, 0x1b)) continue;
            const float v = at<float>(p, 0x4c);
            if (!(best > v)) best = v, pick = p;  // fcom; test ah, 0x41; je: not greater (NaN taken)
        }
        if (!pick) return head;
        sort_append(pick, head, tail);
    }
}

// 0x41be30: the players with +0x48 != 0 sorted by +0x48 (signed), lowest
// first (ties: the later one); returns the head.
inline u8* game_rank_0x41be30(Game* g) {
    using namespace leaf_detail;
    sort_clear(g);
    u8 *head = nullptr, *tail = nullptr;
    for (;;) {
        int32_t best = 0x7fffffff;
        u8* pick = nullptr;
        for (u8* p = step(g, 0x1228, nullptr, 0x4); p; p = step(g, 0x1228, p, 0x4)) {
            if (at<u8>(p, 0x1b)) continue;
            const int32_t v = at<int32_t>(p, 0x48);
            if (v == 0 || v > best) continue;
            pick = p, best = v;
        }
        if (!pick) return head;
        sort_append(pick, head, tail);
    }
}

inline bool player_finished_0x42b490(void* p);
inline CcCoord3d* marker_pos_0x4301a0(void* m);

// 0x41bec0: the race order of the players with a car (+0x44), head returned.
// First those with +0x48 > 0 (0x42b490), by +0x48 ascending (finish order?;
// ties: the first). Then the others by +0x6c descending (progress?; signed,
// from INT_MIN); a tie with the best so far goes to the player whose car is
// nearer the best's marker +0x70 (0x4301a0): squared distances compared, the
// best's difference rounded to floats first, the other's kept in X; only a
// strictly nearer one wins. The cars' positions are their slot 6 (+0x18)
// into a local buffer. A player at INT_MIN before any is picked meets the
// tie test with no best and reads through a null pointer, as the original.
template <class X>
u8* game_race_order_0x41bec0(Game* g) {
    using namespace leaf_detail;
    sort_clear(g);
    u8 *head = nullptr, *tail = nullptr;
    for (;;) {
        u8* pick = nullptr;
        int32_t best = 0x7fffffff;
        for (u8* p = step(g, 0x1228, nullptr, 0x4); p; p = step(g, 0x1228, p, 0x4)) {
            if (!at<u32>(p, 0x44) || at<u8>(p, 0x1b) || !player_finished_0x42b490(p)) continue;
            const int32_t v = at<int32_t>(p, 0x48);
            if (v >= best) continue;
            best = v, pick = p;
        }
        if (!pick) break;
        sort_append(pick, head, tail);
    }
    for (;;) {
        u8* pick = nullptr;
        int32_t best = int32_t(0x80000000u);
        for (u8* p = step(g, 0x1228, nullptr, 0x4); p; p = step(g, 0x1228, p, 0x4)) {
            if (!at<u32>(p, 0x44) || at<u8>(p, 0x1b)) continue;
            const int32_t v = at<int32_t>(p, 0x6c);
            if (v > best) {
                pick = p, best = v;
                continue;
            }
            if (v != best) continue;
            const float* m = &marker_pos_0x4301a0(ptr<u8>(pick, 0x70))->x;
            u8 buf1[0x10], buf2[0x10];
            const float* a = &vcall<CcCoord3d*>(ptr<u8>(pick, 0x44), 6, reinterpret_cast<CcCoord3d*>(buf1))->x;
            const float d1x = F(X(m[0]) - X(a[0]));
            const float d1y = F(X(m[1]) - X(a[1]));
            const float d1z = F(X(m[2]) - X(a[2]));
            const float* b = &vcall<CcCoord3d*>(ptr<u8>(p, 0x44), 6, reinterpret_cast<CcCoord3d*>(buf2))->x;
            const X ex = X(m[0]) - X(b[0]), ey = X(m[1]) - X(b[1]), ez = X(m[2]) - X(b[2]);
            const X s2 = ez * ez + ey * ey + ex * ex;
            const X s1 = X(d1z) * X(d1z) + X(d1y) * X(d1y) + X(d1x) * X(d1x);
            if (s1 > s2) pick = p;  // fcompp; and 0x4100; jne: kept unless greater
        }
        if (!pick) return head;
        sort_append(pick, head, tail);
    }
}

// 0x41c080: the players sorted by +0x54 (signed), highest first, from -1
// (players below -1 are left out; ties: the later one); returns the head.
inline u8* game_rank_0x41c080(Game* g) {
    using namespace leaf_detail;
    sort_clear(g);
    u8 *head = nullptr, *tail = nullptr;
    for (;;) {
        int32_t best = -1;
        u8* pick = nullptr;
        for (u8* p = step(g, 0x1228, nullptr, 0x4); p; p = step(g, 0x1228, p, 0x4)) {
            if (at<u8>(p, 0x1b)) continue;
            const int32_t v = at<int32_t>(p, 0x54);
            if (v < best) continue;
            pick = p, best = v;
        }
        if (!pick) return head;
        sort_append(pick, head, tail);
    }
}

// 0x41c110: the player after p in the game's list (+0x1230, next +0x4); the
// first for p = 0.
inline u8* game_next_player_0x41c110(Game* g, void* p) { return leaf_detail::step(g, 0x1228, static_cast<u8*>(p), 0x4); }
// 0x41c130: the next player after p whose byte +0x18 (computer driver) is clear.
inline u8* game_next_human_0x41c130(Game* g, u8* p) {
    do p = leaf_detail::step(g, 0x1228, p, 0x4);
    while (p && at<u8>(p, 0x18));
    return p;
}
// 0x41c160: the next computer driver (list +0x1238, next +0x7c).
inline u8* game_next_driver_0x41c160(Game* g, void* p) { return leaf_detail::step(g, 0x1230, static_cast<u8*>(p), 0x7c); }
// 0x41c180: the next character (portrait list +0x1244, next +0x0).
inline u8* game_next_character_0x41c180(Game* g, void* p) { return leaf_detail::step(g, 0x123c, static_cast<u8*>(p), 0x0); }
// 0x41c1a0: the next vehicle type (list +0x124c, next +0x4).
inline u8* game_next_vehicle_type_0x41c1a0(Game* g, void* p) { return leaf_detail::step(g, 0x1240, static_cast<u8*>(p), 0x4); }
// 0x41c1c0: the next town (list +0x1240, next +0x110).
inline u8* game_next_town_0x41c1c0(Game* g, void* p) { return leaf_detail::step(g, 0x1238, static_cast<u8*>(p), 0x110); }
// 0x41c1e0: the number of players (+0x1230).
inline u32 game_count_players_0x41c1e0(Game* g) { return leaf_detail::count(g, 0x1228, 0x4); }
// 0x41c200: the object with id `id` (+0xc) in the game's object list (+0x123c,
// next +0x4), or 0.
inline u8* game_object_by_id_0x41c200(Game* g, u32 id) {
    u8* p = nullptr;
    do p = leaf_detail::step(g, 0x1234, p, 0x4);
    while (p && at<u32>(p, 0xc) != id);
    return p;
}
// 0x41c230: the number of characters (+0x1244, next +0x0).
inline u32 game_count_characters_0x41c230(Game* g) { return leaf_detail::count(g, 0x123c, 0x0); }
// 0x41c250: character idx (0-based; a negative index gives the first), or 0.
inline u8* game_character_0x41c250(Game* g, int32_t idx) { return leaf_detail::nth(g, 0x123c, 0x0, idx); }
// 0x41c280: the character whose name (+0xc) is `name` (_stricmp), or 0.
inline u8* game_find_character_0x41c280(Game* g, const char* name) {
    u8* p = nullptr;
    do p = leaf_detail::step(g, 0x123c, p, 0x0);
    while (p && crt::stricmp(ptr<char>(p, 0xc), name) != 0);
    return p;
}
// 0x41c2c0: the number of vehicle types (+0x124c, next +0x4).
inline u32 game_count_vehicle_types_0x41c2c0(Game* g) { return leaf_detail::count(g, 0x1240, 0x4); }
// 0x41c2e0: vehicle type idx (as 0x41c250), or 0.
inline u8* game_vehicle_type_0x41c2e0(Game* g, int32_t idx) { return leaf_detail::nth(g, 0x1240, 0x4, idx); }
// 0x41c310: the vehicle type named `name` (+0x14, _stricmp), or 0.
inline u8* game_find_vehicle_type_0x41c310(Game* g, const char* name) {
    u8* p = nullptr;
    do p = leaf_detail::step(g, 0x1240, p, 0x4);
    while (p && crt::stricmp(ptr<char>(p, 0x14), name) != 0);
    return p;
}
// 0x41c350: the number of package types (+0x1250, next +0x4) whose byte +0x11
// is clear.
inline u32 game_count_package_types_0x41c350(Game* g) {
    u32 n = 0;
    for (u8* p = leaf_detail::step(g, 0x1244, nullptr, 0x4); p; p = leaf_detail::step(g, 0x1244, p, 0x4))
        if (!at<u8>(p, 0x11)) ++n;
    return n;
}
// 0x41c380: package type idx among those with +0x11 clear (a down-counter:
// a negative index runs off the list and gives 0).
inline u8* game_package_type_0x41c380(Game* g, u32 idx) {
    u8* p = nullptr;
    for (;;) {
        p = leaf_detail::step(g, 0x1244, p, 0x4);
        if (!p) return nullptr;
        if (at<u8>(p, 0x11)) continue;
        if (idx-- == 0) return p;
    }
}
// 0x41c3b0: the package type named `name` (+0x14, _stricmp), or 0 (the flag
// +0x11 not looked at).
inline u8* game_find_package_type_0x41c3b0(Game* g, const char* name) {
    u8* p = nullptr;
    do p = leaf_detail::step(g, 0x1244, p, 0x4);
    while (p && crt::stricmp(ptr<char>(p, 0x14), name) != 0);
    return p;
}
namespace leaf_detail {
// The package types of 0x41c3f0 / 0x41c440: +0x11 clear and not in the game's
// array of words +0x1274 (count +0x1270, signed: a negative count keeps
// every type out).
inline bool package_type_free(Game* g, u8* p) {
    if (at<u8>(p, 0x11)) return false;
    const int32_t n = at<int32_t>(g, 0x1264);
    int32_t i = 0;
    if (n > 0) {
        const u32* a = ptr<u32>(g, 0x1268);
        const u32 w = bits(p);
        for (; i < n; ++i)
            if (a[i] == w) break;
    }
    return i == n;
}
}  // namespace leaf_detail
// 0x41c3f0: the number of package types not flagged (+0x11) and not in the
// array +0x1274.
inline u32 game_count_free_package_types_0x41c3f0(Game* g) {
    u32 n = 0;
    for (u8* p = leaf_detail::step(g, 0x1244, nullptr, 0x4); p; p = leaf_detail::step(g, 0x1244, p, 0x4))
        if (leaf_detail::package_type_free(g, p)) ++n;
    return n;
}
// 0x41c440: free package type idx (counted as 0x41c3f0, down-counter as
// 0x41c380), or 0.
inline u8* game_free_package_type_0x41c440(Game* g, u32 idx) {
    u8* p = nullptr;
    for (;;) {
        p = leaf_detail::step(g, 0x1244, p, 0x4);
        if (!p) return nullptr;
        if (!leaf_detail::package_type_free(g, p)) continue;
        if (idx-- == 0) return p;
    }
}

// ---- the town's lists (0x42ce80-0x42d200) ------------------------------------------------
// Cars +0x184 (next +0xe8), dynamic bodies +0x188 (+0x58), package bodies
// +0x18c (+0xe8), list +0x194 (+0xe8); markers (next +0x8): spawn points
// +0x1a4, pickup +0x1ac, drop +0x1b4, AI points +0x1bc, fuel +0x1c4; three
// counts cached at +0x1a8, +0x1b0, +0x1c0.

// 0x42ce80: the number of cars.
inline u32 town_count_cars_0x42ce80(void* t) { return leaf_detail::count(t, 0x184, 0xe8); }
// 0x42cea0: the car with id (+0xc) `id`, or 0.
inline u8* town_car_by_id_0x42cea0(void* t, u32 id) {
    u8* p = nullptr;
    do p = leaf_detail::step(t, 0x184, p, 0xe8);
    while (p && at<u32>(p, 0xc) != id);
    return p;
}
// 0x42ced0: the first car whose +0xf4 object (its player?) has +0x48 != 0.
inline u8* town_find_car_0x42ced0(void* t) {
    u8* p = nullptr;
    do p = leaf_detail::step(t, 0x184, p, 0xe8);
    while (p && !at<u32>(ptr<u8>(p, 0xf4), 0x48));
    return p;
}
// 0x42cf00: the number of package bodies with +0xf8 = 0 whose type (+0x114)
// has byte +0x11 clear.
inline u32 town_count_packages_0x42cf00(void* t) {
    u32 n = 0;
    for (u8* p = leaf_detail::step(t, 0x18c, nullptr, 0xe8); p; p = leaf_detail::step(t, 0x18c, p, 0xe8))
        if (!at<u32>(p, 0xf8) && !at<u8>(ptr<u8>(p, 0x114), 0x11)) ++n;
    return n;
}
// 0x42cf40: the number of list +0x194's items with byte +0xf4 clear.
inline u32 town_count_0x42cf40(void* t) {
    u32 n = 0;
    for (u8* p = leaf_detail::step(t, 0x194, nullptr, 0xe8); p; p = leaf_detail::step(t, 0x194, p, 0xe8))
        if (!at<u8>(p, 0xf4)) ++n;
    return n;
}
// 0x42cf70: the number of spawn points (cached in +0x1a8).
inline u32 town_count_spawns_0x42cf70(void* t) { return leaf_detail::cached_count(t, 0x1a4, 0x8, 0x1a8); }
// 0x42cfa0: spawn point idx (as 0x41c250), or 0.
inline u8* town_spawn_0x42cfa0(void* t, int32_t idx) { return leaf_detail::nth(t, 0x1a4, 0x8, idx); }
// 0x42cfd0: the number of pickup points (cached in +0x1b0).
inline u32 town_count_pickups_0x42cfd0(void* t) { return leaf_detail::cached_count(t, 0x1ac, 0x8, 0x1b0); }
// 0x42d000: pickup point idx, or 0.
inline u8* town_pickup_0x42d000(void* t, int32_t idx) { return leaf_detail::nth(t, 0x1ac, 0x8, idx); }
namespace leaf_detail {
// 0x42d030 / 0x42d090: the marker whose node (+0x4) is named `name`
// (CcName at the node's +0xf8, _stricmp). A marker without a node passes a
// null name to _stricmp, as the original does.
inline u8* find_marker(void* t, unsigned head, const char* name) {
    u8* p = nullptr;
    for (;;) {
        p = step(t, head, p, 0x8);
        if (!p) return nullptr;
        CcSrtNode* n = ptr<CcSrtNode>(p, 0x4);
        const char* s = n ? static_cast<CcNamedSrtNode*>(n)->name().GetName() : nullptr;
        if (crt::stricmp(s, name) == 0) return p;
    }
}
}  // namespace leaf_detail
// 0x42d030: the pickup point named `name`, or 0.
inline u8* town_find_pickup_0x42d030(void* t, const char* name) { return leaf_detail::find_marker(t, 0x1ac, name); }
// 0x42d090: the drop point named `name`, or 0.
inline u8* town_find_drop_0x42d090(void* t, const char* name) { return leaf_detail::find_marker(t, 0x1b4, name); }
// 0x42d0f0: the number of AI points (cached in +0x1c0).
inline u32 town_count_ai_points_0x42d0f0(void* t) { return leaf_detail::cached_count(t, 0x1bc, 0x8, 0x1c0); }
// 0x42d120-0x42d200: the next element after p (the first for p = 0).
inline u8* town_next_body_0x42d120(void* t, void* p) { return leaf_detail::step(t, 0x188, static_cast<u8*>(p), 0x58); }
inline u8* town_next_car_0x42d140(void* t, void* p) { return leaf_detail::step(t, 0x184, static_cast<u8*>(p), 0xe8); }
inline u8* town_next_spawn_0x42d160(void* t, void* p) { return leaf_detail::step(t, 0x1a4, static_cast<u8*>(p), 0x8); }
inline u8* town_next_pickup_0x42d180(void* t, void* p) { return leaf_detail::step(t, 0x1ac, static_cast<u8*>(p), 0x8); }
inline u8* town_next_0x42d1a0(void* t, void* p) { return leaf_detail::step(t, 0x194, static_cast<u8*>(p), 0xe8); }
inline u8* town_next_drop_0x42d1c0(void* t, void* p) { return leaf_detail::step(t, 0x1b4, static_cast<u8*>(p), 0x8); }
inline u8* town_next_fuel_0x42d1e0(void* t, void* p) { return leaf_detail::step(t, 0x1c4, static_cast<u8*>(p), 0x8); }
inline u8* town_next_package_0x42d200(void* t, void* p) { return leaf_detail::step(t, 0x18c, static_cast<u8*>(p), 0xe8); }

// ---- markers (0x430110-0x4301a0, allow/deny) -------------------------------------------
// A marker: +0x4 its scene node (a CcNamedSrtNode), +0x8 next. The node's
// fields through src/cc's class (its native layout has the 8-byte vtable
// pointer): world transform +0x58 (CcSRT), its translation +0x84, name +0xf8.

// 0x430110: the node's room (CcSrtNode::GetRoom), 0 without a node.
inline CcRoom* marker_room_0x430110(void* m) {
    CcSrtNode* n = ptr<CcSrtNode>(m, 0x4);
    return n ? n->GetRoom() : nullptr;
}
// 0x430120: the node's name (CcName::GetName), 0 without a node.
inline char* marker_name_0x430120(void* m) {
    CcSrtNode* n = ptr<CcSrtNode>(m, 0x4);
    return n ? static_cast<CcNamedSrtNode*>(n)->name().GetName() : nullptr;
}
// 0x430140: fills a placement (0x48 bytes) from the node: +0x0 the world
// position (CcPosition::operator=(CcCoord3d&)), +0xc the room, +0x10 the 11
// words of the world transform's matrix, scale and inverse scale (rep movsd),
// +0x3c..+0x44 zero. False without a node.
inline bool marker_place_0x430140(void* m, void* out) {
    CcSrtNode* n = ptr<CcSrtNode>(m, 0x4);
    if (!n) return false;
    *reinterpret_cast<CcPosition*>(out) = n->world.t;
    set_ptr(out, 0xc, n->GetRoom());
    const u32* s = reinterpret_cast<const u32*>(&n->world);
    for (unsigned i = 0; i < 11; ++i) at<u32>(out, 0x10 + 4 * i) = s[i];
    at<u32>(out, 0x3c) = 0;
    at<u32>(out, 0x40) = 0;
    at<u32>(out, 0x44) = 0;
    return true;
}
// 0x4301a0: the node's world position, 0 without a node.
inline CcCoord3d* marker_pos_0x4301a0(void* m) {
    CcSrtNode* n = ptr<CcSrtNode>(m, 0x4);
    return n ? &n->world.t : nullptr;
}
// 0x430430 (PickupPoint, package type): allowed: no allow list (+0x14), or the
// type's name lower-cased is in it (strstr).
inline bool pickup_allows_0x430430(void* m, void* type) {
    const char* l = ptr<char>(m, 0x14);
    return l ? leaf_detail::listed(l, type, true) : true;
}
// 0x4304a0: denied: there is a deny list (+0x18) and the name is in it.
inline bool pickup_denies_0x4304a0(void* m, void* type) {
    const char* l = ptr<char>(m, 0x18);
    return l ? leaf_detail::listed(l, type, true) : false;
}
// 0x430770 (DropPoint): allowed: no allow list (+0x1c), or the name is in it.
inline bool drop_allows_0x430770(void* m, void* type) {
    const char* l = ptr<char>(m, 0x1c);
    return l ? leaf_detail::listed(l, type, true) : true;
}
// 0x4307e0: the DropPoint's deny test, inverted in the original (sete where
// 0x4304a0 has setne): with a deny list (+0x20) it is true when the name is
// NOT in it. The callers (0x42acff, 0x42adf9) use it as 0x4304a0's, so a
// drop point with a deny list refuses every package but the listed ones.
inline bool drop_denies_0x4307e0(void* m, void* type) {
    const char* l = ptr<char>(m, 0x20);
    return l ? leaf_detail::listed(l, type, false) : false;
}

// ---- players (0x42b430-0x42b520; 0x42b4a0 is in messages.h) ---------------------------
// Player: +0x14 the game, +0x18 computer driver, +0x28 name, +0x3c character,
// +0x40 vehicle type, +0x48 (mode 2: finish time; mode 3: bomb time left).

// 0x42b430: is the local player (the game's +0x12dc); false for 0.
inline bool player_is_local_0x42b430(void* p) { return p && p == ptr<void>(ptr<u8>(p, 0x14), 0x12d0); }
// 0x42b450: is run on this machine: the local player, or a computer driver
// unless this machine is a network client (game +0x2a4 = 2, +0x10ac clear).
// p = 0 reads +0x18 of 0, as the original.
inline bool player_is_here_0x42b450(void* p) {
    if (p && p == ptr<void>(ptr<u8>(p, 0x14), 0x12d0)) return true;
    if (!at<u8>(p, 0x18)) return false;
    u8* g = ptr<u8>(p, 0x14);
    return !(at<u32>(g, 0x2a4) == 2 && !at<u8>(g, 0x10ac));
}
// 0x42b490: +0x48 > 0 (signed).
inline bool player_finished_0x42b490(void* p) { return at<int32_t>(p, 0x48) > 0; }
// 0x42b4f0: the name (+0x28), or "[N/A]" (0x442294).
inline char* player_name_0x42b4f0(void* p) {
    char* s = ptr<char>(p, 0x28);
    return s ? s : exe::ptr<char>(0x442294);
}
// 0x42b500: the character's name (+0x3c, its +0xc), or "[N/A]".
inline char* player_character_name_0x42b500(void* p) {
    u8* c = ptr<u8>(p, 0x3c);
    return c ? ptr<char>(c, 0xc) : exe::ptr<char>(0x442294);
}
// 0x42b520: the vehicle type's name (+0x40, its +0x14), or "[N/A]".
inline char* player_vehicle_name_0x42b520(void* p) {
    u8* c = ptr<u8>(p, 0x40);
    return c ? ptr<char>(c, 0x14) : exe::ptr<char>(0x442294);
}

// ---- the settings object (0x40ef50, 0x40f330-0x40f3c0) -------------------------------
// +0x24 a word, +0x28 and +0x2c floats (the volumes?), +0x30 and +0x31 bytes;
// +0x40 the list of locked items (each its name inline at +0x0, next +0x40).

inline u32 config_get_24_0x40f330(void* c) { return at<u32>(c, 0x24); }
inline void config_set_24_0x40f340(void* c, u32 v) { at<u32>(c, 0x24) = v; }
inline float config_get_28_0x40f350(void* c) { return at<float>(c, 0x28); }
// The float setters copy the argument's dword (no FPU load).
inline void config_set_28_0x40f360(void* c, float v) { at<u32>(c, 0x28) = __builtin_bit_cast(u32, v); }
inline float config_get_2c_0x40f370(void* c) { return at<float>(c, 0x2c); }
inline void config_set_2c_0x40f380(void* c, float v) { at<u32>(c, 0x2c) = __builtin_bit_cast(u32, v); }
inline u8 config_get_30_0x40f390(void* c) { return at<u8>(c, 0x30); }
inline void config_set_30_0x40f3a0(void* c, u8 v) { at<u8>(c, 0x30) = v; }
inline u8 config_get_31_0x40f3b0(void* c) { return at<u8>(c, 0x31); }
inline void config_set_31_0x40f3c0(void* c, u8 v) { at<u8>(c, 0x31) = v; }

namespace leaf_detail {
int vsprintf(char* d, const char* fmt, __builtin_va_list ap);  // msvcrt's (leaf.cpp)
}
// 0x40ef50 (cdecl, settings, format, ...): is the item named by the format
// locked: vsprintf into a 0x100-byte buffer, then _stricmp against each
// locked item. Here with the va_list (the substitute takes the "...").
inline bool config_is_locked_0x40ef50(void* c, const char* fmt, __builtin_va_list ap) {
    char buf[0x100];
    leaf_detail::vsprintf(buf, fmt, ap);
    u8* p = nullptr;
    do p = leaf_detail::step(c, 0x30, p, 0x40);  // PUE1: the locks at the settings' +0x30 (PT-BR +0x40)
    while (p && crt::stricmp(reinterpret_cast<char*>(p), buf) != 0);
    return p != nullptr;
}

}  // namespace pux::pue1::game
