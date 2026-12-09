#!/usr/bin/env python3
"""One class's field offsets in the other release, from its methods (ROADMAP 10.4.5).

    python3 -I tools/re/variant_object.py <PT-BR exe> <other exe> <map.json> <type> [<from> <to>]

tools/re/variant_layout.py pairs [reg+X] with [reg+Y] in aligned instructions of
every function pair, whatever object the register holds, so a class's fields mix
with every other's. This keeps one class: its methods are the PT-BR substitutes
whose `this` is <type> (src/pxgame/pxgame.cpp and src/pxgame/subst/*.inc, the
wrappers `PUX_THISCALL s_0x...(<type>* ...`), and in each method pair the register
holding `this` is followed on both sides (ecx at the entry; a `mov r, <this>` copies
it; any other write to r, and a call for eax/ecx/edx, ends it; read straight through,
branches ignored). Only [this+X] against [this+Y] in aligned instructions count.

<type> may also be `vftable:<PT-BR address>` (e.g. vftable:0x43dbb0, the Vehicle): the
methods are then that vftable's slots in analysis/pickup-exe/inventory.json, for a
class whose substitutes take a void* (ROADMAP 10.5.1).

Prints, for each PT-BR offset in [<from>, <to>) (default all), the other release's
offsets with their counts and the number of methods; a line is marked when the most
frequent counterpart is not X. Standard library plus llvm-objdump (as variant_layout.py)."""
import difflib
import json
import os
import re
import sys
from collections import Counter, defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools", "re"))
import variant_layout as vl  # noqa: E402  (disasm, body, shape, MEM)

REGS = ("eax", "ebx", "ecx", "edx", "esi", "edi", "ebp")


def methods(typ):
    out = set()
    if typ.startswith("vftable:"):
        inv = json.load(open(os.path.join(ROOT, "analysis/pickup-exe/inventory.json")))
        want = int(typ.split(":", 1)[1], 16)
        for t in inv["vtables"]:
            if int(t["vtable"], 16) == want:
                out.update(int(a, 16) for a in t["slots"])
        return out
    pat = re.compile(r"PUX_THISCALL\s+(?:s_0x([0-9a-f]{6})|\w+_0x([0-9a-f]{6}))\w*\(\s*" + re.escape(typ) + r"\s*\*")
    paths = [os.path.join(ROOT, "src/pxgame/pxgame.cpp")]
    d = os.path.join(ROOT, "src/pxgame/subst")
    paths += [os.path.join(d, n) for n in sorted(os.listdir(d)) if n.endswith(".inc")]
    for p in paths:
        for m in pat.finditer(open(p, encoding="utf-8").read()):
            out.add(int(m.group(1) or m.group(2), 16))
    if typ == "Game":
        out.add(0x419980)  # the frame tick (a naked entry in pxgame.cpp)
    return out


def this_regs(ins):
    """for each instruction, the registers holding `this` before it runs"""
    cur, out = {"ecx"}, []
    for t in ins:
        out.append(set(cur))
        op, _, rest = t.partition(" ")
        args = [a.strip() for a in rest.split(",")] if rest else []
        if op == "call":
            cur -= {"eax", "ecx", "edx"}
            continue
        if op == "mov" and len(args) == 2 and args[0] in REGS and args[1] in REGS:
            if args[1] in cur:
                cur.add(args[0])
            else:
                cur.discard(args[0])
            continue
        if op in ("push", "cmp", "test") or op.startswith("j") or not args:
            continue
        if args[0] in REGS:  # written (mov, lea, xor, add, pop, ...)
            cur.discard(args[0])
    return out


def main():
    pt_exe, ot_exe, map_path, typ = sys.argv[1:5]
    lo = int(sys.argv[5], 16) if len(sys.argv) > 5 else 0
    hi = int(sys.argv[6], 16) if len(sys.argv) > 6 else 1 << 32
    m = json.load(open(map_path))
    want = methods(typ)
    pi, oi = vl.disasm(pt_exe), vl.disasm(ot_exe)
    pa, oa = [x[0] for x in pi], [x[0] for x in oi]
    moved = defaultdict(Counter)
    where = defaultdict(lambda: defaultdict(set))
    used = 0
    for f in m["functions"]:
        if not f.get("pt") or int(f["pt"], 16) not in want:
            continue
        used += 1
        p, o = int(f["pt"], 16), int(f["address"], 16)
        pb = vl.body(pi, pa, p, p + f["pt_size"])
        ob = vl.body(oi, oa, o, o + f["size"])
        pt_this, ot_this = this_regs(pb), this_regs(ob)
        sm = difflib.SequenceMatcher(None, [vl.shape(x) for x in pb], [vl.shape(x) for x in ob], autojunk=False)
        for tag, i1, i2, j1, j2 in sm.get_opcodes():
            if tag != "equal":
                continue
            for i, j in zip(range(i1, i2), range(j1, j2)):
                ma, mb = vl.MEM.findall(pb[i]), vl.MEM.findall(ob[j])
                if len(ma) != len(mb):
                    continue
                for x, y in zip(ma, mb):
                    if x[1] or y[1] or x[0] not in pt_this[i] or y[0] not in ot_this[j]:
                        continue
                    xv = int(x[3], 16) * (1 if x[2] == "+" else -1)
                    yv = int(y[3], 16) * (1 if y[2] == "+" else -1)
                    if lo <= xv < hi:
                        moved[xv][yv] += 1
                        where[xv][yv].add(f["pt"])
    print(f"{typ}: {len(want)} methods in the substitutes, {used} paired in the map")
    for x in sorted(moved):
        c = moved[x]
        top = c.most_common(1)[0][0]
        parts = ", ".join(f"0x{y:x} x{n} ({len(where[x][y])} fn)" for y, n in c.most_common())
        print(f"{'*' if top != x else ' '} 0x{x:x}: {parts}")


main()
