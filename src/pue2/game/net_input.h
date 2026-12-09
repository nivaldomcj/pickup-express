// The game's network input (0x41d600, milestone 7.3), ported from the
// assembly: every message a link hands the game (its slot 0) handled by type
// (jump table 0x41e634, byte index 0x41dc24 for the types 0x15..0x36; every
// other type, 0x35 included, is dropped). Called four times a frame, once per
// link (src/game/frame.h). docs/game/network-protocol.md, "Link events in the game
// (0x41d600)". No floating point.
//
// The payload of each message is not freed here: the link's next slot 0 call
// frees it (0x401010 inside 0x403970).
#pragma once

#include "game/ai.h"
#include "game/core.h"
#include "game/crt.h"
#include "game/exe.h"
#include "game/menu.h"
#include "game/messages.h"
#include "game/net.h"
#include "game/player.h"
#include "game/sys.h"

namespace pux::pue2::game {

namespace net_input_detail {
// The message's peer id, the unaligned word at +0xd.
inline u32 peer(const u8* m) {
    u32 v;
    __builtin_memcpy(&v, m + net::kMsgPeer, 4);
    return v;
}
// The first human (the game's list +0x1234, next +0x7c) whose peer id (+0x38)
// is `id`, or null: the loop 0x41e121, 0x41e321, 0x41e470.
inline u8* human_by_peer(Game* g, u32 id) {
    for (u8* p = ptr<u8>(g, player::kGameHumans); p; p = ptr<u8>(p, player::kHumanNext))
        if (at<u32>(p, 0x38) == id) return p;
    return nullptr;
}
// The server entry's string field `off` replaced: the old one freed (msvcrt
// free), the new one strdup'ed (null for a null source: the original's test,
// never true here).
inline void set_string(u8* e, unsigned off, const char* s) {
    if (void* old = ptr<void>(e, off)) crt::free(old);
    set_ptr(e, off, s ? crt::strdup(s) : static_cast<char*>(nullptr));
}
}  // namespace net_input_detail

// 0x41d600 (thiscall on the game; the link's word): the link's messages read
// with its slot 0 into one 0x14-byte message until it returns false. A second
// 0x14-byte message holds the "Server FULL" answer. Both are cleared first
// (0x401000) and destroyed at the end (0x401030, nothing).
//
// The game messages built here keep the original's stack buffers in Scratch
// (zeroed; the original sends the bytes it does not set as stack garbage),
// because msg_send_to_0x40f830 stores the message's address in the packet as
// a 32-bit word, which natively has to be in the arena.
inline void net_poll_0x41d600(Game* g, u32 link) {
    using namespace net_input_detail;
    u8* l = pux::cc::ptr_from_bits<u8>(link);
    alignas(4) u8 m[0x14] = {};    // esp+0x4
    alignas(4) u8 out[0x14] = {};  // esp+0x1c
    net_msg_clear_0x401000(m);
    net_msg_clear_0x401000(out);
    while (vcall<bool>(l, 0, static_cast<void*>(m))) {
        switch (at<u32>(m, net::kMsgType)) {
        // 0x15 (0x41e08a), a peer connected (host): logged; on the host of a
        // network game (+0x2a4 2, +0x10ac set) the players of +0x1230 that are
        // not computer drivers (byte +0x18 clear) are counted.
        case net::kEvConnect: {
            sys::log(g, exe::str(0x441dd4));  // "NetIn: NETMSG_CONNECT"
            if (at<u32>(g, 0x298) != 2 || !at<u8>(g, 0x10a0)) break;
            int32_t humans = 0;
            for (u8* p = ptr<u8>(g, player::kGamePlayers); p; p = ptr<u8>(p, player::kNext))
                if (!at<u8>(p, player::kShared)) ++humans;
            if (humans >= 6) {
                // 0x41e0e1: six already: link message 0x33, reliable, to the
                // peer, its payload "Server FULL" (0x441dc8) without the NUL,
                // through the link's slot 1 (its result ignored).
                const char* full = exe::str(0x441dc8);
                u32 n = 0;
                while (full[n]) ++n;  // repne scasb
                at<u8>(out, net::kMsgReliable) = 1;
                at<u32>(out, net::kMsgType) = net::kFull;
                __builtin_memcpy(out + net::kMsgPeer, m + net::kMsgPeer, 4);
                set_ptr(out, net::kMsgData, full);
                at<u32>(out, net::kMsgSize) = n;
                vcall<bool>(l, 1, static_cast<void*>(out));
                break;
            }
            // 0x41e121: a human already at that peer id: nothing.
            const u32 id = peer(m);
            if (human_by_peer(g, id)) break;
            // 0x41e142: a remote human (0x84, 0x42b640 with no name and id 0)
            // at the peer id (+0x38; written even if the allocation failed,
            // as the original).
            void* mem = ::operator new(0x84);
            u8* np = mem ? static_cast<u8*>(human_ctor(mem, g, nullptr, 0)) : nullptr;
            at<u32>(np, 0x38) = id;
            // 0x41e165: to it, message 1 (0x18): +0x10 its id, +0x14 the mode.
            {
                Scratch<0x18> s;
                u8* a = s.get();
                msg_init(a, 0, 1);
                at<u32>(a, 0x10) = at<u32>(np, player::kId);
                at<u32>(a, 0xc) = 0x18;
                at<u32>(a, 0x14) = at<u32>(g, 0x294);
                msg_send_to_0x40f830(a, g, np, 1);
            }
            // 0x41e1a5: message 4 (0x7c) with its info to every human (itself
            // included).
            {
                Scratch<0x7c> s;
                u8* b = s.get();
                msg_init(b, 0, 4);
                at<u32>(b, 0xc) = 0x7c;
                msg_player_info_0x40f950(b, np);
                for (u8* h = ptr<u8>(g, player::kGameHumans); h; h = ptr<u8>(h, player::kHumanNext))
                    msg_send_to_0x40f830(b, g, h, 1);
            }
            // 0x41e1eb: to it, message 4 with the info of every other player
            // of +0x1230 (computer drivers and the host's own included).
            for (u8* p = ptr<u8>(g, player::kGamePlayers); p; p = ptr<u8>(p, player::kNext)) {
                if (p == np) continue;
                Scratch<0x7c> s;
                u8* c = s.get();
                msg_init(c, 0, 4);
                at<u32>(c, 0xc) = 0x7c;
                msg_player_info_0x40f950(c, p);
                msg_send_to_0x40f830(c, g, np, 1);
            }
            // 0x41e23d: to it, message 15 (0x50) with the town's name (+0x154)
            // at +0x10, if a town is chosen (+0x12c8).
            if (at<u32>(g, 0x12b0)) {
                Scratch<0x50> s;
                u8* d = s.get();
                msg_init(d, 0, 0xf);
                at<u32>(d, 0xc) = 0x50;
                msg_detail::copy(reinterpret_cast<char*>(d + 0x10), ptr<const char>(ptr<u8>(g, 0x12b0), 0x154));
                msg_send_to_0x40f830(d, g, np, 1);
            }
            // 0x41e28e: to it, messages 12 and 13 (0x14): +0x10 the game's
            // +0x116c, then +0x1178.
            {
                Scratch<0x14> s;
                u8* e = s.get();
                msg_init(e, 0, 0xc);
                at<u32>(e, 0x10) = at<u32>(g, 0x1164);
                at<u32>(e, 0xc) = 0x14;
                msg_send_to_0x40f830(e, g, np, 1);
            }
            {
                Scratch<0x14> s;
                u8* f = s.get();
                msg_init(f, 0, 0xd);
                at<u32>(f, 0xc) = 0x14;
                at<u32>(f, 0x10) = at<u32>(g, 0x1170);
                msg_send_to_0x40f830(f, g, np, 1);
            }
            game_create_drivers_0x41c190(g);
            break;
        }
        // 0x16 (0x41e2f0), a peer gone (host): logged; on the host of a
        // network game, the human at that peer id: message 6 (0x7c, +0x18 its
        // id) to every human (itself included), then it is deleted (slot 0,
        // flag 1) and the drivers made up again.
        case net::kEvGone: {
            sys::log(g, exe::str(0x441dac));  // "NetIn: NETMSG_DISCONNECT"
            if (at<u32>(g, 0x298) != 2 || !at<u8>(g, 0x10a0)) break;
            u8* p = human_by_peer(g, peer(m));
            if (!p) break;
            {
                Scratch<0x7c> s;
                u8* q = s.get();
                msg_init(q, 0, 6);
                at<u32>(q, 0xc) = 0x7c;
                at<u32>(q, 0x18) = at<u32>(p, player::kId);
                for (u8* h = ptr<u8>(g, player::kGameHumans); h; h = ptr<u8>(h, player::kHumanNext))
                    msg_send_to_0x40f830(q, g, h, 1);
            }
            vcall<void*>(p, 0, 1u);  // the loop's last `push esi` is the flag
            game_create_drivers_0x41c190(g);
            break;
        }
        // 0x17 (0x41e3a2), accepted (client): while connecting (state 2,
        // sub-state +0x29c 4) the join deadline +0x10f8 restarts at now
        // (+0x10e0).
        case net::kEvAccepted:
            if (at<u32>(g, 0x288) == 2 && at<u32>(g, 0x290) == 4) at<i64>(g, 0x10f0) = at<i64>(g, 0x10d8);
            break;
        // 0x18 (0x41e3d9), the server gone (client): every player deleted
        // (the head of +0x1230, slot 0 with flag 1, until none), the UDP
        // client link (+0x10b4, whichever link this is) closed (slot 5), and
        // state 1, sub-state 1 requested (+0x288, +0x284).
        case net::kEvServerGone:
            while (u8* p = ptr<u8>(g, player::kGamePlayers)) vcall<void*>(p, 0, 1u);
            vcall(ptr<u8>(g, 0x10a8), 5);
            at<u32>(g, 0x27c) = 1;
            at<u32>(g, 0x278) = 1;
            break;
        // 0x33 (0x41e40e), "Server FULL": while connecting (state 2, sub-state
        // 4) or on a network client (+0x2a4 2, +0x10ac clear) the join
        // deadline +0x10f8 moves 500,000 ticks (5 s) later.
        case net::kFull: {
            const bool connecting = at<u32>(g, 0x288) == 2 && at<u32>(g, 0x290) == 4;
            if (!connecting && (at<u32>(g, 0x298) != 2 || at<u8>(g, 0x10a0))) break;
            at<i64>(g, 0x10f0) = static_cast<i64>(static_cast<uint64_t>(at<i64>(g, 0x10f0)) + 0x7a120u);
            break;
        }
        // 0x36 (0x41e466), a game message: its sender (+0x4) replaced by the
        // id (+0x34) of the human at the message's peer id, if there is one
        // (no host test: a client's peer id is 0, as its remote humans'
        // +0x38), then delivered here (0x40f6a0).
        case net::kGame: {
            u8* msg = ptr<u8>(m, net::kMsgData);
            if (u8* p = human_by_peer(g, peer(m))) at<u32>(msg, 0x4) = at<u32>(p, player::kId);
            msg_deliver_0x40f6a0(msg, g);
            break;
        }
        // 0x31 (0x41e49d), server info (client): logged; in the server list
        // (state 1, sub-state +0x298 2) and with exactly 0x73 bytes, the entry
        // of the game's list +0x1254 (next at +0) whose GUID (+0x20, 16 bytes)
        // is the info's (+0x0), or a new one (0x48, 0x428740 with this link's
        // word). Only an entry of this link (+0x18) is updated: +0x10 (i64)
        // now, the GUID, +0x30 the byte +0x10 (race running), +0x34 / +0x44
        // the signed bytes +0x11 (mode) / +0x12 (humans), +0x38 / +0x3c /
        // +0x40 copies of the strings +0x13 / +0x33 / +0x53.
        case net::kServerInfo: {
            sys::log(g, exe::str(0x441d90));  // "NetIn: NETMSG_SERVERINFO"
            if (at<u32>(g, 0x288) != 1 || at<u32>(g, 0x28c) != 2) break;
            if (at<u32>(m, net::kMsgSize) != 0x73) break;
            u8* info = ptr<u8>(m, net::kMsgData);
            u8* e = ptr<u8>(g, game::kServers);
            for (; e; e = ptr<u8>(e, 0x0)) {
                bool same = true;  // rep cmpsd, 4 dwords
                for (unsigned i = 0; i < 16 && same; i += 4) same = at<u32>(e, 0x20 + i) == at<u32>(info, i);
                if (same) break;
            }
            if (!e) {
                void* mem = ::operator new(0x48);
                e = mem ? static_cast<u8*>(server_ctor_0x428740(mem, g, link)) : nullptr;
                // (the original reads +0x18 of a failed allocation)
            }
            if (at<u32>(e, 0x18) != link) break;
            at<i64>(e, 0x10) = at<i64>(g, 0x10d8);
            for (unsigned i = 0; i < 16; i += 4) at<u32>(e, 0x20 + i) = at<u32>(info, i);
            at<u8>(e, 0x30) = at<u8>(info, 0x10);
            at<int32_t>(e, 0x34) = static_cast<int8_t>(at<u8>(info, 0x11));
            set_string(e, 0x38, reinterpret_cast<const char*>(info + 0x13));
            set_string(e, 0x3c, reinterpret_cast<const char*>(info + 0x33));
            set_string(e, 0x40, reinterpret_cast<const char*>(info + 0x53));
            at<int32_t>(e, 0x44) = static_cast<int8_t>(at<u8>(info, 0x12));
            break;
        }
        default:  // 0x41e5fa: 0x19..0x30, 0x32, 0x34, 0x35 and every other type
            break;
        }
    }
    net_msg_dtor_0x401030(out);
    net_msg_dtor_0x401030(m);
}

}  // namespace pux::pue2::game
