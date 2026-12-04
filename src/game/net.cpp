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
namespace pux::game {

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

}  // namespace pux::game
#endif
