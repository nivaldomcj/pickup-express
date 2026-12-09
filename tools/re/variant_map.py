"""Map the functions of another release's program onto the PT-BR Pickup.exe's (ROADMAP
10.4.1): for each function of the other program, its PT-BR counterpart, how the pair was
found, and how alike the two are.

usage:
  python3 -I tools/re/variant_map.py <PT-BR exe> <PT-BR inventory.json> <other exe>
      <other inventory.json> <repo> [<out map.json>]

The inventories come from tools/re/exe_inventory.py (PT-BR: analysis/pickup-exe/
inventory.json, which also gives each function's area and purpose). <repo> is read for
the port's names (src/game, `name_0x4xxxxx`). Pairs are found in this order:

  bytes      the same code with call offsets and image addresses masked, one of a kind
             on each side
  vtable     the same slot of a vtable already paired (vtables are paired by the slots
             already paired, or by their order)
  calls      the n-th direct call of a paired function, when both call the same number
             of functions (or aligned on the calls already paired)
  strings    the same set of referenced strings, one of a kind on each side
  position   between two paired neighbours with as many functions unpaired on each side
             (the link order is the source order)
  near       between two paired neighbours, the most alike unpaired functions (masked
             bytes at least 60 % alike); least sure

Pairs found through vtables, calls or strings need sizes within 60 % of each other.

and graded:

  identical  masked bytes equal
  shifted    same length, at least 80 % of the bytes equal: offsets or constants moved,
             most likely the same logic (check against the assembly)
  changed    the rest

Reads the files by path only; standard library."""
import difflib
import json
import os
import re
import struct
import sys
from collections import Counter, defaultdict


def sections(d):
    pe = struct.unpack_from("<I", d, 0x3c)[0]
    base = struct.unpack_from("<I", d, pe + 0x34)[0]
    nsec = struct.unpack_from("<H", d, pe + 6)[0]
    opt = struct.unpack_from("<H", d, pe + 20)[0]
    out = {}
    for i in range(nsec):
        o = pe + 24 + opt + 40 * i
        name = d[o:o + 8].rstrip(b"\0").decode()
        vs, va, rs, ra = struct.unpack_from("<IIII", d, o + 8)
        out[name] = (base + va, d[ra:ra + min(vs, rs)] + b"\0" * max(0, vs - rs))
    return out


class Exe:
    def __init__(self, path, inv_path):
        self.secs = sections(open(path, "rb").read())
        self.tva, self.text = self.secs[".text"]
        inv = json.load(open(inv_path))
        self.inv = inv
        self.funcs = {int(f["address"], 16): f for f in inv["functions"]}
        self.starts = sorted(self.funcs)
        self.vtables = [[int(s, 16) for s in t["slots"]] for t in inv["vtables"]]
        self.vt_addr = [int(t["vtable"], 16) for t in inv["vtables"]]
        self.code = {}
        self.masked = {}
        for s, f in self.funcs.items():
            c = self.text[s - self.tva:s - self.tva + f["size"]]
            n = len(c)
            while n > 1 and c[n - 1] in (0xCC, 0x90):
                n -= 1
            c = c[:n]
            self.code[s] = c
            self.masked[s] = mask(c)
        self.calls = {s: self._calls(s) for s in self.funcs}
        self.strings = {s: self._strings(s) for s in self.funcs}

    def _calls(self, s):
        c = self.code[s]
        out = []
        for i in range(len(c) - 4):
            if c[i] == 0xE8:
                t = (s + i + 5 + struct.unpack_from("<i", c, i + 1)[0]) & 0xffffffff
                if t in self.funcs:
                    out.append(t)
        return out

    def string_at(self, a):
        for name in (".rdata", ".data"):
            va, data = self.secs[name]
            if va <= a < va + len(data):
                o = a - va
                e = data.find(b"\0", o)
                if e - o >= 4 and all(32 <= ch < 127 or ch in (9, 10, 13) or ch >= 0xc0 for ch in data[o:e]):
                    return data[o:e]
        return None

    def _strings(self, s):
        c = self.code[s]
        out = set()
        for i in range(len(c) - 3):
            v = struct.unpack_from("<I", c, i)[0]
            if 0x430000 <= v < 0x460000:
                st = self.string_at(v)
                if st:
                    out.add(st)
        return frozenset(out)


