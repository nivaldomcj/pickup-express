#!/usr/bin/env python3
"""icon.py: the AppImage's icon, drawn here (no game artwork): a 256 x 256 PNG.

usage: python3 -I tools/appimage/icon.py <out.png>

A rounded orange square with a white parcel: plain shapes, Python standard library only."""
import struct
import sys
import zlib

N = 256


def pixel(x, y):
    # the rounded square
    r, m = 40, 8
    cx = min(max(x, m + r), N - 1 - m - r)
    cy = min(max(y, m + r), N - 1 - m - r)
    if (x - cx) ** 2 + (y - cy) ** 2 > r * r:
        return (0, 0, 0, 0)
    # a parcel: a white box with a brown band across and down
    if 64 <= x < 192 and 80 <= y < 192:
        if 120 <= x < 136 or 128 <= y < 144:
            return (120, 72, 32, 255)
        return (250, 246, 236, 255)
    return (232, 120, 32, 255)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__.split("\n\n")[1])
    raw = b"".join(b"\0" + b"".join(bytes(pixel(x, y)) for x in range(N)) for y in range(N))

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", N, N, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    open(sys.argv[1], "wb").write(png)


if __name__ == "__main__":
    main()
