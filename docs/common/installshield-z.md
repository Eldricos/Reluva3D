# InstallShield .Z archives

## What it is

Some early InstallShield installers keep each component in a separate
`.Z` archive. Ultimate Yahtzee has one for common data, one per language,
and separate runtime archives; LEGO Chess has one for the whole game, and
its installer's own files are in another (`_setup.lib`). Later InstallShield installers use
[cabinets](installshield.md).

## What Reluva supports

`common/installshield_z.cpp` reads the member catalog and extracts a file
with the shared PKWARE DCL decoder. The archive can be a file, or a file
on a disc's image, read there without copying it out first. The reader
handles the single-archive layout found on both games' CDs. It verifies catalog and member
bounds, checks relative paths, and requires the decoded size to match the
catalog. An engine decides which archives and members belong in its
import layout.

## The format

Numbers are little endian. The header fields below locate the two
catalogs. Each record's size includes its variable name and any trailing
bytes. The record count and byte length delimit each catalog.

| Header offset | Size | Meaning |
|---|---|---|
| `0x00` | 4 | Signature `13 5d 65 8c` |
| `0x0c` | 2 | Number of files |
| `0x29` | 4 | Folder catalog offset |
| `0x2d` | 4 | Folder catalog byte length |
| `0x31` | 2 | Number of folders |
| `0x33` | 4 | File catalog offset |
| `0x37` | 4 | File catalog byte length |

| Folder record offset | Size | Meaning |
|---|---|---|
| `0x02` | 2 | Record size |
| `0x04` | 2 | Folder name byte length |
| `0x06` | Variable | Folder name in Windows-1252. An empty name is the archive root. |

| File record offset | Size | Meaning |
|---|---|---|
| `0x01` | 2 | Zero-based folder index |
| `0x03` | 4 | Expanded byte length |
| `0x07` | 4 | Compressed byte length |
| `0x0b` | 4 | Compressed member offset from the start of the archive |
| `0x17` | 2 | Record size |
| `0x1d` | 1 | Filename byte length |
| `0x1e` | Variable | Filename in Windows-1252 |

Each observed payload is an independent DCL stream. The first payload
starts at `0xff` on the sampled discs. Reluva takes the offset from the
file record. The observed filenames use ASCII. The reader interprets
names as Windows-1252. Other header fields and file metadata remain
unidentified or unused.

## Sources and checks

- **Format.** The nine `.Z` archives on the supplied
  Ultimate Yahtzee CD have the same header and catalog layout. Catalog
  offsets and record lengths were identified by locating known names.
  Member offsets and lengths were checked by decoding every payload with
  Reluva's DCL reader and comparing its size with the catalog. Every
  decoded file with a matching path in the loose CD tree was
  byte-identical. The archive's `paintcup2.rwx` also matches the disc
  tree's `PAINTC~1.RWX` byte for byte. The two archives on LEGO Chess's CD
  (871 and 7 files) read the same way, and every file taken from them is
  byte for byte the one its installer leaves.
- **Tests.** `common.unit.archives` checks a synthetic archive with a
  nested path, an invalid member extent, an incorrect decoded size and
  unsafe paths, and one on a disc's image, read and imported from. `yahtzee.gamedata.installer` imports all three editions
  from the original archives and checks their files and Classic play.
  [Yahtzee testing guide](../engines/yahtzee/TESTING.md#installer-archives)
- **Confidence:** confirmed for the eleven sampled archives.

## Used by

- **`yahtzee`** imports shared and language-specific data, the Windows 95
  runtime and the RenderWare drivers. [Ultimate Yahtzee](../engines/yahtzee/README.md)
- **`legochess`** imports the game from its CD's `main.z`, and its text from
  `_setup.lib`. [The game's files](../engines/legochess/systems/game-files.md)
