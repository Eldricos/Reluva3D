# Paganitzu: libraries of pictures (`pcxLib`)

> **Status:** decoded · **Code:** `src/engines/paganitzu/formats/picture_library.cpp` · **Checked on:** all four releases, 13 files · **Confidence:** confirmed unless marked

## Overview

The large pictures (the title, the story, the talks and Part 3's ending) are
PCX files kept together in libraries, made with pcxLib, a tool of Genus
Microprogramming's: its name and copyright are in each file.

| Part | Files | Pictures |
|---|---|---|
| 1 | `.004`, `.006`, `.009` | 10, 14, 22 |
| 2 | `.004`, `.006`, `.008` | 14, 11, 25 |
| 3 | `.004`, `.006`, `.008`, `.009` | 16, 8, 14, 10 |

Most come twice, for EGA and for CGA, told apart by a letter of the name
(`SKULLE.PCC`, `SKULLC.PCC`), by the ending (`AL_NORM.CGA`) or, in Part 3's
ending, by the file: `.008` is EGA's and `.009` CGA's.

## Layout

A header of 122 bytes, then the pictures, each with a header of its own
right before it, to the end of the file. There is no list of them.

| Offset | Size | Field |
|---|---|---|
| 0 | 6 | `pcxLib` |
| 10 | | Genus' copyright, as text |

A picture's header takes 84 bytes, then the PCX file follows:

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | 1 |
| 1 | 13 | Its name, blanks before the dot, and a 0: `SKULLE  .PCC` |
| 14 | 4 | The PCX file's size |
| 18 | 66 | Not needed to read it; some is left over from the memory it was made in *(inferred)* |

The [PCX pictures](../../../common/graphics/pcx.md) are packed, of up to
320 x 200 pixels, with four planes of a bit for EGA or two bits in one
plane for CGA. Three are of version 2, and the others of version 5.

## Behaviour

A picture's own palette isn't used: the game shows EGA's in the 16 fixed
colours and CGA's in [the scene's four](../systems/title.md#on-cga). Some of the
palettes in the files would look wrong.

**On CGA** the programs ask for another picture where there is one: `P2APOCGA`
for `P2APOEGA`, or a `C` where EGA's name has an `E`. Part 1's ending has its
own under the same name, `.CGA` in place of `.PCC`, and in `.009` rather than
`.006`. A picture made for both, such as the dagger's gleam, has one name.

The library's code, in each program, can also have a picture [appear in many
ways](../systems/title.md#how-pictures-appear), and puts it only at whole bytes
of the screen, 8 pixels apart, or 4 on CGA. Where a CGA picture's place isn't at
a whole byte, most ways of appearing start it a byte further left.

## In Reluva

`PictureLibrary` lists a library and reads a picture as palette indices.
`reluva-tool paganitzu picture` lists a library's names and writes a
picture, and the data viewer's second page shows them all.

## Sources and checks

- **Where the facts come from:** ModdingWiki's
  [PCX Library](https://moddingwiki.shikadi.net/wiki/PCX_Library) page, by
  the CTPAX-X Team; the files.
- **How it was checked:** every library ends where its last picture does,
  and all 144 pictures of the parts' ten libraries read to their last row.
  Part 1's of `.004`, `.006` and `.009` for EGA were compared with the
  original's screen, in its [story and title](../systems/title.md) and its
  [ending](../systems/ending.md).
