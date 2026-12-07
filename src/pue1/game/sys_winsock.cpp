// Our exe's socket functions (PUX_STANDALONE): Winsock 1.1, imported by name
// (src/pickup/win32.h; pxrec hooks them there), through the relay client
// (sys_relay.cpp, milestone 7.8) when PUX_RELAY is set. Without it they are
// the plain Winsock calls they were in 7.4. A relayed socket's receive waits
// in select of 1 s so its keepalive goes out (the thread is killed anywhere
// by TerminateThread, as the original's).
#include "game/sys.h"

#ifdef PUX_STANDALONE

#include "game/crt.h"

namespace pux::pue1::game::sys {

namespace {
struct FdSet {  // Winsock's fd_set
    u32 count;
    u32 fds[64];
};
struct TimeVal {
    long sec, usec;
};
}  // namespace

int32_t net_bind(u32 s, const void* addr, int32_t len) {
    const int32_t r = bind(s, addr, len);
    if (r == 0) relay::bound(s, addr, len);
    return r;
}

int32_t net_sendto(u32 s, const void* buf, int32_t len, int32_t flags, const void* to, int32_t tolen) {
    u8 frame[relay::kFrameMax];
    int32_t flen = 0;
    u8 server[16];
    if (buf && relay::wrap(s, buf, len, to, frame, &flen, server)) {
        const int32_t r = sendto(s, frame, flen, flags, server, 16);
        return r == flen ? len : r;
    }
    return sendto(s, buf, len, flags, to, tolen);
}

int32_t net_recvfrom(u32 s, void* buf, int32_t len, int32_t flags, void* from, int32_t* fromlen) {
    if (!relay::relayed(s)) return recvfrom(s, buf, len, flags, from, reinterpret_cast<int*>(fromlen));
    u8 frame[relay::kFrameMax];
    for (;;) {
        for (;;) {
            relay::tick(s);
            FdSet set = {1, {s}};
            TimeVal t = {1, 0};
            if (select(0, &set, nullptr, nullptr, &t) != 0) break;  // readable, or an error recvfrom reports
        }
        u8 wa[16];
        int wl = 16;
        const int32_t n = recvfrom(s, frame, relay::kFrameMax, 0, wa, &wl);
        if (n < 0) return n;
        u8 v[16];
        const int32_t r = relay::unwrap(s, frame, n, wa, buf, len, v);
        if (r == relay::kConsumed) continue;
        if (from && fromlen && *fromlen >= 16) crt::memcpy(from, v, 16), *fromlen = 16;
        return r < 0 ? -1 : r;  // larger than the game's buffer: an error, as WSAEMSGSIZE
    }
}

int32_t net_closesocket(u32 s) {
    relay::closed(s);
    return closesocket(s);
}

int32_t net_raw_sendto(u32 s, const void* buf, int32_t len, const u8* to) { return sendto(s, buf, len, 0, to, 16); }

void net_note(const char*) {}  // the relay client's notes go to OutputDebugString already

u32 net_clock_ms() {
    u32 ft[2];  // FILETIME: 100 ns since 1601
    GetSystemTimeAsFileTime(ft);
    return u32(((u64(ft[1]) << 32) | ft[0]) / 10000);
}

}  // namespace pux::pue1::game::sys

#endif
