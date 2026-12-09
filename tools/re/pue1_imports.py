#!/usr/bin/env python3
"""PT-BR's import slots in PUE1's copy of the game code turned into PUE1's (ROADMAP 10.4.5).

    python3 -I tools/re/pue1_imports.py [--write] [--release pue1|pue2]

The substitution build calls Windows, the C runtime and Cc.dll through the exe's
own import slots (src/pue1/game/sys.h, crt.h; docs/port/game-port.md). The copy
of PT-BR's code (10.4.4) held PT-BR's slots (0x43d000..), which in PUE1's image are
other data: the first substitutes that called DirectInputCreateA jumped to
0x0003d5d4 and crashed at start-up. Each PT-BR slot is matched by its DLL and
function name (or ordinal) to PUE1's slot (0x43c000..), read from both exes'
import directories; slots PUE1 does not import are listed. exe.h and exe.cpp keep
PT-BR's section bounds for comparison and are skipped. Safe to run again: PUE1's
slots are not PT-BR's. Without --write only lists. --release pue2 (10.5.2): PUE2's
Pickup2.exe and src/pue2 (its slots also 0x43c000..)."""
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


def iat(p):
    b = open(p, 'rb').read(); pe=struct.unpack_from('<I',b,0x3c)[0]; n=struct.unpack_from('<H',b,pe+6)[0]; opt=pe+24
    secs=[struct.unpack_from('<8sIIII',b,opt+0xe0+40*i) for i in range(n)]
    def off(rva):
        for _,vs,va,rs,ro in secs:
            if va<=rva<va+max(vs,rs): return rva-va+ro
    imp=struct.unpack_from('<I',b,opt+0x68)[0]; o=off(imp); out={}
    while True:
        ilt,_,_,nm,ia=struct.unpack_from('<5I',b,o)
        if not nm: break
        dll=b[off(nm):b.index(b'\0',off(nm))].decode().upper()
        t=off(ilt or ia); k=0
        while True:
            e=struct.unpack_from('<I',b,t+4*k)[0]
            if not e: break
            name=('#%d'%(e&0xffff)) if e&0x80000000 else b[off(e)+2:b.index(b'\0',off(e)+2)].decode()
            out[0x400000+ia+4*k]=dll+'!'+name; k+=1
        o+=20
    return out


def main():
    write = "--write" in ARGS
    pt, sv = iat(os.path.join(ROOT, PT)), iat(os.path.join(ROOT, SV))
    byname = {v: k for k, v in sv.items()}
    hits = []
    for d, _, ns in os.walk(REL.path(REL.tree)):
        for n in ns:
            if not n.endswith((".h", ".cpp", ".def", ".inc")) or n in ("exe.h", "exe.cpp"):
                continue
            p = os.path.join(d, n)
            s = open(p, encoding="utf-8").read()

            def sub(m):
                a = int(m.group(1), 16)
                if a not in pt or sv.get(a) == pt[a]:
                    return m.group(0)
                q = byname.get(pt[a])
                hits.append((os.path.relpath(p, ROOT), hex(a), pt[a], hex(q) if q else f"not in {REL.name}"))
                return "0x%06x" % q if q else m.group(0)

            s2 = re.sub(r"(?<![0-9A-Za-z_])0x(43[cd][0-9a-f]{3})\b", sub, s)
            if write and s2 != s:
                open(p, "w", encoding="utf-8").write(s2)
    for h in hits:
        print(*h)
    print(f"{len(hits)} slots{'' if write else ' (dry run)'}")


main()
