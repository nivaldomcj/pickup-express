#!/usr/bin/env python3
"""PT-BR's addresses in PUE1's copy of the game code turned into PUE1's, where
ROADMAP 10.4.1's maps pair them (ROADMAP 10.4.5, docs/port/pue1.md).

    python3 -I tools/re/pue1_remap.py <map.json> <data-map.json> [--write] [--report <file>]

<map.json> and <data-map.json> are tools/re/variant_map.py's and
variant_layout.py's output for PUE1 (analysis/pue1-exe/). Reads src/pue1 and
tests/pue1 (but exe.h and exe.cpp, PUE1's already); with --write rewrites them. Every hexadecimal literal 0x4xxxxx,
in code and comments, and every name suffix _0x4xxxxx is looked up:

- a PT-BR function paired with a PUE1 function (map.json): PUE1's entry;
- an image address paired in data-map.json (addresses in the paired
  functions' aligned instructions: data, import slots, vtables), when one
  counterpart is at least twice as frequent as the next: PUE1's;
- anything else is left as it is and reported: PT-BR-only functions,
  addresses inside functions, data no instruction pairs. Those are ported by
  hand, area by area.

All in one pass, so a rewritten address is never rewritten again. Prints the
counts; --report writes the unpaired literals with their files. Run once (10.4.5,
2026-12-07); --write now refuses."""
import collections
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
LIT = re.compile(r"(?<![0-9A-Za-z])0x(4[0-4][0-9a-fA-F]{4})(?![0-9A-Za-z])")


def pairs(map_path, data_path):
    m = json.load(open(map_path))
    fn = {int(e["pt"], 16): int(e["address"], 16) for e in m["functions"] if e.get("pt")}
    pt_only = {int(e["pt"], 16) for e in m.get("pt_only", [])}
    data = {}
    for e in json.load(open(data_path))["addresses"]:
        o = e["other"]
        if len(o) > 1 and o[1]["count"] * 2 > o[0]["count"]:
            continue  # ambiguous: by hand
        data[int(e["pt"], 16)] = int(o[0]["address"], 16)
    return fn, pt_only, data


def files():
    for top in ("src/pue1", "tests/pue1"):
        for d, _, names in os.walk(os.path.join(ROOT, top)):
            for n in names:
                # exe.h/exe.cpp: PUE1's window and sections already (10.4.4), PT-BR's as a comparison
                if n.endswith((".h", ".cpp", ".def", ".inc")) and n != "all.def" and not (top == "src/pue1" and n in ("exe.h", "exe.cpp")):
                    yield os.path.join(d, n)


def main():
    args = sys.argv[1:]
    write = "--write" in args
    report = args[args.index("--report") + 1] if "--report" in args else None
    pos = [a for i, a in enumerate(args) if not a.startswith("--") and (i == 0 or args[i - 1] != "--report")]
    # Not idempotent (a PUE1 address equal to another PT-BR one would move again): run once, on PT-BR's copy.
    if write and "game_rank_0x41bda0" in open(os.path.join(ROOT, "src/pue1/game/leaf.h")).read():
        sys.exit("pue1_remap.py: src/pue1 has PUE1's addresses already (run once, on the copy of PT-BR's)")
    fn, pt_only, data = pairs(pos[0], pos[1])
    table = dict(data)
    table.update(fn)  # a function entry wins over a data-map pair of the same address
    done = collections.Counter()
    left = collections.defaultdict(set)
    for path in files():
        text = open(path, encoding="utf-8").read()

        def sub(mo):
            a = int(mo.group(1), 16)
            if a in table:
                done["function" if a in fn else "data"] += 1
                upper = mo.group(1) != mo.group(1).lower()
                h = f"{table[a]:06x}"
                return "0x" + (h.upper() if upper else h)
            left[a].add(os.path.relpath(path, ROOT))
            return mo.group(0)

        new = LIT.sub(sub, text)
        if write and new != text:
            open(path, "w", encoding="utf-8").write(new)
    kinds = collections.Counter("PT-BR only" if a in pt_only else "code" if a < 0x43b000 else "data" for a in left)
    print(f"rewritten: {done['function']} function addresses, {done['data']} image addresses"
          f"{'' if write else ' (dry run: --write to rewrite)'}")
    print(f"left: {len(left)} distinct ({', '.join(f'{v} {k}' for k, v in sorted(kinds.items()))})")
    if report:
        with open(report, "w") as f:
            for a in sorted(left):
                kind = "PT-BR only" if a in pt_only else "code" if a < 0x43b000 else "data"
                f.write(f"0x{a:06x}  {kind:10}  {' '.join(sorted(left[a]))}\n")


main()
