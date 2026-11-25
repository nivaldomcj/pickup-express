"""GtDevice renderer-plugin vtables (PickUp Express gt*.dll / Cc.dll).

usage:
  python3 -I tools/re/gtdevice.py plugins <gt*.dll>...      # compare plugin vtables
  python3 -I tools/re/gtdevice.py vftable <Cc.dll> <Class> [nslots]
                                                            # exported ??_7Class@@6B@
  python3 -I tools/re/gtdevice.py dialogs <exe>              # RT_DIALOG controls

`plugins`: dllCreate -> operator new(size) -> constructor; the constructor's
last `mov DWORD PTR [reg],imm32` is the vtable. Each slot resolves to a Cc.dll
import (through a local `jmp [IAT]` thunk) or a local function with its
`ret N` (thiscall: N = stack-argument bytes) and the instruction count up to
that first ret (a size hint; 1 means the body is a bare `ret`).

Needs i686-w64-mingw32-objdump (Homebrew mingw-w64) for disassembly.
Reads the game files by path only; prints JSON lines / text, writes nothing.
"""
import json
import re
import struct
import subprocess
import sys

OBJDUMP = "i686-w64-mingw32-objdump"
NSLOTS = 49


class PE:
    def __init__(self, path):
        self.path = path
        b = self.b = open(path, "rb").read()
        e = struct.unpack_from("<I", b, 0x3C)[0]
        nsec = struct.unpack_from("<H", b, e + 6)[0]
        optsz = struct.unpack_from("<H", b, e + 20)[0]
        opt = e + 24
        self.base = struct.unpack_from("<I", b, opt + 28)[0]
        self.dd = opt + 96
        self.secs = []
        for i in range(nsec):
            s = e + 24 + optsz + i * 40
            vsz, va, rsz, raw = struct.unpack_from("<IIII", b, s + 8)
            self.secs.append((va, max(vsz, rsz), raw))
        self.iat = self._imports()
        self.exports = self._exports()

    def off(self, rva):
        for va, sz, raw in self.secs:
            if va <= rva < va + sz:
                return raw + rva - va
        raise ValueError(hex(rva))

    def u32(self, va):
        return struct.unpack_from("<I", self.b, self.off(va - self.base))[0]

    def cstr(self, rva):
        o = self.off(rva)
        return self.b[o:self.b.index(b"\0", o)].decode("latin-1")

    def _dir(self, i):
        return struct.unpack_from("<II", self.b, self.dd + 8 * i)

    def _imports(self):
        iat = {}
        rva, size = self._dir(1)
        if not size:
            return iat
        o = self.off(rva)
        while True:
            oft, _, _, namerva, ft = struct.unpack_from("<IIIII", self.b, o)
            if not namerva:
                return iat
            dll = self.cstr(namerva)
            t, i = oft or ft, 0
            while True:
                v = struct.unpack_from("<I", self.b, self.off(t) + 4 * i)[0]
                if not v:
                    break
                nm = f"#{v & 0xffff}" if v & 0x80000000 else self.cstr(v + 2)
                iat[self.base + ft + 4 * i] = f"{dll}!{nm}"
                i += 1
            o += 20

    def _exports(self):
        ex = {}
        rva, size = self._dir(0)
        if not size:
            return ex
        eo = self.off(rva)
        _, nnames, af, an, ao = struct.unpack_from("<IIIII", self.b, eo + 20)
        for i in range(nnames):
            nm = self.cstr(struct.unpack_from("<I", self.b, self.off(an) + 4 * i)[0])
            o = struct.unpack_from("<H", self.b, self.off(ao) + 2 * i)[0]
            ex[nm] = self.base + struct.unpack_from("<I", self.b, self.off(af) + 4 * o)[0]
        return ex

    def dis(self, start, length):
        out = subprocess.run([OBJDUMP, "-d", "-M", "intel", f"--start-address={start:#x}",
                              f"--stop-address={start + length:#x}", self.path],
                             capture_output=True, text=True, check=True).stdout
        rows = []
        for line in out.splitlines():
            m = re.match(r"\s*([0-9a-f]+):\s+(?:[0-9a-f]{2} )+\s*(.*)", line)
            if m:
                rows.append((int(m.group(1), 16), m.group(2).strip()))
        return rows

    def thunk_target(self, va):
        """Import name if va is a `jmp DWORD PTR [IAT]` thunk."""
        o = self.off(va - self.base)
        if self.b[o:o + 2] == b"\xff\x25":
            return self.iat.get(struct.unpack_from("<I", self.b, o + 2)[0])
        return None

    def first_ret(self, va, limit=0x2000):
        for i, (_, ins) in enumerate(self.dis(va, limit)):
            m = re.match(r"ret\s*(0x[0-9a-f]+)?$", ins)
            if m:
                return (int(m.group(1), 16) if m.group(1) else 0), i + 1
        return None, None


