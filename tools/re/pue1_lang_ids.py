#!/usr/bin/env python3
"""PUE1's language string ids against PT-BR's (ROADMAP 10.4.5, docs/port/pue1.md).

    python3 -I tools/re/pue1_lang_ids.py [--table | --write]

Each exe holds its .lang keys as {id, name} pairs (PT-BR 0x83 at 0x441558, PUE1 0x7c at
0x440558; src/pue1/game/lang.h). A string id in the code means the key with that id, so
the copy of PT-BR's code asks PUE1 for the wrong texts where the ids differ. This pairs
the ids by key name (case ignored, as the loader's _stricmp) and prints the PT-BR ids
whose PUE1 id differs or that PUE1 lacks; --table prints both tables side by side.

--write rewrites the ids in src/pue1: a literal second argument of the helpers that
take one (lang, text, L, blink_text, item_named, item_is, lang_get_0x411de0); an id
PUE1 lacks is left and listed. Ids reaching those helpers another way (a parameter,
a table) are listed for reading by hand. Run once: it marks lang.h and then refuses."""
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
PT = ("extracted/Pickup-Express_Win_PT-BR_CD/disc/Pickup.exe", 0x441558, 0x83)
SV = ("extracted/Pickup-Express_Win_SV_CD/disc/PickUp.exe", 0x440558, 0x7c)


def table(spec):
    path, va, n = spec
    b = open(os.path.join(ROOT, path), "rb").read()
    pe = struct.unpack_from("<I", b, 0x3c)[0]
    ns = struct.unpack_from("<H", b, pe + 6)[0]
    opt = pe + 24
    secs = [struct.unpack_from("<8sIIII", b, opt + 0xe0 + 40 * i) for i in range(ns)]

    def off(v):
        rva = v - 0x400000
        for _, vs, a, rs, ro in secs:
            if a <= rva < a + max(vs, rs):
                return rva - a + ro
    out = []
    for i in range(n):
        ident, name = struct.unpack_from("<II", b, off(va + 8 * i))
        o = off(name)
        out.append((ident, b[o:b.index(b"\0", o)].decode("latin-1")))
    return out


def mapping():
    pt, sv = table(PT), table(SV)
    by = {name.lower(): ident for ident, name in sv}
    return pt, sv, {ident: by.get(name.lower()) for ident, name in pt}


def main():
    pt, sv, m = mapping()
    if "--table" in sys.argv[1:]:
        for i in range(max(len(pt), len(sv))):
            a = f"0x{pt[i][0]:02x} {pt[i][1]}" if i < len(pt) else ""
            b = f"0x{sv[i][0]:02x} {sv[i][1]}" if i < len(sv) else ""
            print(f"{a:40} {b}")
        return
    names = dict(pt)
    moved = [(k, v) for k, v in m.items() if v != k]
    for k, v in sorted(moved):
        print(f"0x{k:02x} {names[k]:32} -> " + (f"0x{v:02x}" if v is not None else "not in PUE1"))
    print(f"{len(moved)} of {len(pt)} PT-BR ids differ or are missing; PUE1 has {len(sv)}")


MARK = "// String ids in src/pue1 are PUE1's (tools/re/pue1_lang_ids.py --write, 10.4.5)."
CALL = re.compile(r"\b(lang|text|L|blink_text|item_named|item_is|lang_get_0x411de0)\(")


def args_end(s, i):
    """the index after the closing parenthesis of the call whose '(' is at i, and the
    start of its second argument"""
    depth, second = 0, None
    for j in range(i, len(s)):
        c = s[j]
        if c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
            if depth == 0:
                return j + 1, second
        elif c == "," and depth == 1 and second is None:
            second = j + 1
    return len(s), second


def write():
    lang_h = os.path.join(ROOT, "src/pue1/game/lang.h")
    if MARK in open(lang_h, encoding="utf-8").read():
        sys.exit("pue1_lang_ids.py: src/pue1 has PUE1's string ids already")
    _, _, m = mapping()
    done, absent, other = 0, [], []
    for d, _, ns in os.walk(os.path.join(ROOT, "src/pue1")):
        for n in ns:
            if not n.endswith((".h", ".cpp")):
                continue
            p = os.path.join(d, n)
            s = open(p, encoding="utf-8").read()
            out, pos = [], 0
            for mo in CALL.finditer(s):
                if mo.start() < pos:
                    continue
                line_start = s.rfind("\n", 0, mo.start()) + 1
                if "//" in s[line_start:mo.start()] or re.match(r"\s*(inline|char\*|bool|u8\*)", s[line_start:mo.start()] + " ") and "{" in s[mo.end():s.find("\n", mo.end())] and "return" not in s[line_start:mo.start()]:
                    continue  # a comment, or the helper's own definition
                end, second = args_end(s, mo.end() - 1)
                if second is None:
                    continue
                arg = s[second:end - 1].strip()
                lineno = s.count("\n", 0, mo.start()) + 1
                lit = re.fullmatch(r"0x[0-9a-fA-F]+|\d+", arg)
                if not lit:
                    other.append(f"{os.path.relpath(p, ROOT)}:{lineno}: {s[line_start:s.find(chr(10), mo.start())].strip()[:120]}")
                    continue
                v = int(arg, 0)
                new = m.get(v, v) if v in m else v
                if v in m and m[v] is None:
                    absent.append(f"{os.path.relpath(p, ROOT)}:{lineno}: 0x{v:x}")
                    continue
                if new != v:
                    a0 = s.index(arg, second)
                    out.append(s[pos:a0])
                    out.append(f"0x{new:x}")
                    pos = a0 + len(arg)
                    done += 1
            out.append(s[pos:])
            ns_ = "".join(out)
            if ns_ != s:
                open(p, "w", encoding="utf-8").write(ns_)
    t = open(lang_h, encoding="utf-8").read()
    open(lang_h, "w", encoding="utf-8").write(t.replace("#pragma once\n", "#pragma once\n" + MARK + "\n", 1))
    print(f"ids rewritten: {done}; ids PUE1 lacks: {len(absent)}; not literal: {len(other)}")
    for l in absent:
        print("ABSENT", l)
    for l in other:
        print("BY HAND", l)


if __name__ == "__main__":
    write() if "--write" in sys.argv[1:] else main()
