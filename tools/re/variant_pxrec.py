#!/usr/bin/env python3
"""What pxrec needs from another release's program, found from the variant maps
(ROADMAP 10.5.1, for 10.5.2: one kReleases entry in src/pxrec/pxrec.cpp).

    python3 -I tools/re/variant_pxrec.py <PT-BR exe> <other exe> <map.json> <data-map.json>
        <layouts.json>

The maps come from tools/re/variant_map.py and tools/re/variant_layout.py (e.g.
analysis/pue2-exe/). Prints, PT-BR's value against the other's:

  stamp, size    the PE time stamp kReleases picks a release by, and the file size
  import slots   by the import's name (Winsock by ordinal), as pxrec hooks them
  vftables       through data-map.json, then checked slot for slot: every PT-BR slot's
                 function must pair (map.json) with the other's slot; a slot that does not
                 is printed
  functions      through map.json; the vehicle update is the Vehicle vftable's slot 2
  tick_qpc       the frame tick's `call [QueryPerformanceCounter]` in the other's tick,
                 and the address after it (the return pxrec's QPC hook looks for)
  game, gears    the global game pointer through data-map.json; the gear table by its 16
                 bytes, searched in the other's image (must be one of a kind)
  game fields    every game-object offset pxrec reads, from tools/re/variant_object.py's
                 pairs of the Game methods (the `this` register followed)
  other fields   the car, player, level and body offsets pxrec reads, from layouts.json
                 (any register: seen in place, seen moved)
  object sizes   `push N` before each `call operator new` and the constructor called on
                 the result, paired through map.json: every class whose size differs

Reads the files by path only; standard library plus llvm-objdump (as variant_layout.py)."""
import json
import os
import re
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools", "re"))
import variant_layout as vl  # noqa: E402

# PT-BR's values, as in src/pxrec/pxrec.cpp kReleases[0]
IMPORTS = [
    ("ds_create", "dsound.dll", "#1"),
    ("qpc", "kernel32.dll", "QueryPerformanceCounter"),
    ("peek", "user32.dll", "PeekMessageA"),
    ("mci", "winmm.dll", "mciSendCommandA"),
    ("mixer_get", "winmm.dll", "mixerGetControlDetailsA"),
    ("mixer_controls", "winmm.dll", "mixerGetLineControlsA"),
    ("mixer_line", "winmm.dll", "mixerGetLineInfoA"),
    ("mixer_set", "winmm.dll", "mixerSetControlDetails"),
] + [(f"winsock[{i}]", "wsock32.dll", f"#{o}") for i, o in enumerate((2, 21, 23, 115, 20, 3, 17, 11, 10, 52, 51))]
VTABLES = [("UdpHost", 0x43d4ec), ("UdpClient", 0x43d504), ("IpxHost", 0x43d4a0), ("IpxClient", 0x43d4b8),
           ("ThunderRaceAI", 0x43d650), ("DemoAI", 0x43d6cc), ("DeliveryAI", 0x43d6f8), ("FormulaAI", 0x43d76c),
           ("PackageBody", 0x43da68), ("Vehicle", 0x43dbb0)]
FUNCS = [("msg_free", 0x401010), ("alloc (operator new)", 0x43c9b6), ("tick", 0x41ceb0),
         ("game log", 0x4147e0), ("sound update", 0x4088e0), ("buffer gone", 0x408850), ("quit", 0x42c8f0),
         ("Vehicle slot 4", 0x435ee0), ("Delivery enter", 0x405ac0), ("ranking", 0x41c7a0)]
GAME_PTR, GEARS = 0x44db60, 0x443a20
GAME_FIELDS = [0x294, 0x2a0, 0x2a4, 0x10e8, 0x1110, 0x1140, 0x116c, 0x1170, 0x1174, 0x1178,
               0x1228, 0x1230, 0x12b0, 0x12dc, 0x12e0]
OTHER_FIELDS = [("car", [0xf0, 0xf4, 0x100] + list(range(0x104, 0x134, 4)) + [0x1128, 0x112c, 0x1190]),
                ("player", [0x44, 0x48, 0x5c]), ("level", [0x140, 0x188, 0x1c4]),
                ("body", [0x58, 0x64, 0x114])]


