#!/usr/bin/env python3
"""Compare two TGA frames pixel by pixel (renderer checks, docs/port/gtmodern.md).

    python3 -I tools/tga_diff.py <a.tga> <b.tga> [--png diff.png] [--scale N]

Reads uncompressed (type 2) and RLE (type 10) true-colour TGAs, 24 or 32 bits,
either row order: the game's own screenshots (ScreenShots/imageNNN.tga, RLE,
top-down) and gtModern's frame dumps (GTMODERN_SHOT, uncompressed, bottom-up).
Alpha is ignored. Prints the share of identical pixels, the largest channel
difference, a histogram of per-pixel differences, the bounding box of the
differing pixels and the per-channel mean (b - a). With --png, writes a
picture of |a - b| (times --scale, default 16) for looking at where they
differ. Standard library only.
"""
import argparse
import struct
import sys
import zlib


def load_tga(path):
    """Return (width, height, rows) with rows[y] a bytes of RGB triples, top row first."""
    data = open(path, 'rb').read()
    id_len, cmap_type, img_type = data[0], data[1], data[2]
    if cmap_type != 0 or img_type not in (2, 10):
        sys.exit('%s: only true-colour TGA (type 2 or 10) is supported, got type %d'
                 % (path, img_type))
    w, h = struct.unpack('<HH', data[12:16])
    bpp, desc = data[16], data[17]
    if bpp not in (24, 32):
        sys.exit('%s: %d bits per pixel not supported' % (path, bpp))
    bp = bpp // 8
    pos = 18 + id_len + (struct.unpack('<H', data[5:7])[0] * ((data[7] + 7) // 8) if cmap_type else 0)
    n = w * h
    if img_type == 2:
        px = data[pos:pos + n * bp]
    else:  # RLE: packet header, then 1 pixel (run) or count pixels (raw)
        out = bytearray()
        while len(out) < n * bp:
            head = data[pos]
            pos += 1
            count = (head & 0x7f) + 1
            if head & 0x80:
                out += data[pos:pos + bp] * count
                pos += bp
            else:
                out += data[pos:pos + count * bp]
                pos += count * bp
        px = bytes(out[:n * bp])
    if len(px) < n * bp:
        sys.exit('%s: truncated pixel data' % path)
    top_down = bool(desc & 0x20)
    rows = []
    for y in range(h):
        src = y if top_down else h - 1 - y
        row = px[src * w * bp:(src + 1) * w * bp]
        rgb = bytearray(w * 3)
        rgb[0::3] = row[2::bp]  # stored B, G, R(, A)
        rgb[1::3] = row[1::bp]
        rgb[2::3] = row[0::bp]
        rows.append(bytes(rgb))
    return w, h, rows


def write_png(path, w, h, rows):
    raw = b''.join(b'\0' + r for r in rows)

    def chunk(tag, body):
        return struct.pack('>I', len(body)) + tag + body + struct.pack('>I', zlib.crc32(tag + body))
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n')
        f.write(chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)))
        f.write(chunk(b'IDAT', zlib.compress(raw)))
        f.write(chunk(b'IEND', b''))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('a')
    ap.add_argument('b')
    ap.add_argument('--png', help='write |a - b| as a PNG')
    ap.add_argument('--scale', type=int, default=16, help='diff PNG gain (default 16)')
    args = ap.parse_args()

    wa, ha, ra = load_tga(args.a)
    wb, hb, rb = load_tga(args.b)
    if (wa, ha) != (wb, hb):
        sys.exit('sizes differ: %dx%d vs %dx%d' % (wa, ha, wb, hb))
    w, h = wa, ha

    same = 0
    worst = 0
    hist = {}  # max channel difference -> pixel count
    bbox = [w, h, -1, -1]
    sums = [0, 0, 0]
    diff_rows = []
    for y in range(h):
        a, b = ra[y], rb[y]
        out = bytearray(w * 3)
        for x in range(w):
            i = x * 3
            d0, d1, d2 = b[i] - a[i], b[i + 1] - a[i + 1], b[i + 2] - a[i + 2]
            sums[0] += d0
            sums[1] += d1
            sums[2] += d2
            m = max(abs(d0), abs(d1), abs(d2))
            hist[m] = hist.get(m, 0) + 1
            if m == 0:
                same += 1
                continue
            worst = max(worst, m)
            bbox = [min(bbox[0], x), min(bbox[1], y), max(bbox[2], x), max(bbox[3], y)]
            out[i] = min(255, abs(d0) * args.scale)
            out[i + 1] = min(255, abs(d1) * args.scale)
            out[i + 2] = min(255, abs(d2) * args.scale)
        diff_rows.append(bytes(out))

    n = w * h
    print('%dx%d: %d of %d pixels identical (%.3f%%), largest channel difference %d'
          % (w, h, same, n, 100.0 * same / n, worst))
    if same < n:
        print('differing pixels in x %d..%d, y %d..%d' % (bbox[0], bbox[2], bbox[1], bbox[3]))
        print('mean (b - a) per channel: R %+.4f G %+.4f B %+.4f' % tuple(s / n for s in sums))
        print('pixels by largest channel difference:')
        for lo, hi in ((1, 1), (2, 2), (3, 4), (5, 8), (9, 16), (17, 32), (33, 64), (65, 255)):
            c = sum(v for k, v in hist.items() if lo <= k <= hi)
            if c:
                print('  %3d..%-3d %8d (%.3f%%)' % (lo, hi, c, 100.0 * c / n))
    if args.png:
        write_png(args.png, w, h, diff_rows)
        print('wrote', args.png)


if __name__ == '__main__':
    main()
