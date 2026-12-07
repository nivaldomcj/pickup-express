#!/usr/bin/env python3
"""Read pxrec recordings (src/pxrec, docs/dev/replay.md).

    python3 -I tools/pxr.py summary <file.pxr>      record counts, bodies, devices
    python3 -I tools/pxr.py keys <file.pxr>         keyboard events with their frame
    python3 -I tools/pxr.py bodies <file.pxr> [n]   the first n states of every body
    python3 -I tools/pxr.py diff <a.pxr> <b.pxr>    first step that differs, overall and per body
    python3 -I tools/pxr.py snaps <file.pxr>        vehicle snapshots (PXSNAP)
    python3 -I tools/pxr.py callers rand|qpc|tick <a.pxr> [b.pxr]
                                                    calls per caller (recorded since 2026-12-02);
                                                    with b, side by side and the first call
                                                    whose caller differs

A recording is "PXR1" then records: type (u8), device (u8), payload size
(u16), value (u32), payload. A body state (type 8) is dt then the CcODE state
floats: position (3), quaternion (4), momentum (3), angular momentum (3) for a
CcRigidBody. Reads the files by path only; standard library only.
"""
import struct
import sys

NAMES = {1: "QPC", 2: "QPF", 3: "TICK", 4: "TIME", 5: "SRAND", 6: "DIDATA", 7: "DISTATE", 8: "ODE", 9: "DEVICE",
         10: "FORCE", 11: "VEHIN", 12: "RAND", 13: "AIEXTRA", 14: "VEHPRE", 15: "VEHPOST", 16: "MEM", 17: "ROOMS", 18: "WIN",
         19: "DSSTATUS", 20: "DSCREATE"}
KEYBOARD = bytes.fromhex("612b1d6fa0d5cf11bfc7444553540000")
MOUSE = bytes.fromhex("602b1d6fa0d5cf11bfc7444553540000")


def records(path):
    data = open(path, "rb").read()
    if data[:4] != b"PXR1":
        sys.exit(f"{path}: not a pxrec recording")
    pos = 4
    while pos + 8 <= len(data):
        t, dev, size, value = struct.unpack_from("<BBHI", data, pos)
        pos += 8
        yield t, dev, value, data[pos:pos + size]
        pos += size


def devices(path):
    names = {}
    for t, dev, value, p in records(path):
        if t == 9:
            names[dev] = "keyboard" if p == KEYBOARD else "mouse" if p == MOUSE else p.hex()
    return names


def summary(path):
    counts, bodies, steps = {}, {}, 0
    for t, dev, value, p in records(path):
        counts[t] = counts.get(t, 0) + 1
        if t == 8:
            bodies[value] = bodies.get(value, 0) + 1
            steps += 1
    for t in sorted(counts):
        print(f"{NAMES.get(t, t):8} {counts[t]:9}")
    print("devices:", devices(path))
    print(f"bodies: {len(bodies)}")
    for b, n in sorted(bodies.items(), key=lambda kv: -kv[1]):
        print(f"  {b:08x} {n:7} steps")


CALLER_AT = {"rand": (12, 0), "qpc": (1, 8), "tick": (3, 0)}  # record type, caller's offset in the payload


def calls_of(kind, path):
    """(caller or None, value, physics steps so far) per record of that kind."""
    rtype, at = CALLER_AT[kind]
    calls, steps = [], 0
    for t, dev, value, p in records(path):
        if t == 8:
            steps += 1
        elif t == rtype:
            calls.append((struct.unpack_from("<I", p, at)[0] if len(p) >= at + 4 else None, value, steps))
    return calls


def callers(kind, a, b=None):
    runs = [calls_of(kind, a)] + ([calls_of(kind, b)] if b else [])
    counts = [{} for _ in runs]
    for run, c in zip(runs, counts):
        for caller, _, _ in run:
            c[caller] = c.get(caller, 0) + 1
    print("caller    " + " ".join(f"{len(r):9}" for r in runs))
    for caller in sorted(set().union(*counts), key=lambda k: -1 if k is None else k):
        name = "none    " if caller is None else f"{caller:08x}"
        marks = "" if len(runs) == 1 or counts[0].get(caller, 0) == counts[1].get(caller, 0) else "  *"
        print(name + "  " + " ".join(f"{c.get(caller, 0):9}" for c in counts) + marks)
    if b:
        for i, (x, y) in enumerate(zip(*runs)):
            if x[0] != y[0]:
                print(f"first different caller: call {i + 1} (after {x[2]} / {y[2]} steps): "
                      f"{x[0] or 0:08x} / {y[0] or 0:08x}")
                break
        else:
            print("callers identical over the shorter run")


