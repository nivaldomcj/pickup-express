#!/usr/bin/env python3
"""PT-BR's string addresses left in PUE1's copy of the game code, matched by content
(ROADMAP 10.4.5, docs/port/pue1.md).

    python3 -I tools/re/pue1_strings.py [--write] [--release pue1|pue2]
    python3 -I tools/re/pue1_strings.py --check <commit> [--release pue1|pue2]

10.4.1's data map pairs addresses only where aligned instructions use them; the data no
instruction pairs stayed PT-BR's (analysis/pue1-exe/remap-left.txt), and in PUE1's image
they are other bytes: the vehicle type's "General\\Textures" search path (PT-BR 0x4436ac)
read a palette table in PUE1, and Cc.dll's allocation of that path moved the heap and the
leftovers the original reads. For every literal 0x43c000-0x450000 in src/pue1 (not exe.h,
exe.cpp) that starts a C string in PT-BR's image and is not one in PUE1's, the same
string is looked for in PUE1's .rdata and .data at a string start: one place, it is
rewritten (--write); none (a text PUE1 has translated or lacks) or several, it is
listed. Safe to run again (a PUE1 string start is left alone).

--check <commit> (a commit whose src/pue1 still had PT-BR's addresses: ae670fc) finds
the other mistake, a string remapped onto another of PUE1's strings: the data map paired
some by position, and where PT-BR has a string PUE1 lacks (UpnDown) the rest of the run
moved by one. Each line of the commit's copy is matched to today's by its code with the
addresses masked, and each string's text compared at both addresses; the differences are
listed (PUE1's own data, as its cars and characters, shows up too: read each).

--release pue2 (10.5.2): the same for PUE2's Pickup2.exe and src/pue2."""
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools", "re"))
import releases  # noqa: E402

REL, ARGS = releases.from_args(sys.argv[1:])
PT = releases.PT_BR_EXE
SV = REL.exe  # (named for PUE1, the first release it served)
LIT = re.compile(r"(?<![0-9A-Za-z_])0x(4[34][0-9a-fA-F]{4})\b")


class Image:
    def __init__(self, path):
        self.b = open(os.path.join(ROOT, path), "rb").read()
        pe = struct.unpack_from("<I", self.b, 0x3c)[0]
        n = struct.unpack_from("<H", self.b, pe + 6)[0]
        opt = pe + 24
        self.secs = [struct.unpack_from("<8sIIII", self.b, opt + 0xe0 + 40 * i) for i in range(n)]

    def off(self, va):
        rva = va - 0x400000
        for name, vs, a, rs, ro in self.secs:
            if a <= rva < a + rs:
                return rva - a + ro
        return None

    def in_data(self, va):
        rva = va - 0x400000
        return any(a <= rva < a + rs and name.rstrip(b"\0") in (b".rdata", b".data") for name, vs, a, rs, ro in self.secs)

    def cstr(self, va):
        """the C string starting at va (after a NUL) in .rdata or .data, or None"""
        if not self.in_data(va):
            return None
        o = self.off(va)
        if o is None or (o > 0 and self.b[o - 1] != 0):
            return None
        e = self.b.find(b"\0", o)
        s = self.b[o:e]
        if len(s) < 2 or e - o > 300 or not all(32 <= c < 127 or c in (9, 10, 13) or c >= 0xa0 for c in s):
            return None
        return s

    def find_all(self, s):
        out = []
        for name, vs, a, rs, ro in self.secs:
            if name.rstrip(b"\0") not in (b".rdata", b".data"):
                continue
            seg = self.b[ro:ro + rs]
            i = seg.find(b"\0" + s + b"\0")
            while i >= 0:
                out.append(0x400000 + a + i + 1)
                i = seg.find(b"\0" + s + b"\0", i + 1)
        return out


def check(base):
    import subprocess
    pt, sv = Image(PT), Image(SV)

    def cs(img, a):
        o = img.off(a)
        if o is None or (o > 0 and img.b[o - 1] != 0):
            return None
        e = img.b.find(b"\0", o)
        t = img.b[o:e]
        return t if 1 <= len(t) < 300 and all(32 <= c < 127 or c >= 0xa0 or c in (9, 10, 13) for c in t) else None

    files = subprocess.run(["git", "ls-tree", "-r", "--name-only", base, REL.tree], capture_output=True, text=True,
                           cwd=ROOT).stdout.split()
    out = set()
    for f in files:
        path = os.path.join(ROOT, f)
        if not f.endswith((".h", ".cpp", ".def", ".inc")) or os.path.basename(f) in ("exe.h", "exe.cpp") or not os.path.exists(path):
            continue
        old = subprocess.run(["git", "show", f"{base}:{f}"], capture_output=True, text=True, cwd=ROOT).stdout.split("\n")
        keys = {}
        for i, nl in enumerate(open(path, encoding="utf-8").read().split("\n"), 1):
            keys.setdefault(LIT.sub("A", nl.split("//")[0]).strip(), []).append((i, nl))
        for ol in old:
            code = ol.split("//")[0]
            ol_l = [int(x, 16) for x in LIT.findall(code)]
            c = keys.get(LIT.sub("A", code).strip()) if ol_l else None
            if not c or len(c) != 1:
                continue
            i, nl = c[0]
            nl_l = [int(x, 16) for x in LIT.findall(nl.split("//")[0])]
            if len(nl_l) != len(ol_l):
                continue
            for o, n in zip(ol_l, nl_l):
                ps = cs(pt, o)
                if ps is not None and cs(sv, n) != ps:
                    t = cs(sv, n)
                    out.add(f"{f}:{i}: PT-BR 0x{o:x} {ps[:40]!r} -> 0x{n:x} {t[:40] if t else None!r}")
    for line in sorted(out):
        print(line)
    print(f"{len(out)} to read")


def main():
    if ARGS[0:1] == ["--check"]:
        return check(ARGS[1])
    write = "--write" in ARGS
    pt, sv = Image(PT), Image(SV)
    done, left = 0, []
    for d, _, ns in os.walk(REL.path(REL.tree)):
        for n in ns:
            if not n.endswith((".h", ".cpp", ".def", ".inc")) or n in ("exe.h", "exe.cpp"):
                continue
            p = os.path.join(d, n)
            s = open(p, encoding="utf-8").read()

            def sub(m):
                nonlocal done
                a = int(m.group(1), 16)
                ps = pt.cstr(a)
                if ps is None or sv.cstr(a) is not None:
                    return m.group(0)
                hits = sv.find_all(ps)
                if len(hits) == 1:
                    done += 1
                    return "0x%06x" % hits[0]
                left.append((os.path.relpath(p, ROOT), hex(a), ps.decode("latin-1")[:50], len(hits)))
                return m.group(0)

            s2 = LIT.sub(sub, s)
            if write and s2 != s:
                open(p, "w", encoding="utf-8").write(s2)
    print(f"string addresses {'rewritten' if write else 'to rewrite'}: {done}; left: {len(left)}")
    for l in left:
        print("LEFT", *l)


main()
