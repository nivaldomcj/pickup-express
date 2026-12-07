// pux-relay (milestone 7.8): the meeting point for games behind NAT. A host
// game registers and gets a code; client games send to the relay under that
// code; the relay passes each side's datagrams to the other. Every flow is
// opened from the game's side, so nothing has to be forwarded to the games:
// only the relay's port has to be reachable.
//
//   pux-relay [port]     (default 19950; UDP)
//
// The frames are the relay client's (src/game/sys_relay.cpp, which has the
// table): "PXR1" and a type letter. A host (R, re-sent every 5 s) gets C and
// its code: the one it asked for if free, else six letters and digits. A
// client's J (code, payload) goes to that host as D (client, payload), where
// the client is the relay's number for that client flow (address and port),
// so the host keeps a client's sockets apart. The host's D (client, payload)
// goes back to that flow as D (payload). A flow not heard from for 60 s is
// forgotten, a host with its clients.
//
// The rules live in Relay::frame, apart from the UDP loop in main, so another
// front (a WebSocket one for the web build, 10.7) can feed the same rules.
#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#define poll WSAPoll
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <chrono>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <random>
#include <string>
#include <vector>

#include "version/version.h"

namespace {

using Clock = std::chrono::steady_clock;
using Bytes = std::vector<uint8_t>;

constexpr uint16_t kDefaultPort = 19950;
constexpr auto kForget = std::chrono::seconds(60);
constexpr size_t kHead = 5;
constexpr size_t kCodeMax = 12;

// A flow: the address and port a game's socket sends from, as the relay sees it.
struct Flow {
    uint32_t addr;  // network order
    uint16_t port;  // host order
    bool operator<(const Flow& o) const { return addr != o.addr ? addr < o.addr : port < o.port; }
    bool operator==(const Flow& o) const { return addr == o.addr && port == o.port; }
};
std::string text(const Flow& f) {
    const auto* b = reinterpret_cast<const uint8_t*>(&f.addr);
    char t[32];
    std::snprintf(t, sizeof t, "%u.%u.%u.%u:%u", b[0], b[1], b[2], b[3], f.port);
    return t;
}

void log(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void log(const char* fmt, ...) {
    const std::time_t now = std::time(nullptr);
    char stamp[32];
    std::strftime(stamp, sizeof stamp, "%H:%M:%S", std::localtime(&now));
    std::printf("%s ", stamp);
    va_list ap;
    va_start(ap, fmt);
    std::vprintf(fmt, ap);
    va_end(ap);
    std::printf("\n");
    std::fflush(stdout);
}

Bytes head(char type) { return Bytes{'P', 'X', 'R', '1', uint8_t(type)}; }
void put32(Bytes& b, uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(uint8_t(v >> (8 * i)));
}
uint32_t get32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }

class Relay {
public:
    using Send = void (*)(const Flow& to, const Bytes& frame, void* ctx);
    Relay(Send send, void* ctx) : send_(send), ctx_(ctx), rng_(std::random_device{}()) {}

    // One frame from a flow.
    void frame(const Flow& from, const uint8_t* p, size_t n) {
        if (n < kHead || std::memcmp(p, "PXR1", 4) != 0) return;
        const char type = char(p[4]);
        p += kHead, n -= kHead;
        const auto now = Clock::now();
        if (type == 'R') {
            std::string want;
            if (n >= 1 && n >= 1u + p[0] && p[0] <= kCodeMax) want.assign(reinterpret_cast<const char*>(p + 1), p[0]);
            reg(from, want, now);
        } else if (type == 'J') {
            if (n < 1 || n < 1u + p[0] || p[0] > kCodeMax) return;
            const std::string code(reinterpret_cast<const char*>(p + 1), p[0]);
            join(from, code, p + 1 + p[0], n - 1 - p[0], now);
        } else if (type == 'K') {
            if (auto c = clients_.find(from); c != clients_.end()) c->second.last = now;
        } else if (type == 'D') {
            if (n < 4) return;
            to_client(from, get32(p), p + 4, n - 4, now);
        }
    }

    // Flows not heard from for a while: forgotten, a host with its clients.
    void sweep() {
        const auto now = Clock::now();
        for (auto h = hosts_.begin(); h != hosts_.end();) {
            if (now - h->second.last > kForget) {
                log("host %s (%s) gone quiet: forgotten, with %zu clients", h->first.c_str(), text(h->second.flow).c_str(),
                    h->second.clients.size());
                for (auto& [id, f] : h->second.clients) clients_.erase(f);
                by_flow_.erase(h->second.flow);
                h = hosts_.erase(h);
            } else {
                ++h;
            }
        }
        for (auto c = clients_.begin(); c != clients_.end();) {
            if (now - c->second.last > kForget) {
                log("client %u of %s (%s) gone quiet: forgotten", c->second.id, c->second.code.c_str(), text(c->first).c_str());
                if (auto h = hosts_.find(c->second.code); h != hosts_.end()) h->second.clients.erase(c->second.id);
                c = clients_.erase(c);
            } else {
                ++c;
            }
        }
    }

private:
    struct Host {
        Flow flow;
        Clock::time_point last;
        uint32_t next = 1;
        std::map<uint32_t, Flow> clients;
    };
    struct Client {
        std::string code;
        uint32_t id;
        Clock::time_point last;
    };

