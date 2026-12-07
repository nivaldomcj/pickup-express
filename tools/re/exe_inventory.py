"""Function inventory of a PickUp Express program (any release): Ghidra's functions plus
the ones Ghidra missed, as docs/game/pickup-exe.md "How the inventory was built" (ROADMAP
10.4.1). The binaries have no RTTI, so Ghidra does not follow the vtables.

usage:
  python3 -I tools/re/exe_inventory.py <exe> <ghidra decompile dir> [<out.json>]

<ghidra decompile dir> holds decompile-index.json (REA decompile_all, layout address),
e.g. analysis/pue1-exe. Prints a summary; writes the inventory as JSON when <out.json> is
given. Found:

  ghidra        Ghidra's functions (their bodies' extents)
  vtable slot   runs of pointers into .text in .rdata, starting at an address that code
                stores as an immediate (mov [reg+off], imm32: MSVC's constructors) and cut at
                the next such address
  code pointer  an address in .text that code pushes or stores as an immediate (thread
                procedures, callbacks, window and dialog procedures)
  data pointer  an address in .text held in .rdata/.data outside the vtables (SEH scope
                tables)
  call target   a direct call/jmp rel32 target outside every body found so far

A function found here and not by Ghidra extends to the next known start, less trailing
int3/nop padding (an upper bound; PT-BR's earlier inventory followed the branches).
Reads the files by path only; standard library."""
import json
import os
import struct
import sys


def sections(d):
    pe = struct.unpack_from("<I", d, 0x3c)[0]
    base = struct.unpack_from("<I", d, pe + 0x34)[0]
    nsec = struct.unpack_from("<H", d, pe + 6)[0]
    opt = struct.unpack_from("<H", d, pe + 20)[0]
    out = {}
    for i in range(nsec):
        o = pe + 24 + opt + 40 * i
        name = d[o:o + 8].rstrip(b"\0").decode()
        vs, va, rs, ra = struct.unpack_from("<IIII", d, o + 8)
        data = d[ra:ra + min(vs, rs)] + b"\0" * max(0, vs - rs)
        out[name] = (base + va, data)
    return base, out


def modrm_len(b, i):
    """Bytes after the opcode for a ModRM operand at b[i] (ModRM, SIB, displacement)."""
    m = b[i]
    mod, rm = m >> 6, m & 7
    n = 1
    if mod != 3 and rm == 4:
        n += 1
        if mod == 0 and (b[i + 1] & 7) == 5:
            n += 4
    if mod == 0 and rm == 5:
        n += 4
    elif mod == 1:
        n += 1
    elif mod == 2:
        n += 4
    return n


def immediates(code, va):
    """(instruction address, imm32, kind) for every push imm32, mov reg, imm32 and
    mov r/m32, imm32 at any offset (a byte scan: some are inside other instructions)."""
    out = []
    n = len(code)
    for i in range(n - 5):
        op = code[i]
        if op == 0x68:
            out.append((va + i, struct.unpack_from("<I", code, i + 1)[0], "push"))
        elif 0xB8 <= op <= 0xBF:
            out.append((va + i, struct.unpack_from("<I", code, i + 1)[0], "movreg"))
        elif op == 0xC7 and i + 2 < n and ((code[i + 1] >> 3) & 7) == 0 and (code[i + 1] >> 6) != 3:
            k = i + 1 + modrm_len(code, i + 1)
            if k + 4 <= n:
                out.append((va + i, struct.unpack_from("<I", code, k)[0], "store"))
    return out


def rel_targets(code, va):
    """(instruction address, target, 'call'|'jmp') for E8/E9 rel32 at any offset."""
    out = []
    for i in range(len(code) - 4):
        if code[i] in (0xE8, 0xE9):
            t = (va + i + 5 + struct.unpack_from("<i", code, i + 1)[0]) & 0xffffffff
            out.append((va + i, t, "call" if code[i] == 0xE8 else "jmp"))
    return out


