# Star Trek: Legacy: data files

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

Unless marked, facts about the files are read from release 1.0 by a
reader written for this look and run over every file of the kind:
confirmed in the sense of [README.md](README.md). Facts given with an
address are from the code of `Legacy.exe` 1.0 (a linear disassembly).

## Which parser reads what

Source paths in the program put ParameterDB, IParser and ItemCache in
`Source\Utilities\`, LConfig and LDatabase in `lib\`, a library shared
with Empire Earth II, as an exception message's "EE2" suggests
*(inferred)*. Smaller files: [Other files](#other-files).

| Reader | Files | Entry in Legacy.exe |
|---|---|---|
| ParameterDB (ODF) | `odf/**/*.odf`, `db.pak`, `misc/gui_*.cfg` | open by name 0x62e640 (13 callers); from the pak 0x62d240, loose 0x62e100; pak load 0x62dd40 |
| IParser (C declarations) | `RTS_CFG.h` (with `ART_CFG.h`, `ADLOG_CFG.h`), `game_cfg.h`, `AI/AIPs/*.aip`, `AI/formations/*.frm`, `AI/strategic_AI_config.txt` | 0x625bc0 (5 callers), 0x627c40; getters 0x624ad0 (float, 156 callers), 0x624a20 (64), 0x624c30 (string, 10) |
| LConfig | `config.cfg`, then `myconfig.cfg`; `log.cfg` | 0x660c10 (called at 0x4679c5, 0x4679d0); `log.cfg` 0x660580 |
| LHandParserChdr | `DbHdrs/*.h` | `DbDefHeaders::ReadAllHeaders` |
| LHandParserCsv, LDatabase | `Db/*.csv` | `LDatabase::ReadCsvSetFromFilenameArray` 0x474ba0 |
| own line reader | `events.dat` | blocks 0x46ba30, properties 0x46b100 |
| own reader | `Input.map`, then `user.map` | 0x4cc010 |
| XML | `ui/**/*.xml`, the string tables, `IntroMovies.xml` (0x5f319c), `ControllerConfig.xml` (0x6646c4), `objectives/`, `campaign/` | not traced |

## ODF

Text object definitions. Star Trek: Armada's also include their parents,
as the [stau](https://github.com/elenterius/stau) project's reader shows
*(published)*. 31 of Legacy's keep older `[Section]` lines, with no `=`.

### Folders

| Folder under `odf/` | Files | Bytes | Records | Keys | Commonest keys |
|---|---|---|---|---|---|
| Explosions | 126 | 194,634 | 3,127 | 68 | `particle*`, `spritelist` |
| chunkgen | 303 | 73,253 | 2,906 | 14 | `offset0`, `minsize0`, `numchunks0` |
| commands | 31 | 20,301 | 236 | 14 | `tooltip`, `verbose`, `buttonname` |
| default fleets | 7 | 2,964 | 26 | 9 | `ent`, `tos`, `tng`, `numships` |
| other | 250 | 196,380 | 3,118 | 883 | `menutitle`, `unitname`, `classlabel` |
| ships | 254 | 802,291 | 8,971 | 246 | `race`, `tooltip`, `possiblecraftnames` |
| special_weapons | 20 | 30,005 | 354 | 124 | `classlabel`, `tooltip`, `firesound` |
| stations | 150 | 391,786 | 3,526 | 249 | `unitname`, `tooltip`, `race` |
| weapons/Phasers | 212 | 79,227 | 926 | 55 | `wpnname`, `ordname`, `range` |
| weapons/Photons | 217 | 177,045 | 2,106 | 71 | `shotdelay`, `range` |
| weapons/Pulse | 100 | 60,629 | 818 | 41 | `ordname`, `shotdelay` |
| All | 1,670 | 2,028,515 | 26,114 | 1,335 | |

Not counted: 1,684 records whose keys start with `/` (1,681 `//` lines
with an `=`, 3 `/upgradeN`). Of those counted, 3 start with `#` and one
key holds a space. 1,640 files are CRLF throughout, 30 have no line end,
1 is empty; 37 hold Windows-1252 bytes. `ships/` also holds
`ShipSystemTemplate.txt`; `psbeamsparks.odf` is in two folders, differing.

### Tokenizer

