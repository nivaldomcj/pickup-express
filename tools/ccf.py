"""Read PickUp Express .ccf scene files (Cc.dll CcRoom::LoadScene).

usage:
  python3 -I tools/ccf.py summary <file-or-dir>...      # counts per file
  python3 -I tools/ccf.py verify <file-or-dir>...       # strict parse of every chunk
  python3 -I tools/ccf.py dump <file.ccf> [--max N]     # entities, readable
  python3 -I tools/ccf.py markers <file-or-dir>...      # gameplay markers (null user data)
  python3 -I tools/ccf.py obj <file.ccf> <out-dir>      # OBJ + MTL + PNG textures

Format: docs/formats/ccf.md. "CcFf", u32 0x98092901, then one chunk 0x0001.
Chunk = u16 tag, u32 length (including the 6-byte header), data. Entities mix
fixed fields with sub-chunks, in the order the engine's loader reads them.
The parser is strict: every chunk must be consumed exactly, and unknown tags
are reported. Standard library only; reads game files by path.
"""
import collections
import math
import os
import struct
import sys
import unicodedata

VERSION = 0x98092901


class CcfError(ValueError):
    pass


class Chunk:
    """Cursor over one chunk's data."""

    def __init__(self, b, start, end, tag, path):
        self.b, self.o, self.end, self.tag, self.path = b, start, end, tag, path

    def left(self):
        return self.end - self.o

    def _take(self, n):
        if self.o + n > self.end:
            raise CcfError(f"{self.path}: read past end of chunk {self.tag:#06x} at {self.o:#x}")
        v = self.b[self.o:self.o + n]
        self.o += n
        return v

    def u8(self):
        return self._take(1)[0]

    def u32(self):
        return struct.unpack("<I", self._take(4))[0]

    def f32(self):
        return struct.unpack("<f", self._take(4))[0]

    def block(self, n):
        return self._take(n)

    def has_chunks(self):
        return self.o < self.end

    def open(self, expect=None):
        if self.o + 6 > self.end:
            raise CcfError(f"{self.path}: no room for a chunk at {self.o:#x}")
        tag, ln = struct.unpack_from("<HI", self.b, self.o)
        if ln < 6 or self.o + ln > self.end:
            raise CcfError(f"{self.path}: bad chunk {tag:#06x} length {ln} at {self.o:#x}")
        c = Chunk(self.b, self.o + 6, self.o + ln, tag, f"{self.path}/{tag:04x}")
        self.o += ln
        if expect is not None and tag != expect:
            raise CcfError(f"{c.path}: expected {expect:#06x}")
        return c

    def done(self):
        if self.o != self.end:
            raise CcfError(f"{self.path}: {self.end - self.o} unread bytes")


# ---- primitive chunks -------------------------------------------------------

def string(c):            # 0xF020: u32 length (incl. NUL) + chars
    n = c.u32()
    s = c.block(n)
    c.done()
    return s.rstrip(b"\0").decode("latin-1")


def vec3(c):              # 0xF030 (colour) / 0xF040 (vector)
    v = (c.f32(), c.f32(), c.f32())
    c.done()
    return v


def name(c):              # 0xF010: name + prefix strings
    n = string(c.open(0xF020))
    p = string(c.open(0xF020))
    c.done()
    return n, p


def rotation(c):          # 0xF070: F040 (3 floats, mode 1) or F050 (3 x F040 rows)
    inner = c.open()
    if inner.tag == 0xF040:
        r = ("v3", vec3(inner))
    elif inner.tag == 0xF050:
        r = ("m33", tuple(vec3(inner.open(0xF040)) for _ in range(3)))
        inner.done()
    else:
        raise CcfError(f"{inner.path}: unknown rotation chunk")
    c.done()
    return r


def srt(c):               # node transform: F040 translation, f32 scale, F070 rotation
    t = vec3(c.open(0xF040))
    s = c.f32()
    r = rotation(c.open(0xF070))
    return {"t": t, "scale": s, "rot": r}


def bsp(c, stats):        # 0xF0C0 node
    stats["bsp nodes"] += 1
    node = {}
    for side in ("front", "back"):
        if c.u32():
            node[side] = bsp(c.open(0xF0C0), stats)
    node["a"] = vec3(c.open(0xF040))
    node["b"] = vec3(c.open(0xF040))
    polys = []
    while c.has_chunks():
        p = c.open(0xF0C1)
        vs = [vec3(p.open(0xF040)) for _ in range(5)]
        polys.append({"v": vs, "poly": p.u32(), "object": p.u32()})
        p.done()
    stats["bsp polys"] += len(polys)
    node["polys"] = polys
    c.done()
    return node


