#!/usr/bin/env python3
"""The x87 arithmetic of PT-BR's and PUE1's Cc.dll compared function by function, as
expressions (ROADMAP 10.4.9, docs/port/pue1.md): tools/re/pue1_x87.py's symbolic run on
every pair of tools/re/variant_dll.py's map.

    python3 -I tools/re/pue1_cc_x87.py <PT-BR Cc.dll> <PT-BR decompile dir>
        <PUE1 Cc.dll> <PUE1 decompile dir> <map.json> [<name part>...] [-v] [--all] [--release pue1|pue2]
        [--same]

The decompile dirs hold REA's decompile-index.json (analysis/cc-dll,
analysis/pue1-cc-dll), map.json is variant_dll.py --out's. Pairs graded "same" (the same
instructions) are skipped unless --same; with name parts, only the pairs whose name
contains one. Calls are named by the PT-BR function they reach (PUE1's mapped through the
pairs), so a call to the same function compares equal. Prints each differing pair's
effects (- PT-BR only, + PUE1 only; F(...) a rounding to float), then a count. -v
prints every effect of each pair; --all compares the effects without float arithmetic
too. Standard library plus llvm-objdump.
--release pue2 (10.5.2): the other side is PUE2's (its files given as PUE1's are); only the
labels change, the files come from the arguments."""
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools", "re"))
import pue1_x87 as x87  # noqa: E402
import variant_dll as vd  # noqa: E402
import releases  # noqa: E402
from collections import Counter  # noqa: E402


def main():
    rel, args = releases.from_args(sys.argv[1:])
    flags = {a for a in args if a.startswith("-")}
    argv = [a for a in args if not a.startswith("-")]
    pt_dll, pt_dir, ot_dll, ot_dir, map_path = argv[:5]
    parts = argv[5:]
    pt, ot = vd.Dll(pt_dll, pt_dir), vd.Dll(ot_dll, ot_dir)
    pimg, oimg = x87.Image(pt_dll), x87.Image(ot_dll)
    rows = json.load(open(map_path))["functions"]
    o2p = {int(r["address"], 16): int(r["pt"], 16) for r in rows if r.get("pt")}
    lab = {a: n for a, n in pt.label.items()}
    hexd = "%x" % (pt.base >> 24)
    x87.STR_RE = re.compile(r"0x%s[0-9a-f]{6}" % hexd)
    x87.ADDR_RE = re.compile(r"0x%s[0-9a-f]{6}" % hexd)

    def ins_of(dll, a):
        out = []
        for lo, hi in dll.funcs[a]:
            i, j = vd.bisect.bisect_left(dll.addrs, lo), vd.bisect.bisect_left(dll.addrs, hi)
            out += dll.ins[i:j]
        return out

    fl = re.compile(r"F\(|D\(|compare|return st0|\* |/ |sqrt|log2|atan2|I\(")

    def norm(x):
        x = re.sub(r"\bret\d+\b", "ret", re.sub(r"\blocal\(-?\d+\)", "local", x))
        # the entry values of registers (a register the compiler chose, unknown
        # here) and stack temporaries' offsets: one name each
        x = re.sub(r"\be(?:ax|bx|cx|dx|si|di|bp)0\b", "R", x)
        return re.sub(r"stk\(-?\d+\)\+0\+0x[0-9a-f]+", "stk", x)

    n_same = n_diff = n_skip = 0
    for r in rows:
        if not r.get("pt"):
            continue
        if r["grade"] == "same" and "--same" not in flags:
            continue
        if parts and not any(p in r["name"] for p in parts):
            continue
        a, p = int(r["address"], 16), int(r["pt"], 16)
        if a not in ot.funcs or p not in pt.funcs:
            n_skip += 1
            continue
        x87.IMG, x87.CALL_NAME = pimg, lambda t: lab.get(t)
        fp = x87.run(ins_of(pt, p), 0, 1 << 32)
        x87.IMG, x87.CALL_NAME = oimg, lambda t: lab.get(o2p.get(t))
        fo = x87.run(ins_of(ot, a), 0, 1 << 32)
        if "--all" not in flags:
            fp, fo = [x for x in fp if fl.search(x)], [x for x in fo if fl.search(x)]
        fp, fo = [norm(x) for x in fp], [norm(x) for x in fo]
        cp, co = Counter(fp), Counter(fo)
        only_p, only_o = cp - co, co - cp
        if not only_p and not only_o:
            n_same += 1
            if "-v" not in flags:
                continue
        else:
            n_diff += 1
        print(f"{r['name']} ({rel.name} {r['address']}, PT-BR {r['pt']}, {r['grade']}): {len(fo)} effects; "
              f"{'the same' if not only_p and not only_o else 'differ'}")
        if "--mid" in flags:
            # each PT-BR-only effect beside the PUE1-only one most like it, the
            # common start and end cut (long expressions that differ in one place)
            import difflib
            rest = list(only_o.elements())
            for k in only_p.elements():
                if not rest:
                    print(f"  - {k}")
                    continue
                o = max(rest, key=lambda x: difflib.SequenceMatcher(None, k, x).quick_ratio())
                rest.remove(o)
                i = 0
                while i < min(len(k), len(o)) and k[i] == o[i]:
                    i += 1
                j = 0
                while j < min(len(k), len(o)) - i and k[-1 - j] == o[-1 - j]:
                    j += 1
                i = max(0, i - 40)
                j = max(0, j - 40)
                print(f"  - ...{k[i:len(k) - j]}...")
                print(f"  + ...{o[i:len(o) - j]}...")
            for o in rest:
                print(f"  + {o}")
        else:
            for k, n in sorted(only_p.items()):
                print(f"  - {k}" + (f"  x{n}" if n > 1 else ""))
            for k, n in sorted(only_o.items()):
                print(f"  + {k}" + (f"  x{n}" if n > 1 else ""))
        if "-v" in flags:
            for k in fo:
                print(f"    {k}")
    print(f"{n_same + n_diff} pairs compared: {n_same} the same arithmetic, {n_diff} differ"
          + (f"; {n_skip} without a body" if n_skip else ""))


if __name__ == "__main__":
    main()
