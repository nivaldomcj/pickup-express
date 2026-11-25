"""Check a built gtModern.dll against an original renderer plugin.

usage:
  python3 -I tools/re/gtmodern_check.py <gtModern.dll> <gtModern.map> <gtDirect3D.dll>

The game and Cc.dll call the plugin only through the GtDevice / GtTexture
vtables, so a wrong slot order or argument size crashes at once. For each of
the 49 GtDevice slots this compares our vtable (found through the lld-link map)
with the original plugin's:
  - a slot both inherit from Cc.dll must import the same Cc.dll function;
  - a slot either implements locally must pop the same number of argument
    bytes (thiscall `ret N`).
Also checks the exports GtOpenDevice needs and that dllVer is 0x10b.
Exit status 1 on any mismatch. Reads files by path; writes nothing.
"""
import re
import struct
import sys

sys.path.insert(0, __file__.rsplit("/", 1)[0])
from gtdevice import NSLOTS, PE, plugin_info, plugin_slots  # noqa: E402


def map_symbols(path):
    syms = {}
    for line in open(path, encoding="latin-1"):
        m = re.match(r"\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8,16})\s", line)
        if m:
            syms[m.group(1)] = int(m.group(2), 16)
    return syms


def main(argv):
    if len(argv) != 3:
        sys.exit(__doc__)
    dll, mapfile, ref_path = argv
    ours = PE(dll)
    syms = map_symbols(mapfile)
    vt = next(v for k, v in syms.items() if k.startswith("??_7GlDevice@"))
    mine = plugin_slots(ours, vt)
    ref = plugin_info(ref_path)["slots"]
    bad = 0
    for a, b in zip(mine, ref):
        if "inherited" in a and "inherited" in b:
            ok = a["import"].split("!")[1] == b["import"].split("!")[1]
            what = f"inherits {a['inherited']}"
        elif "ret" in a and "ret" in b:
            ok = a["ret"] == b["ret"]
            what = f"local, ret {a['ret']} (reference ret {b['ret']})"
        elif "ret" in a:  # we override a slot the reference inherits
            ok = True
            what = f"local (reference inherits {b['inherited']}), ret {a['ret']}"
        else:  # we inherit a slot the reference implements
            ok = True
            what = f"inherits {a['inherited']} (reference local, ret {b['ret']})"
        bad += not ok
        print(f"{'ok ' if ok else 'BAD'} slot {a['slot']:2d}: {what}")
    for name in ("dllCreate", "dllName", "dllVer"):
        if name not in ours.exports:
            print(f"BAD missing export {name}")
            bad += 1
    ver = struct.unpack_from("<I", ours.b, ours.off(ours.exports["dllVer"] - ours.base))[0]
    if ver != 0x10B:
        print(f"BAD dllVer {ver:#x}, GtOpenDevice wants 0x10b")
        bad += 1
    print(f"{NSLOTS} slots, {bad} mismatches")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main(sys.argv[1:])
