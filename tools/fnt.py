"""PickUp Express .fnt bitmap fonts (Cc.dll GtFont).

usage:
  python3 -I tools/fnt.py info <file.fnt>...
  python3 -I tools/fnt.py coverage <file.fnt> <file.lang>   # characters of the UI text the font lacks
  python3 -I tools/fnt.py render <file.fnt> <out.png> <text> [scale]

Format and drawing rules: docs/formats/fnt.md. Parsing follows GtFont::Read
(Cc.dll 0x100401b0): skip to a "[Font]" line (any case), stop at the next
"[...]" line, ignore lines under 4 characters, key = text up to the first '='
or space outside quotes, values = space-separated. "HSpace = n"; "'c' = x y w h
texture" fills glyph slot c (Latin-1 byte), first definition wins, texture is
<font dir>/<texture>.gti. Standard library only; reads by path.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gti  # noqa: E402

CONTROL_COLOURS = {1: (255, 0, 0), 2: (0, 255, 0), 3: (0, 0, 255), 4: (255, 255, 0),
                   5: (255, 0, 255), 6: (0, 255, 255), 7: (255, 255, 255)}


def parse(path):
    text = open(path, "rb").read().decode("latin-1")
    lines = text.replace("\r\n", "\n").replace("\r", "\n").split("\n")
    font = {"hspace": 0, "glyphs": {}, "path": path}
    i = 0
    while i < len(lines) and lines[i].lower() != "[font]":
        i += 1
    for line in lines[i + 1:]:
        if len(line) < 4:
            continue
        if line.startswith("[") and line.endswith("]"):
            break
        # key: up to the first '=' or ' ' outside quotes
        quoted, k = False, 0
        while k < len(line) and (quoted or line[k] not in "= "):
            if line[k] == "'":
                quoted = not quoted
            k += 1
        if k == len(line):
            continue
        key, rest = line[:k], line[k:].lstrip(" ")
        if rest.startswith("="):
            rest = rest[1:]
        elif line[k] == " ":
            continue  # "key value" without '=': GtFont::Read gives up on the line
        values = rest.split()
        if key.lower() == "hspace" and len(values) == 1:
            font["hspace"] = int(values[0])
        elif len(key) == 3 and key[0] == "'" and key[2] == "'" and len(values) == 5:
            c = ord(key[1])
            if c not in font["glyphs"]:  # first definition wins
                x, y, w, h = (int(v) for v in values[:4])
                font["glyphs"][c] = (x, y, w, h, values[4])
    return font


def textures(font):
    out = {}
    d = os.path.dirname(os.path.abspath(font["path"]))
    for *_, tex in font["glyphs"].values():
        if tex in out:
            continue
        cand = [f for f in os.listdir(d) if f.lower() == tex.lower() + ".gti"]
        if cand:
            out[tex] = gti.to_rgba(gti.pick(gti.parse(open(os.path.join(d, cand[0]), "rb").read())))
        else:
            out[tex] = None
    return out


def line_height(font, line):
    hs = [font["glyphs"][ord(c)][3] for c in line if ord(c) in font["glyphs"]]
    return (max(hs) if hs else 0) + 1


def render(font, text, scale=1):
    """Left/top aligned, white, like GtFont::Print with default state."""
    texs = textures(font)
    lines = text.split("\n")
    widths = []
    for ln in lines:
        w = 0
        for c in ln:
            g = font["glyphs"].get(ord(c))
            if g:
                w += g[2] + font["hspace"]
            elif ord(c) > 7:
                w += 4 + font["hspace"]
        widths.append(w)
    W = max(widths + [1]) + 2
    H = sum(line_height(font, ln) for ln in lines) + 2
    img = bytearray(W * H * 4)
    y = 1
    colour = (255, 255, 255)
    for ln in lines:
        x = 1
        for c in ln:
            o = ord(c)
            if o in CONTROL_COLOURS:
                colour = CONTROL_COLOURS[o]
                continue
            g = font["glyphs"].get(o)
            if not g:  # missing glyph: a filled 4x4 box in the current colour
                for yy in range(4):
                    for xx in range(4):
                        p = ((y + yy) * W + x + xx) * 4
                        img[p:p + 4] = bytes(colour + (255,))
                x += 4 + font["hspace"]
                continue
            gx, gy, gw, gh, tex = g
            t = texs.get(tex)
            if t:
                tw, th, px = t
                for yy in range(gh):
                    for xx in range(gw):
                        sx, sy = gx + xx, gy + yy
                        if not (0 <= sx < tw and 0 <= sy < th and y + yy < H and x + xx < W):
                            continue
                        s = (sy * tw + sx) * 4
                        a = px[s + 3]
                        if a == 0:
                            continue
                        d = ((y + yy) * W + x + xx) * 4
                        for k in range(3):
                            img[d + k] = (px[s + k] * colour[k] * a // 255 + img[d + k] * (255 - a)) // 255
                        img[d + 3] = max(img[d + 3], a)
            x += gw + font["hspace"]
        y += line_height(font, ln)
    if scale != 1:
        W2, H2 = W * scale, H * scale
        big = bytearray(W2 * H2 * 4)
        for yy in range(H2):
            for xx in range(W2):
                s = ((yy // scale) * W + xx // scale) * 4
                big[(yy * W2 + xx) * 4:(yy * W2 + xx) * 4 + 4] = img[s:s + 4]
        W, H, img = W2, H2, big
    return W, H, bytes(img)


def main(argv):
    if len(argv) >= 2 and argv[0] == "info":
        for p in argv[1:]:
            f = parse(p)
            texs = sorted({g[4] for g in f["glyphs"].values()})
            chars = "".join(chr(c) for c in sorted(f["glyphs"]))
            print(f"{os.path.basename(p)}: {len(f['glyphs'])} glyphs, HSpace {f['hspace']}, textures {texs}")
            print(f"  {chars}")
    elif len(argv) == 3 and argv[0] == "coverage":
        f = parse(argv[1])
        text = open(argv[2], "rb").read().decode("latin-1")
        values = [ln.split("=", 1)[1] for ln in text.splitlines() if "=" in ln]
        used = {}
        for v in values:
            for c in v.replace("\\n", "\n"):
                if ord(c) > 31:
                    used[c] = used.get(c, 0) + 1
        missing = {c: n for c, n in used.items() if ord(c) not in f["glyphs"]}
        print(f"{len(used)} distinct characters in the text; missing in {os.path.basename(argv[1])}: "
              + (" ".join(f"{c!r}x{n}" for c, n in sorted(missing.items())) or "none"))
    elif len(argv) >= 4 and argv[0] == "render":
        f = parse(argv[1])
        text = argv[3].encode("utf-8").decode("utf-8").replace("\\n", "\n")
        scale = int(argv[4]) if len(argv) > 4 else 1
        gti.write_png(argv[2], *render(f, text, scale))
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
