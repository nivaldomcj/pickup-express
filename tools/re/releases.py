#!/usr/bin/env python3
"""The releases the porting tools work on (ROADMAP 10.5.2): what the pue1_* tools need
to know about PUE1 or PUE2, so each takes `--release pue1|pue2` (PUE1 by default, as
they were written for it in 10.4.5).

    import releases
    rel, args = releases.from_args(sys.argv[1:])

A release names its disc's exe (repo-relative, under extracted/), its tree (the copy
of PT-BR's game code: src/pue1, src/pue2), the analysis folders of its exe and Cc.dll
(tools/re/variant_map.py's and variant_dll.py's output), its substitution tables
(src/pxgame/subst-<key>), its namespace, its language-id table, where its .text ends,
and the game object's layout against PT-BR's: game_field(offset) gives the release's
offset of PT-BR's game-object field, None when the release has no such field, HAND
when the pairs do not settle it (read those against the release's assembly).

PUE1's layout is 10.4.5's (docs/port/pue1.md, "The game object"); PUE2's is from
tools/re/variant_object.py on the Game methods (10.5.1, docs/original/pue2-exe.md,
"Structures: offsets that moved"), with the single-sighting pairs at region edges
read as misalignments: +0x1248, +0x127c, +0x129c, +0x12e4 and +0x1624 leave no room
in PUE2's layout, so they are taken as absent (PUE1 lacks four of them as well:
the sponsors).

Standard library only."""
import os

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HAND = "by hand"

# PT-BR, the port's own release: the side every pair starts from.
PT_BR_EXE = "extracted/Pickup-Express_Win_PT-BR_CD/disc/Pickup.exe"
PT_BR_ANALYSIS = "analysis/pickup-exe"
PT_BR_LANG = (0x441558, 0x83)  # {id, name} pairs: address, count


# ---- PUE1 (10.4.5) ------------------------------------------------------------------------
# The high region: five PT-BR fields absent (the help screen's two images, the sponsors
# list, the sponsor panel's slide, the sponsor), one of PUE1's own at +0x12b4; the rest
# from +0x11a4 on moves by -4 to -0x10 (derived from 10.4.1's layouts and checked against
# PUE1's own loaders, the image and texture names of 0x426a00).
PUE1_FIRST, PUE1_END = 0x11a0, 0x1698
PUE1_ABSENT = {0x11a4: "Info-help image", 0x11bc: "Info-gfun image", 0x1248: "sponsors list",
               0x127c: "sponsor panel slide", 0x12e4: "the sponsor"}


def pue1_layout(pt):
    """PT-BR offset in [0x11a0, 0x1698) -> PUE1 offset, or None if PUE1 has no such field."""
    for a in PUE1_ABSENT:
        if a <= pt < a + 4:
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
# once, had shown it unmoved.
PUE1_LOW_FIRST, PUE1_LOW_END = 0x23, 0xd4
PUE1_LOW_ABSENT = {0x23: "championship page reset", 0x24: "championship on", 0x5c: "help scroll",
                   0x60: "help line count", 0x64: "help up/down held", 0xd0: "the Global Fun menu"}


def pue1_layout_low(pt):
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


def pue1_field(pt):
    if PUE1_FIRST <= pt < PUE1_END:
        return pue1_layout(pt)
    if PUE1_LOW_FIRST <= pt < PUE1_LOW_END:
        return pue1_layout_low(pt)
    return pt


# ---- PUE2 (10.5.1, 10.5.2) ----------------------------------------------------------------
# The game object is 0x1678 bytes (PT-BR 0x1698). Each region: PT-BR's [lo, hi) and the
# move; None absent, HAND to read by hand.
PUE2_FIRST, PUE2_END = 0x58, 0x1698
PUE2_REGIONS = [
    (0x4, 0x58, 0),
    (0x58, 0x68, None),       # the help screen (PT-BR's +0x58..+0x65)
    (0x68, 0x10c0, -0xc),
    (0x10c0, 0x11a4, -0x8),   # PUE2 has a field of its own at +0x10b4
    (0x11a4, 0x11a8, None),   # the Info-help image (10.5.6: PUE2's loader 0x426830 and state 2's
    (0x11a8, 0x11c0, -0xc),   # enter 0x419730 load DarkInfo .. Info-gfun and quit at +0x119c..+0x11b0)
    (0x11c0, 0x1248, -0xc),
    (0x1248, 0x124c, None),   # the sponsors list
    (0x124c, 0x127c, -0x10),
    (0x127c, 0x1280, None),   # the sponsor panel's slide
    (0x1280, 0x129c, -0x14),
    (0x129c, 0x12a0, None),   # (no room: +0x1298 -> +0x1284, +0x12a0 -> +0x1288)
    (0x12a0, 0x12e4, -0x18),
    (0x12e4, 0x12e8, None),   # the sponsor
    (0x12e8, 0x12f6, -0x1c),  # the debug flags (10.5.6, PUE2's keys in 0x41dc50): boxes, players
    (0x12f6, 0x12f7, None),   # no location display (as PUE1)
    (0x12f7, 0x12fc, -0x1d),  # sounds, bodies, the FPS graph
    (0x12fc, 0x1624, -0x1c),
    (0x1624, 0x1628, None),   # (no room: +0x1623 -> +0x1607, +0x1628 -> +0x1608)
    (0x1628, 0x1698, -0x20),
]


