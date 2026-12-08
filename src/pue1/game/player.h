// The players and their cars' spawning, ported from the assembly
// (docs/game/pickup-exe.md, "Players & spawning"): the Player and HumanPlayer
// classes (0x42afc0-0x42b8f0 without the getters 0x42b430-0x42b520, another
// area's, and the restart 0x42b720, modes.h), the game's handler of the
// messages for no object (0x41cd80: players joining, chat, a car's creation
// and spawn, ...) and a spawn point's distance to the cars (0x430250).
// Callees not ported yet: pending/entity.def.
//
// Player (0x7c, vtable 0x43caec = {0x42b180 delete, 0x4116b0, 0x4116b0}):
//   +0x04 next  +0x08 prev (the game's list +0x1230, sorted by id)
//   +0x0c, +0x10 0  +0x14 the game  +0x18 (byte) shared over the network
//   +0x19 (byte) human  +0x1a (byte) ready?  +0x1b  +0x1c (byte), +0x20 a
//   value (message 10)  +0x24 a string (freed)  +0x28 name (_strdup)
//   +0x2c (byte) restart pending  +0x2d (byte) restart done  +0x30 restart
//   countdown (ticks)  +0x34 id (1..255)  +0x38  +0x3c character (name at
//   +0xc)  +0x40 vehicle type (name at +0x14; slot 2 creates the car)
//   +0x44 the car  +0x48 (message 8, 29)  +0x4c money (float)  +0x50
//   +0x58  +0x5c  +0x60  +0x68..+0x78 (+0x70: Formula Express, the last
//   checkpoint: its +0x14 -> +0x4 node)   +0x54, +0x64 not set by the ctor
//   +0x1d (byte): the local player (the game's +0x12dc): its name, character
//   and vehicle are the settings' (game +0x74) and are saved back by the dtor.
// HumanPlayer (0x84, vtable 0x43caf8 = {0x42b8f0, 0x4116b0, 0x42acf0}):
//   +0x19 = 1, +0x7c next, +0x80 prev (the game's list +0x1234).
//
// The car (Vehicle, 0x1250) is the ported vehicle (src/vehicle), which is
// native-only and keeps its own Car struct: the code here reaches the car
// only as a raw game object (its slots 0 and 5, +0xc id, +0xf4 its player,
// +0x160), as in the substitution build; natively, the vehicle has to become
// a raw object with a vtable word first.
#pragma once

#include "cc/room.h"
#include "game/crt.h"
#include "game/entity.h"
#include "game/exe.h"
#include "game/sys.h"
#include "game/leaf.h"
#include "game/messages.h"
#include "game/camera.h"
#include "game/settings.h"

