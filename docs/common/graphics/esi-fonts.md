# ESI fonts (`.esi`)

## What it is

A bitmap font for DOS games of 1987 to about 1990, by several companies:
ShareData's, First Row's and Wesson's among them. The key its pictures are
hidden with names William K. Mason, 1984. Read and drawn by
`src/graphics/esi_font.cpp` (`EsiFont`).

## What Reluva supports

- Every font of the format: up to 95 characters, of any size.
- Drawing a character on a CLUT8 surface, in one colour.

How far apart characters go is left to the engine, as games differ: the
file has no width for a space, and Family Feud spaces every letter alike.

## The format

A header of 109 bytes, then the characters' pictures. Numbers are
little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | Rows above the line a character is drawn at |
| 1 | 1 | How many characters it has |
| 2 | 1 | The first character's code, counted from the space (32): 1 in both files at hand |
| 3 | 2 | Not known: 1, then 10 or 16 |
| 5 | 1 | Rows of a character's picture |
| 6 | 2 | Bytes to a row |
| 8 | 2 | Bytes to a picture: at least the rows times the bytes to a row, as a picture of 7 rows can have room for 8 |
| 10 | 3 | Said to be the height above the baseline, then perhaps the space between letters, then 0 *(published)*. Not used |
| 13 | 95 | Each character's width in pixels |
| 108 | 1 | Not known: 0 |

**A picture** is its rows from the top, a bit a pixel, the leftmost pixel
the highest bit.

**The pictures are hidden** by XOR with the 14 letters `(C)1984WKMASON`,
each with its top bit set. The key starts at the first picture and goes
round and round over all of them, not afresh at each.

## Sources and checks

- **Confidence:** published, and confirmed on two files: ModdingWiki's
  [ESI Format](https://moddingwiki.shikadi.net/wiki/ESI_Format), by
  TheAlmightyGuru, the CTPAX-X Team and Nyerguds. Its viewer's code wasn't
  used.
- What the first three bytes do *(from the code)*: Family Feud's `menu.exe`
  takes the first from the height a character is drawn at (`0x856d`), and
  finds a character by the other two (`0x863a`). `menu.exe` is described in
  [the engine's pages](../../engines/familyfeud/formats/menu-exe.md).
- **Checked** by `common.unit.esi_font` on a font built in the test, whole
  and cut at every length; and on Family Feud's two fonts, against the
  characters its own code draws
  ([how](../../engines/familyfeud/TESTING.md#against-the-originals-own-code)).

## Used by

- [Family Feud](../../engines/familyfeud/README.md): `micprint.esi`, its
  small letters, and `mono.esi`, its large ones.
