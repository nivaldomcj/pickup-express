"""Group an MSVC C++ DLL's exports by class (PickUp Express Cc.dll).

usage:
  python3 -I tools/re/exports.py classes <dll>          # one line per class
  python3 -I tools/re/exports.py class <dll> <Class>    # that class's exports
  python3 -I tools/re/exports.py free <dll>             # non-member exports

A light parser of MSVC mangled names, enough for grouping (no full demangling):
  ?Name@Class@@...    member function / static data
  ??0Class@@ / ??1Class@@   constructor / destructor
  ??_7Class@@6B@      vftable,  ??4Class@@  operator=,  ??_G / ??_E  deleting dtors
Nested scopes (?Name@Inner@Outer@@) are reported as Outer::Inner.
Reads the file by path only; prints text.
"""
import re
import struct
import sys
from collections import defaultdict

OPS = {"0": "<ctor>", "1": "<dtor>", "2": "operator new", "3": "operator delete",
       "4": "operator=", "5": "operator>>", "6": "operator<<", "7": "operator!",
       "8": "operator==", "9": "operator!=", "A": "operator[]", "B": "operator <conv>",
       "C": "operator->", "D": "operator*", "E": "operator++", "F": "operator--",
       "G": "operator-", "H": "operator+", "I": "operator&", "K": "operator/",
       "M": "operator<", "N": "operator<=", "O": "operator>", "P": "operator>=",
       "Y": "operator+=", "Z": "operator-=", "X": "operator*=", "_0": "operator/=",
       "_7": "<vftable>", "_G": "<scalar deleting dtor>", "_E": "<vector deleting dtor>",
       "_U": "operator new[]", "_V": "operator delete[]"}


def exports(path):
    b = open(path, "rb").read()
    e = struct.unpack_from("<I", b, 0x3C)[0]
    nsec = struct.unpack_from("<H", b, e + 6)[0]
    optsz = struct.unpack_from("<H", b, e + 20)[0]
    opt = e + 24
    base = struct.unpack_from("<I", b, opt + 28)[0]
    secs = []
    for i in range(nsec):
        s = e + 24 + optsz + i * 40
        vsz, va, rsz, raw = struct.unpack_from("<IIII", b, s + 8)
        secs.append((va, max(vsz, rsz), raw))

    def off(rva):
        for va, sz, raw in secs:
            if va <= rva < va + sz:
                return raw + rva - va
        raise ValueError(hex(rva))

    def cstr(rva):
        o = off(rva)
        return b[o:b.index(b"\0", o)].decode("latin-1")

    erva = struct.unpack_from("<I", b, opt + 96)[0]
    eo = off(erva)
    _, nnames, af, an, ao = struct.unpack_from("<IIIII", b, eo + 20)
    out = []
    for i in range(nnames):
        nm = cstr(struct.unpack_from("<I", b, off(an) + 4 * i)[0])
        o = struct.unpack_from("<H", b, off(ao) + 2 * i)[0]
        out.append((base + struct.unpack_from("<I", b, off(af) + 4 * o)[0], nm))
    return out


def parse(nm):
    """-> (scope or None, member, kind) ; kind in fn/data/special/free."""
    if not nm.startswith("?"):
        return None, nm, "free"
    m = re.match(r"\?([A-Za-z_0-9]+)@@[YZ0-9]", nm)  # global function / data
    if m:
        return None, m.group(1), "free"
    m = re.match(r"\?\?(_[0-9A-Z]|[0-9A-Z])([A-Za-z_0-9@]+?)@@(.*)$", nm)
    if m:
        op, scope, rest = m.groups()
        parts = scope.split("@")
        return "::".join(reversed(parts)), OPS.get(op, "??" + op), "special"
    m = re.match(r"\?([A-Za-z_0-9]+)@([A-Za-z_0-9@]+?)@@(.*)$", nm)
    if m:
        name, scope, rest = m.groups()
        parts = scope.split("@")
        kind = "data" if rest[:1] in "0123" else "fn"
        if kind == "fn" and rest.startswith("Y"):  # global function in a namespace
            return "::".join(reversed(parts)), name, "fn"
        return "::".join(reversed(parts)), name, kind
    m = re.match(r"\?([A-Za-z_0-9]+)@@(.*)$", nm)
    if m:
        return None, m.group(1), "free"
    return None, nm, "free"


def main(argv):
    if len(argv) < 2:
        sys.exit(__doc__)
    cmd, path = argv[0], argv[1]
    ex = exports(path)
    classes = defaultdict(list)
    free = []
    for addr, nm in ex:
        scope, member, kind = parse(nm)
        if scope is None:
            free.append((addr, member, nm))
        else:
            classes[scope].append((addr, member, kind, nm))
    if cmd == "classes":
        print(f"{len(ex)} exports, {len(classes)} classes, {len(free)} non-member")
        for c in sorted(classes):
            items = classes[c]
            names = {m for _, m, _, _ in items}
            fns = sorted({m for _, m, k, _ in items if k == "fn"})
            data = sorted({m for _, m, k, _ in items if k == "data"})
            flags = [f for f, t in (("ctor", "<ctor>"), ("dtor", "<dtor>"), ("vftable", "<vftable>"))
                     if t in names]
            print(f"{c}\t{len(items)}\t{','.join(flags)}\t{' '.join(fns)}"
                  + (f"\tdata: {' '.join(data)}" if data else ""))
    elif cmd == "class" and len(argv) == 3:
        for addr, member, kind, nm in sorted(classes.get(argv[2], [])):
            print(f"{addr:#x}\t{kind}\t{member}\t{nm}")
    elif cmd == "free":
        for addr, member, nm in sorted(free):
            print(f"{addr:#x}\t{nm}")
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
