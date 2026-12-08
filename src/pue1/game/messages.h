// The game messages of Pickup.exe (0x40fb80-0x40ff20; docs/game/pickup-exe.md,
// "Game messages"), ported from the assembly, and the player setter that
// broadcasts one (0x42b4a0).
//
// A message: +0x0 the id of the object it is for (0: create a player's car,
// 0x41cd80), +0x4 the sender's player id, +0x8 the type, +0xc its size, then
// its data. Delivered locally through the object's slot 1, or over the
// network in a packet (0x14 bytes: +0x0 0x36, +0x4 the size, +0x8 the
// message, +0xc a byte flag, +0xd a peer's address word) given to the links'
// slot 1 (send): the hosts at game +0x10b8 / +0x10b0, the clients at +0x10bc /
// +0x10b4. The network itself is not ported (its packet constructor and
// destructor are pending); single player never takes those paths
// (game +0x2a4 = 2 is a network game, +0x10ac set on the host).
#pragma once

#include "cc/x87mem.h"
#include "game/leaf.h"
#include "game/pending.h"

namespace pux::pue1::game {

namespace msg_detail {
inline bool net_game(Game* g) { return at<u32>(g, 0x2a4) == 2; }
inline bool host(Game* g) { return at<u8>(g, 0x10ac) != 0; }
// The packet (0x401000 zeroes +0x0, +0x4, +0x8 and the word at +0xd, not the
// byte +0xc) around a message. Natively the message (mostly a stack buffer,
// outside the arena) is copied into one in the image, whose address fits the
// 32-bit word: the links' slot 1 copies it at once, and only the game thread
// sends.
inline void packet(u8* pkt, void* msg, u32 flag) {
    fn_0x401000(pkt);
    at<u32>(pkt, 0x4) = at<u32>(msg, 0xc);
    at<u8>(pkt, 0xc) = u8(flag);
    at<u32>(pkt, 0x0) = 0x36;
#if __SIZEOF_POINTER__ == 4
    set_ptr(pkt, 0x8, msg);
#else
    alignas(4) static u8 copy[0x400];
    const u32 n = at<u32>(msg, 0xc);
    __builtin_memcpy(copy, msg, n < sizeof copy ? n : sizeof copy);
    set_ptr(pkt, 0x8, copy);
#endif
}
inline void set_peer(u8* pkt, u32 addr) {  // the unaligned word at +0xd
    for (unsigned i = 0; i < 4; ++i) pkt[0xd + i] = u8(addr >> (8 * i));
}
inline void send(Game* g, unsigned a, unsigned b, u8* pkt) {
    vcall(ptr<u8>(g, a), 1, pkt);
    vcall(ptr<u8>(g, b), 1, pkt);
}
// msvcrt's _ftol (0x43b960): truncation to 64 bits; the callers keep the low
// byte or word. Out of range or NaN: the integer indefinite (low bits 0).
template <class X>
inline i64 ftol(X v);
#ifdef CC_PORTABLE
template <>
inline i64 ftol<float>(float v) {
    if (!(v > -9223372036854775808.0f && v < 9223372036854775808.0f)) return i64(0x8000000000000000ull);
    return static_cast<i64>(v);
}
#else
template <>
inline i64 ftol<long double>(long double v) {
    return static_cast<i64>(v);  // fistp under the chop mode
}
#endif
// The inlined strcpy of 0x40fe60.
inline void copy(char* d, const char* s) {
    while ((*d++ = *s++)) {
    }
}
// 0x40ff20's signed-byte encoding of a value v (the float t its rounding):
// below -1.0 (0x43c778, compared unrounded) -0x7f, above 1.0 (0x43c530,
// compared rounded) 0x7f, else t x 127.0 (0x43c77c) truncated.
template <class X>
inline u8 axis(X v) {
    const float t = F(v);
    if (!(v >= X(-1.0f))) return 0x81;  // PUE1: fcomp; test ah, 1; je: less or unordered (PT-BR: jp, less only)
    if (t > 1.0f) return 0x7f;      // and 0x4100; jne: greater only
    return u8(ftol<X>(X(t) * X(127.0f)));
}
}  // namespace msg_detail

// 0x41cd80 (player.h): the game's handler for messages to no object.
template <class X>
void game_message_0x41cd80(Game* g, u8* m);

// 0x40fb80: a message for object `a` (0: spawn), of type `type`, size 0x10.
inline void msg_init(void* msg, u32 a, u32 type) {
    at<u32>(msg, 0x0) = a;
    at<u32>(msg, 0x4) = 0;
    at<u32>(msg, 0x8) = type;
    at<u32>(msg, 0xc) = 0x10;
}

// 0x40fba0: delivers the message locally: for id 0, 0x41cd80 (create and
// spawn a player's car); else to the object with that id (0x41c200), slot 1.
inline void msg_deliver_0x40fba0(void* msg, Game* g) {
    const u32 id = at<u32>(msg, 0x0);
    if (!id) {
        game_message_0x41cd80<pux::cc::Real>(g, static_cast<u8*>(msg));
        return;
    }
    if (u8* o = game_object_by_id_0x41c200(g, id)) vcall(o, 1, msg);
}

// 0x40fbe0 (message, game, flag): sends the message: a network client sends
// it to the host (the client links +0x10bc, +0x10b4); everyone else delivers
// it here (as 0x40fba0). `to` is the game's word.
inline void msg_send(void* msg, u32 to, u32 flag) {
    Game* g = pux::cc::ptr_from_bits<Game>(to);
    if (msg_detail::net_game(g) && !msg_detail::host(g)) {
        u8 pkt[0x14];
        msg_detail::packet(pkt, msg, flag);
        msg_detail::send(g, 0x10bc, 0x10b4, pkt);
        fn_0x401030(pkt);
        return;
    }
    const u32 id = at<u32>(msg, 0x0);
    if (!id) {
        game_message_0x41cd80<pux::cc::Real>(g, static_cast<u8*>(msg));
        return;
    }
    if (u8* o = game_object_by_id_0x41c200(g, id)) vcall(o, 1, msg);
}

// 0x40fc90 (message, game, flag): on the network host only, sends the
// message to every player but its sender (+0x34 = the message's +0x4), each
// at its address +0x38, through the host links +0x10b8 and +0x10b0. Nothing
// is delivered locally.
inline void msg_broadcast_0x40fc90(void* msg, Game* g, u32 flag) {
    if (!msg_detail::net_game(g) || !msg_detail::host(g)) return;
    u8 pkt[0x14];
    msg_detail::packet(pkt, msg, flag);
    for (u8* p = game_next_player_0x41c110(g, nullptr); p; p = game_next_player_0x41c110(g, p)) {
        if (at<u32>(p, 0x34) == at<u32>(msg, 0x4)) continue;
        msg_detail::set_peer(pkt, at<u32>(p, 0x38));
        msg_detail::send(g, 0x10b8, 0x10b0, pkt);
    }
    fn_0x401030(pkt);
}

// 0x40fd40 (message, game, player, flag): on the network host, sends the
// message to one player (its address +0x38, if it has one).
inline void msg_send_to_0x40fd40(void* msg, Game* g, void* player, u32 flag) {
    if (!msg_detail::net_game(g) || !msg_detail::host(g) || !at<u32>(player, 0x38)) return;
    u8 pkt[0x14];
    msg_detail::packet(pkt, msg, flag);
    msg_detail::set_peer(pkt, at<u32>(player, 0x38));
    msg_detail::send(g, 0x10b8, 0x10b0, pkt);
    fn_0x401030(pkt);
}

// 0x40fdd0 (message, game, flag): sends the message to the host through the
// client links, when connecting (state 2, sub-state +0x29c = 4) or on a
// network client; otherwise nothing.
inline void msg_send_host_0x40fdd0(void* msg, Game* g, u32 flag) {
    const bool connecting = at<u32>(g, 0x294) == 2 && at<u32>(g, 0x29c) == 4;
    if (!connecting && !(msg_detail::net_game(g) && !msg_detail::host(g))) return;
    u8 pkt[0x14];
    msg_detail::packet(pkt, msg, flag);
    msg_detail::send(g, 0x10bc, 0x10b4, pkt);
    fn_0x401030(pkt);
}

// 0x40fe60 (message, player): the player's info into the message: +0x18 its
// id (+0x34), +0x10 its byte +0x1a, +0x11 its +0x18 (computer driver), +0x14
// its float +0x20 but at least 0.0 (0x43c500; NaN kept; copied through the
// FPU, so a signalling NaN comes back quiet), then its name, car and
// character names (0x42b4f0, 0x42b500, 0x42b520) at +0x1c, +0x3c, +0x5c
// (unbounded copies).
inline void msg_player_info_0x40fe60(void* msg, void* p) {
    at<u32>(msg, 0x18) = at<u32>(p, 0x34);
    at<u8>(msg, 0x10) = at<u8>(p, 0x1a);
    at<u8>(msg, 0x11) = at<u8>(p, 0x18);
    const float v = at<float>(p, 0x20);
    at<float>(msg, 0x14) = !(v >= 0.0f) ? 0.0f : v;  // PUE1: fcomp; test ah, 1; je: a NaN gives 0 (PT-BR: jp keeps it)
    msg_detail::copy(reinterpret_cast<char*>(msg) + 0x1c, player_name_0x42b4f0(p));
    msg_detail::copy(reinterpret_cast<char*>(msg) + 0x3c, player_character_name_0x42b500(p));
    msg_detail::copy(reinterpret_cast<char*>(msg) + 0x5c, player_vehicle_name_0x42b520(p));
}

// 0x40ff20 (message, car): a car's state packed for the network: +0x10, +0x14
// its words +0x38, +0x3c; +0x18 bits: 0 cleared, 1 = byte +0x158 set, 2 =
// byte +0x159 set (the others kept); +0x19 2 x +0x1128, +0x1a / +0x1c (words)
// +0x112c / +0x1130, +0x20 (word) +0x144 x 4096.0 (0x43c780), +0x22 / +0x23
// +0x150 / +0x154 x 127.0 (0x43c77c), all truncated (_ftol); +0x24 its room's
// id (+0x123c); +0x28.. the words of +0x1190 (3), +0x119c (4), +0x11ac (3),
// +0x11b8 (3); +0x1f and +0x1e the controls (+0x110 - +0x10c + +0x114 and
// +0x104 - +0x108) as signed bytes (msg_detail::axis).
template <class X>
void msg_body_state_0x40ff20(void* msg, void* b) {
    using msg_detail::ftol;
    at<u32>(msg, 0x10) = at<u32>(b, 0x38);
    at<u32>(msg, 0x14) = at<u32>(b, 0x3c);
    u8 f = u8(at<u8>(msg, 0x18) & ~1u);
    f = u8((f & ~2u) | (at<u8>(b, 0x158) ? 2u : 0u));
    f = u8((f & ~4u) | (at<u8>(b, 0x159) ? 4u : 0u));
    at<u8>(msg, 0x18) = f;
    const X a = X(at<float>(b, 0x1128));
    at<u8>(msg, 0x19) = u8(ftol<X>(a + a));
    at<uint16_t>(msg, 0x1a) = uint16_t(ftol<X>(X(at<float>(b, 0x112c))));
    at<uint16_t>(msg, 0x1c) = uint16_t(ftol<X>(X(at<float>(b, 0x1130))));
    at<uint16_t>(msg, 0x20) = uint16_t(ftol<X>(X(at<float>(b, 0x144)) * X(4096.0f)));  // 0x43c780
    at<u8>(msg, 0x22) = u8(ftol<X>(X(at<float>(b, 0x150)) * X(127.0f)));               // 0x43c77c
    at<u8>(msg, 0x23) = u8(ftol<X>(X(at<float>(b, 0x154)) * X(127.0f)));
    at<int32_t>(msg, 0x24) = ptr<CcRoom>(b, 0x123c)->GetRoomId();
    for (unsigned i = 0; i < 3; ++i) at<u32>(msg, 0x28 + 4 * i) = at<u32>(b, 0x1190 + 4 * i);
    for (unsigned i = 0; i < 4; ++i) at<u32>(msg, 0x34 + 4 * i) = at<u32>(b, 0x119c + 4 * i);
    for (unsigned i = 0; i < 3; ++i) at<u32>(msg, 0x44 + 4 * i) = at<u32>(b, 0x11ac + 4 * i);
    for (unsigned i = 0; i < 3; ++i) at<u32>(msg, 0x50 + 4 * i) = at<u32>(b, 0x11b8 + 4 * i);
    at<u8>(msg, 0x1f) = msg_detail::axis<X>(X(at<float>(b, 0x110)) - X(at<float>(b, 0x10c)) + X(at<float>(b, 0x114)));
    at<u8>(msg, 0x1e) = msg_detail::axis<X>(X(at<float>(b, 0x104)) - X(at<float>(b, 0x108)));
}

// 0x42b4a0 (player, value): +0x48 = value, then message 8 (size 0x18: +0x10
// the player's id +0x34, +0x14 the value) broadcast (0x40fc90, flag 1).
inline void player_set_48_0x42b4a0(void* p, u32 v) {
    u8 msg[0x18];
    at<u32>(p, 0x48) = v;
    msg_init(msg, 0, 8);
    at<u32>(msg, 0x10) = at<u32>(p, 0x34);
    at<u32>(msg, 0xc) = 0x18;
    at<u32>(msg, 0x14) = at<u32>(p, 0x48);
    msg_broadcast_0x40fc90(msg, ptr<Game>(p, 0x14), 1);
}

}  // namespace pux::pue1::game
