"""Inventory of the extracted PickUp Express discs.

usage:
  python3 -I tools/inventory.py types <disc-dir>...      # file types per disc
  python3 -I tools/inventory.py compare <a-dir> <b-dir>  # same / changed / only-in, by folder
  python3 -I tools/inventory.py magic <disc-dir> <ext>   # first bytes of every file of a type

Paths are compared case-insensitively (the discs mix "Textures"/"textures").
Standard library only; reads by path, prints text.
"""
import collections
import hashlib
import os
import sys
import unicodedata


def walk(root):
    """{lower-case relative path: (real path, size)}"""
    out = {}
    for r, _, fs in os.walk(root):
        for f in fs:
            p = os.path.join(r, f)
            rel = unicodedata.normalize("NFC", os.path.relpath(p, root)).lower()
            out[rel] = (p, os.path.getsize(p))
    return out


def ext_of(rel):
    e = os.path.splitext(rel)[1]
    return e if e else "(none)"


def types(roots):
    per = [walk(r) for r in roots]
    exts = sorted({ext_of(k) for w in per for k in w}, key=lambda e: -sum(
        sum(1 for k in w if ext_of(k) == e) for w in per))
    names = [os.path.basename(os.path.dirname(os.path.abspath(r))) or r for r in roots]
    print("ext\t" + "\t".join(names))
    for e in exts:
        cells = []
        for w in per:
            files = [s for k, (_, s) in w.items() if ext_of(k) == e]
            cells.append(f"{len(files)} ({sum(files) / 1e6:.1f} MB)" if files else "-")
        print(f"{e}\t" + "\t".join(cells))
    print("total\t" + "\t".join(f"{len(w)} ({sum(s for _, s in w.values()) / 1e6:.1f} MB)" for w in per))


def digest(p):
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.digest()


def compare(a, b):
    wa, wb = walk(a), walk(b)
    by = collections.defaultdict(collections.Counter)
    for k in sorted(set(wa) | set(wb)):
        top = k.split(os.sep)[0] if os.sep in k else "(root)"
        if k not in wb:
            by[top]["only A"] += 1
        elif k not in wa:
            by[top]["only B"] += 1
        elif wa[k][1] == wb[k][1] and digest(wa[k][0]) == digest(wb[k][0]):
            by[top]["same"] += 1
        else:
            by[top]["changed"] += 1
    print("folder\tsame\tchanged\tonly A\tonly B")
    for top in sorted(by):
        c = by[top]
        print(f"{top}\t{c['same']}\t{c['changed']}\t{c['only A']}\t{c['only B']}")


def magic(root, ext):
    c = collections.Counter()
    for k, (p, s) in sorted(walk(root).items()):
        if ext_of(k) == ext.lower():
            with open(p, "rb") as f:
                head = f.read(8)
            c[head[:4]] += 1
    for m, n in c.most_common():
        print(n, m)


def main(argv):
    if len(argv) >= 2 and argv[0] == "types":
        types(argv[1:])
    elif len(argv) == 3 and argv[0] == "compare":
        compare(argv[1], argv[2])
    elif len(argv) == 3 and argv[0] == "magic":
        magic(argv[1], argv[2])
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
