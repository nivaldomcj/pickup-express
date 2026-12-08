#!/usr/bin/env python3
"""Triage of PT-BR/PUE1 function pairs for review (ROADMAP 10.4.5, docs/port/pue1.md).

    python3 -I tools/re/pue1_review.py <PT-BR exe> <PUE1 exe> <map.json> <PUE1 address>...

For each pair: the instructions of both, registers masked (R), image addresses
masked (ADDR), compared as multisets, so the order the compiler chose and its
register allocation drop out. An offset [R+Y] on PUE1's side matches PT-BR's
[R+X] when Y == X or Y is the game object's field X moved by the layout
(tools/re/pue1_game_offsets.py: layout() and layout_low()). What is left on
either side is printed: an empty residue means the same operations, the
compiler's order apart (still to be read where an x87 sequence is involved:
its order changes results). Standard library plus llvm-objdump."""
import json
import os
import re
import sys
from collections import Counter

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools", "re"))
import variant_layout as vl  # noqa: E402

src = open(os.path.join(ROOT, "tools/re/pue1_game_offsets.py")).read().split("\ndef main_low")[0]
ns = {"__file__": os.path.join(ROOT, "tools/re/pue1_game_offsets.py")}
exec(src, ns)
LAY, LAY_LOW = ns["layout"], ns["layout_low"]
REG = re.compile(r"\b(e?[abcd]x|e?[sd]i|e?bp|[abcd][lh]|st\(\d\)|st)\b")
OFF = re.compile(r"\[(R(?: \+ R(?:\*\d)?)?) ([+-]) (0x[0-9a-f]+)\]")


def norm(t):
    t = re.sub(r"0x4[0-4][0-9a-f]{4}\b", "ADDR", t)
    if t.startswith("j") or t.startswith("call"):
        return t.split(" ")[0] + (" ADDR" if "ADDR" in t else " " + t.split(" ", 1)[1] if " " in t else "")
    return REG.sub("R", t)


def moved(x):
    """the PUE1 offsets PT-BR's x may have become (x itself included)"""
    out = {x}
    if 0x11a0 <= x < 0x1698 and LAY(x) is not None:
        out.add(LAY(x))
    if 0x23 <= x < 0xd4 and LAY_LOW(x) is not None:
        out.add(LAY_LOW(x))
    if x in (0x12f7, 0x12f8, 0x12f9):  # the debug flags: PUE1 has no location display
        out.add(x - 0x11)
    return out


def main():
    pt_exe, ot_exe, map_path = sys.argv[1:4]
    want = [int(a, 16) for a in sys.argv[4:]]
    m = json.load(open(map_path))
    by = {int(e["address"], 16): e for e in m["functions"]}
    pi, oi = vl.disasm(pt_exe), vl.disasm(ot_exe)
    pa, oa = [x[0] for x in pi], [x[0] for x in oi]
    for a in want:
        e = by.get(a)
        if not e or not e.get("pt"):
            print(f"0x{a:x}: no PT-BR counterpart")
            continue
        p = int(e["pt"], 16)
        pb = [norm(t) for t in vl.body(pi, pa, p, p + e["pt_size"]) if t not in ("nop", "int3")]
        ob = [norm(t) for t in vl.body(oi, oa, a, a + e["size"]) if t not in ("nop", "int3")]
        pc, oc = Counter(pb), Counter(ob)
        common = pc & oc
        pr, orr = pc - common, oc - common
        # match the remaining by moved offsets
        for t in list(pr.elements()):
            mo = OFF.search(t)
            if not mo:
                continue
            x = int(mo.group(3), 16) * (1 if mo.group(2) == "+" else -1)
            for y in sorted(moved(x) - {x}):
                u = t[: mo.start(3)] + f"0x{y:x}" + t[mo.end(3):]
                if orr[u] > 0:
                    orr[u] -= 1
                    pr[t] -= 1
                    break
        pr, orr = +pr, +orr
        verdict = "same operations" if not pr and not orr else f"{sum(pr.values())} PT-BR / {sum(orr.values())} PUE1 left"
        print(f"0x{a:x} (PT-BR {e['pt']}, {e['grade']}): {verdict}")
        if pr or orr:
            for t, n in sorted(pr.items()):
                print(f"    - {t}" + (f"  x{n}" if n > 1 else ""))
            for t, n in sorted(orr.items()):
                print(f"    + {t}" + (f"  x{n}" if n > 1 else ""))


main()
