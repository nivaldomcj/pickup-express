#!/usr/bin/env python3
"""PUE1's substitutes for one area, from PT-BR's (ROADMAP 10.4.5, docs/port/pue1.md).

    python3 -I tools/re/pue1_subst.py <area> <map.json> [--also 0xPUE1,...] [--within <file>] [--write]

Reads src/pxgame/subst/<area>.inc (PT-BR's wrappers `s_0x<address>` and its
table of entries) and analysis/pue1-exe/map.json, and writes
src/pxgame/subst-pue1/<area>.inc with PUE1's addresses, keeping a function
only when its port in src/pue1 can be taken for PUE1's as it stands:

- grade "same" (the same instructions in PUE1, addresses apart);
- grade "shifted" when every moved offset is a field of the game object
  that the layout moved the same way (tools/re/pue1_game_offsets.py's
  layout(), already applied to src/pue1);
- any PUE1 address given with --also (a "changed" or other function read
  against PUE1's assembly and ported by hand).

--within limits it to the PUE1 addresses a file lists: those whose callees are
reviewed (tools/re/pue1_ready.py), since a substitute calls our copies directly.
The rest is listed (PT-BR only, "changed", shifted on another object) and
left out: their wrappers and entries are dropped. Without --write only lists.
What goes in is checked by replaying PUE1's recordings with REPGAME (the
original with these substituted), as PT-BR's areas were."""
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
LIT = re.compile(r"(?<![0-9A-Za-z])0x(4[0-4][0-9a-fA-F]{4})(?![0-9A-Za-z])")


def layout():
    src = open(os.path.join(ROOT, "tools/re/pue1_game_offsets.py")).read().split("\ndef main_low")[0]
    ns = {"__file__": os.path.join(ROOT, "tools/re/pue1_game_offsets.py")}
    exec(src, ns)
    hi, lo = ns["layout"], ns["layout_low"]

    def both(x):  # the game object's field x in PUE1 (the high and the low region)
        if ns["FIRST"] <= x < ns["END"]:
            return hi(x)
        if ns["LOW_FIRST"] <= x < ns["LOW_END"]:
            return lo(x)
        return None
    return both, 0, 1 << 32


def main():
    args = sys.argv[1:]
    write = "--write" in args
    also = set()
    if "--also" in args:
        also = {int(x, 16) for x in args[args.index("--also") + 1].split(",") if x}
    within = None
    if "--within" in args:  # only these PUE1 addresses (a file, one per line): those ready (tools/re/pue1_ready.py)
        within = {int(x, 16) for x in open(args[args.index("--within") + 1]).read().split() if x}
    area, map_path = [a for i, a in enumerate(args) if not a.startswith("--") and (i == 0 or args[i - 1] not in ("--also", "--within"))][:2]
    lay, first, end = layout()
    m = json.load(open(map_path))
    by = {int(e["pt"], 16): e for e in m["functions"] if e.get("pt")}
    fn = {pt: int(e["address"], 16) for pt, e in by.items()}
    pt_only = {int(e["pt"], 16) for e in m.get("pt_only", [])}
    text = open(os.path.join(ROOT, "src/pxgame/subst", area + ".inc"), encoding="utf-8").read()
    ENT = r"[({]\s*0x([0-9a-f]{6}),\s*(?:\"|reinterpret_cast)"  # LEAF(0x.., "..") or {0x.., reinterpret_cast<..>(&s_..), ".."}
    entries = [int(x, 16) for x in re.findall(ENT, text)]
    keep, left = set(), []
    for pt in entries:
        e = by.get(pt)
        if not e:
            left.append((pt, "PT-BR only" if pt in pt_only else "not paired", ""))
            continue
        ok = e["grade"] == "same" or int(e["address"], 16) in also
        why = e["grade"]
        if e["grade"] == "shifted" and not ok:
            moved = e.get("moved_offsets") or []
            bad = []
            for mo in moved:
                a, b = re.match(r"(0x[0-9a-f]+)->(0x[0-9a-f]+)", mo).groups()
                a, b = int(a, 16), int(b, 16)
                if not (first <= a < end and lay(a) == b):
                    bad.append(mo)
            ok = not bad
            why = "shifted: " + ", ".join(bad) if bad else why
        if ok and within is not None and int(e["address"], 16) not in within:
            ok, why = False, "not ready (its callees not reviewed)"
        if ok:
            keep.add(pt)
        else:
            left.append((pt, why, e["address"]))
    # Drop the wrappers and entries left out, then PT-BR's addresses -> PUE1's.
    out, skipping = [], False
    for line in text.split("\n"):
        if skipping:  # the rest of a wrapper of several lines, to its closing brace
            skipping = line != "}"
            continue
        mo = re.search(ENT, line) or re.search(r"\bs_0x([0-9a-f]{6})(?:_\w+)?\b", line)
        if mo and int(mo.group(1), 16) in set(entries) - keep:
            skipping = line.rstrip().endswith("{") and line.count("{") > line.count("}")
            continue
        out.append(line)
    text_ns = "\n".join(out)
    text_ns = re.sub(r"\bpux::(game|vehicle)\b", r"pux::pue1::\1", text_ns)  # PUE1's copy (10.4.4)
    out = text_ns.split("\n")
    body = LIT.sub(lambda mo: "0x%06x" % fn[int(mo.group(1), 16)] if int(mo.group(1), 16) in fn else mo.group(0), "\n".join(out))
    head = (f"// PUE1's substitutes of this area (ROADMAP 10.4.5): PT-BR's src/pxgame/subst/{area}.inc\n"
            f"// by tools/re/pue1_subst.py, with PUE1's addresses and only the functions\n"
            f"// ported for PUE1 (docs/port/pue1.md); {len(keep)} of PT-BR's {len(entries)}.\n")
    print(f"{area}: {len(keep)} of {len(entries)} kept{'' if write else ' (dry run)'}")
    for pt, why, pue1 in left:
        print(f"  left out 0x{pt:06x}{' -> ' + pue1 if pue1 else ''}: {why}")
    if write:
        os.makedirs(os.path.join(ROOT, "src/pxgame/subst-pue1"), exist_ok=True)
        open(os.path.join(ROOT, "src/pxgame/subst-pue1", area + ".inc"), "w", encoding="utf-8").write(head + body)


main()