def keys(path):
    names = devices(path)
    kbd = [d for d, n in names.items() if n == "keyboard"]
    frame = 0
    for t, dev, value, p in records(path):
        if t == 6 and dev in kbd:
            for i in range(0, len(p) - 15, 16):
                ofs, data, stamp, seq = struct.unpack_from("<IIII", p, i)
                print(f"frame {frame:6}  DIK {ofs:#04x} {'down' if data & 0x80 else 'up  '}  t={stamp}")
            frame += 1


def body_states(path):
    for t, dev, value, p in records(path):
        if t == 8:
            yield value, struct.unpack(f"<{len(p) // 4}f", p)


def bodies(path, n):
    seen = {}
    for b, s in body_states(path):
        k = seen.get(b, 0)
        if k < n:
            print(f"{b:08x} step {k:4} dt {s[0]:.4f} pos ({s[1]:.4f}, {s[2]:.4f}, {s[3]:.4f}) p ({s[8]:.2f}, {s[9]:.2f}, {s[10]:.2f})")
        seen[b] = k + 1


def per_body(path):
    """Each body's states in order (bodies keyed by their order of appearance)."""
    order, states = [], {}
    for t, dev, value, p in records(path):
        if t == 8:
            if value not in states:
                order.append(value)
                states[value] = []
            states[value].append(p)
    return [(b, states[b]) for b in order]


def diff(a, b):
    """First differing step overall, then per body (matched by order of appearance:
    the addresses can differ between runs), with the position error there."""
    ra = [r for r in records(a) if r[0] == 8]
    rb = [r for r in records(b) if r[0] == 8]
    bad = 0
    for i, (x, y) in enumerate(zip(ra, rb)):
        if x[3] != y[3]:
            print(f"step {i}: body {x[2]:08x} vs {y[2]:08x} differs")
            bad = 1
            break
    if not bad:
        print(f"{min(len(ra), len(rb))} steps identical ({len(ra)} vs {len(rb)})")
    for k, ((ba, sa), (bb, sb)) in enumerate(zip(per_body(a), per_body(b))):
        first = next((i for i, (x, y) in enumerate(zip(sa, sb)) if x != y), None)
        if first is None:
            print(f"  body {k} ({ba:08x} / {bb:08x}): {min(len(sa), len(sb))} steps identical")
            continue
        pa = struct.unpack_from("<4f", sa[first])
        pb = struct.unpack_from("<4f", sb[first])
        err = sum((pa[i] - pb[i]) ** 2 for i in (1, 2, 3)) ** 0.5
        print(f"  body {k} ({ba:08x} / {bb:08x}): first difference at its step {first} of {min(len(sa), len(sb))}, position error {err:.3g} m")
    return bad


MEM_TAGS = {1: "wheel", 2: "object", 3: "driver", 4: "game", 5: "level", 6: "record", 7: "pump (CcSrtNode)",
            8: "pump node", 9: "gears"}


def snaps(path):
    cars, mem, rooms, updates = {}, {}, [], 0
    for t, dev, value, p in records(path):
        if t == 14:
            cars[value] = cars.get(value, 0) + 1
            updates += 1
        elif t == 16:
            name = MEM_TAGS.get(dev & 0x7F, dev) + (" (after)" if dev & 0x80 else "")
            n, size = mem.get(name, (0, set()))
            size.add(len(p))
            mem[name] = (n + 1, size)
        elif t == 17:
            rooms = [struct.unpack_from("<II", p, 8 * i) for i in range(value)]
    print(f"{updates} vehicle updates")
    for c, n in sorted(cars.items()):
        print(f"  car {c:08x}: {n}")
    for name, (n, size) in sorted(mem.items()):
        print(f"  {name:18} {n:8} records, sizes {sorted(size)}")
    print(f"rooms: {len(rooms)}" + (f" (world {rooms[0][0]:08x}, ref {rooms[0][1]})" if rooms else ""))


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    cmd = sys.argv[1]
    if cmd == "summary":
        summary(sys.argv[2])
    elif cmd == "keys":
        keys(sys.argv[2])
    elif cmd == "bodies":
        bodies(sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else 5)
    elif cmd == "snaps":
        snaps(sys.argv[2])
    elif cmd == "callers":
        callers(sys.argv[2], sys.argv[3], sys.argv[4] if len(sys.argv) > 4 else None)
    elif cmd == "diff":
        sys.exit(diff(sys.argv[2], sys.argv[3]))
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