- As the pak builder 0x62cfc0 and the loose loader 0x62e100 do, lines
  split on LF; one starting with a space or tab continues the value
  before it (1,878). `#include "name"` at a line's start names a parent
  (`//#include`, in three files, doesn't).
- Any other line with an `=` is a record: the key is the text before the
  first `=`, trimmed and lowercased; the value runs from the first
  non-blank after it to the line's end, `\r` and continuations included.
- There is no comment syntax: keys on `//` lines and after a `/*` are live
  (35 after an unclosed `/*` in `stations/F_Science.odf`, 4 in
  `stations/B_Tos_Shipyard.odf`). The getters read a leading number or
  the first quoted span, so the 1,031 values ending in a `//` comment
  read right.
- Values: integer 8,122, string 7,495, float 7,150, list of strings 1,992,
  `x,y,z` 681, three numbers 477, four 107, empty 69; 1,478 end in `;`
  and 832 numbers in `f`. 99 keys appear twice in one file.

### Includes and key resolution

- Includes are bare names, found through the [ItemCache](#itemcache): none
  in 640 files, one in 918, two in 112, to a depth of 4. Five don't
  resolve (`fc1phas.odf` four times, `qsewrmhole.odf`); the pak drops them.
- A table takes the file's records, then each include, depth first
  (0x62d240, 0x62e100), into 64 buckets: each lowercased key byte,
  sign-extended and shifted left by its index mod 8, is XORed in, and the
  low 6 bits pick (0x62c330). A key already there is refused, so **the
  first definition wins**: the child over its parents, an earlier include
  over a later one, a file's first duplicate over the rest.
- Lookup (0x62c490) lowercases the key asked for into a 256-byte stack
  buffer, unbounded.

### Typed getters

| Address | Reads | How |
|---|---|---|
| 0x62c510, 0x62c550 | int, float | atoi; atof through 0x62be70, which sets the C library's locale to "English" around it when the game's language isn't English |
| 0x62c590 | bool | `true`, then `false`, by `_stricmp`, else atoi not 0. Values keep their `\r`, so in a CRLF file both words read as false; no ODF uses them |
| 0x62c610, 0x62c000, 0x62c9d0 | three, three, four floats | `%g,%g,%g`; `%g%g%g`; `%g%g%g%g` (defaults 0, 0, 128, 32) |
| 0x62c050, 0x62c0d0 | three, two ints | `%d%d%d`, `%d%d` |
| 0x62c650, 0x62c710, 0x62c7a0, 0x62c870 | a name as a handle (0x6286c0); text to a buffer, the heap, a `std::string` | first quoted span |
| 0x62df70, 0x62c8e0 | quoted names; with floats | the first for `weaponHardpoints%d` |

The weapon loop (0x4949f0) reads `weapon%d` and `weaponHardpoints%d` from
1 and stops at the first missing (0x494b33): `F_Science.odf`'s slot 6,
after a gap, is never read *(inferred)*. Of the 1,335 keys, 577 are
strings in the program and 64 match a format; `hasshield` (152 files)
never matches the program's `hasShields` *(inferred)*.

### How ships are defined

- A ship includes `<race>_<era>class_<role>`, then `class_<role>`, then
  `craft.odf`; `Repair_<era>.odf` includes `craft.odf` too. Common keys:
  `unitName` and `tooltip` (English, not string ids), `race`, five system
  levels, `commandPointCost`, `startYear`, `possibleCraftNames`, weapons,
  hardpoint lists, `PhysicsFile`, `specificCaptain`.
- The model has the ODF's base name unless `baseName` says otherwise (52
  files); `scaleM3D` (17) scales it. Of 151 leaf craft ODFs (140 in
  `ships/`), 145 have a model; not `f_saladin`, `r_hunter`, `r_science`,
  `v_tuerell_a13`, `mtest`, `player`.
- `classLabel` picks the C++ class *(inferred)*: after includes `craft`
  265, `cannon` 209, `launcher` 116, `starbase` 103, `photontorpedo` 97,
  `phaser` 75, `planet` 44; 656 files have none.
- Default fleets are era lists (`ent`, `tos`, `tng`) or `numShips` with
  `shipN` of three quoted fields (sscanf, `PersistentFleet::LoadFromOdf`).

## db.pak

```
0x00  char[4] 'MDPK'
0x04  u32     count (1,683)
0x08  count entries of 120 bytes:
        char name[100]   NUL-padded, case kept
        u32  blobOff     from base = 8 + 120 * count (0x314f0)
        u32  blobSize    the file's length + 1
        u32  recOff      from base
        u32  recCount, inclCount
base  the blobs, back to back, to 0x1f320b; then for each entry
      recCount records {u32 owner, u32 keyOff, u32 valOff}
      and inclCount u32 entry indices, to the file's end (2,586,851)
```

- 27,988 records; `owner` is always the entry's own index, and offsets
  count from its blob. Includes per entry: none 645, one 926, two 112.
- A blob is the loose file's bytes changed in place, with a NUL added:
  keys lowercased; a NUL on the byte after each trimmed key (sometimes the
  `=`, as in `psfire.odf`); each LF a NUL, or a space before a
  continuation. All 1,670 loose files rebuild their blobs byte for byte,
  record offsets included.
- Entries come by folder (`chunkgen` first, `Pulse` last), each run
  sorted without case; the whole isn't. 12 weapons are only in the pak
  (`borg_tngmegapulse`, `fed_tng_phaser_5beam` and ten more), named by
  nothing: stale *(inferred)*. `psbeamsparks.odf` (347, 661) and
  `tractorableturret.odf` (1137, as loose; 1343, another) come twice;
  lookup takes the first, as the loose search order would *(inferred)*.
- After `config.cfg` and `myconfig.cfg` (0x4679c0 to 0x4679d8), 0x62dd40
  opens `db.pak`; if it is missing, `g_bUsePackFile` (0x751bb0, default
  1) is cleared. A name ending in `odf` (0x62c240) is looked for in the
  pak by linear `_stricmp` (0x62c2c0), first match, and the loose file is
  parsed only if there's none. So **the pak wins**: an edited loose ODF
  counts only with `g_bUsePackFile` 0 or `db.pak` gone.
- `g_bGeneratePackFile` (0x7d26b8, default 0) makes 0x62d540 write
  `db.pak` and a byte-swapped `dbx.pak`, for the Xbox 360 *(inferred)*.

## config.cfg

- 198 `name = number` lines and 288 `//` comments, CRLF. Read by LConfig
  (0x660c10), then `myconfig.cfg`, both by bare name before the save
  folder is found (0x4679c0, 0x4679cb); which folder each is read from
  isn't traced. Its header
  describes `INCLUDE file` and handler prefixes (`LOG:`, `CAM:`, `MAP:`);
  LConfig's strings hold `+=` and `*=`. The file uses none of them.
- Static constructors (0x6995a0 to 0x6a95fa) register 484 distinct
  variables, each with name, source file, address, default and a flag
  (1 for 458, 0 for 26, not traced): 165 integers (0x6531d0), 314 floats
  (0x653270), 5 strings (0x653310). All 198 in `config.cfg` are among
  them: 170 floats (18 given integer-looking values) and 28 integers.
- They also register 78 log channels (0x650090) and 38 chunk and glow
  settings (0x623c90, 0x623ce0), 600 settings in all, plus 214 names
  through 0x63bf40 and four console commands (0x664780), each table's use
  guessed from its names. An LConfig message suggests that variables
  affecting the simulation are locked in multiplayer *(guessed)*.

## The C headers read at run time

IParser reads `#include`, `#define`, `struct`s, typed declarations
(`int`, `float`, `double`, `char[N]`, structs) whose initializers are
expressions over earlier names, and arrays of structs in braces.

| File | Contents | Reader |
|---|---|---|
| `RTS_CFG.h` | 178 live declarations (114 float, 62 int, 2 struct arrays), 7 `#define`; includes `ART_CFG.h` (134) and `ADLOG_CFG.h` (28) | 0x47d930 |
| `game_cfg.h` | `MISSIONS_DIRECTORY`, `AI_DIRECTORY` (`char[256]`) | 0x469cb0 |
| `AI/AIPs/*.aip` (6), `Aipdef.h` | `legacy_default.aip`: 55 typed assignments | 0x4294a0, every `%s\*.aip` |
| `AI/formations/*.frm` (2), `formdef.h` | a struct and an initialized array of it | 0x44d0c0 |
| `AI/strategic_AI_config.txt` | 2 doubles, 6 `#define` | 0x42c6c0 |

`RTS_CFG.h` names AI script DLLs for three difficulty levels (0x47e017);
none is installed. `misc/aipdef.h` is another file, unused.
LHandParserChdr reads `DbHdrs/*.h` (sound, sound group, music), which
declare the [CSV tables](#csv-tables)' rows: `DATACLASS(name)` to
`ENDCLASS`, with `ENUM`, `FLAGS`, `CONST` and `USER` members.

## Interface configuration and input

- `misc/gui_*.cfg`: 25 files, 2,619 keys in ODF syntax, read by
  ParameterDB; four include `gui_interface.cfg` (1,172 keys). Race ODFs
  name theirs in `interfaceConfiguration` (0x47b040). Keys are widget and
  property (`Area` 621, `Label` 309, `Color` 308); values are strings
  1,104, x y w h 1,062, RGB 397. Most labels are string ids.
- `Input.map`: 162 bindings, `#` comments: a name, maybe `mappable` (30)
  or an argument, then braces of `+` or `-`, a device and a control
  (keyboard 550, mouse 24); 25 are `cheat_:<command>`. Then `user.map`.
- `ControllerConfig.xml`: 10 `Button` elements.

## XML

73 files: 47 in `ui/`, 20 in `objectives/`, 1 in `campaign/`, 5 at the
top; Windows-1252, with only the `&amp;`, `&lt;` and `&gt;` entities.

| File | Root | `Entry` elements |
|---|---|---|
| `Dynamic_Localized_Strings_EN.xml` | `Localization` | 1,108 (17 with printf conversions) |
| `LabelMap_EN.xml` | `Localization` | 227, each from a name (such as a map's) to text |
| `Objectives_Localized_Strings_EN.xml` | `Root_Element` | 274 |

1,609 ids, none twice. The names sit in writable 0x180-byte buffers
(0x730220 and on): another language changes names, not the format
*(inferred)*. `ui/` holds 2,322,619 bytes, 28,803 elements, 993 tags, all
well formed: a retained-mode interface with 183 command tags, the largest
format job here ([graphics.md](graphics.md)). `IntroMovies.xml` is in
[sound-and-movies.md](sound-and-movies.md), `objectives/` and `campaign/`
in [missions.md](missions.md).

## CSV tables

| Table | Rows | Columns | Notes |
|---|---|---|---|
| `dbsound.csv` | 8,266 | 12 | 77 files named aren't in `sounds/`; 57 differ in case only |
| `dbsoundgroups.csv` | 2,955 | 2 | 5,252 members by spaces, 9 unresolved |
| `dbmusic.csv` | 53 | 7 | enumerations by name; 1 file missing |

Row names are unique; `//` starts a comment, the header row too. The
columns are the name and the `DATACLASS`'s members but `USER` ones
*(inferred)*.

## ItemCache

Files are found by bare name in the folders of one list (0x7d1128), filled
by 0x628a90 from a table of 30 names (0x751a20). First come the 20 from
0x751a48, under the game's folder: `.`, `addon`, the 11 ODF folders,
`misc`, `sol`, `animations`, `sounds\effects`, `sounds\music`,
`objectives`, `timelines`. Then every name from 0x751a20 to the null under
`sounds\voiceover\` (`sounds\voiceover_de\` when the language is 3,
German): `cineractive`, `ingame`, `captains` and seven below it, and the
20 again, where none exists. Which folder wins for a name in two isn't
traced ([program.md](program.md#files-and-folders)). Open is 0x650d70. Zip
code is in the program, but nothing installed is read from a zip
*(inferred)*.

## Other files

| File | What | Confidence | Reader |
|---|---|---|---|
| `events.dat` | 143 `Name{ ... }` blocks of announcer events, `#` comments: `Sound` 367, `Table` 105, `SoundPriority` 40, `Text` 39 | confirmed | 0x46ba30 |
| `misc/KnownLocations.txt` | 30 stars: name, right ascension, declination, distance; one stray comma | confirmed | 0x509c50, with a dialog |
| `misc/light.dat` | 440 bytes: u32 12, u32 3, 12 records of char[16] and 5 floats | layout confirmed; meaning guessed | 0x57f330 |
| `misc/stars.dat` | 113,711 records of 5 floats, no header; a position, then two more | size confirmed; meaning guessed | 0x5ef3c0, through the ItemCache |
| `gamespy.cfg` | GameSpy server hosts | confirmed | named in `NetworkManager.dll`, not traced |
| `misc/moon.*`, `*.stb`, `misn18.des` | Battlezone's palette, tables, sprite records (texture `bzone`), mission text | inferred | none |
| `AI/instant action AIPs.zip` | 13 Armada II AI plans, from 2001 | confirmed | none |

Neither binary names the Battlezone files or the zip: unused *(inferred)*.

## Multiplayer checks

Four messages (0x6dd018 to 0x6dd08c, used from 0x5bfc05) say a node's
AIP and FRM files, PAK files, EXE with `RTS_CFG.h`, or M3D files don't
match: players compare their sums *(inferred)*; 0x5c15b0 names `db.pak`.
Only play against original copies needs them ([program.md](program.md)).

## What Reluva has

- No XML reader: the only XML in `src/common` is UPnP's
  (`src/common/portmap.h`); `src/common/text.h` converts Windows-1252.
- No CSV, C-declaration, ODF or MDPK reader. Star Trek: Generations' INI
  reader (`src/engines/stgenerations/formats/ini.h`) has first key wins,
  in another syntax; id Tech 3's bot scripts have a C-like preprocessor
  (`src/engines/idtech3/botlib/bot_script.h`), but not typed declarations.
  `src/common/zip.h` reads zips, should the AI plans' zip matter.

## Cases to document and test

- The pak over loose files, loose files without it, pak-only entries,
  names packed twice; live keys from `//` lines and after a `/*`;
  multi-line values; `;` and `f` endings; `true` and `false` with `\r`.
- The five includes that don't resolve, `F_Science.odf`'s weapon gap, the
  six leaf ODFs without a model.
- Integers given to float variables; unregistered names in `myconfig.cfg`;
  `INCLUDE` and handler prefixes. The AI script DLLs that aren't shipped.
