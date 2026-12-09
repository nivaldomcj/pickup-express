// pux-game-headers-check: the IPX links (src/game/net_ipx.h, 0x4011c0..
// 0x402c90) compile natively (no floating point: nothing to instantiate).
#include "game/net_ipx.h"

namespace {
[[maybe_unused]] void* (*const kIpxHostCtor)(void*) = &pux::pue2::game::ipxhost_ctor_0x4011c0;
[[maybe_unused]] void* (*const kIpxClientCtor)(void*) = &pux::pue2::game::ipxclient_ctor_0x401c20;
[[maybe_unused]] bool (*const kIpxConnect)(void*, const char*, pux::pue2::game::u32) = &pux::pue2::game::ipxclient_connect_0x401f00;
}  // namespace
