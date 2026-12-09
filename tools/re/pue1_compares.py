#!/usr/bin/env python3
"""The floating-point compares of a PT-BR/PUE1 function pair, in order, with their branch
idioms (ROADMAP 10.4.5, docs/port/pue1.md).

    python3 -I tools/re/pue1_compares.py <PT-BR exe> <PUE1 exe> <map.json> <PUE1 address>... [--release pue1|pue2]

For each fcom/fcomp/fcompp/ficom: the operand (a constant by its value, an import or
stack slot by kind) and the test and jump after fnstsw, read as which outcomes take the
jump: G (greater), L (less), E (equal), U (unordered, a NaN). VC6 build 9044 (PT-BR)
tests the parity flag too where build 8447 (PUE1) does not, so the same source compare
often takes a NaN to the other side; this lists both in order and marks the ones whose
jump sets differ. Standard library plus llvm-objdump (variant_layout.py).
--release pue2 (10.5.2): the other side is PUE2's (its files given as PUE1's are); only the
labels change, the files come from the arguments."""
import json
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools", "re"))
import variant_layout as vl  # noqa: E402
import releases  # noqa: E402

# condition bits after fnstsw ax / sahf-less tests: C0 = 0x01, C2 = 0x04, C3 = 0x40 (of ah)
OUT = {"G": 0x00, "L": 0x01, "E": 0x40, "U": 0x45}


def taken(test, jcc):
    """the outcomes for which `test ah, m` (or `and eax, m<<8`) then jcc jumps"""
    m = test
    res = set()
    for k, ah in OUT.items():
        v = ah & m
        zf = v == 0
        pf = bin(v).count("1") % 2 == 0
        j = {"je": zf, "jz": zf, "jne": not zf, "jnz": not zf, "jp": pf, "jpe": pf, "jnp": not pf, "jpo": not pf}.get(jcc)
        if j is None:
            return None
        if j:
            res.add(k)
    return "".join(sorted(res, key="GLEU".index)) or "-"


class Image:
    def __init__(self, path):
        self.b = open(path, "rb").read()
        pe = struct.unpack_from("<I", self.b, 0x3c)[0]
        n = struct.unpack_from("<H", self.b, pe + 6)[0]
        self.secs = [struct.unpack_from("<8sIIII", self.b, pe + 24 + 0xe0 + 40 * i) for i in range(n)]

    def f32(self, va):
        rva = va - 0x400000
        for _, vs, a, rs, ro in self.secs:
            if a <= rva < a + rs:
                return struct.unpack_from("<f", self.b, rva - a + ro)[0]
        return None


def compares(ins, img, lo, hi):
    body = [(a, t) for a, t in ins if lo <= a < hi]
    out = []
    for i, (a, t) in enumerate(body):
        op = t.split(" ")[0]
        if op not in ("fcom", "fcomp", "fcompp", "ficom", "ficomp", "fucom", "fucomp", "fucompp"):
            continue
        arg = t[len(op):].strip()
        mo = re.search(r"\[(0x4[34][0-9a-f]{4})\]", arg)
        if mo:
            v = img.f32(int(mo.group(1), 16))
            arg = f"{v:.7g}" if v is not None else mo.group(1)
        elif "esp" in arg:
            arg = "[stack]"
        elif "[" in arg:
            arg = re.sub(r"\b(e[a-z]{2})\b", "R", arg)
        test = jcc = None
        for b, u in body[i + 1:i + 8]:
            m1 = re.match(r"test ah, (0x[0-9a-f]+)$", u)
            m2 = re.match(r"and eax, (0x[0-9a-f]+)$", u)
            if m1:
                test = int(m1.group(1), 16)
            elif m2:
                test = int(m2.group(1), 16) >> 8
            elif test is not None and u.split(" ")[0].startswith("j"):
                jcc = u.split(" ")[0]
                break
        out.append((a, f"{op} {arg}", taken(test, jcc) if test is not None and jcc else "?"))
    return out


def main():
    rel, args = releases.from_args(sys.argv[1:])
    pt_exe, ot_exe, map_path = args[0:3]
    m = json.load(open(map_path))
    by = {int(e["address"], 16): e for e in m["functions"]}
    pi, oi = vl.disasm(pt_exe), vl.disasm(ot_exe)
    pimg, oimg = Image(pt_exe), Image(ot_exe)
    for a in (int(x, 16) for x in args[3:]):
        e = by[a]
        p = int(e["pt"], 16)
        cp = compares(pi, pimg, p, p + e["pt_size"])
        co = compares(oi, oimg, a, a + e["size"])
        diff = sum(1 for x, y in zip(cp, co) if x[2] != y[2]) + abs(len(cp) - len(co))
        print(f"0x{a:x} (PT-BR {e['pt']}): {len(cp)} / {len(co)} compares, {diff} to read")
        for i in range(max(len(cp), len(co))):
            x = cp[i] if i < len(cp) else (0, "", "")
            y = co[i] if i < len(co) else (0, "", "")
            mark = "  " if x[1:] == y[1:] else "**"
            print(f"  {mark} PT-BR {x[0]:#x} {x[1]:<22} jumps {x[2]:<5}  {rel.name} {y[0]:#x} {y[1]:<22} jumps {y[2]}")


main()
