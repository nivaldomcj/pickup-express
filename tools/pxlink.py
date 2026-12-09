#!/usr/bin/env python3
"""Read pxrec's link logs (pxlink.log, PXNETLOG=1: src/pxrec, docs/dev/replay.md).

    python3 -I tools/pxlink.py sends <recorded pxlink.log | recording.pxr> <replay pxlink.log>
        the game's sends compared frame by frame (poll): the frames whose number of sends
        differs, then per link, link message type, game message type and size, how many
        were sent and which byte offsets of the link payload differ. The recorded side may
        be the recording itself: its sends (R_NETSEND records) at their poll (the keyboard
        reads before them), which gives the recording's pxlink.log send lines exactly
        (checked on PUE2's net1 host, 187,774 lines) when that log is gone

pxrec's own count ("N sends compared, M differ") compares the sends in order, so one
send missing makes every later one differ; this pairs them within each frame instead,
so a missing message shows as a frame, and stack leftovers as a few offsets
(docs/game/network-protocol.md).

A line is "<poll> L<link> <recv|send> <type> <size> <flag> <peer> = <result>: <hex>"; for
link message 0x36 the payload is the game message (+0x8 its type). Reads the files by
path only; standard library only.
"""
import collections
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pxr import devices, records  # noqa: E402

R_DIDATA, R_NETSEND = 6, 24


def pxr_sends(path):
    """sends() from a recording: its R_NETSEND records (NetMsg {type u32, size u32, flag u8,
    peer u32} then the bytes; device = the link) at the poll pxrec logs them with."""
    out = collections.defaultdict(list)
    keyboard = {d for d, name in devices(path).items() if name == "keyboard"}
    poll = 0
    for kind, dev, _value, payload in records(path):
        if kind == R_DIDATA and dev in keyboard:
            poll += 1
        elif kind == R_NETSEND:
            msg_type = struct.unpack_from("<I", payload)[0]
            out[poll].append(("L%d" % dev, "%x" % msg_type, bytes(payload[13:])))
    return out


def sends(path):
    """Per poll, the send lines in order: (link, link type, payload bytes)."""
    if path.endswith(".pxr"):
        return pxr_sends(path)
    out = collections.defaultdict(list)
    with open(path, encoding="latin-1") as f:
        for line in f:
            field = line.split()
            if len(field) < 4 or field[2] != "send":
                continue
            data = line.split(":", 1)[1].strip() if ":" in line else ""
            out[int(field[0])].append((field[1], field[3], bytes.fromhex(data) if data else b""))
    return out


def ranges(offsets):
    """Sorted offsets as hex ranges: "12 24-26"."""
    spans = []
    for i in sorted(offsets):
        if spans and i == spans[-1][1] + 1:
            spans[-1][1] = i
        else:
            spans.append([i, i])
    return " ".join("%x-%x" % (a, b) if a != b else "%x" % a for a, b in spans)


def compare_sends(rec_path, rep_path):
    a, b = sends(rec_path), sends(rep_path)
    offsets = collections.defaultdict(collections.Counter)
    count, differ = collections.Counter(), collections.Counter()
    frames, mismatched = [], 0
    for poll in sorted(set(a) | set(b)):
        x, y = a.get(poll, []), b.get(poll, [])
        if len(x) != len(y):
            frames.append((poll, len(x), len(y)))
        for m, n in zip(x, y):
            if m[:2] != n[:2] or len(m[2]) != len(n[2]):
                mismatched += 1
                continue
            game = int.from_bytes(m[2][8:12], "little") if len(m[2]) >= 12 else -1
            key = (m[0], m[1], game, len(m[2]))
            count[key] += 1
            d = [i for i in range(len(m[2])) if m[2][i] != n[2][i]]
            if d:
                differ[key] += 1
                for i in d:
                    offsets[key][i] += 1
    total_a = sum(len(v) for v in a.values())
    total_b = sum(len(v) for v in b.values())
    print("sends: %d recorded, %d replayed" % (total_a, total_b))
    print("frames with another number of sends: %d" % len(frames))
    for poll, n, m in frames[:20]:
        print("  poll %d: %d recorded, %d replayed" % (poll, n, m))
    print("pairs of another link, type or size: %d" % mismatched)
    for key in sorted(count, key=lambda k: (k[2], k[0])):
        link, ltype, game, size = key
        what = "msg %x" % game if game >= 0 else "-"
        print("%s type %s %s size %d: %d sent, %d differ%s" % (link, ltype, what, size, count[key], differ[key],
                                                              "; offsets " + ranges(offsets[key]) if differ[key] else ""))


def main(argv):
    if len(argv) == 4 and argv[1] == "sends":
        compare_sends(argv[2], argv[3])
        return 0
    print(__doc__.strip(), file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
