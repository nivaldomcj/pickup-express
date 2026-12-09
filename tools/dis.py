#!/usr/bin/env python3
"""Disassemble functions of a PickUp Express program (Intel syntax, compact).

    python3 -I tools/dis.py <disc>/Pickup.exe 0x41cdd0 [0x42cd90 ...]

Function bounds come from the analysis/*/decompile-index.json made from that exe
(Ghidra's bodies: analysis/pickup-exe for PT-BR, analysis/pue1-exe for PUE1's
PickUp.exe, analysis/pue2-exe for PUE2's Pickup2.exe) when the address is a known entry;
otherwise pass start:end."""
import json
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LLVM = os.environ.get("LLVM") or subprocess.run(["brew", "--prefix", "llvm"], capture_output=True, text=True).stdout.strip() + "/bin"


def bounds(exe):
    """Ghidra's bodies from the analysis/*/decompile-index.json made from this exe
    (analysis/pickup-exe for PT-BR, analysis/pue1-exe for PUE1, analysis/pue2-exe for PUE2)."""
    import glob
    import hashlib
    sha = hashlib.sha256(open(exe, "rb").read()).hexdigest()
    out = {}
    for path in sorted(glob.glob(os.path.join(ROOT, "analysis/*/decompile-index.json"))):
        idx = json.load(open(path))
        if idx.get("target_sha256") != sha:
            continue
        for f in idx["functions"]:
            r = f.get("body", {}).get("ranges") or []
            if r:
                out[int(f["address"], 16)] = (int(r[0]["start"], 16), int(r[-1]["end"], 16) + 1)
    return out


def imports(exe):
    """IAT slot address -> 'dll!name' (names demangled when llvm-undname knows them)."""
    import struct
    d = open(exe, "rb").read()
    pe = struct.unpack_from("<I", d, 0x3c)[0]
    base = struct.unpack_from("<I", d, pe + 0x34)[0]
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

    imp_rva = struct.unpack_from("<I", d, pe + 0x80)[0]
    out = {}
    o = off(imp_rva)
    while o is not None:
        ilt, _, _, name, iat = struct.unpack_from("<IIIII", d, o)
        if not name:
            break
        dll = d[off(name):].split(b"\0")[0].decode()
        t = off(ilt or iat)
        k = 0
        while True:
            e = struct.unpack_from("<I", d, t + 4 * k)[0]
            if not e:
                break
            nm = f"#{e & 0xffff}" if e & 0x80000000 else d[off(e) + 2:].split(b"\0")[0].decode()
            out[base + iat + 4 * k] = f"{dll}!{nm}"
            k += 1
        o += 20
    names = sorted({v.split("!", 1)[1] for v in out.values() if "?" in v})
    if names:
        r = subprocess.run([f"{LLVM}/llvm-undname"], input="\n".join(names), capture_output=True, text=True).stdout.split("\n")
        dem = {}
        lines = [l for l in r if l.strip()]
        # llvm-undname prints each input then its demangling
        for i in range(0, len(lines) - 1, 2):
            dem[lines[i].strip()] = lines[i + 1].strip()
        out = {a: (v.split("!")[0] + "!" + dem.get(v.split("!", 1)[1], v.split("!", 1)[1])) for a, v in out.items()}
    return out


def main():
    exe, args = sys.argv[1], sys.argv[2:]
    b = bounds(exe)
    imp = imports(exe)
    import re
    slot = re.compile(r"\[0x([0-9a-f]+)\]")
    for a in args:
        if ":" in a:
            s, e = (int(x, 16) for x in a.split(":"))
        else:
            s = int(a, 16)
            if s not in b:
                print(f"{a}: not a known function entry; pass start:end", file=sys.stderr)
                continue
            s, e = b[s]
        r = subprocess.run([f"{LLVM}/llvm-objdump", "-d", "--no-show-raw-insn", "--no-leading-addr", "-M", "intel",
                            f"--start-address={s:#x}", f"--stop-address={e:#x}", exe], capture_output=True, text=True)
        print(f"; {s:#x}..{e:#x}")
        addr = s
        for line in r.stdout.splitlines():
            line = line.strip()
            if not line or line.endswith(":") or line.startswith("Disassembly") or "file format" in line:
                continue
            line = re.sub(r" <\.text(\+0x[0-9a-f]+)?>", "", line)
            m = slot.search(line)
            if m and int(m.group(1), 16) in imp:
                line += "    ; " + imp[int(m.group(1), 16)]
            print(line)


main()
