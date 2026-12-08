#!/usr/bin/env python3
"""The game object's field offsets in PUE1's copy of the game code turned
into PUE1's (ROADMAP 10.4.5, docs/port/pue1.md, "The game object").

    python3 -I tools/re/pue1_game_offsets.py [--write]

PUE1's game object is 0x1688 bytes against PT-BR's 0x1698: five PT-BR fields
are absent (the help screen's two images, the sponsors list, the sponsor
panel's slide, the sponsor) and PUE1 has one of its own at +0x12b4; the rest
from +0x11a4 on moves by -4 to -0x10 (layout() below; derived from 10.4.1's
layouts and checked against PUE1's own loaders, the image and texture names
of 0x426a00).

Rewritten, in src/pue1 and tests/pue1: an offset from 0x11a0 to 0x1698 as the
second argument of a call whose first is the game object `g` (the port's
convention: at<T>(g, off), ptr<T>(g, off), step(g, off, ...), tex(g, off),
font(g, off), ...). Anything else in that range (named constants, offset
tables, other objects' fields: a car's +0x1190, +0x123c are not the game's)
is listed for reading by hand. An offset PUE1 lacks is never rewritten: it is
listed as such. Without --write only lists. Run once (10.4.5, 2026-12-07): the
lines it lists were then done by hand, and --write now refuses."""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FIRST, END = 0x11a0, 0x1698
ABSENT = {0x11a4: "Info-help image", 0x11bc: "Info-gfun image", 0x1248: "sponsors list",
          0x127c: "sponsor panel slide", 0x12e4: "the sponsor"}


def layout(pt):
    """PT-BR offset -> PUE1 offset, or None if PUE1 has no such field."""
    for a, (lo, hi) in ((a, (a, a + 4)) for a in ABSENT):
        if lo <= pt < hi:
            return None
    if pt < 0x11a4:
        return pt
    if pt < 0x11bc:
        return pt - 4
    if pt < 0x1248:
        return pt - 8
    if pt < 0x127c:
        return pt - 0xc
    if pt < 0x12c4:
        return pt - 0x10
    if pt < 0x12e4:
        return pt - 0xc
    return pt - 0x10


# The low region (found in 10.4.5 from the game's own methods, tools/re/variant_object.py,
# and PUE1's constructor 0x411ec0): 10.4.1's layouts, pairing offsets of every object at
# once, had shown it unmoved. Applied by --low, separately (the first pass had run).
LOW_FIRST, LOW_END = 0x23, 0xd4
LOW_ABSENT = {0x23: "championship page reset", 0x24: "championship on", 0x5c: "help scroll",
              0x60: "help line count", 0x64: "help up/down held", 0xd0: "the Global Fun menu"}


def layout_low(pt):
    """PT-BR offset in [0x23, 0xd4) -> PUE1's, or None if PUE1 has no such field."""
    if pt in (0x23, 0x24) or 0x5c <= pt < 0x68 or 0xd0 <= pt < 0xd4:
        return None
    if pt < 0x28:
        return pt - 2  # window active, device ready, skip Present
    if pt < 0x54:
        return pt
    if pt < 0x5c:
        return pt + 0xc  # header y, credits scroll (PUE1 has three dwords of its own at +0x54)
    if pt < 0x74:
        return pt
    return pt + 4  # settings .. the Quit menu (PUE1's mouse-control byte at +0x74)


CALL = re.compile(r"(\(\s*g\s*,\s*)0x(1[0-9a-fA-F]{3})\b")
LIT = re.compile(r"(?<![0-9A-Za-z_])0x(1[0-9a-fA-F]{3})(?![0-9A-Za-z])")


def files():
    for top in ("src/pue1", "tests/pue1"):
        for d, _, names in os.walk(os.path.join(ROOT, top)):
            for n in names:
                if n.endswith((".h", ".cpp", ".def", ".inc")) and n != "all.def":
                    yield os.path.join(d, n)


def main_low():
    write = "--write" in sys.argv[1:]
    if write and "kSettings = 0x78" in open(os.path.join(ROOT, "src/pue1/game/town.h")).read():
        sys.exit("pue1_game_offsets.py --low: src/pue1 has PUE1's low game offsets already")
    rewritten, absent_calls, others = [], [], []
    for path in files():
        rel = os.path.relpath(path, ROOT)
        lines = open(path, encoding="utf-8").read().split("\n")
        out = []
        for i, line in enumerate(lines, 1):
            code = line.split("//", 1)[0]

            def sub(mo):
                pt = int(mo.group(2), 16)
                if not LOW_FIRST <= pt < LOW_END:
                    return mo.group(0)
                new = layout_low(pt)
                if new is None:
                    absent_calls.append(f"{rel}:{i}: {line.strip()}")
                    return mo.group(0)
                if new != pt:
                    rewritten.append(f"{rel}:{i}: 0x{pt:x} -> 0x{new:x}: {line.strip()}")
                return f"{mo.group(1)}0x{new:x}"

            new_code = LOWCALL.sub(sub, code)
            out.append(new_code + line[len(code):])
        if write:
            open(path, "w", encoding="utf-8").write("\n".join(out))
    print(f"low (g, offset) rewritten: {len(rewritten)}{'' if write else ' (dry run)'}; absent fields used: {len(absent_calls)}")
    for l in rewritten:
        print("REWRITE", l)
    for l in absent_calls:
        print("ABSENT", l)


# Not the helpers whose second argument is a language string id (frontend.cpp, menu.cpp,
# startup.cpp, render.h, hud.h, states.h): lang, text, blink_text, item_named.
LOWCALL = re.compile(r"(?<!\blang)(?<!\btext)(?<!blink_text)(?<!item_named)(\(\s*g\s*,\s*)0x([0-9a-fA-F]{1,2})\b")


def main():
    if "--low" in sys.argv[1:]:
        return main_low()
    write = "--write" in sys.argv[1:]
    # Not idempotent (an offset already PUE1's would move again): run once, on PT-BR's copy.
    if write and "kSponsors = 0x10000" in open(os.path.join(ROOT, "src/pue1/game/content.h")).read():
        sys.exit("pue1_game_offsets.py: src/pue1 has PUE1's game offsets already (run once, on the copy of PT-BR's)")
    rewritten, absent_calls, others = 0, [], []
    for path in files():
        rel = os.path.relpath(path, ROOT)
        lines = open(path, encoding="utf-8").read().split("\n")
        out = []
        for i, line in enumerate(lines, 1):
            code = line.split("//", 1)[0]

            def sub(mo):
                nonlocal rewritten
                pt = int(mo.group(2), 16)
                if not FIRST <= pt < END:
                    return mo.group(0)
                new = layout(pt)
                if new is None:
                    absent_calls.append(f"{rel}:{i}: {line.strip()}")
                    return mo.group(0)
                rewritten += 1
                return f"{mo.group(1)}0x{new:x}"

            new_code = CALL.sub(sub, code)
            rest = CALL.sub("", new_code)
            for mo in LIT.finditer(rest):
                if FIRST <= int(mo.group(1), 16) < END:
                    others.append(f"{rel}:{i}: {line.strip()}")
                    break
            out.append(new_code + line[len(code):])
        if write:
            open(path, "w", encoding="utf-8").write("\n".join(out))
    print(f"(g, offset) rewritten: {rewritten}{'' if write else ' (dry run)'}; absent fields used: {len(absent_calls)}; "
          f"other lines with an offset in 0x{FIRST:x}-0x{END:x}: {len(others)}")
    for l in absent_calls:
        print("ABSENT", l)
    for l in others:
        print("BY HAND", l)


main()
