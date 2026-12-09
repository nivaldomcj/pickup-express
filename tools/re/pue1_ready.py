#!/usr/bin/env python3
"""Which of PUE1's functions can be substituted next (ROADMAP 10.4.5, docs/port/pue1.md).

    python3 -I tools/re/pue1_ready.py <PUE1 PickUp.exe> <map.json> [--tiers] [--release pue1|pue2]

src/pue1 is a whole copy of PT-BR's port (10.4.4), so a substitute calls our copies
of its callees directly, reviewed for PUE1 or not; only pending functions (the
pending/*.def lists), `orig<>` calls of the substitution build and virtual calls
(through the original's vtables and patched entries) reach the original. So a
function can go into src/pxgame/subst-pue1 only once every function it calls
directly, transitively, that our copy implements has been reviewed.

Implemented: every `name_0x<address>` in src/pue1, and every PUE1 function start
the copy mentions otherwise (the comment over a function named without its address,
such as clock_tick), but those a pending list names and those reached only as
`orig<>(0x...)`. Mentions that are not implementations count too: blockers err on
the side of too many.
Reviewed: the entries of src/pxgame/subst-pue1/*.inc, and the functions listed in
src/pxgame/subst-pue1/reviewed.txt (reviewed with no substitute). The calls: PUE1's own
direct `call 0x4.....` instructions, within each function's bounds (map.json), plus
src/pxgame/subst-pue1/calls.txt: our copy's direct calls where PUE1 calls through a
vtable (the collisions call our on-collide; the original reaches the original's).
Prints the implemented, unreviewed functions that are ready (no unreviewed
implemented callee), by PT-BR area; --tiers also the next tiers (ready once the
previous ones are reviewed). --release pue2 (10.5.2): PUE2's Pickup2.exe and map,
src/pue2 and src/pxgame/subst-pue2. Standard library plus llvm-objdump (variant_layout.py)."""
import bisect
import json
import os
import re
import sys
from collections import defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools", "re"))
import variant_layout as vl  # noqa: E402
import releases  # noqa: E402

REL, ARGS = releases.from_args(sys.argv[1:])

ADDR = re.compile(r"\b[A-Za-z_]\w*_0x(4[0-4][0-9a-f]{4})\b")
PEND = re.compile(r"^\s*PENDING\w*\(\s*\w+\s*,\s*0x(4[0-4][0-9a-f]{4})", re.M)
LIT = re.compile(r"(?<![0-9A-Za-z_])0x(4[0-4][0-9a-f]{4})\b")
ORIG = re.compile(r"orig<[^>]*>\(\s*0x(4[0-4][0-9a-f]{4})")
ENTRY = re.compile(r"(?:\b[A-Z_]+\(|\{)\s*0x(4[0-4][0-9a-f]{4})\s*,")


def walk(top, exts):
    for d, _, names in os.walk(os.path.join(ROOT, top)):
        for n in names:
            if n.endswith(exts) and n != "all.def":
                yield os.path.join(d, n)


def main():
    exe, map_path = ARGS[0:2]
    tiers = "--tiers" in ARGS[2:]
    pending, implemented = set(), set()
    for p in walk(REL.tree, (".def",)):
        pending |= {int(a, 16) for a in PEND.findall(open(p, encoding="utf-8").read())}
    m = json.load(open(map_path))
    fstarts = {int(e["address"], 16) for e in m["functions"]}
    origs = set()
    mentions, orig_mentions = defaultdict(int), defaultdict(int)
    for p in walk(REL.tree, (".h", ".cpp", ".inc")):
        text = open(p, encoding="utf-8").read()
        implemented |= {int(a, 16) for a in ADDR.findall(text)}
        # functions named without their address: any function start the copy mentions
        # (the comment over a definition), but those it only calls as the original's
        implemented |= {int(a, 16) for a in LIT.findall(text)} & fstarts
        for a in LIT.findall(text):
            mentions[int(a, 16)] += 1
        for a in ORIG.findall(text):
            orig_mentions[int(a, 16)] += 1
    # only the original's: every mention an orig<> call (a function the copy also ports,
    # as the frame tick 0x419630, is ours where the copy calls it directly)
    origs = {a for a, n in orig_mentions.items() if n >= mentions[a]}
    named = set()
    for p in walk(REL.tree, (".h", ".cpp", ".inc")):
        named |= {int(a, 16) for a in ADDR.findall(open(p, encoding="utf-8").read())}
    implemented -= pending | (origs - named)
    reviewed = set()
    for p in walk(REL.subst, (".inc",)):
        reviewed |= {int(a, 16) for a in ENTRY.findall(open(p, encoding="utf-8").read())}
    # reviewed with no substitute (the C runtime's helpers in the exe, the native build's own)
    lst = os.path.join(REL.path(REL.subst), "reviewed.txt")
    if os.path.exists(lst):
        reviewed |= {int(l.split()[0], 16) for l in open(lst) if l.strip() and not l.startswith("#")}

    funcs = sorted((int(e["address"], 16), int(e["address"], 16) + e["size"], e.get("pt")) for e in m["functions"])
    starts = [f[0] for f in funcs]
    pt_of = {f[0]: f[2] for f in funcs}
    ins = vl.disasm(exe)
    calls = defaultdict(set)
    for a, t in ins:
        mo = re.match(r"call 0x(4[0-4][0-9a-f]{4})$", t)
        if not mo:
            continue
        i = bisect.bisect_right(starts, a) - 1
        if i >= 0 and funcs[i][0] <= a < funcs[i][1]:
            calls[funcs[i][0]].add(int(mo.group(1), 16))

    # the copy's direct calls where the release calls through a vtable (subst-<release>/calls.txt)
    extra = os.path.join(REL.path(REL.subst), "calls.txt")
    if os.path.exists(extra):
        for l in open(extra):
            w = l.split("#")[0].split()
            if len(w) > 1:
                calls[int(w[0], 16)] |= {int(x, 16) for x in w[1:]}

    # PT-BR's area of each function (src/pxgame/subst/<area>.inc), by its PT-BR address
    area = {}
    for p in walk("src/pxgame/subst", (".inc",)):
        for a in ENTRY.findall(open(p, encoding="utf-8").read()):
            area[int(a, 16)] = os.path.basename(p)[:-4]
    for a in (0x41cdd0, 0x41ceb0, 0x419980, 0x429c00, 0x4088a0, 0x4296c0, 0x406910, 0x4052f0, 0x42c470):
        area[a] = "core"

    def closure(f):
        seen, todo = set(), [f]
        while todo:
            x = todo.pop()
            for c in calls.get(x, ()):
                if c not in seen and c in implemented:
                    seen.add(c)
                    todo.append(c)
        seen.discard(f)
        return seen

    todo = {f for f in implemented if f not in reviewed and f in starts}
    done = set(reviewed)
    print(f"implemented {len(implemented)}, pending {len(pending)}, reviewed {len(reviewed)}, to review {len(todo)}")
    tier = 0
    while todo:
        ready = {f for f in todo if not (closure(f) - done - {f})}
        if not ready:
            break
        tier += 1
        by = defaultdict(list)
        for f in sorted(ready):
            pt = pt_of.get(f)
            by[area.get(int(pt, 16), "-") if pt else f"{REL.name} only"].append(f"0x{f:x}")
        print(f"tier {tier}: {len(ready)}")
        for k in sorted(by):
            print(f"  {k} ({len(by[k])}): {' '.join(by[k])}")
        if not tiers:
            break
        done |= ready
        todo -= ready
    if tiers and todo:
        print(f"left in cycles or behind them: {len(todo)}")


main()
