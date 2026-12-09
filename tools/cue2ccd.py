"""A BIN/CUE CD image as a CloneCD image (.ccd, .img, .sub), for Virtual CloneDrive on
the XP VMs, which mounts CloneCD images with their audio tracks but not .cue files
(ROADMAP 10.4.3: the Swedish disc; 10.5.2: the English/Swedish one, a BIN per track).

usage:
  python3 -I tools/cue2ccd.py <image.cue> <out folder> [<name>]

Handles what the PickUp Express images use: BINARY files of 2,352-byte sectors, one
for the disc or one per track (each FILE's INDEX times count from that file's start: the
files are taken one after the other, as the disc's sectors),
MODE1/2352, MODE2/2352 and AUDIO tracks, INDEX 00/01, PREGAP (not stored in the file:
written to the .img as silent sectors, so the later tracks move by its length) and
FLAGS DCP. The .img holds every sector from LBA 0; the .sub has the P channel (set in
pregaps) and the Q channel (track, index, relative and absolute time, CRC) for each,
in CloneCD's layout (96 bytes: P, Q, then R-W zeroed, 12 bytes each). Reads by path;
standard library."""
import os
import re
import sys

SECTOR = 2352


def msf(text):
    m, s, f = (int(x) for x in text.split(":"))
    return (m * 60 + s) * 75 + f


