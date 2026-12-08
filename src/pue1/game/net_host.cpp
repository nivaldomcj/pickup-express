// NetHost and UdpHost (src/game/net_host.h): the base's functions the IPX host
// shares (0x401040, 0x401130, 0x401300), and the native vtables. In the
// substitution build the game's objects carry the original's (0x43c458,
// 0x43c4cc: vt::nethost(), vt::udphost()).
#include "game/net_host.h"

namespace pux::pue1::game {

void* PUX_THISCALL nethost_ctor_0x401040(void* h) {
    set_vtable(h, vt::nethost());
    for (unsigned off = 0x14; off < 0x87; ++off) at<u8>(h, off) = 0;
    return h;
}
void* PUX_THISCALL nethost_delete_0x401130(void* h, u32 flags) {
    set_vtable(h, vt::nethost());
    if (flags & 1) ::operator delete(h);
    return h;
}
void PUX_THISCALL net_host_set_max_0x401300(void* h, u32 n) { at<u32>(h, net::kHostPeerMax) = n; }

#ifndef PUX_SUBST
namespace net_host_detail {
// 0x401030 (the bases' slot 2: nothing), thiscall for our vtable.
void PUX_THISCALL nethost_nop_0x401030(void* h) { net_msg_dtor_0x401030(h); }
}  // namespace net_host_detail

namespace vt {
// NetHost 0x43c458: slots 0, 1, 4, 5 pure (_purecall 0x43b950 in the original).
void* const kNetHost[6] = {nullptr,
                           nullptr,
                           ::pux::pue1::game::slot(&net_host_detail::nethost_nop_0x401030),
                           ::pux::pue1::game::slot(&nethost_delete_0x401130),
                           nullptr,
                           nullptr};
// UdpHost 0x43c4cc.
void* const kUdpHost[6] = {::pux::pue1::game::slot(&udphost_receive_0x4039f0), ::pux::pue1::game::slot(&udphost_send_0x403b00),
                           ::pux::pue1::game::slot(&udphost_flush_0x403f70),   ::pux::pue1::game::slot(&udphost_delete_0x402f80),
                           ::pux::pue1::game::slot(&net_host_set_max_0x401300), ::pux::pue1::game::slot(&udphost_close_0x4031e0)};
}  // namespace vt
#endif

}  // namespace pux::pue1::game
