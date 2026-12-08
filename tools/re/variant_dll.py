"""Two builds of a DLL compared function by function, by their instructions (ROADMAP
10.4.3: PUE1's Cc.dll against PT-BR's, which our src/cc reproduces bit for bit).

usage:
  python3 -I tools/re/variant_dll.py <PT-BR dll> <PT-BR decompile dir> <other dll>
      <other decompile dir> [--out <json>] [--show <name part>]...

The decompile dirs hold REA decompile_all's decompile-index.json (analysis/cc-dll,
analysis/pue1-cc-dll): Ghidra's functions and their bodies. Functions are paired by
their exported (mangled) names, then the unexported ones by their place between paired
neighbours when both sides have as many there, then what is left by identical
instructions (addresses aside). Each pair is disassembled (llvm-objdump,
$LLVM or Homebrew's) and graded as tools/re/variant_layout.py does:

  same      the same instructions, call targets and image addresses aside
  shifted   the same instructions, numbers aside (field offsets, constants)
  changed   other instructions; shape_similarity is the share in common (difflib)

and, for each function, the memory offsets that moved ([reg+X] against [reg+Y] in
aligned instructions). A changed pair is then compared by what it does rather than how
it is laid out: the fields it touches ([reg+X], esp/ebp aside), its immediate constants
(image addresses aside), its calls (mapped through the pairs) and its x87 arithmetic
(fadd, fmul, fsqrt, fcom, ...; not the loads, stores and exchanges, which register
allocation and spills change; constants of instructions on esp, the frame, left out too),
each as a set (a field read once or in each branch is the same field). All four equal: "same operations", most likely the
compiler's doing (a spill to a 32-bit float can still change a result's last bits);
otherwise what differs is named. The x87 status-word tests after fnstsw (on ah or ax:
`test ax, 0x4100` and `test ah, 0x41` are one test; `test ah, 0x44` and `0x40` differ only
for unordered, NaN, compares) are the compiler's idioms and left out of the four. Prints a summary by class; --show prints the two listings of
each pair whose names contain the given text, aligned, the differing lines marked.
Reads by path; standard library plus llvm-objdump."""
import bisect
import difflib
import json
import os
import re
import struct
import subprocess
import sys
from collections import Counter, defaultdict

LLVM = os.environ.get("LLVM") or "/opt/homebrew/opt/llvm/bin"
NUM = re.compile(r"0x[0-9a-f]+|\b\d+\b")
MEM = re.compile(r"\[([a-z]{3})(?:\s*\+\s*([a-z]{3})(?:\*\d)?)?\s*([+-])\s*(0x[0-9a-f]+)\]")


class Dll:
    def __init__(self, path, gdir):
        d = open(path, "rb").read()
        pe = struct.unpack_from("<I", d, 0x3c)[0]
        self.base = struct.unpack_from("<I", d, pe + 0x34)[0]
        self.size = struct.unpack_from("<I", d, pe + 0x50)[0]
        nsec = struct.unpack_from("<H", d, pe + 6)[0]
        opt = struct.unpack_from("<H", d, pe + 20)[0]
        secs = []
        for i in range(nsec):
            o = pe + 24 + opt + 40 * i
            vs, va, rs, ra = struct.unpack_from("<IIII", d, o + 8)
            secs.append((va, max(vs, rs), ra))

        def off(rva):
            for va, sz, ra in secs:
                if va <= rva < va + sz:
                    return ra + rva - va
            return None

        e = off(struct.unpack_from("<I", d, pe + 24 + 96)[0])
        nname = struct.unpack_from("<I", d, e + 24)[0]
        afun, aname, aord = struct.unpack_from("<III", d, e + 28)
        self.names = defaultdict(list)  # address -> mangled names
        for i in range(nname):
            n = d[off(struct.unpack_from("<I", d, off(aname) + 4 * i)[0]):].split(b"\0")[0].decode()
            o = struct.unpack_from("<H", d, off(aord) + 2 * i)[0]
            self.names[self.base + struct.unpack_from("<I", d, off(afun) + 4 * o)[0]].append(n)
        idx = json.load(open(os.path.join(gdir, "decompile-index.json")))
        self.funcs = {}
        self.label = {}
        for f in idx["functions"]:
            r = (f.get("body") or {}).get("ranges") or []
            if r:
                a = int(f["address"], 16)
                self.funcs[a] = [(int(x["start"], 16), int(x["end"], 16) + 1) for x in r]
                self.label[a] = f["name"]
        self.starts = sorted(self.funcs)
        out = subprocess.run([f"{LLVM}/llvm-objdump", "-d", "--no-show-raw-insn", "-M", "intel", path],
                             capture_output=True, text=True, check=True).stdout
        self.ins = []
        for line in out.splitlines():
            m = re.match(r"\s*([0-9a-f]+):\s+(.*)$", line)
            if m:
                self.ins.append((int(m.group(1), 16), re.sub(r"\s+", " ", re.sub(r"\s+<[^>]*>", "", m.group(2))).strip()))
        self.addrs = [a for a, _ in self.ins]
        self.img = re.compile(r"\b0x%x[0-9a-f]{%d}\b" % (self.base >> 24, 6))

    def body(self, a):
        out = []
        for lo, hi in self.funcs[a]:
            i, j = bisect.bisect_left(self.addrs, lo), bisect.bisect_left(self.addrs, hi)
            out += [t for _, t in self.ins[i:j]]
        while out and out[-1] in ("int3", "nop"):
            out.pop()
        return out

    def key(self, a):
        n = self.names.get(a)
        return min(n) if n else None


