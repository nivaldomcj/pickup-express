#!/usr/bin/env python3
"""The float compares of PT-BR's and PUE1's Cc.dll side by side, function by function
(ROADMAP 10.4.9, docs/port/pue1.md, "The engine"): for each pair of variant_dll.py's map,
every fcom/fucom/ftst whose status word is tested, in order, with the outcomes its branch
is taken for (lt, eq, gt and un, the unordered one of a NaN).

    python3 -I tools/re/pue1_cc_nan.py <PT-BR Cc.dll> <PT-BR decompile dir>
        <PUE1 Cc.dll> <PUE1 decompile dir> <map.json> [<name part>...] [--release pue1|pue2]

The arguments are pue1_cc_x87.py's. A pair is printed when its sites differ: FLIP where
only the unordered outcome moved (PT-BR's `test ah, 0x41; jp` against 8447's `test ah,
0x41; je` and the like: port it with nf::), OTHER where more changed (the compiler
swapped the operands or the branch: read both listings). Standard library plus
llvm-objdump (through variant_dll.py).
--release pue2 (10.5.2): the other side is PUE2's (its files given as PUE1's are); only the
labels change, the files come from the arguments."""
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools", "re"))
import variant_dll as vd  # noqa: E402
import releases  # noqa: E402

# The status word's C3 (0x40), C2 (0x04) and C0 (0x01) after a compare, in AH.
OUTCOMES = {"lt": 0x01, "eq": 0x40, "gt": 0x00, "un": 0x45}


def taken(test, jump):
    """The outcomes for which `test`/`and` followed by `jump` branches."""
    m = re.match(r"(test ah|and eax), (0x[0-9a-f]+)", test)
    if not m:
        return None
    mask = int(m.group(2), 16)
    if m.group(1) == "and eax":
        mask >>= 8
    out = []
    for k, ah in OUTCOMES.items():
        v = ah & mask
        zf, pf = v == 0, bin(v).count("1") % 2 == 0
        if {"je": zf, "jne": not zf, "jp": pf, "jnp": not pf}.get(jump):
            out.append(k)
    return tuple(sorted(out))


def sites(dll, a):
    out = []
    for lo, hi in dll.funcs[a]:
        i, j = vd.bisect.bisect_left(dll.addrs, lo), vd.bisect.bisect_left(dll.addrs, hi)
        ins = dll.ins[i:j]
        for n, (ad, t) in enumerate(ins):
            if not t.startswith("fnstsw"):
                continue
            cmp = next((x for x in reversed(ins[max(0, n - 4):n]) if x[1].startswith(("fcom", "fucom", "ftst"))), None)
            k = n + 1
            while k < len(ins) and not ins[k][1].startswith(("test", "and", "sahf")):
                k += 1
            q = k + 1
            while q < len(ins) and not ins[q][1].startswith("j"):
                q += 1
            if q >= len(ins):
                continue
            text = re.sub(r"\s+", " ", cmp[1]) if cmp else "?"
            out.append((cmp[0] if cmp else ad, text, taken(re.sub(r"\s+", " ", ins[k][1]), ins[q][1].split()[0])))
    return out


def main():
    rel, argv = releases.from_args(sys.argv[1:])
    pt_dll, pt_dir, ot_dll, ot_dir, map_path = argv[:5]
    parts = argv[5:]
    pt, ot = vd.Dll(pt_dll, pt_dir), vd.Dll(ot_dll, ot_dir)
    n_pairs = n_diff = 0
    for r in json.load(open(map_path))["functions"]:
        if not r.get("pt") or (parts and not any(p in r["name"] for p in parts)):
            continue
        a, p = int(r["address"], 16), int(r["pt"], 16)
        if a not in ot.funcs or p not in pt.funcs:
            continue
        sp, so = sites(pt, p), sites(ot, a)
        n_pairs += 1
        differ = sum(1 for x, y in zip(sp, so) if x[2] != y[2])
        if not differ and len(sp) == len(so):
            continue
        n_diff += 1
        print(f"== {r['name']} PT-BR {r['pt']} {rel.name} {r['address']}: {len(sp)}/{len(so)} sites, {differ} differ")
        for i in range(max(len(sp), len(so))):
            x = sp[i] if i < len(sp) else (0, "-", None)
            y = so[i] if i < len(so) else (0, "-", None)
            flag = ""
            if x[2] != y[2]:
                flag = "FLIP" if x[2] and y[2] and set(x[2]) ^ set(y[2]) == {"un"} else "OTHER"
            print(f"  {i:2} {x[0]:08x} {x[1]:30} {str(x[2]):24} {y[0]:08x} {y[1]:30} {str(y[2]):22} {flag}")
    print(f"{n_pairs} pairs compared, {n_diff} with compares that differ")


if __name__ == "__main__":
    main()
