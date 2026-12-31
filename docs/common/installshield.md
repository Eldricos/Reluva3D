# InstallShield cabinets

## What it is

How InstallShield's setup programs kept a game's files on its CDs: a
header naming every file and the groups setup installs them in, and the
files' data in volumes, `data1.cab`, `data2.cab`..., which can be on
different CDs, a file's data running on from the end of one into the
next. InstallShield 7's header is a file of its own, `data1.hdr`;
InstallShield 5's is the start of `data1.cab`. As far as Reluva reads
them: enough to install a game's files from its CDs on any system, without
running setup.

For older installers that use `DATA.Z`, see
[InstallShield .Z archives](installshield-z.md).

## What Reluva supports

`common/installshield.cpp` (`readInstallShieldCabinet`,
`findInstallShieldVolumes`, `extractInstallShieldFile`) reads the
header, finds the volumes beside it or in another folder (the other CD),
and takes a file out, its size checked, and its MD5 where the cabinet has
one. A cabinet can be on a disc's image, read there without copying it
out first. Two versions are read, the only ones seen yet: InstallShield
7's, and InstallShield 5's when it's all in one volume. An
InstallShield 5 cabinet in several is refused, as none has been seen.

An engine's import says which files are the game's, and takes them as
setup would install them (`ImportPlan::File::cabinetFile`; `ImportSource`,
in `common/import_source.h`, opens a cabinet in a folder or on an image).
A plan can take files from several cabinets.
`reluva-tool import <first CD> <dest> -patch <other CD>` shows and does it.

## The format

