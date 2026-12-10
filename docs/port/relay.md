# The relay: network play over the Internet (milestone 7.8)

The original finds servers by broadcast on its own LAN and joins them by address
([network-protocol.md](../game/network-protocol.md)). Over the Internet both players are usually behind NAT,
and neither can reach the other's port 19900 without a port forward. `pux-relay` is a small UDP
program on a machine both can reach. Each game opens its flow to the relay itself, and the
relay passes the datagrams between them. Nothing is forwarded to the games: only the relay's
port must be reachable. The game protocol inside is the original's, unchanged.

This is for the port: `pux-game` natively and our exe on Windows. The original stays on the
LAN, where it plays against the port (the plan, [re-feasibility.md](../project/re-feasibility.md)).
Public hosting of a relay belongs to milestone 8; in 7.8 it runs on the Mac.

## Use

```
pux-relay [port]                      the relay (UDP, default 19950), on a reachable machine
pux-relay --version                   the build's name (docs/project/versioning.md)
PUX_RELAY=<relay>[:port]              a host: Multiplayer -> Iniciar servidor, as on a LAN
  PUX_RELAY_CODE=<code>               (optional) the code it asks for; else the relay picks six characters
PUX_RELAY=<relay>[:port]              a client: Multiplayer -> Conectar servidor, as on a LAN;
  PUX_RELAY_CODE=<code>               the host's game is listed as "Host: 10.89.0.1"
```

A code is letters and digits, at most 12, case-insensitive. The host's code is written to the
network log (`pux-net.log` natively, with `PUX_NETLOG=1`; stderr with `PUX_LOG=1`; DebugView
in our exe): `relay: code ROOM1`. The menus are the original's (the 7.x rule: options, not new
screens).

## How it works

The relay client lives in the port's socket layer (`src/game/sys_relay.cpp`), under the links,
which stay as ported. It is called from the native socket functions (`src/game/sys_net.cpp`)
and from our exe's (`src/game/sys_winsock.cpp`).

- **A host:** the socket the host link binds to 19900 sends `R` (register, with the code it
  asks for) to the relay, and does so again every 5 s. That keeps its NAT mapping open, and
  the relay answers `C` with the code each time. The relay gives each client flow (address
  and port) a number. The host sees client *n* at `10.88.x.y:19901` (*n* = x × 256 + y), so it
  tells a client's sockets apart as on a LAN (the server list's socket and the join's are two
  peers there too: the 7.2 note that a relay must not merge them). What it sends to such an
  address goes to the relay for that client.
