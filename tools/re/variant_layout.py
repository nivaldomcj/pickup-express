"""Instruction-level comparison of the function pairs in a variant map (ROADMAP 10.4.1):
grades each pair by its instructions, and collects the field offsets that moved, the
evidence for the other release's structure layouts.

usage:
  python3 -I tools/re/variant_layout.py <PT-BR exe> <other exe> <map.json>
      [<out map.json> [<out layouts.json> [<out data-map.json>]]]

Both programs are disassembled once with llvm-objdump (Intel syntax; $LLVM or Homebrew's
llvm). An instruction's shape is its text with every number replaced by `#`. Per pair:

  same        the instructions are the same, numbers included, apart from call and jump
              targets and image addresses
  shifted     the same shapes in the same order; only numbers differ (field offsets,
              constants, addresses): the same logic over moved fields
  changed     the shapes differ; `shape_similarity` is the share of shapes in common
              (difflib), and the aligned runs still give their offsets

The offsets: for each aligned instruction pair, a memory operand `[reg+X]` on the PT-BR
side against `[reg+Y]` on the other gives X -> Y (the same register, so the same object
most likely; not checked; esp and ebp left out). layouts.json lists, per PT-BR offset
seen moved at least once, the other release's offsets with their counts (the same one
included) and the functions, so the porter can read where a field went; and, as
`unmoved`, the offsets only ever seen in the same place, with their counts. data-map.json pairs the image addresses (globals, tables, constants, import slots,
vtables) that aligned instructions use: PT-BR address -> the other's, with counts. The map is written back with the grade, `shape_similarity` and the pair's moved
offsets. Reads the files by path only; standard library plus llvm-objdump."""
import difflib
import json
import os
import re
import subprocess
import sys
from collections import Counter, defaultdict

LLVM = os.environ.get("LLVM") or "/opt/homebrew/opt/llvm/bin"
NUM = re.compile(r"0x[0-9a-f]+|\b\d+\b")
IMG = re.compile(r"\b(0x4[0-5][0-9a-f]{4})\b")
MEM = re.compile(r"\[([a-z]{3})(?:\s*\+\s*([a-z]{3})(?:\*\d)?)?\s*([+-])\s*(0x[0-9a-f]+)\]")


def disasm(exe):
    """address -> (text, is_branch) for every instruction of .text, in order."""
    r = subprocess.run([f"{LLVM}/llvm-objdump", "-d", "--no-show-raw-insn", "-M", "intel", "-j", ".text", exe],
                       capture_output=True, text=True, check=True)
    out = []
    for line in r.stdout.splitlines():
        m = re.match(r"\s*([0-9a-f]+):\s+(.*)$", line)
        if m:
            t = re.sub(r"\s+<[^>]*>", "", m.group(2)).strip()
            t = re.sub(r"\s+", " ", t)
            out.append((int(m.group(1), 16), t))
    return out


def body(ins, addrs, lo, hi):
    import bisect
    i = bisect.bisect_left(addrs, lo)
    j = bisect.bisect_left(addrs, hi)
    return [ins[k][1] for k in range(i, j)]


def norm_same(t):
    """the text with branch targets and image addresses blanked (equal in 'same' pairs)"""
    if t.split(" ")[0] in ("call", "jmp") or t.startswith("j"):
        return t.split(" ")[0]
    return re.sub(r"0x4[0-5][0-9a-f]{4}\b", "ADDR", t)


def shape(t):
    return NUM.sub("#", norm_same(t))


def offsets(a, b):
    """X -> Y for memory operands of two instructions of one shape"""
    out = []
    ma, mb = MEM.findall(a), MEM.findall(b)
    if len(ma) == len(mb):
        for x, y in zip(ma, mb):
            if x[0] == y[0] and x[1] == y[1] and x[0] != "esp" and x[0] != "ebp":
                xv = int(x[3], 16) * (1 if x[2] == "+" else -1)
                yv = int(y[3], 16) * (1 if y[2] == "+" else -1)
                out.append((xv, yv))
    return out


