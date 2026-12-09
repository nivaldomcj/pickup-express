#!/usr/bin/env python3
"""The game object's field offsets in PUE1's copy of the game code turned
into PUE1's (ROADMAP 10.4.5, docs/port/pue1.md, "The game object").

    python3 -I tools/re/pue1_game_offsets.py [--write] [--low] [--release pue1|pue2]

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
lines it lists were then done by hand, and --write now refuses.

--release pue2 (10.5.2): the same for PUE2's copy (src/pue2, tests/pue2) with PUE2's
layout (tools/re/releases.py: the object 0x1678 bytes, nearly every field from +0x58 on
moved), in one pass over +0x58..+0x1698 (the low offsets as --low takes them); offsets
the layout leaves to reading by hand (+0x11a4..+0x11bc, +0x12f5..+0x12f8) are listed
with the absent ones. The layouts themselves are in tools/re/releases.py."""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools", "re"))
import releases  # noqa: E402

REL, ARGS = releases.from_args(sys.argv[1:])
# PUE1's (10.4.5), kept here under their old names
FIRST, END = releases.PUE1_FIRST, releases.PUE1_END
ABSENT = releases.PUE1_ABSENT
layout = releases.pue1_layout
LOW_FIRST, LOW_END = releases.PUE1_LOW_FIRST, releases.PUE1_LOW_END
LOW_ABSENT = releases.PUE1_LOW_ABSENT
layout_low = releases.pue1_layout_low


CALL = re.compile(r"(\(\s*g\s*,\s*)0x(1[0-9a-fA-F]{3})\b")
LIT = re.compile(r"(?<![0-9A-Za-z_])0x(1[0-9a-fA-F]{3})(?![0-9A-Za-z])")


def files():
    for top in (REL.tree, REL.tests):
        for d, _, names in os.walk(os.path.join(ROOT, top)):
            for n in names:
                if n.endswith((".h", ".cpp", ".def", ".inc")) and n != "all.def":
                    yield os.path.join(d, n)


def main_low():
    write = "--write" in ARGS
    if write and REL.done("game_offsets_low"):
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


# PUE2 (and a later release): every game-object offset in one pass, through the release's
# game_field (tools/re/releases.py). (g, 0x..) with one to four digits, not the language
# helpers' string ids (LOWCALL's exceptions).
ANYCALL = re.compile(r"(?<!\blang)(?<!\btext)(?<!blink_text)(?<!item_named)(\(\s*g\s*,\s*)0x([0-9a-fA-F]{1,4})\b")
ANYLIT = re.compile(r"(?<![0-9A-Za-z_])0x([0-9a-fA-F]{2,4})(?![0-9A-Za-z])")


def main_release():
    write = "--write" in ARGS
    # Not idempotent (an offset already the release's would move again): run once, on PT-BR's copy.
    if write and REL.done("game_offsets"):
        sys.exit(f"pue1_game_offsets.py: {REL.tree} has {REL.name}'s game offsets already (run once, on the copy of PT-BR's)")
    (first, end), = REL.regions
    rewritten, absent_calls, hand_calls, others = 0, [], [], []
    for path in files():
        rel = os.path.relpath(path, ROOT)
        lines = open(path, encoding="utf-8").read().split("\n")
        out = []
        for i, line in enumerate(lines, 1):
            code = line.split("//", 1)[0]

            def sub(mo):
                nonlocal rewritten
                pt = int(mo.group(2), 16)
                if not first <= pt < end:
                    return mo.group(0)
                new = REL.game_field(pt)
                if new is None or new == releases.HAND:
                    (absent_calls if new is None else hand_calls).append(f"{rel}:{i}: 0x{pt:x}: {line.strip()}")
                    return mo.group(0)
                if new != pt:
                    rewritten += 1
                return f"{mo.group(1)}0x{new:x}"

            new_code = ANYCALL.sub(sub, code)
            rest = ANYCALL.sub("", new_code)
            for mo in ANYLIT.finditer(rest):
                if 0x100 <= int(mo.group(1), 16) < end:  # (small literals are everywhere: listed from 0x100 on)
                    others.append(f"{rel}:{i}: {line.strip()}")
                    break
            out.append(new_code + line[len(code):])
        if write:
            open(path, "w", encoding="utf-8").write("\n".join(out))
    if write:
        REL.mark_done("game_offsets", "tools/re/pue1_game_offsets.py --release " + REL.key)
    print(f"{REL.name}: (g, offset) rewritten: {rewritten}{'' if write else ' (dry run)'}; absent fields used: {len(absent_calls)}; "
          f"by hand: {len(hand_calls)}; other lines with an offset in 0x100-0x{end:x}: {len(others)}")
    for l in absent_calls:
        print("ABSENT", l)
    for l in hand_calls:
        print("HAND", l)
    for l in others:
        print("BY HAND", l)


def main():
    if REL.key != "pue1":
        return main_release()
    if "--low" in ARGS:
        return main_low()
    write = "--write" in ARGS
    # Not idempotent (an offset already PUE1's would move again): run once, on PT-BR's copy.
    if write and REL.done("game_offsets"):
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