class Image:
    def __init__(self, path):
        self.path = path
        self.d = d = open(path, "rb").read()
        pe = struct.unpack_from("<I", d, 0x3c)[0]
        self.stamp = struct.unpack_from("<I", d, pe + 8)[0]
        self.base = struct.unpack_from("<I", d, pe + 0x34)[0]
        nsec = struct.unpack_from("<H", d, pe + 6)[0]
        opt = struct.unpack_from("<H", d, pe + 20)[0]
        self.secs = []
        for i in range(nsec):
            o = pe + 24 + opt + 40 * i
            name = d[o:o + 8].rstrip(b"\0").decode()
            vs, va, rs, ra = struct.unpack_from("<IIII", d, o + 8)
            self.secs.append((name, self.base + va, vs, rs, ra))
        self.text = next(s for s in self.secs if s[0] == ".text")
        self.imports = {}
        o = self.off(self.base + struct.unpack_from("<I", d, pe + 0x80)[0])
        while True:
            ilt, _, _, name, iat = struct.unpack_from("<IIIII", d, o)
            if not name:
                break
            dll = d[self.off(self.base + name):].split(b"\0")[0].decode().lower()
            t = self.off(self.base + (ilt or iat))
            k = 0
            while True:
                e = struct.unpack_from("<I", d, t + 4 * k)[0]
                if not e:
                    break
                nm = f"#{e & 0xffff}" if e & 0x80000000 else d[self.off(self.base + e) + 2:].split(b"\0")[0].decode()
                self.imports[(dll, nm)] = self.base + iat + 4 * k
                k += 1
            o += 20

    def off(self, va):
        for _, sva, vs, rs, ra in self.secs:
            if sva <= va < sva + rs:
                return ra + va - sva
        return None

    def u32(self, va):
        o = self.off(va)
        return None if o is None else struct.unpack_from("<I", self.d, o)[0]

    def in_text(self, v):
        return self.text[1] <= v < self.text[1] + self.text[2]

    def slots(self, vt):
        out = []
        while True:
            v = self.u32(vt + 4 * len(out))
            if v is None or not self.in_text(v):
                return out
            out.append(v)


def h(v):
    return "-" if v is None else f"0x{v:x}"


def object_sizes(ins, alloc):
    """constructor -> the size pushed before `call alloc`, for `new` sites."""
    out = {}
    for i, (a, t) in enumerate(ins):
        if t != f"call 0x{alloc:x}":
            continue
        size = None
        for k in range(i - 1, max(i - 4, -1), -1):
            m = re.match(r"push (0x[0-9a-f]+|\d+)$", ins[k][1])
            if m:
                size = int(m.group(1), 0)
                break
        if size is None:
            continue
        for k in range(i + 1, min(i + 12, len(ins))):
            m = re.match(r"call 0x([0-9a-f]+)$", ins[k][1])
            if m:
                out.setdefault(int(m.group(1), 16), set()).add(size)
                break
    return out


