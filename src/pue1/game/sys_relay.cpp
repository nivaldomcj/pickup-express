// The relay client (milestone 7.8): the native game's and our exe's sockets
// through pux-relay (src/relay), so games behind NAT play over the Internet
// with no port forwarded. Every datagram goes out to the relay, and the
// relay's answers come back on that flow, so the NATs on the way keep it open.
//
// PUX_RELAY=server[:port] (default port 19950) turns it on:
//   - a host: the socket bound to 19900 registers ("R", with PUX_RELAY_CODE
//     if set, the code it asks for) and does so again every 5 s, which also
//     keeps its NAT mapping open; the relay answers with the code ("C"),
//     written to the network log (natively pux-net.log and, with PUX_LOG,
//     stderr; OutputDebugString in our exe). What the relay brings it from client n ("D", n, payload) comes
//     from 10.88.x.y:19901 (n = x * 256 + y); what it sends there goes to the
//     relay for client n.
//   - a client, with PUX_RELAY_CODE=<code>: every other socket the game binds
//     sends what it sends to port 19900 (the server list's broadcast, the
//     join, the rest) to the relay under the code ("J"); what the host sends
//     back comes from 10.89.0.1:19900, the address the server list shows
//     (net_connect gives it as the address text, so no reverse lookup).
// Datagrams from anyone but the relay are dropped on a relayed socket.
//
// The frames: "PXR1", a type letter, then
//   R  host -> relay  : code length (u8), code (may be empty)
//   C  relay -> host  : code length (u8), code
//   J  client -> relay: code length (u8), code, payload
//   D  relay -> host  : client (u32), payload;  host -> relay: client (u32), payload
//   D  relay -> client: payload
//   K  client -> relay: nothing (a keepalive, after 5 s without a send, once
//      the socket has sent anything)
//   E  relay -> anyone: a text (an unknown code, a code taken)
// The relay gives each client flow (address and port) its own number, so the
// host tells a client's sockets apart as on a LAN (the server list's and the
// join's are two peers there too).
#include "game/sys.h"

#if !defined(PUX_SUBST)

#include <cstdlib>  // std::getenv

#include "game/crt.h"

