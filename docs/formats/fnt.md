# `.fnt` bitmap fonts (`GtFont`)

`Fonts\*.fnt`, each with its texture(s) `Fonts\<name>.gti`. Sources: `GtFont::Read`
(`Cc.dll` `0x100401b0`), `Print` (`0x1003f940`), `PutChar` (`0x1003ff00`),
`GetLineWidth`/`GetLineHeight`, the constructor (`0x1003f7b0`). Tools:
`tools/fnt.py info|coverage|render`; C++ `src/formats/fnt.*` (parser + layout), used by
the viewer's HUD; `pux-formats-check` validates every font.

## File

Latin-1 text, CRLF:

```
; Format:
;
; '[Char]' = [X] [Y] [Width] [Height] [Texture]
;

[Font]
HSpace = 1

'0' =   2 55 19 16 font150
'Ã' = 142 141 16 17 font150
```

**Parsing rules (`GtFont::Read`):**

- The whole file is read; lines end at CR, LF or NUL (a CR/LF pair counts once).
- Everything up to a line equal to `[Font]` (any case) is skipped (the comments).
- After it: lines shorter than 4 characters are ignored; a line `[...]` ends the font.
- Key = text up to the first `=` or space **outside single quotes**; then `=` and
  space-separated values.
- `HSpace = n` (one value): extra advance after every glyph.
- `'c' = x y w h texture` (key of exactly three characters, five values): glyph for
  the Latin-1 byte `c` = that rectangle of `<texture>.gti`, looked up in the font's own
  folder (the `GtFont` constructor gives its `GtTextureGroup` the search path, `Fonts`).
  The **first definition wins**; a glyph whose texture fails to load is dropped.
- Anything else is ignored. Consequence: **the apostrophe cannot be defined** (`'''`
  toggles the quote state three times and swallows the rest of the line).

## Drawing rules (`GtFont::Print`)

State on the font object: colour (`+0x18`, ARGB, default white = no tint), scale
(`+0xc`), horizontal and vertical alignment (`+0x10`/`+0x14`: 0 left/top, 1 centre,
2 right/bottom; `GtFont::Align`), sub-pixel flag (`+8`, `EnableSubpixel`), HSpace
(`+0x1c`), 256 glyph pointers (`+0x20`). **Every `Print` resets colour, scale,
alignment and sub-pixel to the defaults afterwards**, so callers set them per call.

- Bytes **1–7** in the text switch the colour: red, green, blue, yellow, magenta, cyan,
  white (`0xFFFF0000` … `0xFFFFFFFF`); they take no space.
- **`\n` (byte 10)** starts a new line: x back to the aligned start, y += line height.
- **Line height** = (tallest glyph on the line + 1) × scale. Line width = Σ (glyph
  width + HSpace) × scale.
- A glyph is a `GtDevice::Blit` of its rectangle at (x, y) (`BlitStretch` when scaled,
  the coloured overloads when tinted); advance (w + HSpace) × scale.
- **Missing glyph**: a filled 4×4 (× scale) box in the current colour (`GtDevice::Fill`),
  advance 4 + HSpace (bytes ≤ 7 excepted).
- Unless sub-pixel is on, x, y and the alignment offsets are floored to whole pixels.
- Strings from `.lang` keep `\n` as two characters ([lang.md](lang.md)); something in
  `Pickup.exe` converts them before printing (not traced).

## The fonts on the PT-BR disc

| Font | Glyphs | Texture | Loaded by `Pickup.exe` into | Notes |
|---|---|---|---|---|
| `font150` | 131 | 256×256 | `game+0x1654` (also `FUN_004298b0`) | main UI font: italic, white outline |
| `fontdel` | 132 | 256×128 | `game+0x164c` | like font150, also has `Õ` |
| `system8` | 102 | 256×64 | `game+0x1648` | dithered 8-px "system" font, Swedish letters only |
| `minifont` | 122 | 64×32 | `game+0x1650` | tiny font |
| `siffror` | 13 | 200×50 | `game+0x1658` | digits, `.` and `:` (Swedish "siffror" = digits): timers |
| `money` | 12 | 256×128 | – | digits and `$`; **not loaded** by the PT-BR exe |

`font150_old.gti`, `*.fnt.bak` and `font150.tga` are leftovers of the PT-BR edit.

**Localization (October 2002).** PUE2's fonts have only the Swedish letters
(å ä ö Å Ä Ö). PT-BR adds the Portuguese ones (À Á Â Ã Ç É Ê Í Ò Ó Ô Ú Ü and lower
case), in two ways:

- `font150` and `fontdel`: **new artwork** for every accented letter (the `.gti` was
  redrawn).
- `minifont`: the texture is unchanged since 1999; most accented letters simply
  **reuse the plain letter's rectangle** (`ã` draws as `a`, `ç` as `c`); only ú Ú ü Ü
  have their own pixels.

**Coverage of `portuguese.lang`** (`tools/fnt.py coverage`): font150 and fontdel lack
only `'` (2 uses, in the credits), so those draw as 4×4 boxes; minifont also lacks `%`
and `&`; system8 lacks every Portuguese accent (it is not used for game text, as far
as seen).

## Open

- Which UI element uses which font (beyond the loads above), and where `\n` is expanded.
- `GTFONTALIGN` enumerator names (values 0/1/2 by behaviour).