def short_name(imp):
    nm = imp.split("!", 1)[1]
    m = re.match(r"\?(\w+)@(\w+)@@", nm)
    return f"{m.group(2)}::{m.group(1)}" if m else nm


def plugin_slots(pe, vtable, n=NSLOTS):
    """Resolve n vtable slots: Cc.dll import (inherited) or local function + ret N."""
    slots = []
    for i in range(n):
        p = pe.u32(vtable + 4 * i)
        imp = pe.thunk_target(p)
        if imp:
            slots.append({"slot": i, "addr": hex(p), "inherited": short_name(imp), "import": imp})
        else:
            r, k = pe.first_ret(p)
            slots.append({"slot": i, "addr": hex(p), "ret": r, "ninstr": k})
    return slots


def plugin_info(path):
    pe = PE(path)
    create = pe.exports["dllCreate"]
    rows = pe.dis(create, 0x60)
    size = next((int(m.group(1), 16) for _, ins in rows
                 if (m := re.match(r"push\s+0x([0-9a-f]+)$", ins))), None)
    ctor = None
    for _, ins in rows:
        m = re.match(r"call\s+0x([0-9a-f]+)", ins)
        if m and not pe.thunk_target(int(m.group(1), 16)):
            ctor = int(m.group(1), 16)
    stores = []
    for _, ins in pe.dis(ctor, 0x200):
        m = re.match(r"mov\s+DWORD PTR \[e[a-z]{2}\],0x([0-9a-f]+)", ins)
        if m:
            stores.append(int(m.group(1), 16))
        if ins.startswith("ret"):
            break
    vtable = stores[-1]
    return {"dll": path.rsplit("/", 1)[-1], "dllCreate": hex(create), "object_size": size,
            "ctor": hex(ctor), "vtable": hex(vtable), "slots": plugin_slots(pe, vtable)}


def plugins(paths):
    for path in paths:
        info = plugin_info(path)
        for s in info["slots"]:
            s.pop("import", None)
        print(json.dumps(info))


def vftable(path, cls, n):
    pe = PE(path)
    byaddr = {}
    for k, v in pe.exports.items():
        byaddr.setdefault(v, []).append(k)
    vt = pe.exports[f"??_7{cls}@@6B@"]
    print(f"{cls} vftable {vt:#x}")
    for i in range(n):
        p = pe.u32(vt + 4 * i)
        names = byaddr.get(p) or ([pe.thunk_target(p)] if pe.thunk_target(p) else ["(not exported)"])
        print(f"{i:3d} +{4 * i:#05x} {p:#x} {' / '.join(names)}")


def dialogs(path):
    pe = PE(path)
    b = pe.b
    rva, _ = pe._dir(2)
    root = pe.off(rva)

    def entries(o):
        nn, ni = struct.unpack_from("<HH", b, o + 12)
        for i in range(nn + ni):
            yield struct.unpack_from("<II", b, o + 16 + 8 * i)

    def wstr(o):
        s = []
        while (c := struct.unpack_from("<H", b, o)[0]):
            s.append(chr(c))
            o += 2
        return "".join(s), o + 2

    def sz_or_ord(o):
        c = struct.unpack_from("<H", b, o)[0]
        if c == 0:
            return None, o + 2
        if c == 0xFFFF:
            return struct.unpack_from("<H", b, o + 2)[0], o + 4
        return wstr(o)

    for typ, d in entries(root):
        if typ != 5:  # RT_DIALOG
            continue
        for name, d2 in entries(root + (d & 0x7FFFFFFF)):
            for lang, d3 in entries(root + (d2 & 0x7FFFFFFF)):
                drva, _ = struct.unpack_from("<II", b, root + d3)
                o = pe.off(drva)
                style, _, cnt = struct.unpack_from("<IIH", b, o)
                p = o + 18
                _, p = sz_or_ord(p)
                _, p = sz_or_ord(p)
                title, p = wstr(p)
                if style & 0x40:  # DS_SETFONT
                    _, p = wstr(p + 2)
                print(f"DIALOG {name:#x} lang {lang:#x} {title!r}")
                for _ in range(cnt):
                    p = (p + 3) & ~3
                    cid = struct.unpack_from("<H", b, p + 16)[0]
                    cls, p = sz_or_ord(p + 18)
                    txt, p = sz_or_ord(p)
                    p += 2 + struct.unpack_from("<H", b, p)[0]
                    print(f"  id={cid} class={cls} text={txt!r}")


def main(argv):
    if len(argv) >= 2 and argv[0] == "plugins":
        plugins(argv[1:])
    elif len(argv) in (3, 4) and argv[0] == "vftable":
        vftable(argv[1], argv[2], int(argv[3]) if len(argv) == 4 else NSLOTS)
    elif len(argv) == 2 and argv[0] == "dialogs":
        dialogs(argv[1])
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