def same_form(t, img):
    op = t.split(" ")[0]
    if op in ("call", "jmp") or op.startswith("j"):
        return op
    return img.sub("ADDR", t)


def offsets(a, b):
    out = []
    ma, mb = MEM.findall(a), MEM.findall(b)
    if len(ma) == len(mb):
        for x, y in zip(ma, mb):
            if x[0] == y[0] and x[1] == y[1] and x[0] not in ("esp", "ebp"):
                xv = int(x[3], 16) * (1 if x[2] == "+" else -1)
                yv = int(y[3], 16) * (1 if y[2] == "+" else -1)
                if xv != yv:
                    out.append((xv, yv))
    return out


FPARITH = re.compile(r"^(fadd|faddp|fiadd|fsub|fsubp|fsubr|fsubrp|fisub|fmul|fmulp|fimul|fdiv|fdivp|fdivr|fdivrp|fidiv"
                     r"|fsqrt|fsin|fcos|fsincos|fpatan|fptan|fabs|fchs|frndint|fscale|f2xm1|fyl2x|fprem|fcom|fcomp|fcompp"
                     r"|fucom|fucomp|fucompp|ftst|fild)\b")


def operations(lines, img, call_map):
    fields, consts, calls, arith, idiom = Counter(), Counter(), Counter(), Counter(), Counter()
    after_fnstsw = 0
    frame = {"esp", "ebp"} if "mov ebp, esp" in lines else {"esp"}  # ebp is a frame pointer only then
    for t in lines:
        op = t.split(" ")[0]
        if op == "fnstsw":
            after_fnstsw = 3
            continue
        after_fnstsw = max(0, after_fnstsw - 1)
        if op == "call":
            m = re.search(r"0x[0-9a-f]+", t)
            tgt = int(m.group(0), 16) if m and "[" not in t else None
            calls[call_map(tgt) if tgt is not None else "indirect"] += 1
            continue
        if op.startswith("j") or op in ("ret", "nop", "int3"):
            continue
        for x in MEM.findall(t):
            if x[0] not in frame:
                fields[(x[2], int(x[3], 16))] += 1
        if FPARITH.match(op):
            arith[op.rstrip("p")] += 1
        if "esp" in t:  # stack frames and spill slots: register allocation's
            continue
        if re.search(r"\b(ah|ax)\b", t) or (after_fnstsw and re.search(r"\beax\b", t)):  # the x87 status word's tests
            idiom[t.split(" ")[0]] += 1
            continue
        u = img.sub("ADDR", t)
        u = MEM.sub("M", u)
        u = re.sub(r"st\(\d\)", "st", u)  # x87 registers: allocation, not constants
        for c in re.findall(r"(?<![\w\[])0x[0-9a-f]+\b|(?<![\w\[+-])\b\d+\b", u.split(" ", 1)[1] if " " in u else ""):
            consts[c] += 1
    return fields, consts, calls, arith, idiom


