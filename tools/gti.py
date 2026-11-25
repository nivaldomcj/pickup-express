"""Read PickUp Express .gti images (Cc.dll GtImage) and export PNG.

usage:
  python3 -I tools/gti.py info <file.gti>...
  python3 -I tools/gti.py png <file.gti> <out.png> [--format NAME] [--mip N]
  python3 -I tools/gti.py pngdir <in-dir> <out-dir>     # every .gti, best format
  python3 -I tools/gti.py verify <in-dir>               # parse all + check CRC0

Format (docs/formats/gti.md): "GtIm", u32 version 4, then chunks
{char tag[4]; u32 len; data}. "CRC0": u32 checksum. "Imag": u32 GT_FMT,
width, height, palette entries, mip levels; palette (4 bytes per entry,
B G R x); then each mip level, (w*h*bpp/8) >> (2*level) bytes, no row padding.
Only the formats found on the disc are decoded: P8, AP88, RGB888, ARGB8888.
Standard library only; reads game files by path; writes only the PNGs asked for.
"""
import os
import struct
import sys
import zlib

GT_FMT = {0: "NONE", 1: "P4", 2: "AP44", 3: "P8", 4: "AP88", 5: "RGB565",
          6: "ARGB4444", 7: "RGB888", 8: "ARGB8888", 9: "RGB332", 10: "RGB555",
          11: "ARGB1555", 12: "ARGB8332"}
BPP = {1: 4, 2: 8, 3: 8, 4: 16, 5: 16, 6: 16, 7: 24, 8: 32, 9: 8, 10: 16, 11: 16, 12: 16}
PREFERENCE = ["ARGB8888", "RGB888", "AP88", "P8"]


class GtiError(ValueError):
    pass


def parse(data):
    if data[:4] != b"GtIm":
        raise GtiError("not a GtIm file")
    (version,) = struct.unpack_from("<I", data, 4)
    if version != 4:
        raise GtiError(f"version {version}, expected 4")
    out = {"crc": None, "images": []}
    o = 8
    while o < len(data):
        if o + 8 > len(data):
            raise GtiError(f"truncated chunk header at {o:#x}")
        tag, length = struct.unpack_from("<4sI", data, o)
        body = data[o + 8:o + 8 + length]
        if len(body) != length:
            raise GtiError(f"chunk {tag!r} at {o:#x} runs past the end")
        if tag == b"CRC0":
            (crc,) = struct.unpack_from("<I", body, 0)
            out.setdefault("crc_chunks", []).append(crc)
            if out["crc"] is None:  # the engine reads the first one
                out["crc"] = crc
        elif tag == b"Imag":
            out["images"].append(parse_imag(body))
        else:
            out.setdefault("other", []).append(tag.decode("latin-1"))
        o += 8 + length
    return out


