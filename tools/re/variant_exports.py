"""Compare two builds of a DLL export by export (ROADMAP 10.4.1: PUE1's Cc.dll against
PT-BR's, which our src/cc reproduces).

usage:
  python3 -I tools/re/variant_exports.py <PT-BR dll> <other dll>

Each exported function's code runs from its address to the next export or known start
(an upper bound), less trailing int3/nop. Call offsets (E8/E9 rel32) and values that look
like image addresses are masked, as tools/re/variant_code.py does. Prints the exports
whose masked code differs or whose size differs, grouped by class, and a summary.
Data exports (vftables, statics) are compared by size only. Reads by path; standard
library."""
import re
import struct
import sys
from collections import defaultdict


def load(path):
    d = open(path, "rb").read()
    pe = struct.unpack_from("<I", d, 0x3c)[0]
    base = struct.unpack_from("<I", d, pe + 0x34)[0]
    nsec = struct.unpack_from("<H", d, pe + 6)[0]
    opt = struct.unpack_from("<H", d, pe + 20)[0]
    secs = []
    for i in range(nsec):
        o = pe + 24 + opt + 40 * i
        name = d[o:o + 8].rstrip(b"\0").decode()
        vs, va, rs, ra = struct.unpack_from("<IIII", d, o + 8)
        secs.append((name, va, max(vs, rs), ra, vs))

    def off(rva):
        for _, va, sz, ra, _ in secs:
            if va <= rva < va + sz:
                return ra + rva - va
        return None

    erva = struct.unpack_from("<I", d, pe + 24 + 96)[0]
    e = off(erva)
    nfun, nname = struct.unpack_from("<II", d, e + 20)
    afun, aname, aord = struct.unpack_from("<III", d, e + 28)
    obase = struct.unpack_from("<I", d, e + 16)[0]
    exp = {}
    for i in range(nname):
        n = d[off(struct.unpack_from("<I", d, off(aname) + 4 * i)[0]):].split(b"\0")[0].decode()
        o = struct.unpack_from("<H", d, off(aord) + 2 * i)[0]
        exp[n] = struct.unpack_from("<I", d, off(afun) + 4 * o)[0]
    text = [s for s in secs if s[0] == ".text"][0]
    return d, base, text, exp, off


def mask(c, base):
    m = bytearray(c)
    i = 0
    while i < len(c):
        if c[i] in (0xE8, 0xE9) and i + 5 <= len(c):
            m[i + 1:i + 5] = b"\0\0\0\0"
            i += 5
            continue
        i += 1
    for i in range(len(c) - 3):
        if base <= struct.unpack_from("<I", c, i)[0] < base + 0x200000:
            m[i:i + 4] = b"\0\0\0\0"
    n = len(m)
    while n > 1 and m[n - 1] in (0xCC, 0x90):
        n -= 1
    return bytes(m[:n])


def bodies(path):
    d, base, text, exp, off = load(path)
    _, tva, _, _, tvs = text
    starts = sorted(set(r for r in exp.values() if tva <= r < tva + tvs))
    out = {}
    for n, r in exp.items():
        if tva <= r < tva + tvs:
            k = starts.index(r)
            end = starts[k + 1] if k + 1 < len(starts) else tva + tvs
            o = off(r)
            out[n] = mask(d[o:o + (end - r)], base)
        else:
            out[n] = None
    return out


def cls(n):
    m = re.match(r"\?+[^@]*@([^@]+)@@", n)
    return m.group(1) if m else "(free)"


def main():
    a, b = bodies(sys.argv[1]), bodies(sys.argv[2])
    names = sorted(set(a) | set(b))
    same = diff = code = 0
    by = defaultdict(list)
    for n in names:
        if n not in a or n not in b:
            by[cls(n)].append((n, "only in one"))
            diff += 1
            continue
        if a[n] is None or b[n] is None:
            continue
        code += 1
        if a[n] == b[n]:
            same += 1
        else:
            diff += 1
            by[cls(n)].append((n, f"{len(a[n])} -> {len(b[n])} bytes"))
    print(f"{len(names)} exports, {code} code: {same} the same, {diff} differ")
    for c in sorted(by, key=lambda c: -len(by[c])):
        print(f"{c}: {len(by[c])}")
        for n, what in by[c]:
            print(f"   {n}  {what}")


main()
