#!/usr/bin/env python3
"""Disassemble functions of the PT-BR Pickup.exe (Intel syntax, compact).

    python3 -I tools/dis.py <disc>/Pickup.exe 0x41cdd0 [0x42cd90 ...]

Function bounds come from analysis/pickup-exe/decompile-index.json (Ghidra's
bodies) when the address is a known entry; otherwise pass start:end."""
import json
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LLVM = os.environ.get("LLVM") or subprocess.run(["brew", "--prefix", "llvm"], capture_output=True, text=True).stdout.strip() + "/bin"


def bounds():
    path = os.path.join(ROOT, "analysis/pickup-exe/decompile-index.json")
    out = {}
    if os.path.exists(path):
        for f in json.load(open(path))["functions"]:
            r = f.get("body", {}).get("ranges") or []
            if r:
                out[int(f["address"], 16)] = (int(r[0]["start"], 16), int(r[-1]["end"], 16) + 1)
    return out


def main():
    exe, args = sys.argv[1], sys.argv[2:]
    b = bounds()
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
            print(line)


main()