def bsp_list(c, stats):   # 0x1200 / 0x1201 / 0x4101: list of F0C0 trees
    out = []
    while c.has_chunks():
        out.append(bsp(c.open(0xF0C0), stats))
    c.done()
    return out


# ---- entities ---------------------------------------------------------------

def room(c, stats):       # 0x1100
    r = {"name": name(c.open(0xF010)), "ref": c.u32(), "bsp": [], "bsp2": []}
    while c.has_chunks():
        k = c.open()
        if k.tag == 0x1200:
            r["bsp"] += bsp_list(k, stats)
        elif k.tag == 0x1201:
            r["bsp2"] += bsp_list(k, stats)
        elif k.tag == 0xF0C0:
            r["bsp"].append(bsp(k, stats))
        else:
            raise CcfError(f"{k.path}: unknown tag in room")
    return r


def material(c):          # 0x2100
    m = {"name": name(c.open(0xF010)), "ref": c.u32()}
    while c.has_chunks():
        k = c.open()
        if k.tag == 0x2110:
            m["texture"] = string(k.open())
            k.done()
        elif k.tag == 0x2140:
            m["colour1"] = vec3(k.open(0xF030))
            m["colour2"] = vec3(k.open(0xF030))
            m["f2140"] = k.f32()
            k.done()
        elif k.tag == 0x2150:
            m["b2150"] = (k.u8(), k.u8(), k.u32())
            k.done()
        elif k.tag == 0x2152:
            m["v2152"] = (k.u32(), k.f32(), k.f32())
            k.done()
        elif k.tag == 0x2153:
            m["v2153"] = (k.u32(), k.f32(), k.f32(), k.f32())
            k.done()
        else:
            raise CcfError(f"{k.path}: unknown tag in material")
    return m


def mesh_bp(c, stats):    # 0x3100
    m = {"name": name(c.open(0xF010)), "ref": c.u32(), "flags": (c.u8(), c.u8()),
         "parent": c.u32(), "centre": vec3(c.open(0xF040)), "radius": c.f32()}
    m["srt_rot"] = rotation(c.open(0xF070))
    verts, polys = [], []
    while c.has_chunks():
        k = c.open()
        if k.tag == 0x3110:
            v = {"pos": vec3(k.open(0xF040))}
            while k.has_chunks():
                a = k.open()
                if a.tag == 0xF030:
                    v["colour"] = vec3(a)
                elif a.tag == 0xF040:
                    v["normal"] = vec3(a)
                elif a.tag == 0x4500:  # not read by the engine (skipped by CloseChunk)
                    v["x4500"] = a.u32()
                    a.done()
                    stats["x4500 values"][v["x4500"]] = stats["x4500 values"].get(v["x4500"], 0) + 1
                else:
                    raise CcfError(f"{a.path}: unknown tag in vertex")
            verts.append(v)
        elif k.tag == 0x3120:
            p = {"v": (k.u32(), k.u32(), k.u32()), "material": k.u32()}
            while k.has_chunks():
                a = k.open()
                if a.tag == 0xF060:
                    p["uv"] = tuple((a.f32(), a.f32()) for _ in range(3))
                    a.done()
                elif a.tag == 0xF090:
                    kind = a.u32()
                    n = {1: 1, 3: 3, 4: 3}.get(kind)
                    if n is None:
                        raise CcfError(f"{a.path}: paint type {kind}")
                    p["paint"] = (kind, [vec3(a.open(0xF030)) for _ in range(n)])
                    a.done()
                else:
                    raise CcfError(f"{a.path}: unknown tag in polygon")
            polys.append(p)
        elif k.tag == 0xF0A0:
            m["vampire"] = k.u32()
            k.done()
        elif k.tag == 0xF0B2:
            m["fb2"] = k.u8()
            k.done()
        elif k.tag == 0xF0D0:
            m["fd0"] = (k.u32(), k.f32(), k.f32())
            k.done()
        else:
            raise CcfError(f"{k.path}: unknown tag in mesh")
    m["verts"], m["polys"] = verts, polys
    stats["vertices"] += len(verts)
    stats["polygons"] += len(polys)
    return m