All numbers little endian; offsets in bytes. This is InstallShield 7's;
[InstallShield 5's](#installshield-5) follows.

**The common header** (0x14 bytes), at the start of the header and of
every volume:

| Offset | Size | What |
|---|---|---|
| 0x00 | 4 | `ISc(` (0x28635349) |
| 0x04 | 4 | the version: 0x01007000, InstallShield 7 in bits 12–15 |
| 0x08 | 4 | not read |
| 0x0c | 4 | the header's: where the cab descriptor is (0x200) |
| 0x10 | 4 | the header's: its size |

**The cab descriptor** (offsets from its start):

| Offset | Size | What |
|---|---|---|
| 0x0c | 4 | the file table's offset, from the descriptor |
| 0x1c | 4 | how many folders |
| 0x28 | 4 | how many files (entries) |
| 0x2c | 4 | the file entries' offset, from the file table |
| 0x3e | 4 × 71 | the file groups: each a list (0 for none), offset from the descriptor |

**The file table** starts with an offset for each folder's name (from the
table), then the names: NUL-terminated, `\` between folders, the top one
empty. The file entries follow, 0x57 bytes each, a file's index its place:

| Offset | Size | What |
|---|---|---|
| 0 | 2 | flags: 1 its data runs on into the next volume, 4 compressed, 8 no file (no name either) |
| 2 | 8 | its size |
| 10 | 8 | its data's size, all volumes together |
| 18 | 8 | where its data starts, in its volume |
| 26 | 16 | the MD5 of the file |
| 58 | 4 | its name's offset, from the file table |
| 62 | 2 | its folder |
| 76 | 4 | with link flag 1: the file whose data it has |
| 84 | 1 | link flags: 1 it has another file's data (and its volume isn't then that data's: it's the file's own CD's) |
| 85 | 2 | its volume, from 1 |

**File groups:** each list entry is three offsets from the descriptor:
the group's name, its descriptor, the next entry (0 for none). A group
descriptor has its name's offset at 0 and the indexes of its first and
last files at 0x16 and 0x1a: a group is the files between them.

**A volume** (`data<n>.cab`): after its common header, at 0x14:

| Offset | Size | What |
|---|---|---|
| 0x14 | 4 | where its data starts (0x200) |
| 0x18 | 4 | not read |
| 0x1c | 4 | the first file whose data is in it |
| 0x20 | 4 | the last |
| 0x24 | 8 | when the first file's data began in the volume before: where the rest is here |
| 0x2c | 8 | the first file's size |
| 0x34 | 8 | how much of the first file's data is here |
| 0x3c | 8 | where the last file's data starts |
| 0x44 | 8 | the last file's size |
| 0x4c | 8 | when its data runs on: how much of it is here |

**A compressed file's data** is in chunks of 32 KiB of the file (the last
the rest), each a 16-bit length, then that many bytes of raw deflate (RFC
1951), a stream of its own ending in a final block. A file that runs on
from one volume into the next has the first part at its offset and the
rest at the next volume's 0x24, the sizes from the two volumes' headers;
the chunks don't start again where it's cut.

Not read: the rest of a group's descriptor and the components, which say
which groups setup offers; the link entries' other fields (+80, the next
file sharing the data); flag 2 (never set here).

### InstallShield 5

One file, `data1.cab`: the common header, the first volume's own header,
the cab descriptor at 0x200, then the files' data. The version is
0x01000004. What differs from the layout above:

- **The volume's header,** at 0x14, has where the data starts (which is
  where the header ends) and, at 0x20, the last file's index. The rest is
  0 in the two cabinets seen.
- **The descriptor's size,** at 0x10 of the common header, leaves out the
  file table, which follows it.
- **The file table** starts with an offset for each folder and then for
  each file, from the table's start: a folder's to its name, a file's to
  its entry. Entries and names are mixed after them.
- **A file's entry** is 0x2a bytes, and has no MD5:

  | Offset | Size | What |
  |---|---|---|
  | 0x00 | 4 | its name's offset, from the file table |
  | 0x04 | 4 | its folder |
  | 0x08 | 2 | flags, as above: 4 on every file seen |
  | 0x0a | 4 | its size |
  | 0x0e | 4 | its data's size |
  | 0x12 | 4 | its attributes: 0x20, or 0x21 for one that's read-only |
  | 0x16 | 4 | its date, as MS-DOS has it |
  | 0x1a | 4 | its time, the same |
  | 0x1e | 8 | 0, but for some programs and DLLs, perhaps their version |
  | 0x26 | 4 | where its data starts, in the cabinet |

- **A group's descriptor** has its first and last files at 0x4c and 0x50.
- **A chunk** is 10 KiB of the file. Reluva doesn't count on it: it
  inflates each to its own end, and checks what they come to.

## Sources and checks

- **Worked out on** And Then There Were None's two English CDs: the first
  holds `data1.hdr` (650,025 bytes), `data1.cab` (8,865,586) and
  `data2.cab` (638,181,376), the second `data3.cab` (526,667,432). The
  header's 5,918 entries were found by their names (`ac.exe`'s and the
  install's), their sizes and MD5s matched to the installed game's files;
  the folders by where those files are installed; the volumes' fields by
  the file split between `data2.cab` and `data3.cab`
  (`FMV/lombardsaved.bik`: 62,017,046 bytes of data in the first, 2,310,329
  in the second); the chunks by inflating from a file's offset; the
  groups' first and last fields by finding known files' indexes in their
  descriptors; the linked files by one that didn't inflate from its own
  volume, its data at the same offset in the volume of the file +76
  names (196 entries have link flag 1).
- **Checked:** every file of the game's two groups, 5,865, taken out of
  the CDs is byte for byte the installed game's
  (`awe.attwn.gamedata.import`), and the same as `unshield x` (a
  free tool that takes cabinets apart) gives; `unshield`'s listing of the
  groups (17, the same names and files) was the check on the groups' fields.
  Its source wasn't read.
- **Checked on** Murder on the Orient Express's two English CDs too, laid
  out the same way (`data1.hdr`, 889,260 bytes, version 7; `data1.cab`
  and `data2.cab` on the first, `data3.cab` on the second, the same 17
  groups): its 7,875 files are the installed game's
  (`awe.gamedata.import`) and `unshield x`'s, but for one name, which
  `unshield` writes with `_` for the `Ä` (0xc4 in Windows-1252) the
  header has, as the install has it
  (`Text/Dialogue/Events/gen_solutionexit_0_Ä3b.txt`).
- **InstallShield 5's was worked out on** the English CD of Parker
  Brothers Classic Card Games: `Card/data1.cab` (8,288,968 bytes, 49 files)
  and `Shared/data1.cab` (31,009,000 bytes, 282 files). The file table was
  found by its names; an entry's fields by the installed files' sizes, by
  inflating from its offset, and by the dates the readme (13 March 1999)
  and the program (linked 9 March) give themselves; the groups' fields by
  the five files of the group *Shared DLLs*, the last five of the 282.
- **Checked:** all 331 files come out at their size. 326 of them are byte
  for byte the installed game's; the other five are Windows' own DLLs,
  which its setup puts elsewhere. `unshield x` gives the same 331,
  byte for byte.
- **Confidence:** confirmed (worked out on these CDs) unless marked.

## Used by

- **`awe`**: Murder on the Orient Express's and And Then There Were
  None's CDs ([README](../engines/awe/games/motoe/README.md),
  [README](../engines/awe/games/attwn/README.md)).
- **`hasbroclassic`**: Parker Brothers Classic Card Games' CD, from a copy
  of it or its image
  ([game-files.md](../engines/hasbroclassic/games/classiccard/systems/game-files.md)).
