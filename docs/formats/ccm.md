# `.ccm` surface materials (exporter input)

`Towns\<t>\<t>[-<variant>].ccm`, 13–15 per disc. Text, LF line endings, written
Dec 1999 – Mar 2000. The two short files (`country.ccm`, `downtown.ccm`, 179 bytes)
hold only the header comment, which documents the format:

```
' CcMaterial Description configuration file
' <Texture Filename> <Material Type> [Friction] [Energy Absorbation]
'
' Example of Material Types: Water, Glass, Steel, Mud, Tree
```

Rows (all on the PT-BR disc have five columns, one more than documented):

```
cykelbana01                    None        1.000  0.900  2.000
```

| Column | Values on the PT-BR disc |
|---|---|
| texture name | as in the `.gti` / material |
| material type | `None` 1,279, `Concrete` 15, `Water` 8, `Tree` 3 |
| friction *(per the comment)* | 0.0, 0.7, 0.8, 0.9, 1.0 |
| energy absorption *(per the comment)* | almost always 0.9 (0.2, 0.5 rare) |
| fifth value *(undocumented)* | 0.0 or 2.0 (2.0 on e.g. `cykelbana`, `grassgrus` = bike path, grass/gravel) |

**The game never reads `.ccm`:** neither `Pickup.exe` nor `Cc.dll` contains the
extension or opens it. The values reach the game through the scene: the
exporter copied each row into the `.ccf` material chunk **`0x2153`** =
`{u32 type, f32 friction, f32 absorption, f32 fifth}` ([ccf.md](ccf.md)). Matching
materials by texture name across the PT-BR towns:

| Result | Materials |
|---|---|
| `0x2153` equals the `.ccm` row | 680 |
| differs (the `.ccm` is older than the `.ccf`) | 208 |
| texture not listed in the `.ccm` | 475 |

Type IDs in `0x2153`: `None` = 0, `Tree` = 2, `Concrete` = 10, `Water` = 15 (Glass,
Steel, Mud: not seen). **For the port, `0x2153` in the `.ccf` is authoritative**; the
`.ccm` files only explain its fields. How the physics uses them (`CcMaterial`, the
100 Hz bodies): milestone 3.
