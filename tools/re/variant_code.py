"""How much of the PT-BR Pickup.exe's code is in the other two executables:
each PT-BR function (starts from analysis/pickup-exe/functions, sizes to the
next start), with call/jump offsets (E8/E9 rel32) and values that look like
image addresses masked, searched in the other .text. Usage: python3 -I tools/re/variant_code.py <repo> (improvements 10.4 and 10.5)"""
import os, re, struct, sys

repo = sys.argv[1]
EXES = {"PT-BR": "extracted/Pickup-Express_Win_PT-BR_CD/disc/Pickup.exe",
        "SV": "extracted/Pickup-Express_Win_SV_CD/disc/PickUp.exe",
        "PUE2": "extracted/PickUp-Express-2_Win_EN-SV_CD/disc/Pickup2.exe"}

def text(path):
    b = open(os.path.join(repo, path), "rb").read()
    o = struct.unpack_from("<I", b, 0x3c)[0]
    opt = o + 24
    base = struct.unpack_from("<I", b, opt + 28)[0]
    sh = opt + struct.unpack_from("<H", b, o + 20)[0]
    vsize, va, rsize, rptr = struct.unpack_from("<IIII", b, sh + 8)
    return base + va, b[rptr:rptr + vsize]

tva, tbr = text(EXES["PT-BR"])
starts = sorted(int(f[:-2], 16) for f in os.listdir(os.path.join(repo, "analysis/pickup-exe/functions")) if f.endswith(".c"))
ends = starts[1:] + [tva + len(tbr)]

def pattern(code):
    mask = [False] * len(code)
    i = 0
    while i < len(code):
        if code[i] in (0xE8, 0xE9) and i + 5 <= len(code):
            for k in range(i + 1, i + 5): mask[k] = True
            i += 5; continue
        i += 1
    for i in range(len(code) - 3):
        v = struct.unpack_from("<I", code, i)[0]
        if 0x400000 <= v < 0x460000:
            for k in range(i, i + 4): mask[k] = True
    # trailing padding (int3 / nop) is not part of the function
    n = len(code)
    while n > 1 and code[n - 1] in (0xCC, 0x90): n -= 1
    return b"".join(b"." if m else re.escape(bytes([c])) for c, m in zip(code[:n], mask[:n])), n

others = {k: text(v)[1] for k, v in EXES.items() if k != "PT-BR"}
res = {k: {"found": 0, "found_bytes": 0, "missing": 0, "missing_bytes": 0, "list": []} for k in others}
total = 0
for s, e in zip(starts, ends):
    code = tbr[s - tva:e - tva]
    pat, n = pattern(code)
    total += n
    rx = re.compile(pat, re.DOTALL)
    for k, t in others.items():
        r = res[k]
        if rx.search(t):
            r["found"] += 1; r["found_bytes"] += n
        else:
            r["missing"] += 1; r["missing_bytes"] += n; r["list"].append((s, n))
print(f"PT-BR: {len(starts)} functions, {total} bytes of code")
for k, r in res.items():
    print(f"{k}: same code {r['found']} functions ({100 * r['found_bytes'] / total:.0f}% of the bytes); "
          f"changed or new in PT-BR {r['missing']} ({r['missing_bytes']} bytes)")
    big = sorted(r["list"], key=lambda x: -x[1])[:15]
    print("   largest:", ", ".join(f"{s:#x} ({n})" for s, n in big))