def light_body(c, l):     # chunks shared by light blueprints and instances
    while c.has_chunks():
        k = c.open()
        if k.tag == 0x4320:
            l["flare"] = [k.f32() for _ in range(4)]
            if k.has_chunks():
                l["flare_tex"] = (string(k.open()), string(k.open()))
            k.done()
        elif k.tag in (0x4310, 0x4311):
            if k.tag == 0x4311:
                l["flag4311"] = k.u8()
            l["kind"] = k.tag
            l["f140"] = k.f32()
            l["colour"] = vec3(k.open(0xF030))
            l["f144"], l["f148"] = k.f32(), k.f32()
            if k.has_chunks():
                l["lightmap"] = string(k.open())
            k.done()
        elif k.tag == 0x4330:
            l["dir"] = vec3(k.open(0xF040))
            l["f170"], l["f174"] = k.f32(), k.f32()
            k.done()
        elif k.tag == 0xF0B0:
            l["fb0"] = k.u32()
            k.done()
        else:
            raise CcfError(f"{k.path}: unknown tag in light")


def null_body(c, n):
    while c.has_chunks():
        k = c.open(0x4210)
        size = k.u32()
        n["data"] = k.block(size)
        k.done()


def blueprint(c, stats):  # 0x3000 children
    if c.tag == 0x3100:
        return "mesh", mesh_bp(c, stats)
    e = {"name": name(c.open(0xF010)), "ref": c.u32(), "u2": c.u32(), "parent": c.u32()}
    e.update(srt(c))
    if c.tag == 0x4200:
        null_body(c, e)
        return "null", e
    if c.tag == 0x4300:
        light_body(c, e)
        return "light", e
    raise CcfError(f"{c.path}: unknown blueprint tag")


def instance(c, stats):   # 0x4000 children
    e = {"name": name(c.open(0xF010)), "ref": c.u32()}
    if c.tag == 0x4100:
        e.update(mesh=c.u32(), room=c.u32(), parent=c.u32(), flag=c.u8(),
                 portal_type=c.u32(), portal_room=c.u32())
        e.update(srt(c))
        while c.has_chunks():
            k = c.open()
            if k.tag == 0x4101:
                e.setdefault("bsp", []).extend(bsp_list(k, stats))
            elif k.tag == 0xF0B0:
                e["fb0"] = k.u32()
                k.done()
            elif k.tag == 0xF0B1:
                e["fb1"] = k.u32()
                k.done()
            else:
                raise CcfError(f"{k.path}: unknown tag in object")
        return "object", e
    e.update(room=c.u32(), parent=c.u32())
    e.update(srt(c))
    if c.tag == 0x4200:
        null_body(c, e)
        return "null", e
    if c.tag == 0x4300:
        light_body(c, e)
        return "light", e
    raise CcfError(f"{c.path}: unknown instance tag")


def parse(path):
    b = open(path, "rb").read()
    if b[:4] != b"CcFf":
        raise CcfError(f"{path}: not a CcFf file")
    if struct.unpack_from("<I", b, 4)[0] != VERSION:
        raise CcfError(f"{path}: version {struct.unpack_from('<I', b, 4)[0]:#x}")
    top = Chunk(b, 8, len(b), 0, os.path.basename(path))
    root = top.open(0x0001)
    top.done()
    stats = collections.Counter()
    stats["x4500 values"] = {}
    scene = {"rooms": [], "materials": [], "blueprints": [], "instances": []}
    while root.has_chunks():
        sec = root.open()
        while sec.has_chunks():
            c = sec.open()
            if sec.tag == 0x1000 and c.tag == 0x1100:
                scene["rooms"].append(room(c, stats))
            elif sec.tag == 0x2000 and c.tag == 0x2100:
                scene["materials"].append(material(c))
            elif sec.tag == 0x3000:
                scene["blueprints"].append(blueprint(c, stats))
            elif sec.tag == 0x4000:
                scene["instances"].append(instance(c, stats))
            else:
                raise CcfError(f"{c.path}: unknown section/tag")
            c.done()
    scene["stats"] = stats
    return scene


# ---- commands ---------------------------------------------------------------

