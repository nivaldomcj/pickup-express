// The network links (src/game/net.h): the platform functions the game calls
// by name (src/game/pending/platform.def), natively and in our exe. In the
// substitution build the game calls the original's at their addresses, which
// PXGAME points at ours (src/pxgame/subst/net*.inc).
#include "game/net.h"
#include "game/net_client.h"
#include "game/net_host.h"
#include "game/net_input.h"
#include "game/net_ipx.h"

#ifndef PUX_SUBST
#include <cstdlib>  // std::getenv (PUX_CONNECT)

namespace pux::pue1::game {

void* fn_0x402e70(void* h) { return udphost_ctor_0x402e70(h); }
void* fn_0x4040e0(void* c) { return udpclient_ctor_0x4040e0(c); }
void* fn_0x401240(void* h) { return ipxhost_ctor_0x401240(h); }
void* fn_0x401ca0(void* c) { return ipxclient_ctor_0x401ca0(c); }
void net_poll(Game* g, u32 link) { net_poll_0x41e030(g, link); }
void fn_0x401000(void* m) { net_msg_clear_0x401000(m); }
void fn_0x401030(void* m) { net_msg_dtor_0x401030(m); }
void fn_0x401060(void* link, void* info) { net_set_info_0x401060(link, info); }
bool fn_0x402f50(void* link, u32 port) { return udphost_open_0x402f50(link, port); }
bool fn_0x404400(void* link, const char* addr, u32 port) { return udpclient_connect_0x404400(link, addr, port); }
bool fn_0x401f80(void* link, const char* addr, u32 port) { return ipxclient_connect_0x401f80(link, addr, port); }

// PUX_CONNECT=host[:port] (net.h, net_connect). Read once, on the first
// query; the address, once resolved, is only read after (the receive thread
// sees a 0x31 from it only after a query went there). A client joining
// through the relay (PUX_RELAY with PUX_RELAY_CODE, 7.8) gets the relay's
// virtual host instead, and no query of its own.
namespace net_connect {
namespace {
struct Target {
    bool read = false, on = false, resolved = false;
    bool relay = false;    // joining by a relay code (7.8): the server list's broadcast goes there already
    char host[256] = {};
    char text[0x20] = {};  // the server info's address text: the host, or the address if longer
    u32 addr = 0;          // network order
    u32 port = net::kPort;
};
Target target;

void read_env() {
    target.read = true;
    // Through pux-relay with a code (sys_relay.cpp): the host is at the relay's
    // virtual address, and that text joins it.
    if (sys::relay::client_target(&target.addr, target.text, sizeof target.text)) {
        target.on = target.resolved = target.relay = true;
        return;
    }
    const char* v = std::getenv("PUX_CONNECT");
    if (!v || !*v) return;
    unsigned n = 0;
    while (v[n] && v[n] != ':' && n + 1 < sizeof target.host) {
        target.host[n] = v[n];
        ++n;
    }
    target.host[n] = 0;
    if (v[n] == ':') {
        u32 p = 0;
        const char* d = v + n + 1;
        while (*d >= '0' && *d <= '9' && p <= 0xffff) p = p * 10 + u32(*d++ - '0');
        if (*d || p == 0 || p > 0xffff) {
            crt::output_debug_string("PUX_CONNECT: bad port, ignored\n");
            return;
        }
        target.port = p;
    } else if (v[n]) {
        crt::output_debug_string("PUX_CONNECT: host too long, ignored\n");
        return;
    }
    target.on = n > 0;
}

// As the join (0x404400) resolves: gethostbyname's first address, else
// inet_addr.
bool resolve() {
    u32 a = 0;
    if (u8* h = sys::net_gethostbyname(target.host)) {
        a = at<u32>(ptr<u8>(ptr<u8>(h, 0xc), 0), 0);
    } else {
        a = sys::net_inet_addr(target.host);
        if (a == 0xffffffffu) return false;
    }
    if (crt::strlen(target.host) < sizeof target.text) {
        crt::strcpy(target.text, target.host);
    } else {
        const u8* b = reinterpret_cast<const u8*>(&a);
        crt::sprintf(target.text, "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
    }
    target.addr = a;
    target.resolved = true;
    char line[0x80];
    crt::sprintf(line, "PUX_CONNECT: %s port %u\n", target.text, target.port);
    crt::output_debug_string(line);
    return true;
}
}  // namespace

void query(void* client) {
    if (!target.read) read_env();
    if (!target.on || target.relay || (!target.resolved && !resolve())) return;
    alignas(4) u8 h[net::kHeader];
    net_client_detail::header(h, net::kQuery, 0, 0);
    net_client_detail::send_to(client, h, net::kHeader, target.addr, u16(target.port));
}

bool info(const u8* from, char* text) {
    if (!target.resolved) return false;
    if (net_client_detail::ld32(from + 4) != target.addr) return false;
    if (u32(sys::net_ntohs(net_client_detail::ld16(from + 2))) != target.port) return false;
    crt::memcpy(text, target.text, sizeof target.text);
    return true;
}

u32 port(const char* addr, u32 port) {
    if (!target.resolved || crt::strcmp(addr, target.text) != 0) return port;
    return target.port;
}
}  // namespace net_connect

}  // namespace pux::pue1::game
#endif
