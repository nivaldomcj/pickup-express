"""Compare the three game executables: PE sections, and where the strings the
port reads from the PT-BR Pickup.exe (exe::str addresses in src/) are in the
others. Usage: python3 -I tools/re/variant_strings.py <repo> (improvements 13.2 and 13.3)"""
import os, re, struct, sys, time

repo = sys.argv[1]
EXES = {
    "PT-BR": "extracted/Pickup-Express_Win_PT-BR_CD/disc/Pickup.exe",
    "SV": "extracted/Pickup-Express_Win_SV_CD/disc/PickUp.exe",
    "PUE2": "extracted/PickUp-Express-2_Win_EN-SV_CD/disc/Pickup2.exe",
}

def pe(path):
    b = open(os.path.join(repo, path), "rb").read()
    o = struct.unpack_from("<I", b, 0x3c)[0]
    nsec = struct.unpack_from("<H", b, o + 6)[0]
    ts = struct.unpack_from("<I", b, o + 8)[0]
    opt = o + 24
    base = struct.unpack_from("<I", b, opt + 28)[0]
    entry = struct.unpack_from("<I", b, opt + 16)[0]
    sh = opt + struct.unpack_from("<H", b, o + 20)[0]
    secs = []
    for i in range(nsec):
        s = sh + 40 * i
        name = b[s:s + 8].rstrip(b"\0").decode()
        vsize, va, rsize, rptr = struct.unpack_from("<IIII", b, s + 8)
        secs.append((name, base + va, vsize, rsize, rptr))
    return b, base, ts, entry, secs

def image(b, secs):
    """address -> byte: the sections' raw data laid out at their addresses."""
    m = {}
    for name, va, vsize, rsize, rptr in secs:
        m[name] = (va, b[rptr:rptr + rsize], vsize)
    return m

def read_at(img, addr, n):
    for va, raw, vsize in img.values():
        if va <= addr < va + max(vsize, len(raw)):
            off = addr - va
            return raw[off:off + n]
    return None

def cstr(img, addr):
    d = read_at(img, addr, 512)
    if d is None: return None
    return d.split(b"\0", 1)[0]

info = {k: pe(v) for k, v in EXES.items()}
for k, (b, base, ts, entry, secs) in info.items():
    print(f"{k}: {len(b)} bytes, built {time.strftime('%Y-%m-%d %H:%M', time.gmtime(ts))} UTC, entry {base + entry:#x}")
    for name, va, vsize, rsize, rptr in secs:
        print(f"   {name:8} {va:#x}-{va + vsize:#x} vsize {vsize:#7x} raw {rsize:#7x}")

# The port's string addresses.
addrs = set()
for root, _, files in os.walk(os.path.join(repo, "src")):
    for f in files:
        if f.endswith((".h", ".cpp", ".inc")):
            for m in re.finditer(r"exe::str\((0x[0-9a-fA-F]+)", open(os.path.join(root, f), errors="replace").read()):
                addrs.add(int(m.group(1), 16))
imgs = {k: image(v[0], v[4]) for k, v in info.items()}
data_secs = {k: [s for s in imgs[k] if s in (".rdata", ".data")] for k in imgs}

def find_all(k, s):
    hits = []
    for name in data_secs[k]:
        va, raw, _ = imgs[k][name]
        start = 0
        while True:
            i = raw.find(b"\0" + s + b"\0", start) if s else -1
            if i < 0: break
            hits.append(va + i + 1)
            start = i + 1
        if raw.startswith(s + b"\0"): hits.append(va)
    return sorted(set(hits))

print(f"\nstrings the port reads: {len(addrs)}")
stats = {k: {"same": 0, "moved": 0, "many": 0, "missing": 0} for k in ("SV", "PUE2")}
missing = {"SV": [], "PUE2": []}
for a in sorted(addrs):
    s = cstr(imgs["PT-BR"], a)
    for k in ("SV", "PUE2"):
        hits = find_all(k, s)
        if not hits:
            stats[k]["missing"] += 1; missing[k].append((a, s))
        elif len(hits) > 1:
            stats[k]["many"] += 1
        elif hits[0] == a:
            stats[k]["same"] += 1
        else:
            stats[k]["moved"] += 1
for k in stats:
    print(k, stats[k])
for k in missing:
    print(f"\nmissing in {k} ({len(missing[k])}):")
    for a, s in missing[k][:60]:
        print(f"  {a:#x} {s!r}")