def main():
    args = sys.argv[1:]
    shows, out_path = [], None
    while "--show" in args:
        k = args.index("--show")
        shows.append(args[k + 1])
        del args[k:k + 2]
    if "--out" in args:
        k = args.index("--out")
        out_path = args[k + 1]
        del args[k:k + 2]
    pt, ot = Dll(args[0], args[1]), Dll(args[2], args[3])
    pair = {}
    pk = {pt.key(a): a for a in pt.starts if pt.key(a)}
    for a in ot.starts:
        k = ot.key(a)
        if k and k in pk:
            pair[a] = pk[k]
    how = {a: "name" for a in pair}
    back = {v: k for k, v in pair.items()}
    anchors = sorted(pair)
    for lo, hi in zip([None] + anchors, anchors + [None]):
        og = [a for a in ot.starts if (lo is None or a > lo) and (hi is None or a < hi) and a not in pair]
        plo = pair[lo] if lo is not None else -1
        phi = pair[hi] if hi is not None else 1 << 32
        pg = [a for a in pt.starts if plo < a < phi and a not in back]
        if og and len(og) == len(pg):
            for a, b in zip(og, pg):
                pair[a], back[b], how[a] = b, a, "position"
    # what is left: the same instructions (addresses aside), one of a kind on each side
    po = defaultdict(list)
    for b in pt.starts:
        if b not in back:
            po[tuple(same_form(x, pt.img) for x in pt.body(b))].append(b)
    oo = defaultdict(list)
    for a in ot.starts:
        if a not in pair:
            oo[tuple(same_form(x, ot.img) for x in ot.body(a))].append(a)
    for k, os_ in oo.items():
        if len(os_) == 1 and len(po.get(k, ())) == 1 and len(k) > 2:
            pair[os_[0]], back[po[k][0]], how[os_[0]] = po[k][0], os_[0], "instructions"
    rows = []
    by_class = defaultdict(Counter)
    moved_all = Counter()
    for a in ot.starts:
        if a not in pair:
            rows.append({"address": hex(a), "name": ot.label[a], "grade": "only here"})
            by_class[ot.label[a].split("::")[0]]["only here"] += 1
            continue
        b = pair[a]
        oi, pi = ot.body(a), pt.body(b)
        if [same_form(x, ot.img) for x in oi] == [same_form(x, pt.img) for x in pi]:
            g, sim, aligned = "same", 1.0, list(zip(pi, oi))
        else:
            os_ = [NUM.sub("#", same_form(x, ot.img)) for x in oi]
            ps_ = [NUM.sub("#", same_form(x, pt.img)) for x in pi]
            sm = difflib.SequenceMatcher(None, ps_, os_, autojunk=False)
            sim = sm.ratio()
            g = "shifted" if os_ == ps_ else "changed"
            aligned = []
            for tag, i1, i2, j1, j2 in sm.get_opcodes():
                if tag == "equal":
                    aligned += list(zip(pi[i1:i2], oi[j1:j2]))
        mv = Counter()
        for x, y in aligned:
            for o in offsets(x, y):
                mv[o] += 1
                moved_all[o] += 1
        ops_same, ops_diff = None, None
        if g == "changed":
            fo = operations(oi, ot.img, lambda x: x)
            fp = operations(pi, pt.img, lambda x: back.get(x, ("pt", x)) if x in back else x)
            # the other's call targets as they are; PT-BR's mapped to the other's
            fp = (fp[0], fp[1], Counter({(back[k] if k in back else k): v for k, v in operations(pi, pt.img, lambda x: x)[2].items()}), fp[3])
            names_ = ("fields", "constants", "calls", "x87 arithmetic")
            # as sets: a compiler may load a field once or in each branch, or duplicate a tail
            ops_diff = [n for n, x, y in zip(names_, fp[:4], fo[:4]) if set(x) != set(y)]
            ops_same = not ops_diff
            by_class[ot.label[a].split("::")[0]]["same ops" if ops_same else "other ops"] += 1
        cls = ot.label[a].split("::")[0]
        by_class[cls][g] += 1
        rows.append({"address": hex(a), "pt": hex(b), "name": ot.label[a], "export": ot.key(a), "paired_by": how[a],
                     "grade": g, "shape_similarity": round(sim, 3), "instructions": [len(pi), len(oi)],
                     "same_operations": ops_same, "operations_differ_in": ops_diff or None,
                     "moved_offsets": [f"{x:#x}->{y:#x} x{n}" for (x, y), n in sorted(mv.items())] or None})
        for s in shows:
            if s in ot.label[a] or s in (ot.key(a) or ""):
                print(f"\n=== {ot.label[a]} ({ot.key(a)}): PT-BR {b:#x} ({len(pi)}) / other {a:#x} ({len(oi)}), {g}, {sim:.3f}")
                sm = difflib.SequenceMatcher(None, [NUM.sub("#", same_form(x, pt.img)) for x in pi],
                                             [NUM.sub("#", same_form(x, ot.img)) for x in oi], autojunk=False)
                for tag, i1, i2, j1, j2 in sm.get_opcodes():
                    for k in range(max(i2 - i1, j2 - j1)):
                        x = pi[i1 + k] if i1 + k < i2 else ""
                        y = oi[j1 + k] if j1 + k < j2 else ""
                        mark = " " if tag == "equal" and same_form(x, pt.img) == same_form(y, ot.img) else "*"
                        print(f"{mark} {x:<48} | {y}")
    total = Counter(r["grade"] for r in rows)
    print(f"{len(ot.starts)} functions against {len(pt.starts)}: " + ", ".join(f"{k} {v}" for k, v in total.most_common()))
    ch = [r for r in rows if r["grade"] == "changed"]
    print(f"changed: {sum(1 for r in ch if r['same_operations'])} with the same operations, "
          f"{sum(1 for r in ch if not r['same_operations'])} with other operations")
    print("by class (same / shifted / changed: same operations, other operations / only here):")
    for cls in sorted(by_class, key=lambda c: -by_class[c]["other ops"]):
        c = by_class[cls]
        if c["changed"] or c["shifted"] or c["only here"]:
            print(f"  {cls:28} {c['same']:4} {c['shifted']:4} {c['same ops']:4} {c['other ops']:4} {c['only here']:4}")
    print("most seen moved offsets: " + ", ".join(f"{x:#x}->{y:#x} x{n}" for (x, y), n in moved_all.most_common(15)))
    if out_path:
        json.dump({"generated_by": "tools/re/variant_dll.py", "functions": rows}, open(out_path, "w"), indent=1)


if __name__ == "__main__":
    main()