def main():
    pt_exe, ot_exe, map_path = sys.argv[1:4]
    out_map = sys.argv[4] if len(sys.argv) > 4 else None
    out_lay = sys.argv[5] if len(sys.argv) > 5 else None
    out_data = sys.argv[6] if len(sys.argv) > 6 else None
    m = json.load(open(map_path))
    pi, oi = disasm(pt_exe), disasm(ot_exe)
    pa, oa = [x[0] for x in pi], [x[0] for x in oi]
    moved = defaultdict(Counter)        # X -> Counter(Y)
    where = defaultdict(lambda: defaultdict(set))  # X -> Y -> PT-BR functions
    addrs = defaultdict(Counter)        # PT-BR image address -> Counter(other's)
    addr_where = defaultdict(set)
    grades = Counter()
    gbytes = Counter()
    for f in m["functions"]:
        if not f.get("pt"):
            grades["only here"] += 1
            gbytes["only here"] += f["size"]
            continue
        o, p = int(f["address"], 16), int(f["pt"], 16)
        ob = body(oi, oa, o, o + f["size"])
        pb = body(pi, pa, p, p + f["pt_size"])
        # trailing padding
        while ob and ob[-1] in ("int3", "nop"):
            ob.pop()
        while pb and pb[-1] in ("int3", "nop"):
            pb.pop()
        pairs_ = []
        if [norm_same(x) for x in ob] == [norm_same(x) for x in pb]:
            g, sim = "same", 1.0
            pairs_ = list(zip(pb, ob))
        else:
            os_, ps_ = [shape(x) for x in ob], [shape(x) for x in pb]
            if os_ == ps_:
                g, sim = "shifted", 1.0
                pairs_ = list(zip(pb, ob))
            else:
                sm = difflib.SequenceMatcher(None, ps_, os_, autojunk=False)
                sim = sm.ratio()
                g = "changed"
                for tag, i1, i2, j1, j2 in sm.get_opcodes():
                    if tag == "equal":
                        pairs_ += list(zip(pb[i1:i2], ob[j1:j2]))
        fo = Counter()
        for a, b in pairs_:
            if a.split(" ")[0] not in ("call", "jmp") and not a.startswith("j"):
                xa, xb = IMG.findall(a), IMG.findall(b)
                if len(xa) == len(xb):
                    for x, y in zip(xa, xb):
                        addrs[int(x, 16)][int(y, 16)] += 1
                        addr_where[int(x, 16)].add(f["pt"])
            for x, y in offsets(a, b):
                if x != y:
                    fo[(x, y)] += 1
                moved[x][y] += 1
                where[x][y].add(f["pt"])
        f["grade"] = g
        f["shape_similarity"] = round(sim, 3)
        f["moved_offsets"] = [f"{x:#x}->{y:#x} x{n}" for (x, y), n in sorted(fo.items())] or None
        grades[g] += 1
        gbytes[g] += f["size"]
    total = sum(f["size"] for f in m["functions"])
    print(f"{len(m['functions'])} functions, {total} bytes")
    for g in ("same", "shifted", "changed", "only here"):
        print(f"  {g:9} {grades[g]:4} functions, {100 * gbytes[g] / total:5.1f} % of the bytes")
    ch = [f for f in m["functions"] if f.get("grade") == "changed"]
    hist = Counter(min(int(f["shape_similarity"] * 10), 9) for f in ch)
    print("  changed, by shape similarity: " + ", ".join(f"{k * 10}-{k * 10 + 9} %: {hist[k]}" for k in range(9, -1, -1) if hist[k]))
    print(f"  PT-BR offsets seen: {len(moved)}; seen moved at least once: "
          f"{sum(1 for k, c in moved.items() if any(y != k for y in c))}")
    amb = sum(1 for c in addrs.values() if len(c) > 1)
    print(f"  image addresses paired: {len(addrs)} ({amb} with more than one counterpart)")
    if out_data:
        json.dump({"generated_by": "tools/re/variant_layout.py",
                   "note": "image addresses in aligned instructions (code, import slots, vtables, data); "
                           "the most frequent counterpart first",
                   "addresses": [{"pt": f"{x:#x}", "other": [{"address": f"{y:#x}", "count": n}
                                                             for y, n in addrs[x].most_common()],
                                  "functions": sorted(addr_where[x])[:8]} for x in sorted(addrs)]},
                  open(out_data, "w"), indent=1)
    if out_map:
        m["layout_by"] = "tools/re/variant_layout.py"
        json.dump(m, open(out_map, "w"), indent=1)
    if out_lay:
        lay = []
        for x in sorted(moved):
            if not any(y != x for y in moved[x]):
                continue
            lay.append({"pt": f"{x:#x}", "other": [{"offset": f"{y:#x}", "count": n,
                                                     "functions": sorted(where[x][y])[:12]}
                                                    for y, n in moved[x].most_common()]})
        json.dump({"generated_by": "tools/re/variant_layout.py",
                   "note": "[reg+X] in PT-BR against [reg+Y] in the other release, in aligned instructions; "
                           "the register's object is not checked, so one X can show several Ys (Y = X counted too); "
                           "unmoved: the offsets only ever seen in the same place, with their counts",
                   "offsets": lay,
                   "unmoved": {f"{x:#x}": moved[x][x] for x in sorted(moved) if set(moved[x]) == {x}}},
                  open(out_lay, "w"), indent=1)


if __name__ == "__main__":
    main()