MARKERS = {b"PKP1": "pickup", b"PKP0": "pickup (no lists)", b"DRP1": "drop", b"DRP0": "drop (lists)",
           b"SPWN": "spawn", b"FUEL": "fuel", b"AIP0": "ai"}


def marker(data):
    """Null user data used by Pickup.exe (docs/formats/markers.md): magic (read
    big-endian by the game), then for PKPx/DRPx two optional lists: u8 flag at 4,
    char[256] at 5; u8 flag at 0x105, char[256] at 0x106 (CRLF-separated names).
    Returns (kind, allow list, deny list) or None."""
    if len(data) < 4 or data[:4] not in MARKERS:
        return None
    lists = []
    for flag_at in (4, 0x105):
        if len(data) > flag_at and data[flag_at]:
            raw = data[flag_at + 1:flag_at + 257].split(b"\0")[0].decode("latin-1")
            lists.append([x for x in raw.replace("\r", "\n").split("\n") if x])
        else:
            lists.append(None)
    return MARKERS[data[:4]], lists[0], lists[1]


def files(args):
    out = []
    for a in args:
        if os.path.isdir(a):
            for r, _, fs in os.walk(a):
                out += [os.path.join(r, f) for f in fs if f.lower().endswith(".ccf")]
        else:
            out.append(a)
    return sorted(out)


def summary_line(s):
    bp = collections.Counter(k for k, _ in s["blueprints"])
    inst = collections.Counter(k for k, _ in s["instances"])
    st = s["stats"]
    return (f"rooms={len(s['rooms'])} materials={len(s['materials'])} "
            f"bp(mesh={bp['mesh']} null={bp['null']} light={bp['light']}) "
            f"inst(object={inst['object']} null={inst['null']} light={inst['light']}) "
            f"verts={st['vertices']} polys={st['polygons']} bsp={st['bsp nodes']}/{st['bsp polys']}")


def rot_matrix(rot):
    kind, v = rot
    if kind == "m33":
        return v
    # mode 1: three floats; treated as Euler angles in radians (X, Y, Z) — unverified
    x, y, z = v
    cx, sx, cy, sy, cz, sz = math.cos(x), math.sin(x), math.cos(y), math.sin(y), math.cos(z), math.sin(z)
    return ((cy * cz, cy * sz, -sy),
            (sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy),
            (cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy))


def find_texture(ccf_path, name):
    """Search like the game (Pickup.exe search paths): the scene's folder and its
    Textures subfolder (Towns\\<t>\\Textures, Vehicles\\<v>\\Textures, Packages\\<p>\\Textures),
    then General\\Textures at the disc root."""
    d = os.path.dirname(os.path.abspath(ccf_path))
    bases = [d, os.path.join(d, "Textures")]
    root = d
    while root != os.path.dirname(root):
        if os.path.isdir(os.path.join(root, "General")):
            bases += [os.path.join(root, "General", "Textures"), os.path.join(root, "Posters")]
            break
        root = os.path.dirname(root)
    want = unicodedata.normalize("NFC", name + ".gti").lower()
    for base in bases:
        if os.path.isdir(base):
            for fn in os.listdir(base):  # macOS stores names decomposed (NFD)
                if unicodedata.normalize("NFC", fn).lower() == want:
                    return os.path.join(base, fn)
    return None


