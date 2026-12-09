#!/usr/bin/env python3
"""A PUE1 function's Ghidra pseudocode against its PT-BR pair's, with the noise removed
(ROADMAP 10.4.5, docs/port/pue1.md).

    python3 -I tools/re/pue1_decomp_diff.py <map.json> <PUE1 address> [--context N] [--shape] [--release pue1|pue2]

Reads the decompiles of both, preferring analysis/<exe>/vtables/ (all functions,
those reached only through a vtable too: tools/re/ghidra/DecompileVtables.java seeded
with each exe's vtables from its inventory.json), else functions/ (rea decompile_all), drops the headers and declarations, and names what differs between
the builds for no reason of logic: Ghidra's variable names (local_.., uVar.., iVar..,
fVar.., pcVar.., in_.., unaff_..) by their order of first use, function and data
addresses (FUN_, DAT_, s_.._address) to their kind, and image constants to `ADDR`. What
the unified diff then shows is the logic the two programs differ in, plus the compiler's
own reorderings (read those against the assembly: tools/dis.py, pue1_x87.py).
--shape also names every number and local `N`/`v`: only changes of the code's shape
(conditions, calls, loops) are left, offsets moved by the layouts drop out.
--release pue2 (10.5.2): PUE2's decompiles (analysis/pue2-exe) against PT-BR's.
Standard library only."""
import difflib
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools", "re"))
import releases  # noqa: E402


def body(path):
    t = open(path, encoding="utf-8", errors="replace").read()
    t = "\n".join(l for l in t.split("\n") if not l.startswith("//"))
    i = t.find("{")
    if i < 0:
        return []
    lines = t[i:].split("\n")
    out = []
    for l in lines:
        s = l.strip()
        # declarations: "type name;" at the top
        if re.fullmatch(r"(?:[A-Za-z_][\w ]*\*?\s+)+\**[A-Za-z_]\w*(?:\s*\[\w+\])?;", s) and "=" not in s and "(" not in s:
            continue
        out.append(s)
    return out


VAR = re.compile(r"\b(?:local|uVar|iVar|fVar|pcVar|pbVar|piVar|puVar|ppVar|bVar|cVar|sVar|lVar|in_|unaff_|extraout_|param_|auStack|uStack|iStack|pvVar|psVar|ppcVar)\w*\b")


def norm(lines, shape=False):
    names = {}

    def var(m):
        k = m.group(0)
        if k.startswith("param_"):
            return k
        if k not in names:
            names[k] = f"v{len(names)}"
        return names[k]

    out = []
    for l in lines:
        l = re.sub(r"\bFUN_00([0-9a-f]{6})\b", "FUN", l)
        l = re.sub(r"\b(DAT|PTR|LAB|s_\w*?|u_\w*?)_00([0-9a-f]{6})\b", r"\1", l)
        l = re.sub(r"0x4[34][0-9a-f]{4}\b", "ADDR", l)
        l = VAR.sub(var, l)
        if shape:  # offsets and constants too: only the shape of the code is left
            l = re.sub(r"\b0x[0-9a-f]+\b|\b\d+(?:\.\d+)?(?:e[+-]?\d+)?\b", "N", l)
            l = re.sub(r"\b(?:fStack|afStack|aPStack|pGStack|v)\w*", "v", l)
        out.append(l)
    return out


def main():
    rel, args = releases.from_args(sys.argv[1:])
    map_path, addr = args[0], args[1]
    ctx = int(args[args.index("--context") + 1]) if "--context" in args else 2
    m = json.load(open(map_path))
    e = next(x for x in m["functions"] if x["address"] == addr)
    pt = None
    for sub in ("vtables", "functions", "ai", "vehicle", "network", "inventory"):
        c = os.path.join(ROOT, "analysis/pickup-exe", sub, e["pt"] + ".c")
        if os.path.exists(c):
            pt = c
            break
    if not pt:
        sys.exit(f"no decompile of PT-BR {e['pt']} under analysis/pickup-exe")
    sv = os.path.join(rel.path(rel.analysis), "vtables", addr + ".c")
    if not os.path.exists(sv):
        sv = os.path.join(rel.path(rel.analysis), "functions", addr + ".c")
    shape = "--shape" in args
    a, b = norm(body(pt), shape), norm(body(sv), shape)
    d = list(difflib.unified_diff(a, b, f"PT-BR {e['pt']}", f"{rel.name} {addr}", n=ctx, lineterm=""))
    print("\n".join(d) if d else "the same (after normalising)")


main()