def ghidra_bodies(gdir):
    idx = json.load(open(os.path.join(gdir, "decompile-index.json")))
    out = {}
    for f in idx["functions"]:
        r = (f.get("body") or {}).get("ranges") or []
        if r:
            out[int(f["address"], 16)] = {"name": f.get("name"),
                                          "ranges": [(int(x["start"], 16), int(x["end"], 16) + 1) for x in r]}
    return idx.get("target_sha256"), out


def inside(bodies, a):
    for s, b in bodies.items():
        for lo, hi in b["ranges"]:
            if lo <= a < hi:
                return s
    return None


def main():
    exe, gdir = sys.argv[1], sys.argv[2]
    out_path = sys.argv[3] if len(sys.argv) > 3 else None
    d = open(exe, "rb").read()
    import hashlib
    sha = hashlib.sha256(d).hexdigest()
    gsha, bodies = ghidra_bodies(gdir)
    if gsha and gsha != sha:
        sys.exit(f"{gdir} is the decompile of {gsha}, not of {exe} ({sha})")
    base, secs = sections(d)
    tva, text = secs[".text"]
    tend = tva + len(text)
    rva_, rdata = secs[".rdata"]
    rend = rva_ + len(rdata)
    dva, ddata = secs[".data"]

    def in_text(v):
        return tva <= v < tend

    # Only immediates inside Ghidra's bodies count as code (the byte scan finds many
    # inside other instructions and in data).
    code_ranges = sorted(r for b in bodies.values() for r in b["ranges"])

    def in_code(a):
        import bisect
        k = bisect.bisect_right(code_ranges, (a, 0xffffffff)) - 1
        return k >= 0 and code_ranges[k][0] <= a < code_ranges[k][1]

    imms = [x for x in immediates(text, tva) if in_code(x[0])]
    stored_rdata = {}
    for at, v, kind in imms:
        if rva_ <= v < rend and kind in ("store", "movreg"):
            stored_rdata.setdefault(v, []).append(at)

    def dword(a):
        if rva_ <= a < rend - 3:
            return struct.unpack_from("<I", rdata, a - rva_)[0]
        return None

    # vtables: a stored .rdata address whose dwords point into .text, cut at the next
    # stored address
    starts_sorted = sorted(stored_rdata)
    vtables = []
    for i, v in enumerate(starts_sorted):
        nxt = starts_sorted[i + 1] if i + 1 < len(starts_sorted) else rend
        slots = []
        a = v
        while a < nxt:
            w = dword(a)
            if w is None or not in_text(w):
                break
            slots.append(w)
            a += 4
        if slots:
            stored_by = sorted({inside(bodies, x) or x for x in stored_rdata[v]})
            vtables.append({"vtable": hex(v), "slots": [hex(s) for s in slots],
                            "stored_by": [hex(s) for s in stored_by]})
    vt_ranges = [(int(t["vtable"], 16), int(t["vtable"], 16) + 4 * len(t["slots"])) for t in vtables]

    known = dict((s, "ghidra") for s in bodies)
    found = {}

    def add(a, how):
        if a in known or a in found:
            return
        if inside(bodies, a) is not None:
            return
        found[a] = how

    for t in vtables:
        for s in t["slots"]:
            add(int(s, 16), "vtable slot")
    for at, v, kind in imms:
        if in_text(v):
            add(v, "code pointer")
    # DirectInput's data formats (c_dfDIKeyboard, ...: dinput.lib) are linked into .text;
    # their DIDATAFORMAT headers {dwSize 24, dwObjSize 16, dwFlags, dwDataSize, dwNumObjs,
    # rgodf} in .rdata point at them: data, not code
    data_in_text = []
    for o in range(0, len(rdata) - 23, 4):
        size, objsize, _, _, num, rgodf = struct.unpack_from("<6I", rdata, o)
        if size == 24 and objsize == 16 and 0 < num < 1024 and in_text(rgodf):
            data_in_text.append({"start": hex(rgodf), "end": hex(rgodf + 16 * num),
                                 "what": f"DIDATAFORMAT objects ({num}), header {rva_ + o:#x}"})
    not_code = {int(x["start"], 16) for x in data_in_text}
    for sec_va, data in ((rva_, rdata), (dva, ddata)):
        for o in range(0, len(data) - 3, 4):
            a = sec_va + o
            if any(lo <= a < hi for lo, hi in vt_ranges):
                continue
            v = struct.unpack_from("<I", data, o)[0]
            if in_text(v) and v not in not_code:
                add(v, "data pointer")
    # call targets from code found so far, repeated until nothing new
    while True:
        all_starts = sorted(set(known) | set(found))
        new = 0
        ext = extents(all_starts, bodies, text, tva, tend)
        ranges = sorted(ext.values())
        for at, t, kind in rel_targets(text, tva):
            if not (any(lo <= at < hi for lo, hi in ranges) and in_text(t)):
                continue
            if t in known or t in found:
                continue
            # a Ghidra body's holes are its own code (MSVC places cold blocks after the
            # return); a jmp into another function's extent is a tail inside it, a call
            # may split a function found here (a thunk after it)
            if any(s <= t < max(h for _, h in b["ranges"]) for s, b in bodies.items()):
                continue
            if kind == "jmp" and any(lo <= t < hi for lo, hi in ranges):
                continue
            found[t] = f"{kind} target"
            new += 1
        if not new:
            break
    all_starts = sorted(set(known) | set(found))
    ext = extents(all_starts, bodies, text, tva, tend)

    callers = {}
    for at, t, kind in rel_targets(text, tva):
        for s, (lo, hi) in ext.items():
            if lo <= at < hi:
                if t in ext and t != s:
                    callers.setdefault(t, set()).add(s)
                break
    funcs = []
    for s in all_starts:
        lo, hi = ext[s]
        funcs.append({"address": hex(s), "size": hi - lo,
                      "ghidra_name": bodies[s]["name"] if s in bodies else None,
                      "source": "ghidra" if s in bodies else "inventory",
                      "found_by": None if s in bodies else found[s],
                      "callers": len(callers.get(s, ())),
                      "vtable_slots": [f"{t['vtable']}[{i}]" for t in vtables for i, x in enumerate(t["slots"]) if int(x, 16) == s] or None})
    code = sum(f["size"] for f in funcs)
    print(f"{os.path.basename(exe)} sha256 {sha}")
    print(f".text {tva:#x}..{tend:#x} ({len(text)} bytes); .rdata {rva_:#x}; .data {dva:#x} (virtual {len(ddata):#x})")
    print(f"functions: {len(funcs)} ({len(bodies)} Ghidra, {len(found)} more), {code} bytes")
    from collections import Counter
    for k, n in Counter(found.values()).most_common():
        print(f"  {k}: {n}")
    print(f"vtables: {len(vtables)}; data in .text: {', '.join(x['start'] for x in data_in_text) or 'none'}")
    if out_path:
        json.dump({"target": f"{os.path.basename(exe)} sha256 {sha}", "generated_by": "tools/re/exe_inventory.py",
                   "note": "static; sizes of non-Ghidra functions run to the next known start",
                   "functions": funcs, "vtables": vtables, "data_in_text": data_in_text}, open(out_path, "w"), indent=1)


def extents(starts, bodies, text, tva, tend):
    out = {}
    for i, s in enumerate(starts):
        nxt = starts[i + 1] if i + 1 < len(starts) else tend
        if s in bodies:
            hi = max(h for _, h in bodies[s]["ranges"])
            out[s] = (s, min(hi, nxt) if hi > s else nxt)
        else:
            e = nxt
            while e > s + 1 and text[e - 1 - tva] in (0xCC, 0x90):
                e -= 1
            out[s] = (s, e)
    return out


main()