    void error(const Flow& to, const std::string& what) {
        Bytes f = head('E');
        f.insert(f.end(), what.begin(), what.end());
        send_(to, f, ctx_);
    }

    std::string fresh_code() {
        static const char kChars[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
        for (;;) {
            std::string c;
            for (int i = 0; i < 6; ++i) c += kChars[rng_() % (sizeof kChars - 1)];
            if (!hosts_.count(c)) return c;
        }
    }

    void reg(const Flow& from, const std::string& want, Clock::time_point now) {
        std::string code;
        if (auto b = by_flow_.find(from); b != by_flow_.end()) {
            code = b->second;  // registered already: the same code
        } else {
            if (!want.empty()) {
                if (hosts_.count(want)) {
                    error(from, "code " + want + " is taken");
                    return;
                }
                code = want;
            } else {
                code = fresh_code();
            }
            hosts_[code] = Host{from, now, 1, {}};
            by_flow_[from] = code;
            log("host %s registered from %s", code.c_str(), text(from).c_str());
        }
        hosts_[code].last = now;
        Bytes f = head('C');
        f.push_back(uint8_t(code.size()));
        f.insert(f.end(), code.begin(), code.end());
        send_(from, f, ctx_);
    }

    void join(const Flow& from, const std::string& code, const uint8_t* p, size_t n, Clock::time_point now) {
        auto h = hosts_.find(code);
        if (h == hosts_.end()) {
            error(from, "no game with code " + code);
            return;
        }
        auto c = clients_.find(from);
        if (c == clients_.end() || c->second.code != code) {
            if (c != clients_.end()) {  // it moved to another game
                if (auto o = hosts_.find(c->second.code); o != hosts_.end()) o->second.clients.erase(c->second.id);
                clients_.erase(c);
            }
            const uint32_t id = h->second.next++;
            h->second.clients[id] = from;
            c = clients_.emplace(from, Client{code, id, now}).first;
            log("client %u of %s from %s", id, code.c_str(), text(from).c_str());
        }
        c->second.last = now;
        Bytes f = head('D');
        put32(f, c->second.id);
        f.insert(f.end(), p, p + n);
        send_(h->second.flow, f, ctx_);
    }

    void to_client(const Flow& from, uint32_t id, const uint8_t* p, size_t n, Clock::time_point now) {
        auto b = by_flow_.find(from);
        if (b == by_flow_.end()) return;  // not a host (or forgotten: it registers again within 5 s)
        Host& h = hosts_[b->second];
        h.last = now;
        auto c = h.clients.find(id);
        if (c == h.clients.end()) return;
        Bytes f = head('D');
        f.insert(f.end(), p, p + n);
        send_(c->second, f, ctx_);
    }

    Send send_;
    void* ctx_;
    std::mt19937 rng_;
    std::map<std::string, Host> hosts_;
    std::map<Flow, std::string> by_flow_;
    std::map<Flow, Client> clients_;
};

void udp_send(const Flow& to, const Bytes& frame, void* ctx) {
    sockaddr_in sa = {};
#if defined(__APPLE__)
    sa.sin_len = sizeof sa;
#endif
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = to.addr;
    sa.sin_port = htons(to.port);
    ::sendto(*static_cast<int*>(ctx), reinterpret_cast<const char*>(frame.data()), int(frame.size()), 0, reinterpret_cast<sockaddr*>(&sa),
             sizeof sa);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::strcmp(argv[1], "--version") == 0) {
        std::printf("pux-relay %s\n", pux::version());
        return 0;
    }
    unsigned long port = kDefaultPort;
    if (argc > 2 || (argc == 2 && (port = std::strtoul(argv[1], nullptr, 10), port == 0 || port > 0xffff))) {
        std::fprintf(stderr, "usage: pux-relay [port]   (UDP, default %u)\n       pux-relay --version\n", kDefaultPort);
        return 2;
    }
#if defined(_WIN32)
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
    int s = int(::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP));
    sockaddr_in sa = {};
#if defined(__APPLE__)
    sa.sin_len = sizeof sa;
#endif
    sa.sin_family = AF_INET;
    sa.sin_port = htons(uint16_t(port));
    if (s < 0 || ::bind(s, reinterpret_cast<sockaddr*>(&sa), sizeof sa) != 0) {
        std::perror("pux-relay: bind");
        return 1;
    }
    log("pux-relay %s on UDP port %lu", pux::version(), port);
    Relay relay(&udp_send, &s);
    auto swept = Clock::now();
    std::vector<uint8_t> buf(0x10000);
    for (;;) {
        pollfd p = {};
        p.fd = decltype(p.fd)(s);
        p.events = POLLIN;
        if (::poll(&p, 1, 1000) > 0) {
            sockaddr_in from = {};
            socklen_t fl = sizeof from;
            const auto n = ::recvfrom(s, reinterpret_cast<char*>(buf.data()), int(buf.size()), 0, reinterpret_cast<sockaddr*>(&from), &fl);
            if (n > 0) relay.frame(Flow{from.sin_addr.s_addr, ntohs(from.sin_port)}, buf.data(), size_t(n));
        }
        if (Clock::now() - swept > std::chrono::seconds(1)) {
            relay.sweep();
            swept = Clock::now();
        }
    }
}