def mask(c):
    m = bytearray(c)
    i = 0
    while i < len(c):
        if c[i] in (0xE8, 0xE9) and i + 5 <= len(c):
            m[i + 1:i + 5] = b"\0\0\0\0"
            i += 5
            continue
        i += 1
    for i in range(len(c) - 3):
        if 0x400000 <= struct.unpack_from("<I", c, i)[0] < 0x460000:
            m[i:i + 4] = b"\0\0\0\0"
    return bytes(m)


def port_names(repo):
    names = defaultdict(set)
    rx = re.compile(r"\b([A-Za-z][A-Za-z0-9_]*?)_(0x4[0-4][0-9a-f]{4})\b")
    for root, _, files in os.walk(os.path.join(repo, "src/game")):
        for fn in files:
            if fn.endswith((".h", ".cpp", ".def")):
                for m in rx.finditer(open(os.path.join(root, fn), encoding="utf-8", errors="replace").read()):
                    if not m.group(1).startswith("fn"):
                        names[int(m.group(2), 16)].add(f"{m.group(1)}_{m.group(2)}")
    return names


def main():
    pt = Exe(sys.argv[1], sys.argv[2])
    ot = Exe(sys.argv[3], sys.argv[4])
    repo = sys.argv[5]
    out_path = sys.argv[6] if len(sys.argv) > 6 else None
    pair = {}   # other -> pt
    back = {}   # pt -> other
    how = {}

    def link(o, p, h):
        if o in pair or p in back:
            return False
        # a pair found through others must be of a like size (a function that grew or
        # shrank by half is paired only on its own code)
        so, sp = ot.funcs[o]["size"], pt.funcs[p]["size"]
        if h in ("vtable", "calls", "strings") and max(so, sp) > 16 and min(so, sp) / max(so, sp) < 0.6:
            return False
        pair[o], back[p], how[o] = p, o, h
        return True

    # bytes
    by_pt = defaultdict(list)
    for p, m in pt.masked.items():
        by_pt[m].append(p)
    by_ot = defaultdict(list)
    for o, m in ot.masked.items():
        by_ot[m].append(o)
    for m, os_ in by_ot.items():
        ps = by_pt.get(m, [])
        if len(os_) == 1 and len(ps) == 1 and len(m) >= 8:
            link(os_[0], ps[0], "bytes")

    def propagate():
        changed = True
        while changed:
            changed = False
            # vtables: pair by the slots already paired
            vt_pair = {}
            for i, ov in enumerate(ot.vtables):
                votes = Counter()
                for o in ov:
                    if o in pair:
                        for j, pv in enumerate(pt.vtables):
                            if pair[o] in pv:
                                votes[j] += 1
                if votes:
                    # a tie (two vtables alike but for one slot, e.g. two classes'
                    # scalar deleting destructors) goes to the vtable at the nearer
                    # place in the order (PUE2's NetHost/NetClient, 10.5.1)
                    vt_pair[i] = min(votes, key=lambda j: (-votes[j], abs(j - i)))
            for i, j in vt_pair.items():
                ov, pv = ot.vtables[i], pt.vtables[j]
                if len(ov) == len(pv):
                    for o, p in zip(ov, pv):
                        if o != p and ov.count(o) == 1 and pv.count(p) == 1:
                            changed |= link(o, p, "vtable")
            # calls
            for o in list(pair):
                p = pair[o]
                oc, pc = ot.calls[o], pt.calls[p]
                if len(oc) == len(pc):
                    for a, b in zip(oc, pc):
                        changed |= link(a, b, "calls")
                else:
                    sm = difflib.SequenceMatcher(None, [pair.get(a, -a) for a in oc], pc, autojunk=False)
                    for tag, i1, i2, j1, j2 in sm.get_opcodes():
                        if tag == "replace" and i2 - i1 == j2 - j1:
                            for a, b in zip(oc[i1:i2], pc[j1:j2]):
                                changed |= link(a, b, "calls")

    propagate()
    # strings
    s_pt = defaultdict(list)
    for p, s in pt.strings.items():
        if s and p not in back:
            s_pt[s].append(p)
    s_ot = defaultdict(list)
    for o, s in ot.strings.items():
        if s and o not in pair:
            s_ot[s].append(o)
    for s, os_ in s_ot.items():
        if len(os_) == 1 and len(s_pt.get(s, [])) == 1:
            link(os_[0], s_pt[s][0], "strings")
    propagate()
    # position
    while True:
        n = 0
        anchors = sorted(pair)
        for a, b in zip([None] + anchors, anchors + [None]):
            olo = a if a is not None else -1
            ohi = b if b is not None else 1 << 32
            plo = pair[a] if a is not None else -1
            phi = pair[b] if b is not None else 1 << 32
            if plo >= phi:
                continue
            og = [o for o in ot.starts if olo < o < ohi and o not in pair]
            pg = [p for p in pt.starts if plo < p < phi and p not in back]
            if og and len(og) == len(pg):
                for o, p in zip(og, pg):
                    n += link(o, p, "position")
        propagate()
        if not n:
            break
    # near: in a gap with unequal counts, the most alike unpaired functions (masked bytes,
    # at least 60 %), best first
    anchors = sorted(pair)
    for a, b in zip([None] + anchors, anchors + [None]):
        olo = a if a is not None else -1
        ohi = b if b is not None else 1 << 32
        plo = pair[a] if a is not None else -1
        phi = pair[b] if b is not None else 1 << 32
        og = [o for o in ot.starts if olo < o < ohi and o not in pair]
        pg = [p for p in pt.starts if plo < p < phi and p not in back]
        cand = []
        for o in og:
            for p in pg:
                mo, mp = ot.masked[o], pt.masked[p]
                if min(len(mo), len(mp)) / max(len(mo), len(mp)) >= 0.6:
                    r = difflib.SequenceMatcher(None, mo, mp, autojunk=False).ratio()
                    if r >= 0.6:
                        cand.append((r, o, p))
        for r, o, p in sorted(cand, reverse=True):
            link(o, p, "near")
    propagate()

    names = port_names(repo)
    pt_inv = {int(f["address"], 16): f for f in pt.inv["functions"]}
    rows = []
    grade_n = Counter()
    grade_b = Counter()
    for o in ot.starts:
        f = ot.funcs[o]
        r = {"address": hex(o), "size": f["size"], "source": f["source"]}
        if o in pair:
            p = pair[o]
            mo, mp = ot.masked[o], pt.masked[p]
            if mo == mp:
                g, ratio = "identical", 1.0
            else:
                if len(mo) == len(mp):
                    ratio = sum(x == y for x, y in zip(mo, mp)) / len(mo)
                else:
                    ratio = difflib.SequenceMatcher(None, mo, mp, autojunk=len(mo) * len(mp) >= 4e7).ratio()
                g = "shifted" if len(mo) == len(mp) and ratio >= 0.8 else "changed"
            pf = pt_inv.get(p, {})
            r.update({"pt": hex(p), "pt_size": pt.funcs[p]["size"], "found_by": how[o], "grade": g,
                      "similarity": round(ratio, 3), "area": pf.get("area"), "purpose": pf.get("purpose"),
                      "port": sorted(names.get(p, ())) or None})
        else:
            g = "only here"
            r.update({"pt": None, "grade": g})
        grade_n[g] += 1
        grade_b[g] += f["size"]
        rows.append(r)
    pt_only = [{"pt": hex(p), "size": pt.funcs[p]["size"], "area": pt_inv.get(p, {}).get("area"),
                "purpose": pt_inv.get(p, {}).get("purpose"), "port": sorted(names.get(p, ())) or None}
               for p in pt.starts if p not in back]
    total = sum(f["size"] for f in ot.funcs.values())
    print(f"{len(ot.starts)} functions ({total} bytes) against PT-BR's {len(pt.starts)}")
    for g in ("identical", "shifted", "changed", "only here"):
        print(f"  {g:10} {grade_n[g]:4} functions, {100 * grade_b[g] / total:5.1f} % of the bytes")
    print("  found by: " + ", ".join(f"{k} {v}" for k, v in Counter(how.values()).most_common()))
    print(f"  PT-BR functions with no counterpart: {len(pt_only)} ({sum(x['size'] for x in pt_only)} bytes)")
    ported = [r for r in rows if r.get("port")]
    print(f"  paired with a ported PT-BR function: {len(ported)}; of them identical "
          f"{sum(r['grade'] == 'identical' for r in ported)}, shifted {sum(r['grade'] == 'shifted' for r in ported)}, "
          f"changed {sum(r['grade'] == 'changed' for r in ported)}")
    if out_path:
        json.dump({"pt_target": pt.inv["target"], "target": ot.inv["target"], "generated_by": "tools/re/variant_map.py",
                   "functions": rows, "pt_only": pt_only}, open(out_path, "w"), indent=1)


main()