- **A client:** every other socket the game binds sends what it sends to port 19900 (the
  server list's broadcast, the join, the session) to the relay under the code (`J`). What
  comes back carries the host's datagram, and the game sees it from `10.89.0.1:19900`. The
  server list shows that address, and joining it reaches the host through the relay.
  `net_connect` gives that text to the server info (no reverse lookup, as for `PUX_CONNECT`).
  A socket that has sent something sends `K` after 5 s of silence, so its flow stays open.
- **Anything else** arriving on a relayed socket is dropped. Without `PUX_RELAY`, nothing in
  the relay client runs.
- **The relay client's clock** is not the game's. Its keepalive times come from `steady_clock`
  natively and `GetSystemTimeAsFileTime` in our exe. pxrec records the game's clock
  (`QueryPerformanceCounter`, `GetTickCount`, `timeGetTime`) call by call, and a recording made
  through the relay is replayed without it. The first build used the game's clock, and its
  recording replayed wrong from the first step (net16, below).

### The frames

Every frame starts with `PXR1` and a type letter. The `1` is the relay protocol's version
([versioning.md](../project/versioning.md)): a new frame layout gets a new number, and the "update
your game" check for a mismatch comes with the relay's public rooms (11.16).

| Type | Direction | After the type |
|---|---|---|
| `R` | host → relay | code length (u8), code (may be empty) |
| `C` | relay → host | code length (u8), code |
| `J` | client → relay | code length (u8), code, the game's datagram |
| `D` | relay → host | client number (u32, little-endian), the game's datagram |
| `D` | host → relay | client number (u32), the game's datagram |
| `D` | relay → client | the game's datagram |
| `K` | client → relay | nothing (keepalive) |
| `E` | relay → anyone | a text: `no game with code X`, `code X is taken` |

### The relay

`src/relay/main.cpp`, one UDP socket and one thread (since 10.7, also a TCP listener on the
same port number for WebSocket clients, below). Hosts are kept by code and client flows
by address and port. A client flow that joins another code leaves its old game. A flow not
heard from for 60 s is forgotten, and a host with all its clients. The relay logs
registrations, new clients and what it forgets. Its rules (`Relay::frame`) are apart from the
UDP loop, so a WebSocket front for the web build (10.7) can feed them too.

### WebSocket clients (10.7.6, 2026-12-10)

A browser has no UDP, so the relay also accepts WebSocket connections (RFC 6455) on TCP, on
the same port number as its UDP socket: `ws://<relay>:19950/`. Each binary message is one
datagram, the same frames as over UDP; the relay answers pings, closes on a close frame,
and refuses a message over 64 KB or more than 1 MB queued for a slow peer. A WebSocket
peer is a flow like a UDP one (`ws#1` in the log; a 240.0.0.0/4 address inside the relay),
so a web game hosts native clients and joins native hosts. The web build's sockets are
these connections ([web.md](web.md#network-games)); its page takes `?relay=<relay>:<port>`
and `&code=<code>`, or `?relay=wss://...` for a relay behind a TLS proxy (a page served
over HTTPS may open only `wss://`). Checked: a native and a web game through a local
relay, each as host and as client, a race to its end
([10.7-web.md](../project/roadmap/10.7-web.md#1076-the-network-through-the-relay)).

## Checked (net16, 2026-12-04)

Captures in `captures/net16/` (git-ignored).

| Run | What | Result |
|---|---|---|
| `local` | two hidden `pux-game` on the Mac through the relay (`net-session.sh`, code `TEST1`) | the whole session: join, chat, Pronto, a 1:30 race, results, the client leaving; every datagram both ways (7,258 and 7,256 with the server list's answers); the same bonus pixel for pixel |
| `local-sim` | the same through a second relay, the client with 100 ms each way and 5% loss | the race whole and the same bonus; after it, a pong and the next ping lost in a row in the lobby, and the host timed the client out (the faithful lobby timing, [network-protocol.md](../game/network-protocol.md#what-it-found)) |
| `vm` host | our exe hosting on **VM2** (no port forwarded to it) with code `ROOM2`, `pux-game` on the Mac joining by the code | the relay saw VM2's port 19900 as `<laptop-ip>:49665`, VMware NAT's outbound mapping; a race, the same results on both screens, the client leaving; every datagram both ways (7,019 to VM2, 3,059 from it, 17 registrations each answered); the recording's replay exact: 36,604 steps, 468,425 forces, 10,774 `rand` values, 73,528 link reads; 218 of 110,954 sends differ in leftover bytes |
| `vm` client | `pux-game` hosting on the Mac with code `ROOM1`, our exe on VM2 joining | the server list showed "Player's Game, Host: 10.89.0.1"; a race with chat and a horn, the same results; every datagram both ways (6,995 to VM2, 1,635 from it); the replay exact: 36,608 steps, 474,397 forces, 80,074 link reads; 4 of 3,034 sends differ |

The first two VM runs (`vm-first`) played the same way, but their recordings did not replay:
the relay client's keepalive clock then read the game's clock (above). In the first client
run, 9 unreliable car-state batches from the Mac never reached VM2. They were lost in one
110 ms burst at the race's start, and every reliable message arrived. Where they were lost is
not known: the relay logs no single datagrams. The repeat lost none.

Also found: the host process's other socket, bound to port 0, counted as a relay client
because the host had `PUX_RELAY_CODE` set to ask for its code. It sent keepalives for a flow
that never existed. A client socket now keeps its flow open only once it has sent something.
The server list's socket that the join leaves behind ([network-protocol.md](../game/network-protocol.md#quirks))
keeps its flow open for the whole session; the relay forgets it 60 s after the game quits.
