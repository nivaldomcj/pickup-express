"""PickUp Express .vcfg vehicle configs (magic PEV7, 193 bytes).

usage:
  python3 -I tools/vcfg.py dump <file.vcfg>...          # every field, one file per block
  python3 -I tools/vcfg.py table <file-or-dir>...       # one row per vehicle, key fields
  python3 -I tools/vcfg.py diff <a.vcfg> <b.vcfg>       # fields that differ

Layout from Pickup.exe's loader (0x432930): fields are read one by one with
fread in this order, unaligned; "dst" is the field's offset in the 0xE8-byte
vehicle record. Names are ours (docs/formats/vcfg.md); most are inferred.
Standard library only; reads by path.
"""
import os
import struct
import sys

# (name, type, count, dst offset in the vehicle record)
FIELDS = [
    ("magic", "4s", 1, None),
    ("name", "32s", 1, 0x1c),
    ("flag_11", "B", 1, 0x11),
    ("vec_78", "f", 3, 0x78),
    ("vec_84", "f", 3, 0x84),
    ("inertia_box", "f", 3, 0x90),     # CcRigidBody::AddMassiveBlock(size, mass)
    ("spawn_offset", "f", 3, 0x9c),    # added to the spawn transform
    ("vec_a8", "f", 3, 0xa8),
    ("mass", "f", 1, 0x5c),            # rigid body mass
    ("f_60", "f", 1, 0x60),
    ("f_dc", "f", 1, 0xdc),
    ("f_e0", "f", 1, 0xe0),
    ("f_e4", "f", 1, 0xe4),
    ("f_70", "f", 1, 0x70),
    ("f_74", "f", 1, 0x74),
    ("k_b4", "f", 1, 0xb4),            # wheel force x mass (lateral?)
    ("k_b8", "f", 1, 0xb8),            # wheel force x mass
    ("k_bc", "f", 1, 0xbc),            # wheel force x mass, when vehicle+0x159
    ("k_c0", "f", 1, 0xc0),            # wheel force x mass, when vehicle+0x158
    ("k_c4", "f", 1, 0xc4),            # used in a steering rotation
    ("k_c8", "f", 1, 0xc8),
    ("wheel_attach_dy", "f", 1, 0xcc),  # wheel attachment = wheel node + (0, dy, 0)
    ("wheel_vec_y", "f", 1, 0xd0),     # wheel vector (0, y, 0)
    ("wheel_param", "f", 1, 0xd4),
    ("k_d8", "f", 1, 0xd8),            # spring-like term x mass
    ("i_48", "I", 1, 0x48),
    ("i_4c", "I", 1, 0x4c),
    ("i_50", "I", 1, 0x50),
    ("i_54", "I", 1, 0x54),
    ("i_58", "I", 1, 0x58),
    ("f_68", "f", 1, 0x68),
    ("f_6c", "f", 1, 0x6c),
]
SIZE = 193


def parse(path):
    b = open(path, "rb").read()
    if len(b) != SIZE or b[:4] != b"PEV7":
        raise ValueError(f"{path}: not a 193-byte PEV7 file ({len(b)} bytes, {b[:4]!r})")
    out, o = {}, 0
    for name, t, n, _ in FIELDS:
        size = struct.calcsize("<" + t) * n
        v = struct.unpack_from("<" + t * n if t not in ("4s", "32s") else "<" + t, b, o)
        o += size
        if t in ("4s", "32s"):
            v = v[0].split(b"\0")[0].decode("latin-1")
        elif n == 1:
            v = v[0]
        out[name] = v
    assert o == SIZE
    return out


def fmt(v):
    if isinstance(v, float):
        return f"{v:.4g}"
    if isinstance(v, tuple):
        return "(" + " ".join(fmt(x) for x in v) + ")"
    return str(v)


def files(args):
    out = []
    for a in args:
        if os.path.isdir(a):
            for r, _, fs in os.walk(a):
                out += [os.path.join(r, f) for f in fs if f.lower().endswith(".vcfg")]
        else:
            out.append(a)
    return sorted(out)


def main(argv):
    if len(argv) >= 2 and argv[0] == "dump":
        for p in argv[1:]:
            print(p)
            for k, v in parse(p).items():
                print(f"  {k:16} {fmt(v)}")
    elif len(argv) >= 2 and argv[0] == "table":
        cols = ["name", "mass", "inertia_box", "spawn_offset", "wheel_attach_dy", "wheel_vec_y", "wheel_param",
                "k_b4", "k_b8", "k_d8", "i_48", "i_4c", "i_50", "i_54"]
        print("file\t" + "\t".join(cols))
        for p in files(argv[1:]):
            v = parse(p)
            print(os.path.basename(p) + "\t" + "\t".join(fmt(v[c]) for c in cols))
    elif len(argv) == 3 and argv[0] == "diff":
        a, b = parse(argv[1]), parse(argv[2])
        for k in a:
            if a[k] != b[k]:
                print(f"  {k:16} {fmt(a[k])}  ->  {fmt(b[k])}")
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
