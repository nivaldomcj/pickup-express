#!/usr/bin/env python3
"""Integration helper for the game port (docs/port/game-port.md): every call to a
pending placeholder fn_0x<address> whose function another area has ported
(as <name>_0x<address>) is renamed to it, the defining header is included,
and the placeholder's PENDING line is dropped.

    python3 -I tools/re/game_integrate.py"""
import collections
import glob
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
os.chdir(ROOT)
srcs = glob.glob("src/game/*.h") + glob.glob("src/game/*.cpp")
defs = {}
for f in srcs:
    for m in re.finditer(r"\b([a-z][a-z0-9_]*?_0x([0-9a-f]{6}))\s*(?:<[^>]*>)?\s*\(", open(f).read()):
        if not m.group(1).startswith("fn_0x"):
            defs.setdefault(m.group(2), m.group(1))


# Also from the substitution wrappers: `... s_0xADDR(...) { [return] name[<...>](...); }`
for f in glob.glob("src/pxgame/subst/*.inc"):
    for m in re.finditer(r"\b\w_0x([0-9a-f]{6})\s*\([^)]*\)\s*\{\s*(?:return\s+)?([A-Za-z_][\w:]*)\s*(?:<[^>]*>)?\s*\(", open(f).read()):
        if not m.group(2).startswith("fn_0x"):
            defs.setdefault(m.group(1), m.group(2).split("::")[-1] if "::" not in m.group(2) else m.group(2))


def headers(name):
    out = []
    leaf = name.split("::")[-1]
    for f in glob.glob("src/game/*.h"):
        if re.search(r"(^|\n)[^\n;{}()]*\b[\w:<>\*&]+\s+\**" + re.escape(leaf) + r"\s*\(", open(f).read()):
            out.append(os.path.basename(f))
    return out


changed, missing = collections.Counter(), []
for f in srcs:
    t = open(f).read()
    new = t
    adds = set()
    for a in set(re.findall(r"\bfn_0x([0-9a-f]{6})\b", t)):
        if a not in defs:
            continue
        hs = headers(defs[a])
        if not hs:
            missing.append((a, defs[a]))
            continue
        new = re.sub(r"\bfn_0x" + a + r"\b", defs[a], new)
        if os.path.basename(f) not in hs:
            adds.add(hs[0])
        changed[f] += 1
    if adds:
        lines = new.split("\n")
        k = max(i for i, l in enumerate(lines) if l.startswith("#include"))
        lines[k + 1:k + 1] = [f'#include "game/{h}"' for h in sorted(adds) if f'"game/{h}"' not in new]
        new = "\n".join(lines)
    if new != t:
        open(f, "w").write(new)
for f in glob.glob("src/game/pending/*.def"):
    if f.endswith("all.def"):
        continue
    keep = [l for l in open(f) if not ((m := re.match(r"PENDING\w*\(\s*fn_0x([0-9a-f]+)", l)) and m.group(1) in defs)]
    open(f, "w").writelines(keep)
print("renamed in:", dict(changed))
print("no header found:", missing)