def bcd(n):
    return ((n // 10) << 4) | (n % 10)


def to_msf(sectors):
    return sectors // 4500, (sectors // 75) % 60, sectors % 75


def crc16(data):
    c = 0
    for b in data:
        c ^= b << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021) if c & 0x8000 else c << 1
            c &= 0xffff
    return c ^ 0xffff


def parse(path):
    """the BINARY files in order with their sizes in sectors, and the tracks, their INDEX
    times as sectors from the first file's start"""
    tracks = []
    files = []  # (path, sectors)
    base = 0    # the current file's first sector among all the files'
    for line in open(path, encoding="latin-1"):
        w = line.strip()
        m = re.match(r'FILE\s+"?(.*?)"?\s+BINARY$', w, re.I)
        if m:
            f = os.path.join(os.path.dirname(path), m.group(1))
            size = os.path.getsize(f)
            if size % SECTOR:
                sys.exit(f"{f}: not whole {SECTOR}-byte sectors")
            base = sum(n for _, n in files)
            files.append((f, size // SECTOR))
            continue
        m = re.match(r"TRACK\s+(\d+)\s+(\S+)", w, re.I)
        if m:
            mode = m.group(2).upper()
            if mode not in ("AUDIO", "MODE1/2352", "MODE2/2352"):
                sys.exit(f"track mode {mode}: not handled")
            tracks.append({"n": int(m.group(1)), "mode": mode, "pregap": 0, "index": {}, "dcp": False})
            continue
        if w.upper().startswith("PREGAP"):
            tracks[-1]["pregap"] = msf(w.split()[1])
        elif w.upper().startswith("INDEX"):
            _, i, t = w.split()
            tracks[-1]["index"][int(i)] = base + msf(t)
        elif w.upper().startswith("FLAGS"):
            tracks[-1]["dcp"] = "DCP" in w.upper()
    if not files:
        sys.exit("no BINARY FILE")
    return files, tracks


class Files:
    """the BINARY files read one after the other, as one"""
    def __init__(self, files):
        self.paths = [p for p, _ in files]
        self.f = None

    def read(self, n):
        out = b""
        while len(out) < n:
            if self.f is None:
                if not self.paths:
                    break
                self.f = open(self.paths.pop(0), "rb")
            b = self.f.read(n - len(out))
            if not b:
                self.f.close()
                self.f = None
                continue
            out += b
        return out

    def close(self):
        if self.f:
            self.f.close()

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()


def main():
    cue, out = sys.argv[1], sys.argv[2]
    files, tracks = parse(cue)
    name = sys.argv[3] if len(sys.argv) > 3 else os.path.splitext(os.path.basename(cue))[0]
    file_sectors = sum(n for _, n in files)
    # File positions -> disc LBAs: each PREGAP inserts its sectors before the track's
    # first stored sector.
    shift = 0
    for t in tracks:
        shift += t["pregap"]
        t["shift"] = shift
        t["lba"] = {i: v + shift for i, v in t["index"].items()}
        if t["pregap"]:
            t["lba"][0] = t["lba"][1] - t["pregap"] if 0 not in t["index"] else t["lba"][0]
        t["start"] = min(t["lba"].values())
        t["control"] = (0x4 if t["mode"] != "AUDIO" else 0) | (0x2 if t["dcp"] else 0)
    total = file_sectors + shift
    os.makedirs(out, exist_ok=True)
    # .img: the file's sectors, silent pregap sectors inserted
    inserts = {t["index"].get(0, t["index"][1]): t["pregap"] for t in tracks if t["pregap"]}
    with Files(files) as src, open(os.path.join(out, name + ".img"), "wb") as img:
        pos = 0
        for at in sorted(inserts):
            n = at - pos
            while n:
                k = min(n, 4096)
                img.write(src.read(k * SECTOR))
                n -= k
            img.write(b"\0" * SECTOR * inserts[at])
            pos = at
        while True:
            b = src.read(4096 * SECTOR)
            if not b:
                break
            img.write(b)
    # .sub: P and Q for every sector
    with open(os.path.join(out, name + ".sub"), "wb") as sub:
        k = 0
        for lba in range(total):
            while k + 1 < len(tracks) and lba >= tracks[k + 1]["start"]:
                k += 1
            t = tracks[k]
            i1 = t["lba"][1]
            index = 1 if lba >= i1 else 0
            rel = lba - i1 if index else i1 - lba
            q = bytes([(t["control"] << 4) | 1, bcd(t["n"]), bcd(index), *map(bcd, to_msf(rel)), 0,
                       *map(bcd, to_msf(lba + 150))])
            c = crc16(q)
            q += bytes([c >> 8, c & 0xff])
            p = b"\xff" * 12 if index == 0 else b"\0" * 12
            sub.write(p + q + b"\0" * 72)
    # .ccd
    first, last = tracks[0], tracks[-1]
    xa = any(t["mode"] == "MODE2/2352" for t in tracks)
    entries = [(0xa0, first["control"], (first["n"], 0x20 if xa else 0, 0)),
               (0xa1, last["control"], (last["n"], 0, 0)),
               (0xa2, last["control"], to_msf(total + 150))]
    entries += [(t["n"], t["control"], to_msf(t["lba"][1] + 150)) for t in tracks]
    lines = ["[CloneCD]", "Version=3", "[Disc]", f"TocEntries={len(entries)}", "Sessions=1",
             "DataTracksScrambled=0", "CDTextLength=0", "[Session 1]",
             f"PreGapMode={2 if first['mode'] == 'MODE2/2352' else 1 if first['mode'] == 'MODE1/2352' else 0}",
             "PreGapSubC=0"]
    for e, (point, control, (pm, ps, pf)) in enumerate(entries):
        lines += [f"[Entry {e}]", "Session=1", f"Point={point:#04x}", "ADR=0x01", f"Control={control:#04x}",
                  "TrackNo=0", "AMin=0", "ASec=0", "AFrame=0", "ALBA=-150", "Zero=0",
                  f"PMin={pm}", f"PSec={ps}", f"PFrame={pf}", f"PLBA={(pm * 60 + ps) * 75 + pf - 150}"]
    for t in tracks:
        mode = {"AUDIO": 0, "MODE1/2352": 1, "MODE2/2352": 2}[t["mode"]]
        lines += [f"[TRACK {t['n']}]", f"MODE={mode}"]
        for i in sorted(t["lba"]):
            lines.append(f"INDEX {i}={t['lba'][i]}")
    open(os.path.join(out, name + ".ccd"), "w", newline="\r\n").write("\n".join(lines) + "\n")
    print(f"{name}.ccd/.img/.sub: {total} sectors ({shift} of pregap added), {len(tracks)} tracks"
          + (f" from {len(files)} files" if len(files) > 1 else ""))
    for t in tracks:
        print(f"  track {t['n']:2} {t['mode']:10} index 1 at LBA {t['lba'][1]}" + (f", pregap {t['pregap']}" if t["pregap"] else ""))


main()
