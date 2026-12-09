"""Decode (and re-encode) PickupExpress.cfg, the PT-BR PickUp Express settings/records file,
and PUE2's Pickup.cfg (the English/Swedish release: a 0x98-byte header, 10.5.3).

Format and encoding: docs/formats/pickupexpress-cfg.md.

    python3 -I tools/pucfg.py <PickupExpress.cfg>            # print as JSON
    python3 -I tools/pucfg.py <PickupExpress.cfg> --raw OUT  # write the decoded bytes
    python3 -I tools/pucfg.py <PickupExpress.cfg> --unlock OUT "Gamemode: Stuntrace" ...
                                                             # a copy without those locked items
"""
import json
import struct
import sys

HEADER = 0x94    # PT-BR's header; PUE2's is 0x98 (header_size)
HEADER_PUE2 = 0x98
TABLE = 356      # records table: level name + 6 entries
TABLE_HEAD = 20
ENTRY = 56
LOCK = 64


def xor_block(buf, file_size):
    """Each block is XORed with a key that starts at the file size's low byte and
    grows by the number of bytes left after each byte. The same call encodes and decodes."""
    out = bytearray(buf)
    key = file_size & 0xFF
    left = len(buf)
    for i in range(len(out)):
        out[i] ^= key
        left -= 1
        key = (key + left) & 0xFF
    return out


def cstr(b):
    return b.split(b'\0', 1)[0].decode('latin-1')


def header_size(data):
    """PT-BR's header (0x94) or PUE2's (0x98): the one whose block decodes to the magic and
    whose counts give the file's size. Both are one block, so the key differs after byte 0."""
    n = len(data)
    for size in (HEADER, HEADER_PUE2):
        if n < size:
            continue
        h = xor_block(data[:size], n)
        tables, locks = struct.unpack_from('<ii', h, 0x7C)
        if h[:4] == b'PCF3' and size + tables * TABLE + locks * LOCK == n:
            return size
    raise ValueError(f'no PT-BR or PUE2 settings header fits ({n} bytes)')


def decode(data):
    n = len(data)
    hsize = header_size(data)
    h = xor_block(data[:hsize], n)
    tables, locks = struct.unpack_from('<ii', h, 0x7C)
    out = {
        'player': {'name': cstr(h[0x04:0x14]), 'character': cstr(h[0x14:0x24]),
                   'car': cstr(h[0x24:0x34]), 'field_0x34': cstr(h[0x34:0x44])},
        'player2': {'name': cstr(h[0x45:0x58]), 'character': cstr(h[0x5C:0x6C]),
                    'car': cstr(h[0x6C:0x7C])},
        'field_0x84': struct.unpack_from('<i', h, 0x84)[0],
        'records': [],
        'locked': [],
    }
    if hsize == HEADER:
        out.update({'volume_0x88': struct.unpack_from('<f', h, 0x88)[0],
                    'volume_0x8c': struct.unpack_from('<f', h, 0x8C)[0],
                    'input_0x90': h[0x90], 'tutorial_0x91': h[0x91]})
    else:
        # PUE2 (its load 0x40e410): the input byte first, the volumes after it.
        out.update({'release': 'PUE2', 'input_0x88': h[0x88],
                    'volume_0x8c': struct.unpack_from('<f', h, 0x8C)[0],
                    'volume_0x90': struct.unpack_from('<f', h, 0x90)[0],
                    'tutorial_0x94': h[0x94]})
    off = hsize
    for _ in range(tables):
        t = xor_block(data[off:off + TABLE], n)
        off += TABLE
        rows = []
        for e in range(6):
            s = t[TABLE_HEAD + e * ENTRY:TABLE_HEAD + (e + 1) * ENTRY]
            rows.append({'name': cstr(s[0:16]), 'character': cstr(s[16:32]), 'car': cstr(s[32:48]),
                         'points': struct.unpack_from('<i', s, 48)[0],
                         'field_52': struct.unpack_from('<i', s, 52)[0]})
        out['records'].append({'level': cstr(t[0:16]), 'entries': rows})
    for _ in range(locks):
        out['locked'].append(cstr(xor_block(data[off:off + LOCK], n)))
        off += LOCK
    return out


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    data = open(argv[1], 'rb').read()
    if len(argv) == 4 and argv[2] == '--raw':
        n = len(data)
        hsize = header_size(data)
        h = xor_block(data[:hsize], n)
        tables, locks = struct.unpack_from('<ii', h, 0x7C)
        raw = bytearray(h)
        off = hsize
        for size in [TABLE] * tables + [LOCK] * locks:
            raw += xor_block(data[off:off + size], n)
            off += size
        open(argv[3], 'wb').write(raw)
        return 0
    if len(argv) >= 5 and argv[2] == '--unlock':
        n = len(data)
        hsize = header_size(data)
        h = bytearray(xor_block(data[:hsize], n))
        tables, locks = struct.unpack_from('<ii', h, 0x7C)
        blocks = []
        off = hsize
        for _ in range(tables):
            blocks.append(xor_block(data[off:off + TABLE], n))
            off += TABLE
        kept = []
        for _ in range(locks):
            b = xor_block(data[off:off + LOCK], n)
            off += LOCK
            if cstr(b) not in argv[4:]:
                kept.append(b)
        struct.pack_into('<i', h, 0x80, len(kept))
        m = hsize + tables * TABLE + len(kept) * LOCK
        out = xor_block(h, m)
        for b in blocks + kept:
            out += xor_block(b, m)
        open(argv[3], 'wb').write(out)
        print(f'{locks - len(kept)} unlocked, {len(kept)} locked items left')
        return 0
    print(json.dumps(decode(data), indent=2, ensure_ascii=False))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