def write_obj(scene, outdir, ccf_path):
    """Placed meshes (objects, portals skipped) as OBJ + MTL + PNG textures.
    world = v * R + t (row vectors; checked visually on Downtown), scale 1."""
    import gti  # tools/gti.py
    os.makedirs(os.path.join(outdir, "textures"), exist_ok=True)
    stem = os.path.splitext(os.path.basename(ccf_path))[0]
    meshes = {m["ref"]: m for k, m in scene["blueprints"] if k == "mesh"}
    mats = {m["ref"]: m for m in scene["materials"]}
    with open(os.path.join(outdir, stem + ".mtl"), "w") as f:
        for m in scene["materials"]:
            f.write(f"newmtl m{m['ref']:x}\nKd 1 1 1\n")
            tex = m.get("texture")
            src = find_texture(ccf_path, tex) if tex else None
            if src:
                png = os.path.join("textures", tex + ".png")
                if not os.path.exists(os.path.join(outdir, png)):
                    g = gti.parse(open(src, "rb").read())
                    gti.write_png(os.path.join(outdir, png), *gti.to_rgba(gti.pick(g)))
                f.write(f"map_Kd {png}\n")
            f.write("\n")
    vbase = tbase = 1
    with open(os.path.join(outdir, stem + ".obj"), "w") as f:
        f.write(f"# {stem}: from a PickUp Express .ccf (tools/ccf.py); game-derived, do not commit\n")
        f.write(f"mtllib {stem}.mtl\n")
        for kind, e in scene["instances"]:
            if kind != "object" or e["mesh"] not in meshes or e["portal_type"] == 0:
                continue
            m = meshes[e["mesh"]]
            R, t, s = rot_matrix(e["rot"]), e["t"], e["scale"]
            f.write(f"o {e['name'][0] or 'object'}_{e['ref']:x}\n")
            for v in m["verts"]:
                x, y, z = v["pos"]
                w = [s * (x * R[0][i] + y * R[1][i] + z * R[2][i]) + t[i] for i in range(3)]
                f.write(f"v {w[0]:.5f} {w[1]:.5f} {w[2]:.5f}\n")
            cur = None
            for p in m["polys"]:
                mn = f"m{p['material']:x}" if p["material"] in mats else None
                if mn and mn != cur:
                    f.write(f"usemtl {mn}\n")
                    cur = mn
                vi = [vbase + i for i in p["v"]]
                if "uv" in p:
                    for u, v in p["uv"]:
                        f.write(f"vt {u:.5f} {1 - v:.5f}\n")
                    f.write("f " + " ".join(f"{a}/{tbase + j}" for j, a in enumerate(vi)) + "\n")
                    tbase += 3
                else:
                    f.write("f " + " ".join(str(a) for a in vi) + "\n")
            vbase += len(m["verts"])


def main(argv):
    if len(argv) >= 2 and argv[0] in ("summary", "verify"):
        bad = 0
        for p in files(argv[1:]):
            try:
                s = parse(p)
                print(f"{p}: {summary_line(s)}" if argv[0] == "summary" else f"{p}: ok")
            except CcfError as e:
                bad += 1
                print(f"{p}: ERROR {e}")
        if argv[0] == "verify":
            print(f"{len(files(argv[1:])) - bad} ok, {bad} failed")
    elif len(argv) >= 2 and argv[0] == "dump":
        opts = dict(zip(argv[2::2], argv[3::2]))
        mx = int(opts.get("--max", 5))
        s = parse(argv[1])
        print(summary_line(s))
        for r in s["rooms"][:mx]:
            print("room", r["name"], hex(r["ref"]), "bsp trees", len(r["bsp"]), len(r["bsp2"]))
        for m in s["materials"][:mx]:
            print("material", {k: v for k, v in m.items()})
        for k, e in s["blueprints"][:mx]:
            short = {x: y for x, y in e.items() if x not in ("verts", "polys", "data")}
            print("blueprint", k, short, f"verts={len(e.get('verts', []))} polys={len(e.get('polys', []))}"
                  if k == "mesh" else e.get("data", b"")[:60])
        for k, e in s["instances"][:mx]:
            print("instance", k, {x: y for x, y in e.items() if x not in ("bsp", "data")}, e.get("data", b"")[:60])
    elif len(argv) >= 2 and argv[0] == "markers":
        for p in files(argv[1:]):
            s = parse(p)
            counts = collections.Counter()
            rows = []
            for k, e in s["instances"]:
                m = marker(e.get("data", b"")) if k == "null" else None
                if m:
                    counts[m[0]] += 1
                    rows.append((m, e))
            anim = sum(1 for k, e in s["instances"] if k == "object" and e["name"][0][:6].upper() == "ANIMSF")
            print(f"{p}: " + " ".join(f"{k}={v}" for k, v in sorted(counts.items())) + f" ANIMSF-objects={anim}")
            if len(argv) == 2:
                for (kind, allow, deny), e in rows:
                    if kind == "ai":
                        continue
                    t = " ".join(f"{x:.1f}" for x in e["t"])
                    extra = (f" allow={','.join(allow)}" if allow else "") + (f" deny={','.join(deny)}" if deny else "")
                    print(f"  {kind:6} {e['name'][0]:20} ({t}){extra}")
    elif len(argv) == 3 and argv[0] == "obj":
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        write_obj(parse(argv[1]), argv[2], argv[1])
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
