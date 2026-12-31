# NSIS installers

## What it is

The installers made with the Nullsoft Scriptable Install System, version
2, as far as Reluva reads them: enough to take a program's files out of one
on any system, without running it.

## What Reluva supports

`src/common/nsis.cpp` (`NSISInstaller`) lists the files an installer has
for its program's folder (`$INSTDIR` in its script), and unpacks them one
at a time, from a file or straight from a CD's image. `verify` checks the
whole installer's checksum. `reluva-tool nsis <setup.exe> [folder]` lists
or unpacks them by hand.

A game's import takes them with `ImportPlan::File::installer`. An
installer has no checksum of each file, so an engine that knows what a
file should be gives its CRC-32 too, and the import refuses another.

Left out are:

- files for elsewhere: Windows's folders, or a folder in a variable that
  isn't the program's;
- files the installer makes itself: its uninstaller, links, settings.

It takes the steps in order, as if every one is taken: it doesn't know
which parts are optional or for one language, and a path may come twice.

Refused, as "of a kind that isn't read": NSIS 3's installers, those
packed with zlib or bzip2, "solid" ones (all their files packed as one),
and any with no file for the program's folder.

## The format

Numbers are little-endian, 32-bit unless said. After the Windows program,
from the first multiple of 512 bytes that has the mark:

| Offset | What |
|---|---|
| 0 | flags: 4 when there's no checksum |
| 4 | the mark: 0xDEADBEEF, then `NullsoftInst` |
| 20 | the header's size, unpacked |
| 24 | the size of all this, from the flags to the end |
| 28 | the header, then the files |

The header and each file are a size and that many bytes. The size's top
bit is set if they're packed, with [LZMA](lzma.md); the installer leaves
what doesn't shrink as it is. A checksum ends it: the CRC-32 (as zip's) of
all before it but the program's first 512 bytes.

**The header** has 4 bytes (0xA0 in the one seen), then eight blocks, each
as an offset in the header and a count. The third is the installer's
steps, the fourth its texts, up to where the fifth starts. The others
aren't read.

**A step** is seven numbers: what it does, and what with. Of the kinds,
these say where files go:

| Kind | What it does | Its numbers |
|---|---|---|
| 11 | makes a folder | a text; 1 to go to it too, so that files go there |
| 20 | unpacks a file | flags; a text, its name; where its size is, from the end of the header; its date in two numbers, as Windows keeps files'; one more |
| 25 | sets a variable | the variable; a text |

**A text** is given by its place in the fourth block, and ends with a 0.
It's in Windows' own code page, here read as 1252. Four bytes in it are
marks:

| Byte | What |
|---|---|
| 252 | the next byte is itself, not a mark |
| 253 | a variable: two bytes, seven bits of its number in each, the lowest first |
| 254 | one of Windows's folders, by the two bytes after |
| 255 | not seen in a path; taken as elsewhere |

Variable 21 is the program's folder, 22 the one gone to last, and 31 where
NSIS keeps 22 while it unpacks a tree of folders. A name without a folder
goes in the last one gone to.

**NSIS 3** has the same layout with marks 1 to 4, or its texts in UTF-16.
The first text is always empty, so in UTF-16 the block starts with two 0s.

## Sources and checks

- **Where the facts come from:** worked out from Ghost Hunters Majesty
  Manor's `setup.exe` (89,342,774 bytes; its manifest says NSIS 2.28) and
  what it installs. NSIS 3's differences, the flag for no checksum and the
  other kinds of packing are from small installers made for this with
  NSIS 3.09. No source code of NSIS was read.
- **How it was checked:** the checksum matches, the sizes lead from one
  file to the next up to exactly the end, and all 2,171 files are byte for
  byte what 7-Zip takes out. A folder it installed has the same 2,171
  names, and two files that the installer makes: its uninstaller and a
  link to a website. 200 of the 2,171 were compared with the folder's own
  and are the same; the other 1,971, the encrypted pictures (`.xpng`) and
  the sounds, were matched by name only. `common.unit.archives` reads
  installers made in code, also from a CD's image, cut short and damaged.
- **Confidence:** confirmed on that one installer. Inferred: the flag for
  no checksum in NSIS 2, a packed size without the top bit for the header,
  and byte 252, which no path of the game's has. Whether every NSIS 2
  numbers its steps and variables as 2.28 does isn't known.

## Used by

- **`tgb`**: The Haunting of Majesty Manor is imported from its CD's
  `setup.exe` ([setup.md](../engines/tgb/games/majestymanor/formats/setup.md)).
- `reluva-tool nsis`.
