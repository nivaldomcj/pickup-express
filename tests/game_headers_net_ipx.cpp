// pux-game-headers-check: the IPX links (src/game/net_ipx.h, 0x401240..
// 0x402d10) compile natively (no floating point: nothing to instantiate).
#include "game/net_ipx.h"

namespace {
[[maybe_unused]] void* (*const kIpxHostCtor)(void*) = &pux::game::ipxhost_ctor_0x401240;
[[maybe_unused]] void* (*const kIpxClientCtor)(void*) = &pux::game::ipxclient_ctor_0x401ca0;
[[maybe_unused]] bool (*const kIpxConnect)(void*, const char*, pux::game::u32) = &pux::game::ipxclient_connect_0x401f80;
}  // namespace
