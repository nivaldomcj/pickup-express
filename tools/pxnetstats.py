"""What one side of a network session went through, from its call log: pux-game's
pux-net.log (PUX_NETLOG=1) or pxrec's pxnet.log (PXNETLOG=1), which share a format
(docs/dev/replay.md, src/game/sys_net.cpp). For each peer (address:port) it sent to or
heard from:

- datagrams sent and received, and those the simulated Internet or PXNETDROP threw
  away ("sendto dropped", "recvfrom dropped"; milestone 7.7);
- reliable messages sent: how many sequences, how many went more than once (the
  links' resend after 1,000 ms), the most sends of one, and the time from a
  sequence's first send to its first ack (0x12) from that peer;
- reliable messages received: sequences, duplicates, and how many came after a
  higher one (out of order: the client holds them until the gap is filled);
- the longest silence from that peer between its first and last datagram (the
  links time a peer out after 10,000 ms).

  python3 -I tools/pxnetstats.py <log> [<log> ...]
"""
import re
import sys
from collections import defaultdict

LINE = re.compile(
    r"^(\d+\.\d+) \S+ (sendto dropped|recvfrom dropped|sendto|recvfrom) [0-9a-f]+ "
    r"(\d+\.\d+\.\d+\.\d+:\d+) (?:\d+ )?= (-?\d+)((?: \[[^\]]+\])*)")
HEAD = re.compile(r"\[([0-9a-f]+) (seq )?(\d+)( r)?\]")


def parse(path):
    with open(path, encoding="latin-1") as f:
        for text in f:
            m = LINE.match(text)
            if not m:
                continue
            t, call, peer, r, heads = m.groups()
            if int(r) < 0:
                continue
            msgs = [(int(a, 16), int(b), bool(c)) for a, _, b, c in HEAD.findall(heads)]
            yield float(t), call, peer, msgs


class Peer:
    def __init__(self):
        self.count = defaultdict(int)       # call -> datagrams
        self.sent = defaultdict(list)       # reliable seq -> send times (kept or dropped)
        self.acked = {}                     # seq -> first ack time from the peer
        self.got = defaultdict(int)         # reliable seq -> times received
        self.late = 0                       # reliable received below the highest seen
        self.top = -1
        self.heard = []                     # times of datagrams received from the peer


def stats(path):
    peers = defaultdict(Peer)
    sim = None
    with open(path, encoding="latin-1") as f:
        for text in f:
            if " netsim " in text:
                sim = text.split(" netsim ", 1)[1].strip()
                break
    for t, call, peer, msgs in parse(path):
        p = peers[peer]
        p.count[call] += 1
        if call.startswith("sendto"):
            for typ, field, rel in msgs:
                if rel:
                    p.sent[field].append(t)
        elif call == "recvfrom":
            p.heard.append(t)
            for typ, field, rel in msgs:
                if typ == 0x12 and field not in p.acked:
                    p.acked[field] = t
                if rel:
                    p.got[field] += 1
                    if p.got[field] == 1:
                        if field < p.top:
                            p.late += 1
                        p.top = max(p.top, field)
    print(f"{path}: {sim or 'no simulated Internet'}")
    for peer, p in sorted(peers.items(), key=lambda kv: -sum(kv[1].count.values())):
        if sum(p.count.values()) < 3:
            continue
        sent = p.count["sendto"] + p.count["sendto dropped"]
        recv = p.count["recvfrom"] + p.count["recvfrom dropped"]
        print(f"  {peer}: sent {sent} ({p.count['sendto dropped']} dropped), "
              f"received {recv} ({p.count['recvfrom dropped']} dropped)")
        if p.sent:
            again = [s for s, ts in p.sent.items() if len(ts) > 1]
            most = max(len(ts) for ts in p.sent.values())
            waits = sorted(p.acked[s] - ts[0] for s, ts in p.sent.items() if s in p.acked and p.acked[s] >= ts[0])
            unacked = sum(1 for s in p.sent if s not in p.acked)
            line = f"    reliable sent: {len(p.sent)} sequences, {len(again)} resent (most sends of one: {most})"
            if waits:
                line += (f"; first send to ack: median {waits[len(waits) // 2] * 1000:.0f} ms,"
                         f" max {waits[-1] * 1000:.0f} ms")
            if unacked:
                line += f"; {unacked} never acked"
            print(line)
        if p.got:
            dup = sum(n - 1 for n in p.got.values())
            print(f"    reliable received: {len(p.got)} sequences, {dup} duplicates, {p.late} out of order")
        if len(p.heard) > 1:
            gap, at = max((b - a, a) for a, b in zip(p.heard, p.heard[1:]))
            print(f"    longest silence: {gap * 1000:.0f} ms (from {at:.1f} s)")


def main(argv):
    if len(argv) < 2:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    for path in argv[1:]:
        stats(path)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