def pue2_field(pt):
    for lo, hi, move in PUE2_REGIONS:
        if lo <= pt < hi:
            return move if move is None or move == HAND else pt + move
    return pt


class Release:
    def __init__(self, key, name, exe, compiler, lang, code_end, field, regions, review_extra, legacy_marks):
        self.key, self.name, self.exe, self.compiler = key, name, exe, compiler
        self.tree, self.tests = f"src/{key}", f"tests/{key}"
        self.analysis, self.cc_analysis = f"analysis/{key}-exe", f"analysis/{key}-cc-dll"
        self.subst = f"src/pxgame/subst-{key}"
        self.ns = f"pux::{key}"
        self.lang = lang                # (address, count) of its {id, name} pairs
        self.code_end = code_end        # an address below this is code, for reports
        self.game_field = field         # PT-BR game-object offset -> the release's, None, HAND
        self.regions = regions          # [first, end) ranges pue1_game_offsets.py rewrites
        self.review_extra = review_extra  # pue1_review.py: other offsets a PT-BR one may be
        self.legacy_marks = legacy_marks  # pass -> (file, text): PUE1's passes, already run

    def path(self, rel):
        return os.path.join(ROOT, rel)

    # A --write pass of a rewriting tool runs once on the copy of PT-BR's code (an address
    # or offset rewritten twice would move again). PUE1's passes are known by text they
    # left in its tree; a later release's by its tree's rewritten.txt, which records them.
    def done(self, name):
        if name in self.legacy_marks:
            f, text = self.legacy_marks[name]
            return text in open(self.path(f), encoding="utf-8").read()
        p = self.path(f"{self.tree}/rewritten.txt")
        return os.path.exists(p) and any(l.split("#")[0].strip() == name for l in open(p))

    def mark_done(self, name, note):
        if name in self.legacy_marks:
            return
        p = self.path(f"{self.tree}/rewritten.txt")
        new = not os.path.exists(p)
        with open(p, "a", encoding="utf-8") as f:
            if new:
                f.write(f"# The rewriting passes run on {self.tree} (tools/re/releases.py): each runs once.\n")
            f.write(f"{name}  # {note}\n")


RELEASES = {
    "pue1": Release("pue1", "PUE1", "extracted/Pickup-Express_Win_SV_CD/disc/PickUp.exe", "8447",
                    (0x440558, 0x7c), 0x43b000, pue1_field,
                    [(PUE1_FIRST, PUE1_END), (PUE1_LOW_FIRST, PUE1_LOW_END)],
                    {0x12f7: -0x11, 0x12f8: -0x11, 0x12f9: -0x11},  # the debug flags: no location display
                    {"remap": ("src/pue1/game/leaf.h", "game_rank_0x41bda0"),
                     "game_offsets": ("src/pue1/game/content.h", "kSponsors = 0x10000"),
                     "game_offsets_low": ("src/pue1/game/town.h", "kSettings = 0x78"),
                     "lang_ids": ("src/pue1/game/lang.h", "String ids in src/pue1 are PUE1's")}),
    "pue2": Release("pue2", "PUE2", "extracted/PickUp-Express-2_Win_EN-SV_CD/disc/Pickup2.exe", "8943",
                    (0x440560, 0x80), 0x43b780, pue2_field,
                    [(PUE2_FIRST, PUE2_END)], {}, {}),
}


def from_args(args):
    """(the release `--release <key>` names, PUE1 without it; the other arguments)"""
    args = list(args)
    key = "pue1"
    if "--release" in args:
        i = args.index("--release")
        if i + 1 >= len(args) or args[i + 1] not in RELEASES:
            raise SystemExit(f"--release takes one of: {', '.join(RELEASES)}")
        key = args[i + 1]
        del args[i:i + 2]
    return RELEASES[key], args