def main():
    pt_path, ot_path, map_path, dmap_path, lay_path = sys.argv[1:6]
    pt, ot = Image(pt_path), Image(ot_path)
    m = json.load(open(map_path))
    fmap = {int(f["pt"], 16): int(f["address"], 16) for f in m["functions"] if f.get("pt")}
    dmap = {int(a["pt"], 16): int(a["other"][0]["address"], 16) for a in json.load(open(dmap_path))["addresses"]}

    print(f"{'':24} {'PT-BR':>12} {'other':>12}")
    print(f"{'PE time stamp':24} {h(pt.stamp):>12} {h(ot.stamp):>12}")
    print(f"{'file size':24} {len(pt.d):>12} {len(ot.d):>12}")

    print("\nimport slots")
    for key, dll, nm in IMPORTS:
        print(f"  {key:22} {h(pt.imports.get((dll, nm))):>12} {h(ot.imports.get((dll, nm))):>12}   {dll}!{nm}")

    print("\nvftables (checked slot for slot)")
    vts = {}
    for name, vt in VTABLES:
        o = dmap.get(vt)
        vts[name] = o
        ps, os_ = pt.slots(vt), ot.slots(o) if o else []
        bad = [i for i, f in enumerate(ps) if i >= len(os_) or fmap.get(f) != os_[i]]
        note = f"{len(ps)} slots, all paired" if not bad and len(ps) == len(os_) else \
            f"{len(ps)}/{len(os_)} slots; unpaired: " + ", ".join(
                f"{i} (0x{ps[i]:x} -> {h(fmap.get(ps[i]))}, other {h(os_[i] if i < len(os_) else None)})" for i in bad)
        print(f"  {name:22} {h(vt):>12} {h(o):>12}   {note}")

    print("\nfunctions")
    for name, a in FUNCS:
        print(f"  {name:22} {h(a):>12} {h(fmap.get(a)):>12}")
    upd = ot.slots(vts["Vehicle"])[2] if vts["Vehicle"] else None
    print(f"  {'vehicle update (slot 2)':22} {h(pt.slots(0x43dbb0)[2]):>12} {h(upd):>12}")

    pi, oi = vl.disasm(pt_path), vl.disasm(ot_path)

    def qpc_return(ins, image, tick):
        slot = image.imports[("kernel32.dll", "QueryPerformanceCounter")]
        for k, (a, t) in enumerate(ins):
            if a >= tick and t == f"call dword ptr [0x{slot:x}]":
                return ins[k + 1][0]
            if a >= tick and t.startswith("ret"):
                return None
        return None
    print(f"  {'tick_qpc (QPC return)':22} {h(qpc_return(pi, pt, 0x41ceb0)):>12} "
          f"{h(qpc_return(oi, ot, fmap[0x41ceb0])):>12}")

    print("\ndata")
    print(f"  {'game pointer':22} {h(GAME_PTR):>12} {h(dmap.get(GAME_PTR)):>12}")
    gb = pt.d[pt.off(GEARS):pt.off(GEARS) + 16]
    hits = [m_.start() for m_ in re.finditer(re.escape(gb), ot.d)]
    gva = []
    for off in hits:
        for _, sva, vs, rs, ra in ot.secs:
            if ra <= off < ra + rs:
                gva.append(sva + off - ra)
    print(f"  {'gear table (16 bytes)':22} {h(GEARS):>12} {', '.join(h(v) for v in gva) or '-':>12}"
          f"   {'one of a kind' if len(gva) == 1 else f'{len(gva)} hits'}")

    print("\ngame-object fields pxrec reads (tools/re/variant_object.py, Game methods)")
    r = subprocess.run([sys.executable, "-I", os.path.join(ROOT, "tools/re/variant_object.py"),
                        pt_path, ot_path, map_path, "Game"], capture_output=True, text=True, check=True)
    seen = {}
    for line in r.stdout.splitlines():
        mm = re.match(r"[ *] 0x([0-9a-f]+): (.*)$", line)
        if mm:
            seen[int(mm.group(1), 16)] = mm.group(2)
    for x in GAME_FIELDS:
        print(f"  +0x{x:<6x} {seen.get(x, 'not seen')}")

    print("\nother fields pxrec reads (layouts.json, any register: in place / moved)")
    lay = json.load(open(lay_path))
    moved = {int(e["pt"], 16): e["other"] for e in lay["offsets"]}
    unmoved = {int(k, 16): v for k, v in lay["unmoved"].items()}
    for obj, offs in OTHER_FIELDS:
        parts = []
        for x in offs:
            if x in unmoved:
                parts.append(f"+0x{x:x} {unmoved[x]}/0")
            elif x in moved:
                same = sum(o["count"] for o in moved[x] if int(o["offset"], 16) == x)
                parts.append(f"+0x{x:x} {same}/{sum(o['count'] for o in moved[x]) - same}")
            else:
                parts.append(f"+0x{x:x} -")
        print(f"  {obj}: " + ", ".join(parts))

    print("\nobject sizes that differ (constructor PT-BR -> other: size PT-BR, other)")
    ps = object_sizes(pi, 0x43c9b6)
    os_ = object_sizes(oi, fmap[0x43c9b6])
    same = 0
    for ctor, sizes in sorted(ps.items()):
        o = fmap.get(ctor)
        osz = os_.get(o) if o else None
        if osz == sizes:
            same += 1
            continue
        print(f"  0x{ctor:x} -> {h(o)}: {', '.join(hex(s) for s in sorted(sizes))}; "
              f"{', '.join(hex(s) for s in sorted(osz)) if osz else 'no new site'}")
    rev = {v: k for k, v in fmap.items()}
    for ctor, sizes in sorted(os_.items()):
        if ctor not in rev or rev[ctor] not in ps:
            print(f"  other only: {h(rev.get(ctor))} -> 0x{ctor:x}: {', '.join(hex(s) for s in sorted(sizes))}")
    print(f"  ({same} constructors the same size in both)")


main()
