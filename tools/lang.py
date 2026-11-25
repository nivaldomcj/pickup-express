"""PickUp Express .lang files (UI strings) and the exe's string-ID table.

usage:
  python3 -I tools/lang.py dump <file.lang>                    # id-less key = value list
  python3 -I tools/lang.py check <file.lang> <Pickup.exe>
      # parse like the game; report keys the exe doesn't know and IDs left at "<Error>"

Format (docs/formats/lang.md): Latin-1 text, one "KEY = value" per line; the
game (Pickup.exe FUN_004118e0) splits at the first '=', trims spaces/tabs on
both sides, matches KEY case-insensitively against its table of
{id, "STRING_..."} pairs and keeps the value raw ("\\n" stays two characters).
Standard library only; reads files by path.
"""
import struct
import sys



def parse(path):
    out = {}
    for raw in open(path, "rb").read().split(b"\n"):
        line = raw.rstrip(b"\r\n").decode("latin-1")
        if "=" not in line:
            continue
        key, value = line.split("=", 1)
        key, value = key.strip(" \t"), value.strip(" \t")
        if key and value:
            out[key.upper()] = (key, value)  # later lines replace earlier ones
    return out


def exe_table(exe, va):
    b = open(exe, "rb").read()
    e = struct.unpack_from("<I", b, 0x3C)[0]
    ns = struct.unpack_from("<H", b, e + 6)[0]
    optsz = struct.unpack_from("<H", b, e + 20)[0]
    base = struct.unpack_from("<I", b, e + 24 + 28)[0]
    secs = [struct.unpack_from("<IIII", b, e + 24 + optsz + i * 40 + 8) for i in range(ns)]

    def off(addr):
        r = addr - base
        for vsz, v, rsz, raw in secs:
            if v <= r < v + max(vsz, rsz):
                return raw + r - v
        raise ValueError(hex(addr))

    def cstr(addr):
        p = off(addr)
        return b[p:b.index(b"\0", p)].decode("latin-1")

    if va is None:  # find {0, &"STRING_MOTOR_MANIA"}: the first entry of the table
        s = b.find(b"STRING_MOTOR_MANIA\0")
        for vsz, v, rsz, raw in secs:
            if raw <= s < raw + rsz:
                sva = base + v + s - raw
        at = b.find(struct.pack("<II", 0, sva))
        for vsz, v, rsz, raw in secs:
            if raw <= at < raw + rsz:
                va = base + v + at - raw
    table, i = [], 0
    while True:
        ident, name_va = struct.unpack_from("<II", b, off(va + 8 * i))
        try:
            name = cstr(name_va)
        except ValueError:
            break
        if not name.startswith("STRING_"):
            break
        table.append((ident, name))
        i += 1
    return table


def main(argv):
    if len(argv) == 2 and argv[0] == "dump":
        for key, value in parse(argv[1]).values():
            print(f"{key} = {value}")
    elif len(argv) == 3 and argv[0] == "check":
        strings = parse(argv[1])
        table = exe_table(argv[2], None)
        known = {n.upper() for _, n in table}
        print(f"{len(strings)} keys in file, {len(table)} IDs in exe (0..{max(i for i, _ in table)})")
        for k, (key, _) in strings.items():
            if k not in known:
                print(f"  ignored by the game (unknown key): {key}")
        for ident, name in table:
            if name.upper() not in strings:
                print(f"  ID {ident} {name}: missing, shows <Error>")
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
