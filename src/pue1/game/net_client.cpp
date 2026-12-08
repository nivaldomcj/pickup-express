// NetClient and UdpClient (src/game/net_client.h): the native vtables (in the
// substitution build the original's, 0x43c4b4 and 0x43c4e4).
#include "game/net_client.h"

#ifndef PUX_SUBST
namespace pux::pue1::game {
namespace {
// 0x401030 as NetClient's slot 2 (nothing), thiscall for the table.
void PUX_THISCALL netclient_flush_0x401030(void* c) { net_msg_dtor_0x401030(c); }
}  // namespace

namespace vt {
#define PUX_NET(f) ::pux::pue1::game::slot(&f)
// NetClient 0x43c4b4: slots 0, 1, 4, 5 pure.
void* const kNetClient[6] = {nullptr, nullptr, PUX_NET(netclient_flush_0x401030), PUX_NET(netclient_delete_0x401d70),
                             nullptr, nullptr};
// UdpClient 0x43c4e4.
void* const kUdpClient[7] = {PUX_NET(udpclient_receive_0x404ba0),    PUX_NET(udpclient_send_0x404de0),
                             PUX_NET(udpclient_flush_0x4052b0),      PUX_NET(udpclient_delete_0x404200),
                             PUX_NET(udpclient_disconnect_0x4043d0), PUX_NET(udpclient_close_0x404680),
                             PUX_NET(udpclient_query_0x404240)};
#undef PUX_NET
}  // namespace vt
}  // namespace pux::pue1::game
#endif
