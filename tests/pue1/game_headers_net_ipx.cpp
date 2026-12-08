// pux-game-headers-check: the IPX links (src/game/net_ipx.h, 0x401220..
// 0x402d10) compile natively (no floating point: nothing to instantiate).
#include "game/net_ipx.h"

namespace {
[[maybe_unused]] void* (*const kIpxHostCtor)(void*) = &pux::pue1::game::ipxhost_ctor_0x401220;
[[maybe_unused]] void* (*const kIpxClientCtor)(void*) = &pux::pue1::game::ipxclient_ctor_0x401c90;
[[maybe_unused]] bool (*const kIpxConnect)(void*, const char*, pux::pue1::game::u32) = &pux::pue1::game::ipxclient_connect_0x401f70;
}  // namespace