namespace pux::pue1::game {

// Defined by other areas (src/game/game.h includes them all):
inline void game_create_drivers_0x41c4a0(Game* g);  // ai.h


namespace player {
constexpr unsigned kNext = 0x04, kPrev = 0x08, kGame = 0x14, kShared = 0x18, kHuman = 0x19, kLocalCfg = 0x1d, kName = 0x28, kId = 0x34,
                   kCharacter = 0x3c, kVehicleType = 0x40, kCar = 0x44, kMoney = 0x4c;
constexpr unsigned kHumanNext = 0x7c, kHumanPrev = 0x80;
constexpr unsigned kGamePlayers = 0x1228, kGameHumans = 0x122c, kGameLocal = 0x12d0, kGameSettings = 0x78, kGameFollowed = 0x12d4;
}  // namespace player

namespace vt {
#ifdef PUX_SUBST
inline void* const* player() { return at_addr(0x43caec); }
inline void* const* human() { return at_addr(0x43caf8); }
#else
extern void* const kPlayer[3];
extern void* const kHuman[3];
inline void* const* player() { return kPlayer; }
inline void* const* human() { return kHuman; }
#endif
}  // namespace vt

namespace detail {
inline u8* player_game(void* p) { return ptr<u8>(p, player::kGame); }

// The test the setters inline: the local player, or one shared over the
// network unless this machine is a network client (+0x2a4 2, +0x10ac 0).
inline bool player_shares(void* p) {
    u8* g = player_game(p);
    if (p == ptr<void>(g, player::kGameLocal)) return true;
    if (!at<u8>(p, player::kShared)) return false;
    if (at<u32>(g, 0x2a4) == 2 && !at<u8>(g, 0x10ac)) return false;
    return true;
}
// Message 5 (0x7c bytes): the player's info, broadcast and sent to the host.
inline void player_info_message(void* p) {
    u8 m[0x7c];
    msg_init(m, 0, 5);
    at<u32>(m, 0xc) = 0x7c;
    msg_player_info_0x40fe60(m, p);
    msg_broadcast_0x40fc90(m, reinterpret_cast<Game*>(player_game(p)), 1);
    msg_send_host_0x40fdd0(m, reinterpret_cast<Game*>(player_game(p)), 1);
}
inline void player_share(void* p) {
    if (player_shares(p)) player_info_message(p);
}
// The byte-by-byte string copies the compiler inlined (strcpy order).
inline void copy_str(char* d, const char* s) {
    char c;
    do {
        c = *s++;
        *d++ = c;
    } while (c);
}
inline u8* find_player(Game* g, u32 id) {
    for (u8* p = ptr<u8>(g, player::kGamePlayers); p; p = ptr<u8>(p, player::kNext))
        if (at<u32>(p, player::kId) == id) return p;
    return nullptr;
}
}  // namespace detail

// 0x42afc0 (game, name or 0, id or 0): every field cleared; without an id
// the lowest from 1 not used by a player (up to 0x100); the name copied, else
// the character's (+0x3c, still 0 here), else "Player 0" (0x442288) with
// the id added to its digit; inserted in the game's player list before the
// first player with a larger id (unsigned); the first player made is the
// local one (+0x12dc), whose character and vehicle type come from the
// settings (0x40f090, 0x40f050).
inline void* player_ctor(void* p, Game* g, const char* name, u32 id) {
    set_ptr(p, player::kGame, g);
    set_vtable(p, vt::player());
    at<u8>(p, 0x1a) = 0, at<u8>(p, 0x18) = 0, at<u8>(p, 0x19) = 0, at<u8>(p, 0x1b) = 0, at<u8>(p, 0x1c) = 0, at<u8>(p, 0x1d) = 0;
    at<u32>(p, 0x20) = 0, at<u32>(p, 0x24) = 0;
    at<u8>(p, 0x2c) = 0, at<u8>(p, 0x2d) = 0;
    at<u32>(p, 0x30) = 0;
    at<u32>(p, player::kId) = id;
    for (unsigned o = 0x38; o <= 0x50; o += 4) at<u32>(p, o) = 0;
    at<u32>(p, 0x58) = 0, at<u32>(p, 0x5c) = 0, at<u32>(p, 0x60) = 0;
    for (unsigned o = 0x68; o <= 0x78; o += 4) at<u32>(p, o) = 0;
    if (id == 0) {
        at<u32>(p, player::kId) = 1;
    again:
        for (u8* q = game_next_player_0x41c110(g, nullptr); q; q = game_next_player_0x41c110(ptr<Game>(p, player::kGame), q)) {
            if (at<u32>(q, player::kId) == at<u32>(p, player::kId)) {
                const u32 n = at<u32>(p, player::kId) + 1;
                at<u32>(p, player::kId) = n;
                if (n < 0x100) goto again;
                break;
            }
        }
    }
    if (name) {
        set_ptr(p, player::kName, crt::strdup(name));
    } else if (u8* c = ptr<u8>(p, player::kCharacter)) {
        set_ptr(p, player::kName, crt::strdup(ptr<char>(c, 0xc)));
    } else {
        char* s = crt::strdup(exe::str(0x442288));  // "Player 0"
        set_ptr(p, player::kName, s);
        s[7] = static_cast<char>(s[7] + static_cast<char>(at<u32>(p, player::kId)));
    }

    u8* gg = ptr<u8>(p, player::kGame);
    const u32 head = at<u32>(gg, player::kGamePlayers);
    at<u32>(p, player::kPrev) = head;  // a cursor in +0x08 while searching
    if (!head) {
        set_ptr(gg, player::kGamePlayers, p);
        at<u32>(p, player::kNext) = 0;
    } else {
        if (at<u32>(ptr<u8>(p, player::kPrev), player::kNext)) {
            for (;;) {
                u8* cur = ptr<u8>(p, player::kPrev);
                if (at<u32>(cur, player::kId) >= at<u32>(p, player::kId)) break;  // jae
                cur = ptr<u8>(cur, player::kNext);
                set_ptr(p, player::kPrev, cur);
                if (!at<u32>(cur, player::kNext)) break;
            }
        }
        u8* cur = ptr<u8>(p, player::kPrev);
        if (at<u32>(cur, player::kId) > at<u32>(p, player::kId)) {  // before cur
            set_ptr(p, player::kNext, cur);
            const u32 before = at<u32>(cur, player::kPrev);
            at<u32>(p, player::kPrev) = before;
            if (before)
                set_ptr(ptr<u8>(p, player::kPrev), player::kNext, p);
            else
                set_ptr(gg, player::kGamePlayers, p);
            set_ptr(ptr<u8>(p, player::kNext), player::kPrev, p);
        } else {  // after cur (the last one)
            const u32 after = at<u32>(cur, player::kNext);
            at<u32>(p, player::kNext) = after;
            if (after) set_ptr(ptr<u8>(p, player::kNext), player::kPrev, p);
            set_ptr(ptr<u8>(p, player::kPrev), player::kNext, p);
        }
    }
    at<u32>(p, 0x10) = 0;
    at<u32>(p, 0x0c) = 0;
    u8* g2 = ptr<u8>(p, player::kGame);
    if (!at<u32>(g2, player::kGameLocal)) {
        set_ptr(g2, player::kGameLocal, p);
        at<u8>(p, player::kLocalCfg) = 1;
        set_ptr(p, player::kCharacter, config_character_0x40f090(ptr<void>(ptr<u8>(p, player::kGame), player::kGameSettings)));
        set_ptr(p, player::kVehicleType, config_vehicle_type_0x40f050(ptr<void>(ptr<u8>(p, player::kGame), player::kGameSettings)));
    }
    return p;
}

// 0x42b1a0: the destructor body: out of the list; the local player's name
// (or "[N/A]", 0x442294), character and vehicle type saved to the settings
// (0x40f220, 0x40f2a0, 0x40f260); the local player slot cleared; the car
// deleted; the name and +0x24 freed.
inline void player_dtor(void* p) {
    set_vtable(p, vt::player());
    if (u8* n = ptr<u8>(p, player::kNext)) at<u32>(n, player::kPrev) = at<u32>(p, player::kPrev);
    if (u8* q = ptr<u8>(p, player::kPrev))
        at<u32>(q, player::kNext) = at<u32>(p, player::kNext);
    else
        at<u32>(ptr<u8>(p, player::kGame), player::kGamePlayers) = at<u32>(p, player::kNext);
    if (at<u8>(p, player::kLocalCfg)) {
        const char* name = ptr<char>(p, player::kName);
        if (!name) name = exe::str(0x442294);  // "[N/A]"
        config_set_name_0x40f220(ptr<void>(ptr<u8>(p, player::kGame), player::kGameSettings), name);
        config_set_character_0x40f2a0(ptr<void>(ptr<u8>(p, player::kGame), player::kGameSettings), ptr<void>(p, player::kCharacter));
        config_set_vehicle_type_0x40f260(ptr<void>(ptr<u8>(p, player::kGame), player::kGameSettings), ptr<void>(p, player::kVehicleType));
    }
    u8* g = ptr<u8>(p, player::kGame);
    if (ptr<void>(g, player::kGameLocal) == p) at<u32>(g, player::kGameLocal) = 0;
    if (u8* car = ptr<u8>(p, player::kCar)) vcall<void*>(car, 0, 1);
    if (void* s = ptr<void>(p, player::kName)) crt::free(s);
    if (void* s = ptr<void>(p, 0x24)) crt::free(s);
}
// 0x42b180 (slot 0): scalar deleting destructor.
inline void* PUX_THISCALL player_vdelete(void* p, int flags) {
    player_dtor(p);
    if (flags & 1) ::operator delete(p);
    return p;
}

// 0x42b260 (a player-info message): for this player's id (+0x18) only:
// +0x1a, +0x18, +0x20 from +0x10, +0x11, +0x14, the name from +0x1c, then
// the character named at +0x3c and the vehicle type named at +0x5c when
// they exist; after each of the three the info is shared (message 5).
inline void player_set_info(void* p, u8* m) {
    if (at<u32>(p, player::kId) != at<u32>(m, 0x18)) return;
    at<u8>(p, 0x1a) = at<u8>(m, 0x10);
    at<u8>(p, 0x18) = at<u8>(m, 0x11);
    at<u32>(p, 0x20) = at<u32>(m, 0x14);
    crt::free(ptr<void>(p, player::kName));
    set_ptr(p, player::kName, crt::strdup(reinterpret_cast<char*>(m + 0x1c)));
    detail::player_share(p);
    Game* g = ptr<Game>(p, player::kGame);
    if (u8* c = game_find_character_0x41c280(g, reinterpret_cast<char*>(m + 0x3c))) {
        set_ptr(p, player::kCharacter, c);
        detail::player_share(p);
    }
    g = ptr<Game>(p, player::kGame);
    if (u8* v = game_find_vehicle_type_0x41c310(g, reinterpret_cast<char*>(m + 0x5c))) {
        set_ptr(p, player::kVehicleType, v);
        detail::player_share(p);
    }
}

// 0x42b540 (name): the character of that name, shared; false if none.
inline bool player_set_character(void* p, const char* name) {
    u8* c = game_find_character_0x41c280(ptr<Game>(p, player::kGame), name);
    if (!c) return false;
    set_ptr(p, player::kCharacter, c);
    detail::player_share(p);
    return true;
}
// 0x42b5e0 (name): the vehicle type of that name, shared; false if none.
inline bool player_set_vehicle_type(void* p, const char* name) {
    u8* v = game_find_vehicle_type_0x41c310(ptr<Game>(p, player::kGame), name);
    if (!v) return false;
    set_ptr(p, player::kVehicleType, v);
    detail::player_share(p);
    return true;
}
// 0x42b680 (name): the name replaced (_strdup), shared; true.
inline bool player_set_name(void* p, const char* name) {
    crt::free(ptr<void>(p, player::kName));
    set_ptr(p, player::kName, crt::strdup(name));
    detail::player_share(p);
    return true;
}
// 0x42b7a0: shares the player's info (message 5). (The original tests for a
// null player first, then reads its +0x18 anyway.)
inline void player_broadcast(void* p) { detail::player_share(p); }

// 0x42b820: the money message (type 0x1c, 0x18 bytes: +0x10 id, +0x14 the
// money +0x4c), sent (0x40fbe0) when the player is shared.
inline void player_money_message(void* p) {
    if (!detail::player_shares(p)) return;
    u8 m[0x18];
    msg_init(m, 0, 0x1c);
    at<u32>(m, 0x10) = at<u32>(p, player::kId);
    at<u32>(m, 0xc) = 0x18;
    at<u32>(m, 0x14) = at<u32>(p, player::kMoney);
    msg_send(m, at<u32>(p, player::kGame), 1);
}

// 0x42b890 (game, name, id): a Player, human (+0x19), at the head of the
// game's human list +0x1234.
inline void* human_ctor(void* p, Game* g, const char* name, u32 id) {
    player_ctor(p, g, name, id);
    u8* gg = ptr<u8>(p, player::kGame);
    set_vtable(p, vt::human());
    at<u8>(p, player::kHuman) = 1;
    const u32 head = at<u32>(gg, player::kGameHumans);
    at<u32>(p, player::kHumanNext) = head;
    if (head) set_ptr(ptr<u8>(p, player::kHumanNext), player::kHumanPrev, p);
    at<u32>(p, player::kHumanPrev) = 0;
    set_ptr(ptr<u8>(p, player::kGame), player::kGameHumans, p);
    return p;
}
// 0x42b8f0 (slot 0): out of the human list, the Player's destructor, freed
// with flag 1.
inline void* PUX_THISCALL human_vdelete(void* p, int flags) {
    set_vtable(p, vt::human());
    if (u8* n = ptr<u8>(p, player::kHumanNext)) at<u32>(n, player::kHumanPrev) = at<u32>(p, player::kHumanPrev);
    if (u8* q = ptr<u8>(p, player::kHumanPrev))
        at<u32>(q, player::kHumanNext) = at<u32>(p, player::kHumanNext);
    else
        at<u32>(ptr<u8>(p, player::kGame), player::kGameHumans) = at<u32>(p, player::kHumanNext);
    player_dtor(p);
    if (flags & 1) ::operator delete(p);
    return p;
}

// 0x430250 (a spawn point): the distance from its node's world position
// (+0x4 -> +0x84) to the nearest car of its town (+0x10 -> +0x184, next
// +0xe8; each car's slot 6 position): 0 without a node (0x43c500), FLT_MAX
// without cars (0x43c550). The smallest squared distance is kept as a float
// (taken when strictly smaller, or NaN in PUE1), the result sqrt of it in ST(0),
// unrounded.
template <class X>
X spawn_distance(void* s) {
    using Fp = pux::cc::Fpu<X>;
    float best = 3.40282347e+38f;  // mov dword 0x7f7fffff
    void* node = ptr<void>(s, 0x4);
    if (!node) return X(0.0f);                                              // 0x43c500
    if (!at<u32>(ptr<u8>(s, 0x10), 0x184)) return X(3.40282347e+38f);  // 0x43c550
    const CcCoord3d c = pux::cc::vfield<CcCoord3d>(node, 0x84);
    for (u8* car = ptr<u8>(ptr<u8>(s, 0x10), 0x184); car; car = ptr<u8>(car, 0xe8)) {
        alignas(4) u8 out[0x10];  // the slot's return storage (not constructed)
        const CcPosition* q = vcall<CcPosition*>(car, 6, reinterpret_cast<CcPosition*>(out));
        const X dx = X(q->pos.x) - c.x;
        const X dy = X(q->pos.y) - c.y;
        const X dz = X(q->pos.z) - c.z;
        const X d2 = (dz * dz + dy * dy) + dx * dx;
        if (!(d2 >= X(best))) best = F(d2);  // PUE1: fcom; test ah, 1; je: smaller or NaN (PT-BR: jp)
    }
    return Fp::sqrt(X(best));
}

// 0x41cd80 (message): the game's handler of the messages for no object (id
// 0; through 0x40fba0 / 0x40fbe0). By type (+0x8):
//   1  joining a network game: the local player made, the lobby requested
//   2  a chat line: the 32 lines at +0x70c (0x4c each) scrolled, a sound
//   4  a remote human player made from its info; 5 a player's info;
//   6  a player removed
//   7  a player's car (re)spawned: at the last checkpoint in Formula
//      Express, else at the spawn point farthest from the cars (or a random
//      one); the car created from the vehicle type first if needed, and the
//      creation broadcast (message 0x11)
//   8  0x42b4a0; 9 state 2 / sub-state 1; 10 a player's +0x1c / +0x20;
//   11 the sender ready (+0x1a); 12, 13 game options +0x116c, +0x1178;
//   14 the race starts (state 3, the town's CD track); 15 the town chosen;
//   16 back to the menus or results; 17 a remote car created; 19 a car
//   deleted; 20 a package created; 28 a player's money; 29 Thunder Race:
//   the bomb given to one car (every player's +0x48 cleared, the car's
//   driver gets the time left)
template <class X>
void game_message_0x41cd80(Game* g, u8* m) {
    using namespace player;
    using detail::find_player;
    switch (at<u32>(m, 0x8)) {
    case 1: {
        if (!(at<u32>(g, 0x294) == 2 && at<u32>(g, 0x29c) == 4)) {
            if (at<u32>(g, 0x2a4) != 2) return;
            if (at<u8>(g, 0x10ac)) return;
        }
        if (at<u32>(g, kGameLocal)) return;
        const u32 id = at<u32>(m, 0x10);
        if (void* p = ::operator new(0x7c)) player_ctor(p, g, config_name_0x40f040(ptr<void>(g, kGameSettings)), id);
        at<u32>(g, 0x288) = 3;
        at<u32>(g, 0x284) = at<u32>(g, 0x294);
        at<u32>(g, 0x2a4) = 2;
        at<u32>(g, 0x290) = at<u32>(m, 0x14);
        at<u32>(g, 0x284) = 1;
        at<u8>(g, 0x10ac) = 0;
        return;
    }
    case 2: {
        u8* p = find_player(g, at<u32>(m, 0x10));
        if (!p) return;
        msg_broadcast_0x40fc90(m, g, 1);
        u8* e = &at<u8>(g, 0x1040);
        for (int n = 0x1f; n; --n, e -= 0x4c) {
            at<u32>(e, 0) = at<u32>(e - 0x4c, 0);
            detail::copy_str(reinterpret_cast<char*>(e + 4), reinterpret_cast<char*>(e - 0x48));
            detail::copy_str(reinterpret_cast<char*>(e + 0xc), reinterpret_cast<char*>(e - 0x40));
        }
        at<u32>(g, 0x70c) = at<u32>(m, 0x10);
        detail::copy_str(&at<char>(g, 0x710), player_name_0x42b4f0(p));
        detail::copy_str(&at<char>(g, 0x718), reinterpret_cast<char*>(m + 0x14));
        fn_0x409410(ptr<void>(g, 0x1650), 0, 0);
        at<u8>(g, 0x30a) = 1;
        return;
    }
    case 4: {
        if (find_player(g, at<u32>(m, 0x18))) return;
        void* p = ::operator new(0x84);
        if (p) p = human_ctor(p, g, nullptr, at<u32>(m, 0x18));
        player_set_info(p, m);  // (with a failed allocation, on 0)
        return;
    }
    case 5: {
        u8* p = find_player(g, at<u32>(m, 0x18));
        if (!p) return;
        msg_broadcast_0x40fc90(m, g, 1);
        if (p != ptr<u8>(g, kGameLocal)) player_set_info(p, m);
        game_create_drivers_0x41c4a0(g);
        return;
    }
    case 6:
        if (u8* p = find_player(g, at<u32>(m, 0x18))) vcall<void*>(p, 0, 1);
        return;
    case 7: {
        sys::log(g, exe::str(0x441c34));  // "EVENT_PLAYER_RESTART"
        u8* p = find_player(g, at<u32>(m, 0x10));
        if (!p) return;
        sys::log(g, exe::str(0x441c20), at<u32>(p, kId), player_name_0x42b4f0(p));  // "Player = %d - %s"
        if (!at<u32>(p, kVehicleType)) {
            sys::log(g, exe::str(0x441bfc));  // "Error, player has no vehicle type"
            return;
        }
        if (at<u32>(g, 0x2a0) == 2 && at<u32>(p, kCar)) {
            // Formula Express: at the last checkpoint's node (+0x70 -> +0x14 -> +0x4),
            // its world position, room and rotation (+0xa0), no velocity.
            CcSrtNode* node = ptr<CcSrtNode>(ptr<u8>(ptr<u8>(p, 0x70), 0x14), 0x4);
            Spawn sp;
            sp.pos = pux::cc::vfield<CcCoord3d>(node, 0x84);
            sp.pos.room = node->GetRoom();
            for (unsigned i = 0; i < 11; ++i) at<u32>(&sp.rot, 4 * i) = pux::cc::vfield<u32>(node, 0xa0 + 4 * i);
            at<u32>(&sp.vel, 0) = 0, at<u32>(&sp.vel, 4) = 0, at<u32>(&sp.vel, 8) = 0;
            vcall(ptr<u8>(p, kCar), 5, static_cast<const Spawn*>(&sp));
            return;
        }
        // The spawn point farthest from the cars (ties keep the first).
        void* town = ptr<void>(g, body::kGameTown);
        u8* chosen = nullptr;
        float far = 0.0f;
        for (u8* s = town_next_spawn_0x42d160(town, nullptr); s; s = town_next_spawn_0x42d160(ptr<void>(g, body::kGameTown), s)) {
            const X d = spawn_distance<X>(s);
            if (d > X(far)) {  // fcom; and 0x4100; jne: taken unless <, = or unordered
                far = F(d);
                chosen = s;
            }
        }
        if (!chosen || fpu::eq_or_unordered(far, 3.40282347e+38f)) {  // fcomp 0x43c550; PUE1: test ah, 0x40: equal or NaN
            const int n = town_count_spawns_0x42cf70(ptr<void>(g, body::kGameTown));
            if (n < 1) {
                sys::log(g, exe::str(0x441be4));  // "Error, no spawn points"
                return;
            }
            const int r = crt::rand();
            chosen = town_spawn_0x42cfa0(ptr<void>(g, body::kGameTown), r % n);
        }
        Spawn sp;
        if (!marker_place_0x430140(chosen, &sp)) {
            sys::log(g, exe::str(0x441bd0));  // "Error in spawnpoint"
            return;
        }
        if (u8* car = ptr<u8>(p, kCar)) {
            vcall(car, 5, static_cast<const Spawn*>(&sp));
        } else {
            u8* type = ptr<u8>(p, kVehicleType);
            u8* car2 = vcall<u8*>(type, 2, u32(0), &sp);
            sys::log(g, exe::str(0x441ba8), ptr<char>(ptr<u8>(p, kVehicleType), 0x14),
                     exe::str(car2 ? 0x441bc8 : 0x441bc0));  // "Creating Vehicle %s, %s", "Success" / "Failed"
            if (car2) {
                set_ptr(p, kCar, car2);
                set_ptr(car2, 0xf4, p);
                vcall(car2, 5, static_cast<const Spawn*>(nullptr));
                if (at<u32>(g, 0x2a0) == 1) at<u8>(car2, 0x160) = 0;
                u8 c[0x80];  // message 0x11: the car's creation
                msg_init(c, 0, 0x11);
                at<u32>(c, 0xc) = 0x80;
                at<u32>(c, 0x10) = at<u32>(p, kId);
                detail::copy_str(reinterpret_cast<char*>(c + 0x14), ptr<char>(ptr<u8>(p, kVehicleType), 0x14));
                at<u32>(c, 0x34) = at<u32>(car2, 0xc);
                for (unsigned i = 0; i < 3; ++i) at<u32>(c, 0x38 + 4 * i) = at<u32>(&sp, 4 * i);
                at<int32_t>(c, 0x44) = static_cast<CcRoom*>(sp.pos.room)->GetRoomId();
                for (unsigned i = 0; i < 11; ++i) at<u32>(c, 0x48 + 4 * i) = at<u32>(&sp, 0x10 + 4 * i);
                for (unsigned i = 0; i < 3; ++i) at<u32>(c, 0x74 + 4 * i) = at<u32>(&sp, 0x3c + 4 * i);
                msg_broadcast_0x40fc90(c, g, 1);
            }
        }
        if (player_is_local_0x42b430(p))
            if (u8* car = ptr<u8>(p, kCar)) {
                set_ptr(g, kGameFollowed, car);
                car_camera_0x4390a0<pux::cc::Real>(car, 1);
            }
        return;
    }
    case 8:
        if (u8* p = find_player(g, at<u32>(m, 0x10))) player_set_48_0x42b4a0(p, at<u32>(m, 0x14));
        return;
    case 9:
        at<u32>(g, 0x28c) = 1;
        at<u32>(g, 0x284) = 2;
        return;
    case 10:
        if (u8* p = find_player(g, at<u32>(m, 0x10))) {
            msg_broadcast_0x40fc90(m, g, 0);
            at<u8>(p, 0x1c) = 1;
            at<u32>(p, 0x20) = at<u32>(m, 0x14);
        }
        return;
    case 11:
        if (u8* p = find_player(g, at<u32>(m, 0x4))) at<u8>(p, 0x1a) = 1;
        return;
    case 12:
        at<u32>(g, 0x116c) = at<u32>(m, 0x10);
        return;
    case 13:
        at<u32>(g, 0x1178) = at<u32>(m, 0x10);
        return;
    case 14:
        if (const u32 track = at<u32>(ptr<u8>(g, body::kGameTown), 0x134)) fn_0x424670(g, track);
        at<u32>(g, 0x284) = 3;
        return;
    case 15: {
        u8* t = ptr<u8>(g, 0x1238);
        for (; t; t = ptr<u8>(t, 0x110))
            if (crt::stricmp(ptr<char>(t, 0x154), reinterpret_cast<char*>(m + 0x10)) == 0) break;
        if (!t) return;
        u8 c[0x50];
        set_ptr(g, body::kGameTown, t);
        msg_init(c, 0, 0xf);  // (the stricmp result, 0)
        at<u32>(c, 0xc) = 0x50;
        detail::copy_str(reinterpret_cast<char*>(c + 0x10), ptr<char>(ptr<u8>(g, body::kGameTown), 0x154));
        msg_broadcast_0x40fc90(c, g, 1);
        return;
    }
    case 16:
        at<u8>(ptr<u8>(g, 0x98), 0x44) = 0;
        at<u8>(g, 0x160c) = 0;
        if (at<u32>(g, 0x2a0) == 1) {
            at<u32>(g, 0x28c) = 5;
            at<u32>(g, 0x284) = 2;
        } else if (at<u32>(g, 0x2a0) == 2) {
            at<u32>(g, 0x28c) = 6;
            at<u32>(g, 0x284) = 2;
        } else {
            at<u32>(g, 0x288) = 3;
            at<u32>(g, 0x284) = 1;
        }
        fn_0x424670(g, 2);
        return;
    case 17: {
        u8* p = find_player(g, at<u32>(m, 0x10));
        if (!p) return;
        u8* type = ptr<u8>(g, 0x1240);
        for (; type; type = ptr<u8>(type, 0x4))
            if (crt::stricmp(ptr<char>(type, 0x14), reinterpret_cast<char*>(m + 0x14)) == 0) break;
        if (!type) return;
        Spawn sp;
        sp.pos = at<CcCoord3d>(m, 0x38);
        for (unsigned i = 0; i < 11; ++i) at<u32>(&sp, 0x10 + 4 * i) = at<u32>(m, 0x48 + 4 * i);
        for (unsigned i = 0; i < 3; ++i) at<u32>(&sp, 0x3c + 4 * i) = at<u32>(m, 0x74 + 4 * i);
        sp.pos.room = ptr<CcWorld>(ptr<u8>(g, body::kGameTown), body::kTownWorld)->GetRoomById(at<int32_t>(m, 0x44));
        u8* car = vcall<u8*>(type, 2, at<u32>(m, 0x34), &sp);
        if (!car) return;
        set_ptr(p, kCar, car);
        set_ptr(car, 0xf4, p);
        vcall(car, 5, static_cast<const Spawn*>(nullptr));
        if (at<u32>(g, 0x2a0) == 1) at<u8>(car, 0x160) = 0;
        if (player_is_local_0x42b430(p)) {
            set_ptr(g, kGameFollowed, car);
            car_camera_0x4390a0<pux::cc::Real>(car, 1);
        }
        return;
    }
    case 19:
        if (u8* car = static_cast<u8*>(town_car_by_id_0x42cea0(ptr<void>(g, body::kGameTown), at<u32>(m, 0x10)))) vcall<void*>(car, 0, 1);
        return;
    case 20: {
        u8* type = ptr<u8>(g, 0x1244);  // package types
        for (; type; type = ptr<u8>(type, 0x4))
            if (crt::stricmp(ptr<char>(type, 0x14), reinterpret_cast<char*>(m + 0x14)) == 0) break;
        if (!type) return;
        u8* pick = town_find_pickup_0x42d030(ptr<void>(g, body::kGameTown), reinterpret_cast<char*>(m + 0x34));
        if (!pick) return;
        u8* drop = town_find_drop_0x42d090(ptr<void>(g, body::kGameTown), reinterpret_cast<char*>(m + 0x54));
        if (!drop) return;
        Spawn sp;
        marker_place_0x430140(pick, &sp);  // the result is not tested
        u8* pkg = vcall<u8*>(type, 2, at<u32>(m, 0x10), &sp, pick, drop);
        if (!pkg) return;
        at<u32>(pkg, 0xfc) = at<u32>(m, 0x74);
        fn_0x409410(ptr<void>(g, 0x1660), 0, 0);
        return;
    }
    case 28:
        if (u8* p = find_player(g, at<u32>(m, 0x10))) {
            msg_broadcast_0x40fc90(m, g, 1);
            at<float>(p, kMoney) = at<float>(m, 0x14);  // fld / fstp dword
        }
        return;
    case 29: {
        for (u8* p = ptr<u8>(g, kGamePlayers); p; p = ptr<u8>(p, kNext)) at<u32>(p, 0x48) = 0;
        u8* car = static_cast<u8*>(town_car_by_id_0x42cea0(ptr<void>(g, body::kGameTown), at<u32>(m, 0x10)));
        if (!car) return;
        u8* d = ptr<u8>(car, 0xf4);
        at<u32>(d, 0x48) = at<u32>(m, 0x14);
        at<u32>(d, 0x58) = 0;
        if (!at<u32>(ptr<u8>(g, kGameLocal), kCar)) {
            set_ptr(g, kGameFollowed, car);
            car_camera_0x4390a0<pux::cc::Real>(car, 1);
        }
        at<u32>(g, 0x1120) = 0xffffffffu;
        return;
    }
    default:  // 3, 18, 21-27, and outside 1-29
        return;
    }
}

}  // namespace pux::pue1::game