def parse_imag(d):
    fmt, w, h, npal, mips = struct.unpack_from("<5I", d, 0)
    if fmt not in BPP:
        raise GtiError(f"unsupported GT_FMT {fmt}")
    pal = d[20:20 + 4 * npal]
    o = 20 + 4 * npal
    levels = []
    for i in range(mips):
        size = (w * h * BPP[fmt] // 8) >> (2 * i)
        levels.append(d[o:o + size])
        o += size
    if o != len(d):
        raise GtiError(f"Imag length mismatch ({len(d) - o} bytes left)")
    return {"format": GT_FMT.get(fmt, str(fmt)), "width": w, "height": h,
            "palette": pal, "palette_entries": npal, "mips": mips, "levels": levels}


def to_rgba(img, level=0):
    """-> (w, h, bytes RGBA)"""
    w, h = img["width"] >> level, img["height"] >> level
    px, pal, fmt = img["levels"][level], img["palette"], img["format"]
    out = bytearray(w * h * 4)
    if fmt == "P8":
        for i, ix in enumerate(px):
            b, g, r = pal[4 * ix:4 * ix + 3]
            out[4 * i:4 * i + 4] = bytes((r, g, b, 255))
    elif fmt == "AP88":
        for i in range(w * h):
            ix, a = px[2 * i], px[2 * i + 1]
            b, g, r = pal[4 * ix:4 * ix + 3]
            out[4 * i:4 * i + 4] = bytes((r, g, b, a))
    elif fmt == "RGB888":  # bytes R G B (GtImage::GetPixel reads byte 0 as the high byte)
        for i in range(w * h):
            out[4 * i:4 * i + 3] = px[3 * i:3 * i + 3]
            out[4 * i + 3] = 255
    elif fmt == "ARGB8888":  # little-endian u32 0xAARRGGBB: bytes B G R A
        for i in range(w * h):
            b, g, r, a = px[4 * i:4 * i + 4]
            out[4 * i:4 * i + 4] = bytes((r, g, b, a))
    else:
        raise GtiError(f"decoding {fmt} not implemented")
    return w, h, bytes(out)


def checksum(g):
    """CRC0 as the engine computes it: zlib CRC-32 over the image converted to
    ARGB8888 (bytes B G R A, all mip levels); opaque images convert with alpha 0."""
    by = {im["format"]: im for im in g["images"]}
    src = next(by[n] for n in PREFERENCE if n in by)
    alpha = src["format"] in ("ARGB8888", "AP88")
    crc = 0
    for lv in range(src["mips"]):
        _, _, rgba = to_rgba(src, lv)
        buf = bytearray(len(rgba))
        buf[0::4], buf[1::4], buf[2::4] = rgba[2::4], rgba[1::4], rgba[0::4]
        if alpha:
            buf[3::4] = rgba[3::4]
        crc = zlib.crc32(buf, crc)
    return crc


def write_png(path, w, h, rgba):
    raw = b"".join(b"\0" + rgba[y * w * 4:(y + 1) * w * 4] for y in range(h))

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def pick(g, name=None):
    by = {im["format"]: im for im in g["images"]}
    if name:
        if name not in by:
            raise GtiError(f"no {name} image (has {', '.join(by)})")
        return by[name]
    for n in PREFERENCE:
        if n in by:
            return by[n]
    raise GtiError("no decodable image")


def main(argv):
    if len(argv) >= 2 and argv[0] == "info":
        for p in argv[1:]:
            try:
                g = parse(open(p, "rb").read())
            except GtiError as e:
                print(f"{p}: ERROR {e}")
                continue
            ims = ", ".join(f"{im['format']} {im['width']}x{im['height']} mips={im['mips']}"
                            + (f" pal={im['palette_entries']}" if im["palette_entries"] else "")
                            for im in g["images"])
            crc = f"{g['crc']:08x}" if g["crc"] is not None else "-"
            print(f"{p}: crc={crc} {ims}" + (f" other={g['other']}" if "other" in g else ""))
    elif len(argv) >= 3 and argv[0] == "png":
        opts = dict(zip(argv[3::2], argv[4::2]))
        g = parse(open(argv[1], "rb").read())
        img = pick(g, opts.get("--format"))
        write_png(argv[2], *to_rgba(img, int(opts.get("--mip", 0))))
    elif len(argv) == 3 and argv[0] == "pngdir":
        n = 0
        for root, _, files in os.walk(argv[1]):
            for fn in files:
                if not fn.lower().endswith(".gti"):
                    continue
                rel = os.path.relpath(os.path.join(root, fn), argv[1])
                dst = os.path.join(argv[2], os.path.splitext(rel)[0] + ".png")
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                write_png(dst, *to_rgba(pick(parse(open(os.path.join(root, fn), "rb").read()))))
                n += 1
        print(f"{n} images written to {argv[2]}")
    elif len(argv) == 2 and argv[0] == "verify":
        res = {"ok": 0, "crc mismatch": 0, "no crc": 0, "error": 0}
        for root, _, files in os.walk(argv[1]):
            for fn in sorted(files):
                if not fn.lower().endswith(".gti"):
                    continue
                p = os.path.join(root, fn)
                try:
                    g = parse(open(p, "rb").read())
                except GtiError as e:
                    res["error"] += 1
                    print(f"{p}: ERROR {e}")
                    continue
                if g["crc"] is None:
                    res["no crc"] += 1
                elif checksum(g) == g["crc"]:
                    res["ok"] += 1
                else:
                    res["crc mismatch"] += 1
                    print(f"{p}: CRC0 {g['crc']:08x} != {checksum(g):08x}")
        print(res)
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
