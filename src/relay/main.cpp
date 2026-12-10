// pux-relay (milestone 7.8): the meeting point for games behind NAT. A host
// game registers and gets a code; client games send to the relay under that
// code; the relay passes each side's datagrams to the other. Every flow is
// opened from the game's side, so nothing has to be forwarded to the games:
// only the relay's port has to be reachable.
//
//   pux-relay [port]     (default 19950; UDP, and TCP for WebSocket clients)
//
// The web build's games (10.7.6) cannot send UDP: they come over WebSocket, to
// the same port number on TCP (ws://relay:port/; wss:// through a TLS proxy in
// front). Each connection is one flow, each binary message one datagram of the
// same frames; a connection's flow is written ws#n.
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
#include <fcntl.h>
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
#include <cctype>
#include <map>
#include <memory>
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
// A WebSocket connection's flow: an address in 240.0.0.0/4 (reserved, never a UDP
// sender) and the connection's number.
Flow ws_flow(uint32_t id) { return Flow{htonl(0xf0000000u | (id >> 16 & 0x0fffffffu)), uint16_t(id)}; }
bool is_ws(const Flow& f) { return (ntohl(f.addr) >> 28) == 0xf; }
uint32_t ws_id(const Flow& f) { return (ntohl(f.addr) & 0x0fffffffu) << 16 | f.port; }
std::string text(const Flow& f) {
    char t[32];
    if (is_ws(f)) {
        std::snprintf(t, sizeof t, "ws#%u", ws_id(f));
        return t;
    }
    const auto* b = reinterpret_cast<const uint8_t*>(&f.addr);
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

// ---- the WebSocket front (RFC 6455), for the web build ----

// SHA-1 (FIPS 180-4), for the handshake's Sec-WebSocket-Accept only.
std::string sha1(const std::string& in) {
    uint32_t h[5] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0};
    std::string m = in;
    const uint64_t bits = uint64_t(in.size()) * 8;
    m += char(0x80);
    while (m.size() % 64 != 56) m += char(0);
    for (int i = 7; i >= 0; --i) m += char(bits >> (8 * i));
    auto rol = [](uint32_t v, int n) { return v << n | v >> (32 - n); };
    for (size_t at = 0; at < m.size(); at += 64) {
        uint32_t w[80];
        for (int i = 0; i < 16; ++i)
            w[i] = uint32_t(uint8_t(m[at + 4 * i])) << 24 | uint32_t(uint8_t(m[at + 4 * i + 1])) << 16 |
                   uint32_t(uint8_t(m[at + 4 * i + 2])) << 8 | uint8_t(m[at + 4 * i + 3]);
        for (int i = 16; i < 80; ++i) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; ++i) {
            const uint32_t f = i < 20 ? (b & c) | (~b & d) : i < 40 ? b ^ c ^ d : i < 60 ? (b & c) | (b & d) | (c & d) : b ^ c ^ d;
            const uint32_t k = i < 20 ? 0x5a827999 : i < 40 ? 0x6ed9eba1 : i < 60 ? 0x8f1bbcdc : 0xca62c1d6;
            const uint32_t t = rol(a, 5) + f + e + k + w[i];
            e = d, d = c, c = rol(b, 30), b = a, a = t;
        }
        h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e;
    }
    std::string out;
    for (uint32_t v : h)
        for (int i = 3; i >= 0; --i) out += char(v >> (8 * i));
    return out;
}
std::string base64(const std::string& in) {
    static const char k[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (size_t i = 0; i < in.size(); i += 3) {
        const uint32_t v = uint32_t(uint8_t(in[i])) << 16 | (i + 1 < in.size() ? uint32_t(uint8_t(in[i + 1])) << 8 : 0) |
                           (i + 2 < in.size() ? uint8_t(in[i + 2]) : 0);
        out += k[v >> 18 & 63];
        out += k[v >> 12 & 63];
        out += i + 1 < in.size() ? k[v >> 6 & 63] : '=';
        out += i + 2 < in.size() ? k[v & 63] : '=';
    }
    return out;
}

#if defined(_WIN32)
using PollCount = ULONG;
using Sock = SOCKET;
void close_sock(Sock s) { ::closesocket(s); }
void non_blocking(Sock s) {
    u_long on = 1;
    ::ioctlsocket(s, FIONBIO, &on);
}
#else
using PollCount = nfds_t;
using Sock = int;
void close_sock(Sock s) { ::close(s); }
void non_blocking(Sock s) { ::fcntl(s, F_SETFL, ::fcntl(s, F_GETFL) | O_NONBLOCK); }
#endif

constexpr size_t kHeaderMax = 8192;     // the HTTP request
constexpr size_t kMessageMax = 0x10000;  // a frame's payload: a datagram
constexpr size_t kOutMax = 1 << 20;      // queued for a slow client: past it, frames are dropped (as UDP would)

struct Conn {
    Sock s;
    uint32_t id;
    std::string peer;
    Bytes in, out;
    bool open = false;   // the handshake done
    bool closing = false;  // to close once out is sent
};

struct Front {
    Sock udp;
    std::map<uint32_t, std::unique_ptr<Conn>> conns;
    uint32_t next = 1;
};

void ws_put(Conn& c, uint8_t opcode, const uint8_t* p, size_t n) {
    if (c.out.size() + n + 10 > kOutMax) return;
    c.out.push_back(uint8_t(0x80 | opcode));
    if (n < 126) {
        c.out.push_back(uint8_t(n));
    } else if (n < 0x10000) {
        c.out.push_back(126);
        c.out.push_back(uint8_t(n >> 8));
        c.out.push_back(uint8_t(n));
    } else {
        c.out.push_back(127);
        for (int i = 7; i >= 0; --i) c.out.push_back(uint8_t(uint64_t(n) >> (8 * i)));
    }
    c.out.insert(c.out.end(), p, p + n);
}

void send_to(const Flow& to, const Bytes& frame, void* ctx) {
    Front& f = *static_cast<Front*>(ctx);
    if (is_ws(to)) {
        auto c = f.conns.find(ws_id(to));
        if (c != f.conns.end() && c->second->open && !c->second->closing) ws_put(*c->second, 2, frame.data(), frame.size());
        return;
    }
    sockaddr_in sa = {};
#if defined(__APPLE__)
    sa.sin_len = sizeof sa;
#endif
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = to.addr;
    sa.sin_port = htons(to.port);
    ::sendto(f.udp, reinterpret_cast<const char*>(frame.data()), int(frame.size()), 0, reinterpret_cast<sockaddr*>(&sa), sizeof sa);
}

// The HTTP upgrade: the response, or false for a request that is not one.
bool handshake(Conn& c) {
    const std::string req(c.in.begin(), c.in.end());
    const size_t end = req.find("\r\n\r\n");
    if (end == std::string::npos) return req.size() <= kHeaderMax;  // more to come
    std::string key;
    for (size_t at = req.find("\r\n"); at != std::string::npos && at < end;) {
        const size_t eol = req.find("\r\n", at + 2);
        const std::string line = req.substr(at + 2, eol - at - 2);
        const size_t colon = line.find(':');
        if (colon != std::string::npos) {
            std::string name = line.substr(0, colon);
            for (char& ch : name) ch = char(std::tolower(uint8_t(ch)));
            size_t v = colon + 1;
            while (v < line.size() && line[v] == ' ') ++v;
            if (name == "sec-websocket-key") key = line.substr(v);
        }
        at = eol;
    }
    if (req.compare(0, 4, "GET ") != 0 || key.empty()) {
        const char bad[] = "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
        c.out.assign(bad, bad + sizeof bad - 1);
        c.closing = true;
        return true;
    }
    const std::string resp = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " +
                             base64(sha1(key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11")) + "\r\n\r\n";
    c.out.assign(resp.begin(), resp.end());
    c.in.erase(c.in.begin(), c.in.begin() + long(end + 4));
    c.open = true;
    log("websocket %s from %s", text(ws_flow(c.id)).c_str(), c.peer.c_str());
    return true;
}

// The client's frames in c.in: binary messages to the relay's rules; false: close.
bool ws_frames(Conn& c, Relay& relay) {
    for (;;) {
        if (c.in.size() < 2) return true;
        const uint8_t b0 = c.in[0], b1 = c.in[1];
        size_t at = 2;
        uint64_t n = b1 & 0x7f;
        if (n == 126) {
            if (c.in.size() < 4) return true;
            n = uint64_t(c.in[2]) << 8 | c.in[3];
            at = 4;
        } else if (n == 127) {
            if (c.in.size() < 10) return true;
            n = 0;
            for (int i = 0; i < 8; ++i) n = n << 8 | c.in[2 + size_t(i)];
            at = 10;
        }
        if (!(b1 & 0x80) || n > kMessageMax) return false;  // a client's frames are masked; a datagram is small
        if (c.in.size() < at + 4 + n) return true;
        const uint8_t* mask = c.in.data() + at;
        uint8_t* p = c.in.data() + at + 4;
        for (size_t i = 0; i < n; ++i) p[i] ^= mask[i & 3];
        const uint8_t op = b0 & 0x0f;
        if (op == 2 && (b0 & 0x80)) {
            relay.frame(ws_flow(c.id), p, size_t(n));
        } else if (op == 8) {
            ws_put(c, 8, p, size_t(n < 2 ? n : 2));
            c.closing = true;
        } else if (op == 9) {
            ws_put(c, 10, p, size_t(n));
        }  // text, pong, fragments: not the relay's, ignored
        c.in.erase(c.in.begin(), c.in.begin() + long(at + 4 + n));
        if (c.closing) return true;
    }
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::strcmp(argv[1], "--version") == 0) {
        std::printf("pux-relay %s\n", pux::version());
        return 0;
    }
    unsigned long port = kDefaultPort;
    if (argc > 2 || (argc == 2 && (port = std::strtoul(argv[1], nullptr, 10), port == 0 || port > 0xffff))) {
        std::fprintf(stderr, "usage: pux-relay [port]   (UDP, and TCP for WebSocket clients; default %u)\n       pux-relay --version\n",
                     kDefaultPort);
        return 2;
    }
#if defined(_WIN32)
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
    Front front;
    front.udp = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    const Sock listener = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in sa = {};
#if defined(__APPLE__)
    sa.sin_len = sizeof sa;
#endif
    sa.sin_family = AF_INET;
    sa.sin_port = htons(uint16_t(port));
    if (::bind(front.udp, reinterpret_cast<sockaddr*>(&sa), sizeof sa) != 0) {
        std::perror("pux-relay: bind (UDP)");
        return 1;
    }
    const int on = 1;
    ::setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&on), sizeof on);
    if (::bind(listener, reinterpret_cast<sockaddr*>(&sa), sizeof sa) != 0 || ::listen(listener, 64) != 0) {
        std::perror("pux-relay: bind (TCP)");
        return 1;
    }
    non_blocking(listener);
    log("pux-relay %s on UDP port %lu, WebSocket on TCP port %lu", pux::version(), port, port);
    Relay relay(&send_to, &front);
    auto swept = Clock::now();
    std::vector<uint8_t> buf(0x10000);
    std::vector<pollfd> fds;
    std::vector<uint32_t> ids;
    for (;;) {
        fds.clear();
        ids.clear();
        fds.push_back(pollfd{front.udp, POLLIN, 0});
        fds.push_back(pollfd{listener, POLLIN, 0});
        for (auto& [id, c] : front.conns) {
            fds.push_back(pollfd{c->s, short(POLLIN | (c->out.empty() ? 0 : POLLOUT)), 0});
            ids.push_back(id);
        }
        if (::poll(fds.data(), PollCount(fds.size()), 1000) > 0) {
            if (fds[0].revents & POLLIN) {
                sockaddr_in from = {};
                socklen_t fl = sizeof from;
                const auto n = ::recvfrom(front.udp, reinterpret_cast<char*>(buf.data()), int(buf.size()), 0,
                                          reinterpret_cast<sockaddr*>(&from), &fl);
                if (n > 0) relay.frame(Flow{from.sin_addr.s_addr, ntohs(from.sin_port)}, buf.data(), size_t(n));
            }
            if (fds[1].revents & POLLIN) {
                sockaddr_in from = {};
                socklen_t fl = sizeof from;
                const Sock s = ::accept(listener, reinterpret_cast<sockaddr*>(&from), &fl);
                if (s != Sock(-1)) {
                    non_blocking(s);
                    ::setsockopt(s, IPPROTO_TCP, 1 /* TCP_NODELAY */, reinterpret_cast<const char*>(&on), sizeof on);
                    auto c = std::make_unique<Conn>();
                    c->s = s;
                    c->id = front.next++;
                    const Flow f{from.sin_addr.s_addr, ntohs(from.sin_port)};
                    c->peer = text(f);
                    front.conns[c->id] = std::move(c);
                }
            }
            for (size_t i = 0; i < ids.size(); ++i) {
                auto it = front.conns.find(ids[i]);
                if (it == front.conns.end()) continue;
                Conn& c = *it->second;
                const short ev = fds[2 + i].revents;
                bool drop = (ev & (POLLERR | POLLNVAL)) != 0;
                if (!drop && (ev & (POLLIN | POLLHUP))) {
                    const auto n = ::recv(c.s, reinterpret_cast<char*>(buf.data()), int(buf.size()), 0);
                    if (n <= 0) {
                        drop = true;
                    } else {
                        c.in.insert(c.in.end(), buf.data(), buf.data() + n);
                        if (!c.open) drop = !handshake(c);
                        if (!drop && c.open && !c.closing) drop = !ws_frames(c, relay);  // (frames may follow the request at once)
                    }
                }
                if (!drop && !c.out.empty()) {
                    const auto n = ::send(c.s, reinterpret_cast<const char*>(c.out.data()), int(c.out.size()), 0);
                    if (n > 0) c.out.erase(c.out.begin(), c.out.begin() + n);
                }
                if (drop || (c.closing && c.out.empty())) {
                    if (c.open) log("websocket %s closed", text(ws_flow(c.id)).c_str());
                    close_sock(c.s);
                    front.conns.erase(it);
                }
            }
        }
        if (Clock::now() - swept > std::chrono::seconds(1)) {
            relay.sweep();
            swept = Clock::now();
        }
    }
}