namespace pux::pue1::game::sys::relay {

namespace {

constexpr u32 kGamePort = 19900;
constexpr u32 kDefaultPort = 19950;
constexpr u32 kKeepMs = 5000;
constexpr int kSocks = 16;
constexpr int32_t kHead = 5;  // "PXR1" and the type
constexpr u32 kCodeMax = 12;

enum Role : u8 { kNone, kHost, kClient };
struct Sock {
    u32 s;
    Role role;
    u32 last;  // ms of the last frame sent to the relay
};
struct State {
    bool read, on;
    u8 server[16];  // the relay, Winsock sockaddr_in bytes
    char code[kCodeMax + 1];
    char got[kCodeMax + 1];  // the host's code from the relay
    Sock socks[kSocks];
    alignas(8) u8 cs[0x18];
};
State g;

u32 now_ms() { return net_clock_ms(); }  // not the game's clock (sys.h)
bool same(const u8* a, const void* b, u32 n) {
    const u8* c = static_cast<const u8*>(b);
    for (u32 i = 0; i < n; ++i)
        if (a[i] != c[i]) return false;
    return true;
}
void put16be(u8* p, u32 v) { p[0] = u8(v >> 8), p[1] = u8(v); }
u32 get16be(const u8* p) { return u32(p[0]) << 8 | p[1]; }
u32 get32(const u8* p) { return u32(p[0]) | u32(p[1]) << 8 | u32(p[2]) << 16 | u32(p[3]) << 24; }
void put32(u8* p, u32 v) { p[0] = u8(v), p[1] = u8(v >> 8), p[2] = u8(v >> 16), p[3] = u8(v >> 24); }
void addr_in(u8* a, u32 addr, u32 port) {
    crt::memset(a, 0, 16);
    a[0] = 2;
    put16be(a + 2, port);
    crt::memcpy(a + 4, &addr, 4);
}
void note(const char* text) {
    char line[0x100];
    crt::sprintf(line, "relay: %s\n", text);
    net_note(line);
    crt::output_debug_string(line);
}

// PUX_RELAY and PUX_RELAY_CODE, once, on the main thread (the first bind).
void read_env() {
    g.read = true;
    cs_init(g.cs);
    const char* v = std::getenv("PUX_RELAY");
    if (!v || !*v) return;
    char host[256];
    u32 n = 0, port = kDefaultPort;
    while (v[n] && v[n] != ':' && n + 1 < sizeof host) host[n] = v[n], ++n;
    host[n] = 0;
    if (v[n] == ':') {
        port = 0;
        for (const char* d = v + n + 1; *d; ++d) {
            if (*d < '0' || *d > '9' || port > 0xffff) {
                port = 0;
                break;
            }
            port = port * 10 + u32(*d - '0');
        }
    }
    if (!n || !port || port > 0xffff) {
        note("PUX_RELAY: not server[:port], ignored");
        return;
    }
    u32 addr;
    if (u8* h = net_gethostbyname(host)) {
        addr = at<u32>(ptr<u8>(ptr<u8>(h, 0xc), 0), 0);
    } else {
        addr = net_inet_addr(host);
        if (addr == 0xffffffffu) {
            note("PUX_RELAY: the server's name does not resolve, ignored");
            return;
        }
    }
    addr_in(g.server, addr, port);
    if (const char* c = std::getenv("PUX_RELAY_CODE")) {
        u32 k = 0;
        for (; c[k] && k < kCodeMax; ++k) {
            char ch = c[k];
            if (ch >= 'a' && ch <= 'z') ch = char(ch - 'a' + 'A');
            if (!((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9'))) break;
            g.code[k] = ch;
        }
        g.code[k] = 0;
        if (c[k]) {
            note("PUX_RELAY_CODE: letters and digits, at most 12; ignored");
            g.code[0] = 0;
        }
    }
    g.on = true;
    char line[0x80];
    const u8* b = g.server + 4;
    crt::sprintf(line, "server %u.%u.%u.%u:%u, code \"%s\"", b[0], b[1], b[2], b[3], port, g.code);
    note(line);
}

Sock* find(u32 s) {
    for (Sock& k : g.socks)
        if (k.role != kNone && k.s == s) return &k;
    return nullptr;
}

int32_t head(u8* f, char type) {
    f[0] = 'P', f[1] = 'X', f[2] = 'R', f[3] = '1', f[4] = u8(type);
    return kHead;
}
int32_t put_code(u8* f, int32_t at, const char* code) {
    const u32 n = crt::strlen(code);
    f[at] = u8(n);
    crt::memcpy(f + at + 1, code, n);
    return at + 1 + int32_t(n);
}
void send_frame(Sock& k, const u8* f, int32_t n) {
    net_raw_sendto(k.s, f, n, g.server);
    k.last = now_ms();
}
void send_register(Sock& k) {
    u8 f[kHead + 1 + kCodeMax];
    const int32_t n = put_code(f, head(f, 'R'), g.code);
    send_frame(k, f, n);
}

// The host's code, once known (or changed): into the log.
void got_code(const u8* p, u32 n) {
    char code[kCodeMax + 1];
    if (n > kCodeMax) n = kCodeMax;
    crt::memcpy(code, p, n);
    code[n] = 0;
    if (!crt::strcmp(code, g.got)) return;
    crt::memcpy(g.got, code, n + 1);
    char line[0x40];
    crt::sprintf(line, "code %s", code);
    note(line);
}

struct Lock {
    Lock() { cs_enter(g.cs); }
    ~Lock() { cs_leave(g.cs); }
};

}  // namespace

void bound(u32 s, const void* addr, int32_t len) {
    if (!g.read) read_env();
    if (!g.on || !addr || len < 16) return;
    const u32 port = get16be(static_cast<const u8*>(addr) + 2);
    const Role role = port == kGamePort ? kHost : (g.code[0] ? kClient : kNone);
    if (role == kNone) return;
    Lock l;
    for (Sock& k : g.socks) {
        if (k.role != kNone) continue;
        k = Sock{s, role, 0};
        if (role == kHost) send_register(k);
        return;
    }
    note("too many sockets");
}

bool relayed(u32 s) {
    if (!g.on) return false;
    Lock l;
    return find(s) != nullptr;
}

bool wrap(u32 s, const void* buf, int32_t len, const void* to, u8* frame, int32_t* frame_len, u8* server) {
    if (!g.on || !to || len < 0) return false;
    Lock l;
    Sock* k = find(s);
    if (!k) return false;
    const u8* t = static_cast<const u8*>(to);
    int32_t n;
    if (k->role == kHost) {
        if ((get32(t + 4) & 0xffffu) != kClientNet) return false;  // not a relayed client
        n = head(frame, 'D');
        put32(frame + n, u32(t[6]) << 8 | t[7]);
        n += 4;
    } else {
        if (get16be(t + 2) != kGamePort) return false;
        n = put_code(frame, head(frame, 'J'), g.code);
    }
    if (n + len > kFrameMax) return false;
    crt::memcpy(frame + n, buf, u32(len));
    *frame_len = n + len;
    crt::memcpy(server, g.server, 16);
    k->last = now_ms();
    return true;
}

int32_t unwrap(u32 s, const u8* in, int32_t n, const u8* from, void* out, int32_t cap, u8* vfrom) {
    if (!g.on) return kPlain;
    Lock l;
    Sock* k = find(s);
    if (!k) return kPlain;
    if (!from || !same(from + 2, g.server + 2, 6)) return kConsumed;  // not the relay
    if (n < kHead || !same(in, "PXR1", 4)) return kConsumed;
    const u8 type = in[4];
    const u8* p = in + kHead;
    int32_t left = n - kHead;
    if (type == 'C' && k->role == kHost && left >= 1 && left >= 1 + p[0]) {
        got_code(p + 1, p[0]);
        return kConsumed;
    }
    if (type == 'E') {
        char text[0x80];
        const int32_t m = left < int32_t(sizeof text) - 1 ? left : int32_t(sizeof text) - 1;
        crt::memcpy(text, p, u32(m));
        text[m] = 0;
        note(text);
        return kConsumed;
    }
    if (type != 'D') return kConsumed;
    if (k->role == kHost) {
        if (left < 4) return kConsumed;
        const u32 id = get32(p);
        p += 4, left -= 4;
        addr_in(vfrom, kClientNet | (id >> 8 & 0xff) << 16 | (id & 0xff) << 24, kClientPort);
    } else {
        addr_in(vfrom, kHostAddr, kGamePort);
    }
    if (left > cap) return -1;
    crt::memcpy(out, p, u32(left));
    return left;
}

void tick(u32 s) {
    if (!g.on) return;
    Lock l;
    Sock* k = find(s);
    // A client socket that never sent (the host's other socket, with the code
    // it asks for) has no flow at the relay to keep open.
    if (!k || (k->role == kClient && !k->last) || now_ms() - k->last < kKeepMs) return;
    if (k->role == kHost) {
        send_register(*k);
    } else {
        u8 f[kHead];
        send_frame(*k, f, head(f, 'K'));
    }
}

void closed(u32 s) {
    if (!g.on) return;
    Lock l;
    if (Sock* k = find(s)) k->role = kNone;
}

bool client_target(u32* addr, char* text, u32 cap) {
    if (!g.read) read_env();
    if (!g.on || !g.code[0] || cap < 10) return false;
    *addr = kHostAddr;
    crt::strcpy(text, "10.89.0.1");
    return true;
}

}  // namespace pux::pue1::game::sys::relay

#endif
