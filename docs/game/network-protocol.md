# Network protocol (LAN multiplayer, and the port over the Internet)

The original's network play, read from the code without running it (milestone 7.1,
2026-12-03). Code: `Pickup.exe` `0x401000`-`0x405280` (the four link classes), the network
input `0x41e030`, the server list `0x429750`, and the game messages `0x40f970`-`0x40fcc0`
(already ported: `src/game/messages.h`). The function table is in
[pickup-exe.md](pickup-exe.md#multiplayer--network).

The reading was then checked on the wire, step by step through milestone 7 (2026-12-03 to
2026-12-04): the captures below confirm it, and the corrections they made are marked where
they apply. Statements still marked *inferred* come from reading the code, not from a run.

| Step | What | Where |
|---|---|---|
| 7.1 | the protocol read from the code | the sections up to [Quirks](#quirks) |
| 7.2 | two to seven originals on the XP VMs, recorded by pxrec, every side replayed (net1-net7) | [First capture](#first-capture-discovery-and-a-join-that-fails-net1-2026-12-03) to [Six humans](#six-humans-a-seventh-and-packet-loss-net7-726-2026-12-03) |
| 7.3 | the links ported, substituted into the original against an unsubstituted one (net8, net9) | [The port against the original](#the-port-against-the-original-net8-net9-73-2026-12-03) |
| 7.4 | our exe on real Winsock against the original, both ways (net10, net11) | [Our exe against the original](#our-exe-against-the-original-net10-net11-74-2026-12-04) |
| 7.5 | the native game over BSD sockets, two on one Mac | [The native game](#the-native-game-75-2026-12-04) |
| 7.6 | `PUX_CONNECT`, the Mac and the VMs across NAT (net12, net13) | [Join by address](#join-by-address-76-2026-12-04) |
| 7.7 | a simulated Internet (net14, net15) | [The simulated Internet](#the-simulated-internet-77-2026-12-04) |
| 7.8 | `pux-relay`, the Mac and a VM with no port forward (net16) | [relay.md](../port/relay.md) |

On a LAN the port and the original play together, the port on any of its builds; over the
Internet the port plays through `pux-relay`, with the original's protocol inside.

Decompiles: `analysis/pickup-exe/network/` (git-ignored). They were made by
`tools/re/ghidra/DecompileVtables.java`, seeded with the six vtables and the four thread entry
points, because 22 of these functions are reached only through a vtable or `CreateThread`.
`net.asm` holds the range's assembly, with the import slots named.

## Summary

- **UDP, port 19900** (`0x4dbc`) on the host. A client binds any free port. Both sides set
  `SO_BROADCAST`.
- **Discovery by broadcast:** in the server list, the client sends a 9-byte query (type `0x21`)
  to `255.255.255.255:19900` once a second. Every host answers the sender with its server
  info (`0x31`, 115 bytes). A server not heard from for 10 s leaves the list. **No
  address can be typed in**, so the original only finds servers on its own LAN segment. The
  port adds `PUX_CONNECT=host[:port]` ([Join by address](#join-by-address-76-2026-12-04)) and,
  over the Internet, `pux-relay` with a code ([relay.md](../port/relay.md)).
- **Star topology:** clients talk only to the host. The host relays one client's messages to the
  others (`0x40fa70` sends to every player but the sender).
- **One datagram = a 9-byte header + payload**, little-endian x86 structs. Unreliable messages are
  batched into one datagram per peer per frame. Reliable messages go out alone, carry a
  per-direction sequence number, are acknowledged at once, resent every second until
  acknowledged, and handed to the game in order.
- **Times:** resend after 1 s, drop a silent peer after 10 s, host pings every 5 s. Joining
  gives up after 5 s without an answer. Over the Internet (7.7) races hold up to 200 ms each
  way and 10% loss, but one lost ping in a lobby leaves 10.0 s of silence, at the timeout's
  edge ([The simulated Internet](#the-simulated-internet-77-2026-12-04)).
- **IPX** is in the code but unreachable in the PT-BR build (see [IPX](#ipx)).

## The link classes

The game holds four links: `+0x10b0` UdpHost, `+0x10b4` UdpClient, `+0x10b8` IpxHost,
`+0x10bc` IpxClient. All four are made at startup (`0x412490`; `src/game/startup.cpp`). Each frame
the game reads every link's messages (slot 0, through `0x41e030`; `src/game/frame.h`) and
flushes every link's batch (slot 2; `src/game/render.cpp`).

| Slot | NetHost (base `0x43d478`) | UdpHost `0x43d4ec` | IpxHost `0x43d4a0` | NetClient (base `0x43d4d4`) | UdpClient `0x43d504` | IpxClient `0x43d4b8` |
|---|---|---|---|---|---|---|
| 0 receive one message | pure | `0x403970` | `0x401500` | pure | `0x404b00` | `0x402720` |
| 1 send one message | pure | `0x403a70` | `0x401600` | pure | `0x404d40` | `0x4028c0` |
| 2 flush the batch | `0x401030` (nothing) | `0x403ee0` | `0x401a90` | `0x401030` | `0x405200` | `0x402d10` |
| 3 delete | `0x4010d0` | `0x402f00` | `0x4012d0` | `0x401d80` | `0x404170` | `0x401d40` |
| 4 | pure | `0x401320` set the peer limit | `0x401320` | pure | `0x404340` disconnect (opens the socket first if needed) | `0x401f50` |
| 5 close | pure | `0x403160` | `0x401330` | pure | `0x4045f0` | `0x402220` |
| 6 | - | - | - | - | `0x4041b0` query servers (port) | `0x401da0` |

The game also calls three of them directly: `0x402f50` (UdpHost: open on a port), `0x404400`
(UdpClient: connect to an address and port) and `0x401f80` (IpxClient: connect to an IPX
address).

### Message handed between the game and a link (0x14 bytes)

`+0x0` type, `+0x4` payload size, `+0x8` payload pointer, `+0xc` (byte) reliable, `+0xd` (unaligned
word) peer id. Cleared by `0x401000`; `0x401010` also frees the payload. The peer id is the
host's peer record address; a client always gets 0.

### Queued packet (0x38 bytes, `0x4010f0` host / `0x402da0` client)

`+0x0` type, `+0x4` sequence or size, `+0x8` (byte) reliable, `+0xc` owning host link, `+0x10`
owning client link, `+0x14` next, `+0x18` previous, `+0x1c` peer id, `+0x20` (byte) on the
unacknowledged queue (else the incoming queue), `+0x24` payload, `+0x28` payload size, `+0x30`
(i64) time in ms. Freed by `0x4011c0`.

### UdpHost (0xfc bytes, `0x402e70`)

| Offset | Field |
|---|---|
| `+0x04` / `+0x08` | messages / bytes handed to the game |
| `+0x0c` / `+0x10` | datagrams / bytes sent |
| `+0x14`..`+0x86` | the server info (0x73 bytes, [below](#server-info-0x73-bytes)); set by `0x401060` |
| `+0x88` | peers connected |
| `+0x8c` | peer limit (0x100 at construction; slot 4 sets it) |
| `+0x90` | peers (list) |
| `+0x94` | incoming queue (for the game) |
| `+0x98` | unacknowledged reliable packets |
| `+0x9c`, `+0xa0` | receive thread (`0x403090` -> `0x403320`), ping thread (`0x4030b0`) |
| `+0xa4` | socket (-1 when closed) |
| `+0xa8` | buffer size, 0x400 |
| `+0xac`, `+0xb0` | receive buffer, send buffer |
| `+0xb4`, `+0xcc`, `+0xe4` | critical sections: peers, incoming queue, unacknowledged queue |

### Peer (0x30 bytes, made by the receive thread)

`+0x0` host link, `+0x4` next, `+0x8` previous, `+0xc` id (its own address), `+0x10` next sequence
to send, `+0x14` next sequence expected, `+0x18` IPv4 address (network order), `+0x1c` port (host
order), `+0x20` (i64) last heard, ms, `+0x28` batch length, `+0x2c` batch buffer (0x400).

### UdpClient (0x88 bytes, `0x4040e0`)

`+0x04`..`+0x10` counters as the host's, `+0x14` incoming queue, `+0x18` unacknowledged queue,
`+0x1c` (byte) set once a disconnect has been sent (cleared by close), `+0x1d` (byte) connected,
`+0x20` thread (`0x404320` -> `0x404700`), `+0x24` socket, `+0x28` batch length, `+0x2c` buffer size
0x400, `+0x30` / `+0x34` / `+0x38` receive, send and batch buffers, `+0x3c` next sequence to send,
`+0x40` next sequence expected, `+0x48` (i64) server last heard, ms, `+0x50` server address,
`+0x54` server port, `+0x58` / `+0x70` critical sections (incoming, unacknowledged).

## Datagram format

```
+0  u32  type
+4  u32  reliable: sequence number; unreliable: payload size (0 = the rest of the datagram)
+8  u8   reliable flag
+9  ...  payload
```

- A reliable message goes alone in its datagram; its payload is the rest of the datagram.
- Unreliable messages are batched one after another: the reader steps `9 + size` bytes and stops
  at the end, at a reliable header, or at a size of 0.
- Datagrams are at most 0x400 bytes (the buffers). A message needs `size + 9 <= 0x400`,
  otherwise slot 1 refuses it.
- Every integer is little-endian. The port must write these headers byte by byte (they are not
  aligned).

### Link types

| Type | Name (ours) | Sent by | Size | Handling |
|---|---|---|---:|---|
| `0x11` | disconnect | either side; also the host to every peer when it closes (`0x403160`), and the client when it closes (`0x4045f0`), disconnects (`0x404340`), connects elsewhere (`0x404400`) or times out | 9 | Host: the peer is removed, and the game gets event `0x16` "Shutdown". Client (from its server only): event `0x18` "Server shutdown.", a `0x11` back if it was connected, the unacknowledged queue dropped, disconnected |
| `0x12` | ack | the receiver of any reliable datagram, at once | 9 | Field 2 = the sequence. Every unacknowledged packet with that sequence is dropped (the host does not check which peer it was for, nor that the sender is a peer; the client takes acks from the server only; see [Quirks](#quirks)). Then the ack's sequence word in the receive buffer is zeroed, which ends that datagram's handling |
| `0x13` | ping | the host to each peer every 5 s (`0x4030b0`) | 9 | Answered with `0x14` to the sender, by both sides, whoever sent it |
| `0x14` | pong | the answer to `0x13` | 9 | Host: only refreshes the peer's last-heard time (any datagram from a peer does) |
| `0x21` | server query | the client's slot 6, broadcast to `255.255.255.255:19900` | 9 | Host: answers `0x31` to the sender, whatever its state |
| `0x22` | connect | the client (`0x404400`), reliable, sequence 0 | 9 | Host: a new peer if under the limit (`+0x88 < +0x8c`): sequences reset, event `0x15` with the client's dotted address as text, and `0x34` sent. Over the limit: `0x35`. From a known peer: ignored (it is still acknowledged) |
| `0x31` | server info | the host | 9 + 0x73 | Client: from any sender. `gethostbyaddr` on the sender's address; if it resolves, the host name replaces the address text in the info (payload `+0x13`). Then queued for the game |
| `0x34` | accepted | the host, reliable (the host's sequence 0) | 9 | Client (from anyone): event `0x17`, connected |
| `0x35` | refused (peer limit) | the host | 9 | Client: queued for the game as type `0x35`, which ignores it: the join runs out its 5 s and the client is back on the Multiplayer menu with no message (seen in net7) |
| `0x33` | "Server FULL" (game level) | the host's game, reliable, text "Server FULL" without its NUL | 9 + 11 | See [the game's events](#link-events-in-the-game-0x41e030) |
| `0x36` | game message | both games | 9 + message size | See [Game messages](#game-messages-over-the-link) |

Every other type from a known peer (host) or from the server (client) is queued for the game
unchanged.

### Events the links make for the game

Built by the links themselves and handed out through slot 0 like messages:

| Type | Made by | Payload |
|---|---|---|
| `0x15` | host: a peer connected | the peer's dotted IPv4 address (`inet_ntoa`), size without the NUL |
| `0x16` | host: a peer left (`0x11`) or timed out | "Shutdown" or "Timeout" |
| `0x17` | client: accepted (`0x34`) | none |
| `0x18` | client: the server left (`0x11`) or timed out | "Server shutdown." or "Timeout" |

## Discovery and joining

1. **Server list** (state 1, sub-state 2; `0x41adc0`, `src/game/states.h`): entering it opens
   the client socket (slot 4). Every second (100,000 game ticks of 10 µs) the game logs
   "Polling Servers" and calls slot 6 with port 19900: one `0x21` broadcast.
2. Each host answers `0x31`. The network input (`0x41e030`) takes it only in that sub-state and only
   with exactly 0x73 payload bytes. It finds the server entry by GUID, or makes a new one
   (`0x429750`), and copies the fields with the time heard. An entry not refreshed for 10 s
   (1,000,000 ticks) is deleted.
3. **Join** (menu action 20, Enter on a server, `src/game/menu.cpp`): `0x404400` with the entry's
   address text and port 19900. It sends `0x11` to the previous server if connected, then
   resolves the text with `gethostbyname`, falling back to `inet_addr`. It resets the
   sequences (send 1 after this message, expect 1), and sends `0x22` reliable with sequence 0.
   The game goes to state 2, sub-state 4 ("Connecting (%d)...") with a 5 s deadline
   (`+0x10f8` = now, given up at now + 500,000 ticks).
4. The host's thread makes the peer and answers `0x34`. The client's game gets `0x17`, which
   restarts the deadline. The host's game gets `0x15` and adds the player (next section).
5. The host's game sends message 1 ("joining", with the client's player id and the game mode).
   The client makes its local player and goes to the lobby.

### Server info (0x73 bytes)

Filled by the host's game (`0x420b50` when hosting, the lobby frame `src/game/states.cpp`), copied into
the links by `0x401060`, sent as the `0x31` payload:

| Offset | Size | Field | Server entry (`0x429750`, 0x48 bytes) |
|---|---:|---|---|
| `+0x00` | 16 | game GUID (`UuidCreate`, game `+0x1258`) | `+0x20`..`+0x2c`, the key |
| `+0x10` | 1 | 1 = race in progress (the lobby writes 0) | `+0x30` locked (the menu shows a lock and won't join) |
| `+0x11` | 1 | game mode (`+0x2a0`: 1 Delivery Express, 2 Formula Express, 3 Thunder Race; seen in net4-net6) | `+0x34` (signed) |
| `+0x12` | 1 | human players | `+0x44` (signed) |
| `+0x13` | 32 | address text: **not written by the host** (its stack bytes); the client puts the reverse-DNS name there | `+0x38` (strdup), what the join resolves |
| `+0x33` | 32 | "%s's Game" with the host's player name | `+0x3c` |
| `+0x53` | 32 | the town's name | `+0x40` |

Also stored: entry `+0x10` (i64) the game time last heard, and `+0x18` the link it came from (TCP/IP or IPX
in the menu).

## Reliability

- **Sending** (slot 1): a message to an unknown peer, or one bigger than the buffer, is refused.
  - **Unreliable:** appended to the peer's batch (client: its single batch). The batch is
    flushed first if the message would not fit, and once per frame by slot 2.
  - **Reliable:** sent at once, alone, with the next sequence for that peer, and a copy goes
    on the unacknowledged queue with the time.
- **Acknowledging:** the receive thread answers every datagram whose reliable flag is set with
  `0x12` and the same sequence, before anything else (even from unknown senders, and even for a
  `0x22` that it then ignores).
- **Resending** (`0x403cc0` host, `0x405040` client; called from slots 0 and 1): every unacknowledged
  packet older than 1,000 ms is sent again with its original sequence, and its time restarts.
  There is no retry limit; the peer's 10 s timeout ends it. Packets whose peer is gone are
  dropped.
- **In order** (slot 0): the game gets reliable messages per peer strictly by sequence. One that
  arrives early waits in the queue until the gap is filled. Unreliable messages are handed out
  as they come. The client also drops reliable duplicates (sequence below the expected one);
  the host does not (see [Quirks](#quirks)).
- **Times** are QPC × 1000 / frequency on the x87, truncated by `_ftol` to an i64 of ms
  (constants `1000.0` at `0x43d490` and `-1000.0` at `0x43d498`).

## Liveness

| What | Where | Value |
|---|---|---|
| Host pings every peer (`0x13`) | `0x4030b0` | every 5,000 ms (`Sleep(5000)`; 4,998-5,031 ms apart on XP, net7) |
| Host drops a silent peer, event `0x16` "Timeout" | `0x403f80` (slots 0 and 1) | more than 10,000 ms since any datagram from it |
| Client gives up on a silent server: event `0x18` "Timeout", `0x11` sent | `0x404b00`, `0x404d40` | more than 10,000 ms since any datagram from the server |
| Resend unacknowledged | `0x403cc0`, `0x405040` | more than 1,000 ms |
| Server list refresh / expiry | `0x41adc0` | 1 s / 10 s (game ticks) |
| Join deadline | state 2 sub-state 4 | 5 s; restarted by `0x17`, +5 s by each `0x33` |

In a lobby the pings and their pongs are the only traffic, so one lost ping or pong leaves two
ping intervals of silence, 10.0 s give or take a few ms, against a test of *more than*
10,000 ms: a coin toss, and two lost in a row always time the player out (7.7, below).

## Link events in the game (0x41e030)

The network input reads each link's messages every frame. It switches on the type
(jump table `0x41e634`, byte index `0x41e654`). The `0x15` and `0x16` paths come from the
decompile and get checked in 7.3:

| Type | When | What the game does |
|---|---|---|
| `0x15` | host of a network game | logs "NetIn: NETMSG_CONNECT". Under 6 human players: a remote player (0x84, `0x42c5e0`) with the peer id at `+0x38`. Then (read from the assembly in 7.3): message 1 (its id, the mode) to it, message 4 with its info to every human (itself included), message 4 with each other player's info to it (the whole list `+0x1230`: computer drivers and the host's own player too), message 15 with the town if chosen, messages 12 and 13 (`+0x116c`, `+0x1178`), then `0x41cbc0`. The 6 counts players whose `+0x18` is clear (not computer drivers); a peer id a human already has is ignored. Otherwise: link message `0x33` "Server FULL" to that peer (*inferred*; never reached over UDP, where the link refuses a sixth peer first: net7) |
| `0x16` | host of a network game | logs "NetIn: NETMSG_DISCONNECT". Finds the player by peer id, sends message 6 to everyone, deletes it, then `0x41cbc0` |
| `0x17` | connecting (state 2, sub-state 4) | the deadline restarts (`+0x10f8` = now) |
| `0x18` | any | every player deleted, the client link closed (slot 5), back to state 1, sub-state 1 |
| `0x31` | server list (state 1, sub-state 2), 0x73 bytes exactly | logs "NetIn: NETMSG_SERVERINFO", updates the server list: the entry with that GUID, or a new one (`0x429750`); an entry of another link is left as it is |
| `0x33` | connecting, or a network client | the deadline + 500,000 ticks (5 s). So "Server FULL" lengthens the wait rather than ending it (*inferred* from the code) |
| `0x36` | any | the message's sender (`+0x4`) is replaced by the first human (`+0x1234`) whose peer id (`+0x38`) is the message's, then delivered (`0x40f990`). There is no host check: on a client every message has peer 0, so the sender becomes the first human with peer 0 (*inferred* effect; read from the assembly in 7.3) |

## Game messages over the link

A game message (`src/game/messages.h`) is `+0x0` object id, `+0x4` sender's player id, `+0x8` type,
`+0xc` size, then its data. It travels as link type `0x36` with the whole message as payload.

- **Client:** sends to the host only (`0x40fbb0`; also while connecting).
- **Host:** sends to one player (`0x40fb20`) or to all but the sender (`0x40fa70`). It never
  delivers its own broadcasts locally.
- The flag passed to these functions is the reliable bit. Every message is reliable except
  these, which are unreliable:
  - the car state 0x12 (0x60 bytes, sent each rendered frame by every car driven on this
    machine, `0x434570`);
  - the host's relay of it (`0x4382c0`);
  - message 0xa's relay;
  - the timed broadcast in `states.h` (message 0xa, the player's float `+0x20`).

  Call sites: `grep msg_broadcast_0x40fa70 src/game`.

The message types are listed in [pickup-exe.md](pickup-exe.md#game-messages) and in the handler
`0x41d470` (`src/game/player.h`). A car state is applied only if its time (`+0x10`/`+0x14`) is newer
than the last one applied.

*Inferred* bandwidth in a race: 0x69 bytes per car per frame to each peer. With 6 cars at
60 fps that is about 38 KB/s from the host to each client.

## IPX

The IPX classes speak the same protocol over `socket(AF_IPX, SOCK_DGRAM, NSPROTO_IPX)`
(6, 2, 1000; `0x401e30`). Addresses are 14-byte `sockaddr_ipx`, and an address is written as text
"NNNNNNNN:NNNNNNNNNNNN" (8 hex digits of network, 12 of node; `0x401f80` parses exactly 21
characters with `strtol`).

In the PT-BR build IPX cannot be used:
- **The IpxHost has no open function.** The game opens only the UDP host (`0x402f50`,
  `src/game/menu.cpp` `host_open`), so the IPX host's socket stays -1 and its sends fail.
- **The game never asks the IpxClient to look for servers.** Slot 6 is called only on
  `+0x10b4`, so no IPX server entry can appear, and its connect is never reached.

Slot 6 (`0x401da0`) is the IPX server query: `0x21` to every node of the local network, sent
with `MSG_DONTROUTE` (flag 4). The IPX host's peer differs from the UDP one: address (10 bytes)
`+0x18`, socket number `+0x24`, last heard `+0x28`, batch length `+0x30`, batch `+0x34` (the PT-BR
IpxHost never makes one). The IPX client's open asks WSAStartup for version 2.0, the UDP links
for 1.1.

The port keeps the code (decided 2026-12-03, ported in 7.3: `src/game/net_ipx.h`) and natively
fails to open an IPX socket.

## Quirks

Faithful behaviour the port has to keep, all *inferred* from the code:

- **Host acks are not per peer.** `0x12` drops every unacknowledged packet with that sequence,
  whichever peer it was for. Each peer has its own sequence numbers, so with two or more
  clients an ack from one can cancel another's pending packet. If that packet was lost, it is
  never resent, and the in-order delivery for that client waits forever on the gap (until a
  timeout). Lossless LANs hide this. In practice it needs two clients whose counters are in
  step, and they are not: each counter starts at its client's join and the clients get
  different join messages, so in net7 one broadcast went out as seq 13, 143, 73 and 38 to four
  clients, and none of a lossy client's lost packets was cancelled (below).
- **The host does not drop duplicates.** A resent reliable message whose first copy was
  already delivered stays in the incoming queue forever and is scanned every frame. It is
  never delivered twice.
- **A join request is sent once.** The client resends only while connected (slots 0 and 1
  test `+0x1d` first), and it is not connected until the host's `0x34`. A lost `0x22` is never
  resent: the menu gives up after 5 s and the player joins again (7.7).
- **Before the accept, the client hands over whatever comes, in arrival order.** The host
  sends `0x34` and then the lobby's reliable messages (sequences 1 onwards) at once. Until
  `0x34` arrives the client is not connected, and slot 0 gives the game the queue's head
  whatever its sequence, without advancing the expected sequence (1, set by the join). If
  datagrams overtake each other so that sequence 1 comes before `0x34`, it is used up, and
  after `0x34` the client waits for sequence 1 forever: every later reliable message is held,
  and the lobby never fills (seen natively with `PUX_NET_REORDER`, 7.7). On a LAN, and on
  Internet paths that keep the order of back-to-back datagrams, it does not happen.
- **The server list's join leaves a receive thread behind.** The join from the list opens a
  second socket and receive thread for the same link (`0x404230` from `0x404400`); the link
  keeps only the new socket and thread handle, and the first thread lives on, blocked on the
  first socket. On XP it stays there (net9, net11: a handful of reads on the old socket). But it
  reads the link's socket field each time round, so a datagram still reaching the old socket
  (a server-list answer in flight) moves it onto the new one. Two threads then receive into
  the link's one receive buffer: two datagrams arriving together mix, and closing the link
  kills only the new thread and frees the buffer under the old one. Over the Internet an
  answer is in flight at the join much more often than on a LAN. The native game ends the old
  thread when the link starts the new one (7.7, below).
- **A reliable message of type 0** is counted but never delivered, and stays queued on the host
  (the game sends none). The client skips it and drops it as a duplicate on the next pass.
- **The address text in the server info** is uninitialised stack on the host. Joining works
  because the client replaces it with `gethostbyaddr` of the sender. If reverse lookup fails,
  the join uses whatever the host sent.
- **The peer limit** is 5 whenever the lobby is open: hosting enters it through state 1
  sub-state 3 (`+0x288 = 3`, `src/game/menu.cpp`), whose entry (`0x419c30`) sets both host
  links' limit to 5, as it does when coming back from a race. Starting a race sets it to 0.
  256, the constructor's value, never applies to a game. Five peers and the host are the
  game's cap of 6 human players, so a seventh gets the link's `0x35`, not the game's `0x33`
  "Server FULL" (net7; corrected 2026-12-03, it read "256 until a race").
- **The threads are killed with `TerminateThread`** when a link closes, and `WSACleanup` is never
  called.
- **`0x14` (pong) as a datagram's first message** ends that datagram's handling on the host, before
  any ack, whoever sent it; later in a batch it is queued for the game if a peer sent it. The
  client has no case for it: a pong from the server is queued for the game.
- **Two clocks**: the links time packets with QPC x 1000.0 / QPF (`0x43d490`), but their resend
  and timeout tests compute -(QPC x -1000.0 / QPF) (`0x43d498`) and subtract (7.3).

## What this means for the port (milestones 7.2-7.8)

- **Two originals on one machine:** possible in principle, since only the host binds 19900.
  We use two VMs instead (decided 2026-12-03).
- **pxrec (7.2):** the threads call Winsock while the game thread reads the queues, so the
  replays record **what slot 0 hands the game each frame** (type, size, payload, flag, peer),
  not socket timing. Socket calls are logged for the captures only.
- **Wire compatibility (7.3-7.5):** the header, the batching rule, the sequence and ack rules,
  the 0x73-byte info, and the times above. Natively, the 10 µs game ticks drive the game side,
  and milliseconds drive the links.
- **Joining by address (7.6):** the join path takes an address text and port 19900, so
  `PUX_CONNECT` only has to add a server entry with that text. **Decided in 7.6:** the entry
  is not made up. The query also goes to the address, and the host's own answer makes the
  entry (its GUID and fields), as a broadcast answer would
  ([Join by address](#join-by-address-76-2026-12-04)).
- **Native client and reverse DNS (7.5):** on a Mac, `gethostbyaddr` of a LAN address often
  fails, and the original host sends garbage in its place. A faithful native client could not
  join an original host. **Decided in 7.5:** the native lookup answers the sender's dotted
  address when there is no name (the platform layer, `src/game/sys_net.cpp`; the game code is
  the original's). It was needed on the first run: the Mac's own LAN address had no name.
- **Internet (7.7):** a reliable message waits at least 1 s after a loss, and the in-order
  delivery holds everything behind it. A 10 s silence ends the game. Car states are
  unreliable and every frame, so they cope with delay. Ping and RTT are not measured anywhere.
  **Checked in 7.7** with a simulated Internet in the native game: races hold, the protocol
  is unchanged; what it found is in [The simulated Internet](#the-simulated-internet-77-2026-12-04).
- **Relay (7.8):** the host tells peers apart by address and port. A relay has to give each
  remote client its own source port toward the host (one socket per client), or the host will
  merge them into one peer. **Done in 7.8** ([relay.md](../port/relay.md)): `pux-relay` numbers each
  client flow, and the port's socket layer shows client *n* to the host at its own virtual
  address (`10.88.x.y`); the client sees the host at `10.89.0.1:19900`.

## First capture: discovery, and a join that fails (net1, 2026-12-03)

The two XP VMs (VM2 `vm-xp2` hosting with `tools/xp/scripts/net1-host.txt`, VM1 `vm-xp1`
joining by hand), both recorded by pxrec with `PXNETLOG=1`, name lookup blocked by XP's
firewall (as [vm-ground-truth.md](../dev/vm-ground-truth.md#network) describes). Captures in
`captures/net1/` (git-ignored). What the code said, seen on the wire:

- **Discovery:** the client broadcast `0x21` (9 bytes) to `255.255.255.255:19900` from its
  free port (1039) about once a second; the host answered each one at once with `0x31`
  (124 bytes: the header and the 0x73-byte info: GUID, in progress 0, mode 1, 1 human, the
  address text, "Nivald's Game", "Country"). The server list showed it ("Jogadores: 1,
  Cidade: Country, Protocolo: TCP/IP").
- **The address text is the host's stack:** the info's `+0x13` carried `89 a0 48 a0` and
  zeros, shown as the junk "Host" in the menu.
- **`gethostbyaddr` blocks the client's receive thread about 4.5 s** each time it fails
  (NetBIOS timing out), so the game got only 2 of the about 12 answers in that time. The
  list still worked, since an entry lives 10 s.
- **The join failed before sending anything:** `0x404400` opened a second socket (the first
  one of the server list stayed open), `gethostbyname` of the junk text returned null and
  `inet_addr` `INADDR_NONE`, so it closed the new socket and returned; the game still showed
  "Connecting (5)..." and went back to the Multiplayer menu when the 5 s ran out. The host
  never saw a `0x22`. With name lookup blocked, two originals cannot play: on a LAN of
  2002 (no firewall, NetBIOS answering) the lookup gave the host's name.
- **The host's game sends player infos with no one to receive them:** at the frame the
  lobby opened, message 5 (0x7c bytes) for each of its 3 players went to both host links
  (IPX first, then UDP; `result 0`: no peers). Their name fields' tails are stack leftovers
  (heap pointers), which differ between a run and its replay.
- **Closing:** the host's `closesocket` of both its sockets when leaving; no `0x11`, since it
  had no peers.

Replays (pxrec's 7.2.2 check): each side replayed alone, the other VM idle. The client's
20,470 link reads were fed back (2 messages) and its `pxlink.log` came out identical; the
host's 30,052 reads were fed back and its 6 sends matched the recording except in those
leftover bytes (6 per message, the first at `+0x24`, the name's tail).

## A full session (net2, net4; 2026-12-03)

Name lookup working (the two VMs' `hosts` files list each other: [vm-ground-truth.md](../dev/vm-ground-truth.md#network)),
both games recorded with `PXNETLOG=1` and driven live over VNC (every key recorded): VM2
hosts a Delivery Express lobby in Country (3 minutes, its two computer drivers), VM1 joins,
both chat, VM1 sets Pronto, VM2 starts, the race runs to its end (the computer drivers pick
up and deliver), both see the same results, VM1 leaves (Voltar, Sim) and joins again, VM2
leaves with VM1 connected, and both quit. net2 is the same with an Escape where net4 has
Voltar. Captures in `captures/net2/`, `captures/net4/` (git-ignored).

- **The join:** the server list showed "Host: vm-xp2". VM1 resolved that name, sent `0x22`
  (reliable, sequence 0) and got `0x34` within 2 ms; VM2's game got `0x15` and sent the new
  player, in this order: message 1 (its id, the mode), message 4 for each of the 4 players,
  0xf (the town), 0xc and 0xd (time limit, laps) - as `0x41e030`'s decompile reads. VM1
  then sent message 5 (its info) for each player, so the lobby showed 4 players with VM1
  as the second "Nivald".
- **Chat:** message 2 (0x54 bytes) from the client to the host; the host relays it to every
  player but the sender and shows it itself. The text comes from `WM_CHAR`, not DirectInput.
- **Ready and start:** VM1's Pronto is message 0xb to the host; the host's Iniciar becomes
  selectable once every human is ready; the start is message 9 (race setup) then 0xe (go).
- **The race:** every frame each side sends its own car's state (message 0x12, 0x60 bytes,
  unreliable); the host also sends its computer drivers' cars, so its datagrams carry 3 car
  states (315 bytes) about every 44 ms, the client's one about every 47 ms; the largest
  datagram was 630 bytes. Packages are message 0x14 (new), 0x15 (picked up), 0x16
  (delivered) from the host, reliable; message 3 is the horn; 0x10 ends the race.
  Results matched on both screens.
- **No loss on the LAN:** in net2 VM2 sent 4,350 game datagrams and VM1 received 4,350; the
  other way 4,018 and 4,018. Acks matched the reliable messages one for one (VM2 acked VM1's
  12, VM1 acked VM2's 99). Pings (`0x13`/`0x14`) every 5 s.
- **Sequences restart** at every join: both sides number their reliable messages from 1 again
  (0 is the join and its answer).
- **Leaving:**
  - **A client's Escape in the lobby leaves at once**, with no "Você está certo?" (net2). It
    sends `0x11`, the host's game gets `0x16` and sends message 6 (player removed) to the others.
  - **Voltar, Sim** does the same, after the question (net4).
  - **The host leaving** sends `0x11` to its peer. The client's game gets `0x18` "Server
    shutdown." and goes back to the Multiplayer menu.
- **Messages carry stack leftovers:** the unwritten bytes of messages 4, 5 (string tails,
  `+0x12`/`+0x13`), 6 (all but the id), 0x11 (the vehicle type's tail) and 0x14 (after its
  strings) are whatever the stack held, so they differ between runs. So is message 0x15's
  `+0x14` (Formula Express, below).

**Replays (7.2.3's check):** each side of net4 replayed alone, the other VM idle, with every
physics step and force identical (client: 72,619 steps, 917,435 forces; host: 72,616 and
917,581, its AI stack values too), `rand` and the clocks identical, every typed character fed
at its frame. The sends matched except in leftover bytes (client 12 of 8,512, host 360 of
128,032, all in the unwritten bytes above); `pxlink.log` differs also in the send results
(a replayed link is not connected, so its sends return 0; the game ignores them). Getting
there needed two pxrec fixes (2026-12-03, [replay.md](../dev/replay.md)): typed characters
(`WM_CHAR`) are recorded, and the links' own clock reads are left out of the recording.

## Thunder Race and Formula Express (net5, net5b, net6; 7.2.4, 2026-12-03)

The same two VMs, both modes unlocked by typing `GUGUGAMES` on the host's main menu inside
the recording ("Todas as modalidades de Games foram desbloqueadas!"; the cheat comes as
`WM_CHAR`, so pxrec records it). VM2 hosts with its two computer drivers, VM1 joins and sets
Pronto, VM2 starts; neither human drives. Captures in `captures/net5/`, `captures/net5b/`,
`captures/net6/` (git-ignored); net5b and net6 recorded with `PXFRAMES=1`.

- **Server info:** the mode byte (`+0x11`) is the game's mode: 1 Delivery Express (net4),
  2 Formula Express (net6), 3 Thunder Race (net5). The client's list shows the mode's icon.
- **Thunder Race** (Country, 1 minute):
  - Message `0x1d` (0x18 bytes, from the host, reliable): the bomb given to a car: `+0x10` the
    car's id, `+0x14` the bomb's time left in 10 µs ticks (6,000,000 = 60 s for a new bomb;
    3,520,339 when a holder passed it on by touching another car).
  - Message `0x13` (0x14 bytes): the holder's car deleted, its bomb gone off.
  - net5: the bomb went to VM1's car, which blew up; then to a computer driver, which
    passed it to VM2's car; when that blew up no human had a car, and the race ended
    (message `0x10`) about 3 s later with both computer drivers still running. That is the
    network rule of `0x406960` (`src/game/gamemodes.h`): the end timer runs once no human
    has a car. net5b: five bomb handovers, three cars gone, "Biker Venceu!".
  - Each side's eliminated player watches the bomb holder; the client keeps receiving car
    states.
- **Formula Express** (a city town, laps set to 1):
  - Message `0xd` carries the lap count (`+0x10`): sent at the join and again each time the
    host changes it in the lobby (1, 2, 1 in net6; the client's lobby showed each value at once).
  - Message `0x15` (0x18 bytes): a boost prop (the message's object id) taken by the car at
    `+0x10`. Both sides send it: the client also reports props taken by computer drivers' cars
    it simulates, so the host gets them twice. `+0x14` is not written (stack leftover; the
    port builds the message in a 0x18-byte stack array, `src/game/vehicle.h`).
  - Message 8 (0x18 bytes): a player's `+0x48`, here each computer driver's finish time in
    ticks (5,252,017 = 52.52 s, 5,540,065 = 55.40 s, as on screen).
  - The race ends only when every human finishes, so the host aborted it from its pause menu
    (Escape, Abortar o game, Sim): message `0x10` to the client, the host straight back to its
    lobby. **The client's results screen showed junk times for the two humans who never
    finished** ("-15:-51:-…" for the host, "15:51:10" for itself); the computer drivers' were
    right. *Inferred:* an unfinished player's `+0x48` is never set, so the screen formats what
    is there.
- **Traffic** (net6): the host sent the client 1,440 game datagrams and got 1,904; 46 pings.

**Replays:** net5b and net6 replay exactly on both sides (every step, force and `rand` caller;
the only control blocks written back are the first ones' padding byte `+0x130`,
[replay.md](../dev/replay.md), item 5). net5's client replays exactly too. **net5's host does not**,
in the same way in three replays: 850 AI control blocks written back from step 10,787, 14
`rand` callers swapped (a crash sound's pitch `0x436823` against the Thunder Race AI's
wander `0x40b789`), and about 4,550 of 9,803 buffer statuses unlike the real playback
(about 100 in the others). With `PXDSLOG=1` the cause shows at the race start: the replay
duplicated two engine voices before the first sound update where the recording had one, so
the buffer list was ordered differently from then on, recorded statuses went to other
buffers, and an engine loop given a recorded "stopped" was freed and started again (117
buffers created in the race against the recording's 58). It is 4.12's failure
([replay.md](../dev/replay.md#why-the-package-choice-did-not-replay-412-2026-12-02), `t412`), here
with the creations recorded. Why the recording started that engine a frame later is not
known; net5b, the same session again, did not show it.

## Six humans, a seventh, and packet loss (net7; 7.2.6, 2026-12-03)

Seven VMs ([vm-ground-truth.md](../dev/vm-ground-truth.md#network)), every one recorded with
`PXNETLOG=1 PXFRAMES=1`. VM2 hosts a Delivery Express lobby in Country (1:30, its two
computer drivers); VM1, VM3, VM4, VM5 and VM6 join one after the other and each renames its
player (vm1, vm3..vm6); VM6 records with `PXNETDROP=10` (pxrec throws away 10% of the
datagrams it receives: [replay.md](../dev/replay.md)). Then VM7 tries to join, VM3 chats, the five
clients set Pronto, the host starts, VM7 tries again during the race, everyone sits through
the race, VM1 leaves, VM7 joins, the host leaves with five clients, and all quit. Captures in
`captures/net7/` (git-ignored).

- **Computer drivers make room for humans.** Each join runs `0x41cbc0`, which deletes drivers
  from the head of the list while there are more than 6 players (message 6 to every human):
  the fifth human removed Penny, the sixth Biker, whose slot it took. The wanted number of
  drivers (`+0x1170`) then becomes the count left (0), so none came back when vm1 left: the
  lobby showed an empty slot.
- **Renaming** sends the player's info (message 5) at every keystroke; the host relays each
  to the others (VM1 sent 14 and received 141).
- **The seventh human**, with six humans in the lobby: the host acked its `0x22` and refused it
  with the link's `0x35` (peer limit 5, [Quirks](#quirks)). VM7 showed "Connecting (1)..." and
  was back on the Multiplayer menu about 5 s later, with no message.
- **During the race** the server list marks the game in progress (a red cross over the mode's
  icon, info `+0x10`), and the client's menu does not try to join it: no `0x22` is sent, so the
  race's peer limit of 0 is never tested by the original.
- **After the race** the limit is 5 again: once vm1 had left (4 peers), VM7 joined.
- **The host leaving** with five clients: each got `0x11`, then `0x18` "Server shutdown." in its
  game, back on the Multiplayer menu.
- **Loss (VM6, `PXNETDROP=10`):** 171 of the 1,842 datagrams it received were dropped (9.3%),
  9 of them reliable (the host sent VM6 52 reliable sequences, 8 of them more than once). Every
  one was resent after 1.0-1.1 s (2.1 s for the one dropped twice) and acknowledged by VM6;
  the game played on with no gap or timeout. No other client acknowledged the same sequence
  meanwhile: the host's per-client counters were far apart (VM3's chat went out as seq 13 to
  VM6, 143 to VM1, 73 to VM4, 38 to VM5), so the ack quirk never had a chance.
- **Seven VMs at once** are slow: 2-core VMs ran the menus at about 6-12 frames a second while
  all seven games were up, and key presses sent during a menu transition were lost.

**Replays:** each VM replayed its side alone. VM1, VM2 (the host: 70,745 steps, 898,604 forces),
VM3, VM5 and VM6 (the lossy client) replay exactly: every step, force and `rand` caller, every
link read (5,283-6,064 messages each) and typed character; the control blocks written back are
the known padding byte `+0x130` of a new car ([replay.md](../dev/replay.md), item 5). VM4 and VM7
idled into the attract-mode trailer at times (a demo race on the main menu after a while
without input), and there their sound statuses lost step with the recording, as in 4.12:
VM4 swaps 4 `rand` callers in its last 320 steps, VM7 5 in its last 130, where 48 trailer
steps differ. The sends differ only in leftover bytes (the first ten logged on each side are
all player info, 0x7c bytes, in the string tails): 20-26 per client and 1,172 of the host's
71,728.

## The port against the original (net8, net9; 7.3, 2026-12-03)

Milestone 7.3 ports the links (`src/game/net.h`, `net_host.h`, `net_client.h`, `net_ipx.h`: 61
functions, the IPX classes included) and the game's link events (`0x41e030`,
`src/game/net_input.h`) over the network part of the platform layer (`src/game/sys.h`: sockets,
threads, critical sections). In the substitution build (`pxgame.dll`, [game-port.md](../port/game-port.md))
those calls go through the original's import slots, so pxrec logs our sockets exactly as it logs
the original's. `PXGAME=all` now substitutes 555 functions. The classes keep the original's
vtables there, so pxrec's slot 0 and slot 1 hooks see our links too. Natively and in our exe,
WSAStartup fails for now (WSASYSNOTREADY, as on a machine without TCP/IP): 7.4 and 7.5.

Two live sessions on VM1 and VM2, each with our links in one original (`refrec.bat` with
`RECGAME=all`) against an unsubstituted original on the other VM, both recorded with
`PXNETLOG=1`. Captures in `captures/net8/` and `captures/net9/` (git-ignored).

- **net8, our host (VM2) and the original client (VM1):** the client found the server (11
  queries, 11 answers), joined, chatted, raced a Delivery Express and left from the lobby.
  The datagrams are the original host's, kind for kind: 9 acks and a `0x34` for the join, the
  peer's address with `inet_ntoa`, a ping every 5 s (37, each answered), and races sent as the
  original batches them (315-byte datagrams of three car states, 33-byte singles). The
  client's `0x11` closed its peer; nothing was sent back.
- **net9, our client (VM1) and the original host (VM2):** found the server (11 queries; each
  answer looked up with `gethostbyaddr`), joined with `gethostbyname` and one `0x22`, raced,
  and the host left: our receive thread answered its `0x11` with `0x11` and the game closed
  the socket and showed "Server shutdown.", as the original client did in net4.
- **Socket calls** in both sessions follow net4's pattern call for call (WSAStartup 1.1, the
  broadcast option, the bind, the order of the join's datagrams, the closing pair).

**Replays:** each side replayed alone, with the build it recorded with: our code
(`REPGAME=all`) for net8's host and net9's client, the original for the other two. The
substituted replays are exact (steps, forces, controls, `rand`, link reads, typed characters):
net8's host compared 36,604 steps and 52,135 link reads (2,219 messages), net9's client 40,447
steps and 64,133 link reads (6,181 messages). The sends differ only in leftover bytes, as in
earlier replays: 274 of the host's 36,996 and 8 of the client's 4,470; the first ten logged are
player info (0x7c bytes) in the string tails, which the game code writes (the comparison is of
what the game hands slot 1, before the link).

The original sides, replayed plain: net8's client is exact (36,584 steps, 39,730 link reads,
every `rand` and clock caller). **net9's host is not**, the same way in two replays: from step
4,386 the crash sound's `rand` calls (`0x436823`) swap places with the package block's
(`0x4066c6`, `0x4066e8`, `0x405d6b`; 98 callers), and 1,569 control blocks and 303 steps
differ. Every `rand` value and every link read still matches. With `PXDSLOG=1` it is net5's failure again,
at the same point: at the race's first sound update the recording read 4 buffer statuses
before the frame's first creation and the replay 3 (three engine loops started that frame,
a fourth voice duplicated from one of them). So the recorded statuses went to the wrong
buffers from the race's start: 3,827 of 9,833 unlike the real playback, 140 buffers created
against the recording's 98. This was the original with no ported code, so it is the
replay's open point below, not the port's.

**Left for 7.5 (natively):** hosting stops at `UuidCreate` (the server GUID, a platform stub
that says "not ported"), and `msg_detail::packet` (`src/game/messages.h`) stores the game
message's address as a 32-bit word, so natively the message has to live in the arena: the
link events build theirs in Scratch, the other senders are *to check*.

### What the port's reading corrected

Read from the assembly while porting, and folded into the sections above:

- The host acks a reliable datagram, answers a ping and a server query whoever sends it; only
  the rest needs a peer. A `0x14` ends a datagram's handling only as its first message.
- The client queues a pong (`0x14`) from the server for the game, and skips a reliable message
  of type 0 instead of keeping it.
- Slot 1 resends and times peers out before it sends, as slot 0 does before it reads (slot 0
  times out first, slot 1 resends first); the resend and timeout tests use a second, negated
  form of the clock ([Quirks](#quirks)).
- A connecting peer's info goes to every human first, then the list to it (`0x15` above).
- `0x36` replaces the sender on clients too (above).
- `0x31` is taken only at exactly 0x73 bytes; an entry another link found is left alone.
- IPX: slot 6 is a broadcast query, the host's peer is laid out differently, and the client
  asks for Winsock 2.0 ([IPX](#ipx)).
- The hosts' constructors leave four counters (`+0x4`..`+0x10`) as the heap held them. The
  UdpClient's connect runs slot 4 first, which opens a socket and a receive thread although
  the server list opened one already (two sockets per join in net4, net8 and net9), and when
  `gethostbyname` fails it calls `inet_addr` twice. Ported as they are.

## Our exe against the original (net10, net11; 7.4, 2026-12-04)

Our standalone `Pickup.exe` ([pickup-standalone.md](../port/pickup-standalone.md)) now calls the real
Winsock: `wsock32.dll` imported by name (the original imports it by ordinal), the threads and
critical sections from kernel32, and `UuidCreate` from rpcrt4 for a host's server GUID (it was
a "not ported" stop before, so our exe could not host). pxrec hooks our exe's Winsock imports
by name and its links' slots 0 and 1 through `pux_pxrec` version 2 ([replay.md](../dev/replay.md)), so
its sessions record and replay as the original's do. `refrec.bat` records our exe with
`RECDIR=C:\PickupStandalone`.

**First, our exe replaying net4** (the original's recordings): both sides replay exactly
(72,616 and 72,619 steps, every link read). The sends showed two gaps in game code ported
earlier, not in the network code, both fixed (`4e2a8aa`):
- **A car's spawn did not broadcast its state.** The vehicle's slot 5 (`0x4343c0`) ends by
  snapping the followed car's camera and broadcasting the car's state (message 0x12, bit 0 of
  `+0x18` set, so receivers snap their camera too). Ours stopped after placing the body, so a
  host never sent the race's cars as they were created, before their 0x11 (32 sends short in
  net4's host, also in the substitution build).
- **Horns sent nothing** natively and in our exe: `horn()` only set the flag, so the host
  never sent its computer drivers' horns (message 3; 16 sends short in net4's host).
With both fixed, our exe and the substitution build send all 128,032 of net4's host messages,
frame by frame, differing only in bytes the game never writes: player-info string tails,
`+0x12`/`+0x13`, the 0x11 and 0x14 string tails, the car state's `+0x5c..+0x5f`, 0x15's `+0x14`.

Then two live sessions, both recorded with `PXNETLOG=1`, Delivery Express in Country (1:30,
two computer drivers), driven over VNC. Captures in `captures/net10/`, `captures/net11/`.

- **net10, our exe hosting (VM2), the original joining (VM1):** found (7 queries, 7 answers),
  joined (10 acks and `0x34`), chat, Pronto, a race with a horn from each side, the same bonus
  and results on both screens, both back in the lobby, the client leaving (Voltar, Sim: `0x11`,
  dropped from our host's lobby), both quit. Every datagram sent arrived (host 2,405 game
  datagrams, client 2,125; 51 pings answered). Our host's datagrams are the original host's
  kinds: 315-byte batches of three car states, 33-byte singles, 133-byte player infos,
  129-byte packages.
- **net11, the original hosting (VM2), our exe joining (VM1):** found, joined, chat, Pronto, a
  race with a horn from each side, the same results, then the host left with our client in
  its lobby: our client answered `0x11` with `0x11`, closed its socket and went back to the
  Multiplayer menu, as the original client does (net4). Our client's reliable messages are
  the original client's of net10, one for one (chat, horn, five player infos, 7, Pronto), and
  its datagrams the same kinds (105-byte car states, 33-byte singles).
- **Socket calls** on all four sides follow net4's pattern call for call (two sockets per
  join on a client, `inet_ntoa` of the joining peer on the host, the closing pair).

**Replays:** each side alone, with the exe that recorded it. All four are exact (steps,
forces, controls, `rand` values and, for the original, their callers; every link read and
typed character): net10's host (ours) 36,568 steps and 63,207 link reads, its client (the
original) 36,566 and 55,283; net11's client (ours) 36,592 and 47,360, its host (the
original) 37,025 and 65,621. The sends differ only in unwritten bytes, which our exe leaves
too (its stack buffers are not cleared): 250 of our host's 65,220 and 4 of our client's
5,640, every frame with the recorded messages.

## The native game (7.5, 2026-12-04)

The native `pux-game` gets the network over BSD sockets and pthreads (`src/game/sys_net.cpp`):

- **Winsock's bytes kept.** The ported links still hand the platform layer Winsock's data: a
  socket as a 32-bit word, a `sockaddr` as Winsock's 16 bytes (on macOS the native one starts
  with a length byte), Winsock's option and flag numbers (`SO_BROADCAST` 0xffff/0x20,
  `MSG_DONTROUTE` 4). The layer translates both ways. IPX's socket fails, as on a PC without
  IPX. A datagram longer than the buffer fails, as Winsock's `WSAEMSGSIZE` (the game sends none).
- **hostent** in Winsock's 32-bit layout in the arena, one per thread (the client resolves in
  its receive thread), so the game reads its pointers as its own.
- **Threads:** pthreads. **TerminateThread** cannot stop a native thread anywhere, so it sets a
  flag that the thread's two blocking points check (`recvfrom` waits in 20 ms polls, a link
  thread's `Sleep` in 20 ms steps), and the closer waits for the thread to leave before it
  frees what the thread uses. Both points are outside the links' critical sections, so a
  killed thread never holds one (the original's could).
- **Critical sections:** recursive mutexes (Win32's are recursive), the address kept in the
  section's bytes. **UuidCreate:** a random version-4 UUID (natively hosting stopped there).
- **Messages:** natively a game message lives on the stack, outside the arena, so its address
  cannot go into the packet's 32-bit word (`msg_detail::packet`, `src/game/messages.h`); it is
  copied into a buffer in the image first (the link copies it at once, and only the game
  thread sends).
- **`PUX_NETLOG=1`** writes `pux-net.log` in pxrec's `pxnet.log` format (threads are `main`
  and `t<n>`).

**Two games on one Mac** (`tools/native/net-session.sh`: hidden, each with its own settings
folder, the client 5 s after the host; scripts `tools/native/net-host.txt` and
`net-client.txt`; logs in `captures/native-net/`, git-ignored):

- **Discovery** works on one machine: the client's broadcast to `255.255.255.255:19900` is
  looped back to the host's socket (5 queries, 5 answers). The reverse lookup of the Mac's
  LAN address found no name, so the client joined with the dotted address (above).
- **A session:** join (10 acks and `0x34`), chat, Pronto, a Delivery Express race to its end
  with a horn from each side, the same bonus and results on both screens, both back in the
  lobby, the client leaving (`0x11`; the host's lobby drops it), both quit. Every datagram
  arrived (7,077 game datagrams from the host, 7,013 from the client). The datagram kinds are
  the originals' (315-byte batches of three car states, 33-byte singles, 133 and 129 bytes),
  and so are the reliable messages, one for one with net10's. Pings every 5.00 s.
- **The host leaving** with the client in its lobby (`net-host-leaves.txt`,
  `net-client-stays.txt`): the host closed its client link, sent `0x11` and closed; the
  client's receive thread answered `0x11`, the client closed its link (killing that thread)
  and went back to the Multiplayer menu: net9's and net11's sequence.
- **More datagrams per second than on the VMs:** car states go out every frame, and a hidden
  native game renders about 70-75 frames a second (350 frames in 4.8 s in the first run),
  where the VMs sent a batch about every 44 ms (net4, above). A 1:30 race sent 6,752 batches
  natively, 2,075 in net10. Faithful to the code; a matter for 7.7 (the Internet), where the
  rate could be capped.

Not in 7.5: a native game against the XP VMs. The VMs sit behind VMware's NAT on another
machine, so broadcast discovery cannot reach them; joining by address (7.6, below) is the way
across.

## Join by address (7.6, 2026-12-04)

`PUX_CONNECT=host[:port]` (the port 19900 by default) puts a server in the server list as if a
broadcast had found it, in the native game and in our exe (not in the substitution build).
The menus are unchanged. Unset, the links behave as the original's. Code: `net_connect` in
`src/game/net.h` and `net.cpp`, called from three places in `src/game/net_client.h`:

| Where | The original | With `PUX_CONNECT` |
|---|---|---|
| Server query, slot 6 (`0x4041b0`), once a second in the server list | `0x21` to `255.255.255.255:19900` | then another `0x21` to the address. The host is resolved there, on the main thread, as the join resolves (`gethostbyname`, else `inet_addr`), and again each second until it resolves |
| A `0x31` in the receive thread (`0x404700`) | the sender's reverse-DNS name over the info's address text (payload `+0x13`), if it resolves | from the address and port: the host as typed instead (the dotted address if it is longer than 31 characters), with no reverse lookup |
| The join (`0x404400`) | the entry's address text, port 19900 | the same, but to the given port when the text is the typed host |

The host's own answer makes the entry, with its GUID and fields, as a broadcast answer would. A
server found both ways is one entry (the GUID is its key), so its address text is whichever
answer came last: each second the address's answer comes after the broadcast's, and both join
the same host. The port matters when a router forwards another port to the host's 19900. The
host's side is unchanged: it answers a `0x21` from anyone, and a client behind a NAT is the
address and port the NAT gives it. The original cannot type an address, so it can only be the
host in such a game (net13 below). A recording made with `PUX_CONNECT` replays without it: the extra query
is a socket call of the link's own, which pxrec does not compare (it compares slot 1).

**Checked:**
- **One Mac, through a port forward:** two hidden native games, the client with
  `PUX_CONNECT=127.0.0.1:19901` and a small UDP relay on 19901 to 19900 (scratch, not kept).
  The list showed one server, "Host: 127.0.0.1". The join, the lobby and the host leaving all
  went through the relay (the `0x22`, `0x34`, game messages and `0x11` crossed 19901).
- **net12, our exe on VM1 joining a native host on the Mac** (`PUX_CONNECT=<mac-ip>`,
  recorded with `refrec.bat`, `RECDIR=C:\PickupStandalone`, driven over VNC; the Mac's host
  ran `tools/native/net-host-remote.txt`, which waits about two minutes in the lobby). The VM is
  behind VMware's NAT on the Windows 11 laptop, and the Mac saw it as `<laptop-ip>:49665`, the Windows 11 laptop's
  address. Captures in `captures/net12/` (git-ignored).
  - **First session, the host leaving:** found ("Host: <mac-ip>"), joined, Pronto, chat.
    The host's Iniciar presses came before the client was ready, so they landed on Voltar (a
    hidden native game runs faster than the script's frames assumed), and the host left. Our
    client answered `0x11` and went back to the Multiplayer menu, as in net9 and net11.
  - **Second session, a race:** the client waited in the server list and joined a fresh host
    within a second of it appearing. Then chat, Pronto, a Delivery Express race with a horn
    from each side, the same bonus on both screens (Nivald 300, Player 150, Dakha 100, Johnny
    0), back to the lobby, the client leaving (Voltar, Sim: `0x11`). **Every datagram
    arrived both ways:** 7,032 from the Mac (6,972 game, 49 pings, 10 acks, the `0x34`), and
    3,599 from the VM (3,500 game, 49 pongs, 48 acks, the `0x22`, the `0x11`).
  - **The replay** (`refrep.bat`, `OURSONLY=1`, without `PUX_CONNECT`) is exact: 36,616 steps,
    483,175 forces, 36,616 controls and 13,325 `rand` values with no difference, all
    165,391 link reads, the 23 typed characters. 6 of its 7,008 sends differ, each in 13
    bytes from game message `+0x1e`: the tail of a player info's name, which the game never
    writes (as in 7.4).
- **net13, the native game on the Mac joining the original hosting on VM1**
  (`PUX_CONNECT=<laptop-ip>`, the Windows 11 laptop). The Windows 11 laptop forwards UDP 19900 to VM1 (VMware NAT, a
  Win11 firewall rule for the Mac), and VM1's XP firewall exception for the game was widened
  from its subnet to the Mac's address, since the forward keeps the sender's address
  ([vm-ground-truth.md](../dev/vm-ground-truth.md)). The original was recorded (`refrec.bat`,
  `PXNETLOG=1`) and driven over VNC; the Mac's client ran `tools/native/net-client-remote.txt`.
  - Found within a second of starting and joined. The original saw the Mac as
    `<mac-ip>:56199`. It got two queries a second: the one by address, and the Mac's
    broadcast, which reached the Windows 11 laptop's forwarded port 19900 too (the Windows 11 laptop is on the Mac's
    LAN). Both answers came from `<laptop-ip>:19900`, so both carried the typed host.
  - Chat, Pronto, a Delivery Express race (01:30) with the host's horn, the same bonus and
    results on both screens (Biker 750, Penny 360, Player 300, Nivald 150), back to the lobby,
    the client leaving (`0x11`; the original's lobby dropped it), both quit.
  - **Every datagram arrived both ways:** 6,936 from the Mac (6,829 game, 61 acks, 44 pongs,
    the `0x22`, the `0x11`) and 2,240 from the original (2,185 game, 44 pings, 10 acks, the
    `0x34`). The native client sends about three times the original's rate (7.5).
  - **The original's replay** (`refrep.bat`, `ORIGONLY=1`) is exact: 36,616 steps, 463,700
    forces, 7,723 `rand` values and their callers, 3,972 AI stack values, all 70,111 link
    reads, the 12 typed characters. One control block differs, the known padding byte
    `+0x130` of a new car ([replay.md](../dev/replay.md), item 5). All 90,244 sends come in the
    same frames (`tools/pxlink.py`); 258 differ in bytes the game never writes before
    sending: player-info, 0x11 and 0x14 string tails and message 5's `+0x12`/`+0x13` (as in
    7.4), and in the 16 car states broadcast at the race's start (one per car and client
    link), bit 1 of `+0x18`, the car's coasting byte `+0x158`, which no update has written
    yet at spawn. The cars sit at other heap addresses in the replay, so that byte is heap
    leftover (*inferred*; steps and forces are exact).

## The simulated Internet (7.7, 2026-12-04)

The links' times (resend after 1,000 ms, timeout after 10,000 ms, pings every 5,000 ms) were
made for a LAN. To see them against 50-200 ms and some loss, the native game's network layer
(`src/game/sys_net.cpp`) can hold and drop its own datagrams. The game code is unchanged.

| Variable | Effect |
|---|---|
| `PUX_NET_DELAY=<ms>` or `<min>-<max>` | every datagram sent and every one received is held that long (a range: each its own time, uniform). Each direction keeps its order: a datagram is never handed on before the one ahead of it on its socket |
| `PUX_NET_LOSS=<percent>` | that share of the datagrams sent, and of those received, is thrown away, logged as `sendto dropped` / `recvfrom dropped` (as pxrec's `PXNETDROP`) |
| `PUX_NET_SEED=<number>` | the seed of the drop and delay choices (pxrec's linear congruential generator; default 1) |
| `PUX_NET_REORDER=1` | with a range, datagrams may overtake each other |

On one game, both directions of its links get the delay, so the round trip is twice the
delay. On both games, the delays add. Sends go into a queue in time order that a thread of
its own sends (the game's `sendto` returns at once); received datagrams wait in a queue per
socket, and the log shows each when the game gets it. A socket closed with datagrams still
to send sends them on time, through a copy of the socket.

`tools/pxnetstats.py <log>...` sums up a `pux-net.log` or a pxrec `pxnet.log` per peer:
datagrams sent, received and dropped, reliable sequences and how many went more than once,
the time from a sequence's first send to its ack, duplicates and late arrivals, and the
longest silence. It keys peers by address and port, so a client that leaves and joins again
from the same port counts as one peer.

### Runs (net14, two hidden pux-game on the Mac)

`tools/native/net-session.sh` with `HOST_ENV` / `CLIENT_ENV` for each side; the 7.5 scripts
(join, chat, Pronto, a 1:30 Delivery Express race with horns, Bonus and Resultados, the
client leaving, quit). Captures in `captures/net14/` (git-ignored).

| Run | Simulated | Datagrams dropped | Reliable resent | First send to ack | Longest silence | Result |
|---|---|---|---|---|---|---|
| `d50` | host: 50 ms (round trip 100 ms) | none | 0 of 67 | 104-117 ms | 5,022 ms | the whole session; the same bonus on both screens |
| `d200l10` | both: 100 ms and 5% (200 ms each way, about 10% loss each way) | host sent 380 of 7,091, received 341 of 6,690; client 379 of 7,069 and 332 of 6,714 | 13 of 70, each once | median about 410 ms, at most 1,427 ms | 10,000 ms on both sides, in the lobby after the race | the whole session; the same bonus |
| `j50-250l3` | host: 50-250 ms and 3% | host sent 235 of 6,972, received 221 of 6,953 | 3 of 67 | median about 410 ms, at most 1,420 ms | 9,869 ms | the whole session; the same bonus |

Every reliable message got through. Each loss cost about a second (the resend) and held the
messages behind it for that long. Unreliable car states every frame simply carried on, and
the race and its results were the same on both sides. **Races do not break**, so the times
stay the original's (7.7's rule: faithful by default).

Bandwidth: a native host sent a client 74 datagrams a second in the race, about 200 kbit/s
with IP and UDP headers (a client: 79 kbit/s), where the original on XP sent about 22 a
second, 60 kbit/s (net13). The native rate follows the frame rate (7.5). Five clients would
take about 1 Mbit/s up from the host: no cap is needed.

### What it found

- **One lost ping in a lobby nearly times a player out.** In a lobby the only traffic is the
  host's ping every 5 s and its pong. One loss leaves 10.0 s of silence on one side or both,
  against a timeout of more than 10,000 ms. In `d200l10` the silences were 9,999 ms and
  10,000 ms (first run) and 10,000 ms on both sides (final run), all one lost ping; jitter
  (`j50-250l3`) moved it to 9,869 ms. Two losses in a row always time out. This is the
  original's timing (XP's pings are 4,998-5,031 ms apart, net7), so the original would drop
  lobby players on a lossy line just the same. **Decided in 7.7 (2026-12-04): kept as the
  original's**, since races do not break; to look at again with real Internet sessions in
  7.8. The alternative weighed: native links pinging every 2.5 s, host and client (an
  original answers any ping, so it would work against originals too).
- **The native ping thread slept too long.** Its `Sleep(5000)` ran in whole 20 ms steps
  (so a killed thread leaves quickly) and overshot by up to 20 ms: 5,010-5,022 ms between
  pings, which would turn every single lost ping into a timeout. The last step now ends on
  the time, as Win32's `Sleep` does.
- **A lost join request is never resent** ([Quirks](#quirks)). In the first `d200l10` run the
  client's `0x22` was dropped; the menu gave up after 5 s and the script ran on in the wrong
  menus. Faithful; the player joins again.
- **Datagrams that overtake each other can wreck a join** ([Quirks](#quirks)). With
  `PUX_NET_REORDER=1` and 50-250 ms, the ten lobby messages the host sends with the accept
  all came before it; the client used them up before it was connected, then waited for
  sequence 1 forever, and the scripted keys walked it out of an empty lobby
  (`j50-250l3-reorder`). This is why the simulator keeps each direction in order by default.
- **The server list's lost receive thread** ([Quirks](#quirks)) showed up three ways natively,
  each time it had moved onto the new socket: a crash (`SIGBUS` in `0x404700`'s copy out of the
  receive buffer the close had just freed, first `d50` run), a hang (the second thread blocked
  in `recvfrom` after the first took the datagram, and the close waited for it forever,
  `d200l10-hang`), and a mixed datagram (the 9-byte accept written over the head of the
  33-byte sequence 1, which was acked but never handed over, `j50-250l3-mixed`). **Decided in
  7.7:** the native thread layer ends a link's older thread for the same procedure and link
  when the link starts a new one, which is what XP shows on a LAN (the log says
  `thread t1 ended: a new thread for its link`). The native `recvfrom` also reads without
  waiting after its poll, so a thread that loses a datagram to another polls again rather
  than blocking.

### The original against it (net15)

The original hosting on VM1 (recorded by pxrec, `PXNETLOG=1`, driven over VNC), the Mac's
`pux-game` joining by `PUX_CONNECT=<laptop-ip>` with `PUX_NET_DELAY=100 PUX_NET_LOSS=5
PUX_NET_SEED=11` (`tools/native/net-client-remote.txt`): 100 ms each way and 5% loss each way,
all made on the Mac, so the original's own code faced it. Captures in `captures/net15/`
(git-ignored). Run after the Mac got its manual address back
([vm-ground-truth.md](../dev/vm-ground-truth.md#network)).

- **The session:** join (accept 219 ms after the request), chat, Pronto, a 1:30 Delivery
  Express race with a horn from the host, Bonus and Resultados, the client leaving (the
  original's lobby dropped it on its `0x11`), both quit. The same results on both screens:
  Sarah 740, Diana 340, Player 300, Nivald 150.
- **Datagrams:** the Mac sent 7,031, of which it threw away 379; of the original's 3,418 to
  the Mac it threw away 181. The original sent 61 reliable sequences and resent 10 of them,
  each once (first send to ack: median 209 ms, at most 1,246 ms).
- **A lost ping on the original:** in the lobby one ping or its pong was lost, and the
  original went 10,002.8 ms without hearing from the client (`pxnetstats`), more than the
  10,000 ms limit. Its timeout test runs once a frame and none fell in those 2.8 ms: no
  "Timeout" event in its link log. The coin toss of [What it found](#what-it-found), on the
  original.
- **The original's replay** (`refrep.bat`, `ORIGONLY=1`): every step (36,604), force
  (458,012), `rand` value (11,237), AI stack value (6,304) and link read (60,924; 6,548
  messages) matches. It also hit the sound-buffer open point ([below](#open-points-for-the-captures-72);
  net5's and net9's hosts): the replay's sound statuses lost step with the recording (6,535
  of 15,997 unlike the real playback; buffer creations and statuses ran out before the end,
  `recording ended for record type 20` and `19`), and as in net9 a crash sound's `rand` calls
  (`0x436823`) traded places with the package block's (`0x406670`): 153 of 11,237 callers.
  The 2,881 control blocks and 89,750 of 116,342 sends that differ follow from it
  (*inferred*; net13, with no simulator, had 1 and 258). Not the network: every link read
  matched.

## PUE1, the Swedish release: a first session (net1, 10.4.3, 2026-12-07)

The original PUE1 (`PickUp.exe` 2000-04-06, [pue1-exe.md](../original/pue1-exe.md)) on two XP
VMs, `C:\PickupRecSv`, both recorded by pxrec with `PXNETLOG=1` under `gtSoftware` (the
menus drawn) and driven live over VNC: VM2 hosts an Expresstävling lobby in Suburb (Speltid
set down to 01:30 with Left; its two computer drivers), VM1 joins from Nätverksspel → Anslut
spel (the server list, "Välj spelserver", shows "Player's Game", 1 player, Suburb, "Dator:
vm-xp2", TCP/IP), chats ("hej fran vm1"), leaves with Escape, joins again, sets "Färdig för
spel", VM2 starts; the race runs to its end; both see the results; VM1 leaves (Tillbaka, Ja),
then VM2 (Tillbaka, Ja); both quit. Captures in `captures/pxrec/sv/net1/` (local).

- **The same protocol as PT-BR's** on everything seen: UDP 19900, the client's broadcasts
  answered by the host, link type `0x36` for game messages, the chat as game message 2 (0x54
  bytes) from the client, received by the host at poll 7,527 and sent on to its other links
  (the host did not draw the line; the client did).
- **No loss:** the host sent the client's ports 6,279 datagrams and the client received
  6,279; the client sent 6,281 (23 of them discovery broadcasts) and the host received 6,281.
  60 reliable messages from the host and 8 from the client, all acked; the client's 4 resends
  and 15 "duplicates" (`tools/pxnetstats.py`) fall across its two joins, whose sequences start
  again (inferred from PT-BR's net4).
- **Menus:** the client's lobby menu is Namn, Förare, Bilmodell, Färdig för spel, Chat,
  Tillbaka; the host's adds Bana, Speltid, Motståndare and Starta spelet (greyed until every
  human is ready). Escape in the client's lobby leaves at once (as PT-BR's net2); Tillbaka asks
  "Är du säker". Leaving a lobby, either side, lands on the **main menu** (not the Nätverksspel
  menu). The main menu starts a demo race ("Laddar demo...") when left idle.
- **The environment bonus differed between the two screens:** both humans were named
  "Player"; the host's Miljöbonus listed them 300 then 150, the client's 150 then 300
  (Sarah 0 and Cecil 100 on both). If the two lists are in the same order, each game gave its
  own car the full bonus and the other human's 150 (*not verified*: the names are the same;
  the fuel burnt of a remote car is likely not sent). The final results (Slutresultat,
  sorted by score) read the same on both: 540, 410, 300, 150.

**Replays (as 7.2.3's check):** each side replayed alone under `gtSoftware`, the other VM idle.
The host: 19,159 steps, 235,363 forces, 36,592 control blocks, 21,226 `rand` values and
callers, 26,514 clock callers, 0 differing; 15 typed characters fed at their polls; 174,024
sends in the same frames, 252 differing only in messages 4, 5, 6, 0x11 and 0x14, the ones
whose unwritten bytes are stack leftovers in PT-BR too (`tools/pxlink.py sends`); its 82,210
car states (0x12) and every 0xa, 0x15 and 0x16 identical. The client (its count includes the
main menu's demo race, started while idle): 21,349 steps, 262,045 forces, 38,780 control
blocks, 22,585 `rand` values and callers, 0 differing; 31 typed characters at their polls;
**all 12,268 sends identical**. So pxrec records and replays a PUE1 network session as
exactly as a PT-BR one, and this session is the reference for 10.4.7.

## PUE2, the English/Swedish release: two sessions (net1, net2; 10.5.3, 2026-12-09)

The original PUE2 (`Pickup2.exe` 2001-10-24, [pue2-exe.md](../original/pue2-exe.md)) on two XP
VMs, `C:\PickupRecEn`, as PUE1's net1: each side recorded by pxrec with `PXNETLOG=1` under
`gtSoftware` (`tools/xp/netrec.bat <name>`) and driven live over VNC; VM2 hosts an
Expresstävling lobby in Suburb, VM1 joins. Each side then replayed alone, the other VM idle
(`tools/xp/netrep.bat <name>`: the original, no `PXGAME`, so the callers are compared too).
Captures in `captures/pxrec/en/net1/` and `net2/` (local).

- **The same protocol as PUE1's and PT-BR's** on everything seen: the server list ("Välj
  spelserver": "Player's Game", 1 player, Suburb, "Dator: vm-xp2", TCP/IP), UDP 19900, link
  type `0x36`, the chat (net1: "hej fran vm1") as game message 2 of 0x54 bytes from the
  client, received by the host at poll 7,543 and sent on to its other links. The menus are
  PUE1's: the client's lobby Namn, Förare, Bilmodell, Färdig för spel, Chat, Tillbaka; the
  host's adds Bana, Speltid, Motståndare and Starta spelet (greyed until every human is
  ready). Speltid cycles 01:30, 03:00, 05:00, 07:30, 10:00 and wraps (Left from 03:00 gives
  01:30, three Lefts give 07:30). Leaving a lobby lands on the main menu, which starts a demo
  race ("Laddar demo...") when left idle, as PUE1's.
- **No loss** (`tools/pxnetstats.py`): net1's host sent the client 7,226 datagrams and the
  client received 7,226; the client sent 7,231 (and 10 discovery broadcasts), all received;
  64 reliable messages from the host and 9 from the client, all acked, none resent. net2 the
  same from the client's side (7,158 sent, 7,168 received, 57 and 8 reliable, none resent).
- **The environment bonus reads the same on both screens** (net1: 300 and 150 for the two
  "Player"s on both; net2 the same, the host's still counting up when the client's had
  finished), where PUE1's two screens listed them in opposite orders. The final results
  (Slutresultat) are the same on both: net1 640, 480, 300, 150; net2 590, 340, 300, 150.

**Replays.** net1's **client** replays exactly: 18,725 steps, 231,803 forces, 36,612 control
blocks, 21,204 `rand` values and callers, 17,843 clock callers, 0 differing; 27 typed
characters at their polls; all 14,246 sends in the same frames (`tools/pxlink.py sends`), one
message 5 differing at one byte (+0x12, a stack leftover). net1's **host** does not: the
DirectSound status weakness ([replay.md](../dev/replay.md), 11,395 of 26,066 statuses fed back
differing from the real playback against 40-45 in the exact replays) swaps `rand` callers
from the 2,201st step (the crash sound's `0x435241` against `0x406670`), writes back 6,608
control blocks and changes 27,321 of the 82,201 car states (message 0x12) it sends, in 29
frames another number of sends; its physics stays exact up to step 18,731 of 19,244, where
the attract demo the idle host started after the session begins and goes its own way. So the
session was played again as **net2**, the host quitting before its demo could start (the
client's started instead, and was left with Escape). net2's **host** replays exactly: 18,427
steps, 220,926 forces, 36,614 control blocks, 20,691 `rand` values and callers, 10,982 AI
stack values, 18,095 clock callers, 0 differing; all 187,138 sends in the same frames, the
82,390 car states identical, 212 differing only in messages 5, 6, 0x11 and 0x14, the ones
whose unwritten bytes are stack leftovers in PT-BR and PUE1 too. net2's **client** replays exactly too:
18,900 steps, 226,550 forces, 21,071 `rand` values and callers, 19,377 clock callers, 0
differing; one control block of 37,084, the +0x130 padding at a car's first update; 12 typed
characters at their polls; all 14,124 sends in the same frames, one message 5 differing at
+0x12. net2 is the reference for 10.5.6 and 10.5.8.

net2's host was replayed before its recording's `pxlink.log` was fetched, and the replay
wrote over it; `tools/pxlink.py sends` now takes the recording itself as the recorded side
(its sends rebuilt from the `.pxr`, which gives a recording's `pxlink.log` send lines byte
for byte: checked on net1's host, 187,774 lines), and `netrec.bat` keeps each recording's
logs under its name.

**Across releases (noted, not required; 2026-12-09, no recording).** PUE2 hosting an
Expresstävling lobby in Suburb on VM2, plain (`Pickup2.exe -driver gtSoftware`):
- **PUE1** (VM1, `C:\PickupRecSv`) lists it ("Player's Game", Suburb, vm-xp2), joins, and the
  two play a whole 01:30 race to the results, each in its own Suburb (PUE1's start street
  differs from PUE2's). Both lobbies show the same four drivers and cars, but PUE1 draws no
  picture for PUE2's computer driver Diana. The humans' scores agree (300 and 150 on both),
  the computer drivers' do not: Diana has 470 on the PUE2 host (370 money and a 100 bonus)
  and 100, the bonus alone, on the PUE1 client. So the two releases share the protocol
  well enough to race, but not the game state (*why not checked*).
- **PT-BR** (VM1, `C:\PickupRec`) lists it too ("Cidade: Suburb", a town PT-BR does not have)
  and joins the lobby, each side showing the other's cars as "[N/A]" (PT-BR has no YarisVerso,
  Hiace or Avensis, PUE2 no Family). The PT-BR client's "Pronto" shows its check mark on the
  host, but the host's "Starta spelet" stays greyed, so no race starts (likely the unknown
  car; *inferred*).

## Open points for the captures (7.2)

- Why the number of sound buffers at a race's first sound update differs between a host's
  recording and its replay: net5's host (the replay had one more) and net9's host (one
  fewer), both replayed by the original; every other side of net4-net9 replays exactly
  (net7's VM4 and VM7 apart, inside the attract trailer). A
  replay that fed statuses by buffer rather than by list position would not care (*to
  decide*).
- The host's ack quirk, which needs two clients with sequence counters in step: not seen with
  the original's join order (above); 7.7's loss shim on our side can force it.
