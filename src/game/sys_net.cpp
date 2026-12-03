// The network section of the platform layer (src/game/sys.h) for our
// standalone exe and the native game: for now a machine without TCP/IP, the
// original's behaviour there. WSAStartup fails (WSASYSNOTREADY), so no link
// ever opens a socket or starts a thread, and the critical sections the links'
// constructors make guard nothing. Milestone 7.4 gives our exe the real
// Winsock and 7.5 the native game BSD sockets and threads.
#include "game/sys.h"

#ifndef PUX_SUBST
namespace pux::game::sys {

int32_t wsa_startup(u32, void*) { return 10091; }  // WSASYSNOTREADY
u32 net_socket(int32_t, int32_t, int32_t) { return kInvalidSocket; }
int32_t net_bind(u32, const void*, int32_t) { return kSocketError; }
int32_t net_setsockopt(u32, int32_t, int32_t, const void*, int32_t) { return kSocketError; }
int32_t net_sendto(u32, const void*, int32_t, int32_t, const void*, int32_t) { return kSocketError; }
int32_t net_recvfrom(u32, void*, int32_t, int32_t, void*, int32_t*) { return kSocketError; }
int32_t net_closesocket(u32) { return kSocketError; }
u8* net_gethostbyname(const char*) { return nullptr; }
u8* net_gethostbyaddr(const void*, int32_t, int32_t) { return nullptr; }
u32 net_inet_addr(const char*) { return 0xffffffffu; }  // INADDR_NONE
char* net_inet_ntoa(u32) { return nullptr; }
u32 create_thread(ThreadProc, void*, u32*) { return 0; }
int32_t terminate_thread(u32, u32) { return 0; }
int32_t close_handle(u32) { return 0; }
void cs_init(void*) {}
void cs_delete(void*) {}
void cs_enter(void*) {}
void cs_leave(void*) {}

}  // namespace pux::game::sys
#endif
