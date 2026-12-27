# Knights of the Old Republic: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **An import copies the game's files and nothing more.** Setup also
  writes the registry keys its script names, `SOFTWARE\BioWare\SW\KotoR`
  and `App Paths\swkotor.exe` *(inferred)*, and disc 4 holds DirectX
  9.0b; Reluva copies the 15,459 files of the game's group only
  ([files.md](formats/files.md#in-reluva)).

- **A module's own RIM is read where it lies.** The game copies
  `modules/<module>.rim` into `currentgame/` before it loads it, and reads
  the copy. Reluva reads `modules/<module>.rim`, at the place the copy has
  in the order of search, and writes nothing. Like any RIM it's looked
  for as `<module>.rsv` before `.rim`, where the game copies only a `.mod`
  or a `.rim` (0x4b9200); the install has no RSV
  ([resources.md](formats/resources.md#a-modules-resources)).
- **A module whose archive doesn't read isn't loaded**, where the program
  goes on to look for it as an ERF in `currentgame/` (0x409933)
  ([resources.md](formats/resources.md#in-reluva)).
- **Without its key the install isn't opened.** The program goes on
  without `chitin.key` (0x5f4dfb)
  ([resources.md](formats/resources.md#in-reluva)).
- **A RIM's signature is checked**, which the program's RIM loader doesn't
  compare (0x40f7f0): a RIM without `RIM V1.0` is listed among the
  problems ([rim.md](formats/rim.md#how-the-program-reads-one)).
- **A folder is listed in Windows' order on every system**, so of two
  files that make one resref and type, the one Windows lists first stays
  ([resources.md](formats/resources.md#in-reluva)).
- **Paths are followed only inside the game's folder.** A resolved path
  on a drive, or out of the folder, isn't found, where the program opens
  it: an alias such as `OVERRIDE=E:\mods`, `CD0:`'s `d:\`, or a film
  named `d:\x.bik` ([resources.md](formats/resources.md#in-reluva)). A
  BIF is looked for under the key's folder by its whole name, where the
  program keeps the name to its first `.` and refuses the key if it has
  none (0x40fca7 to 0x40fce7, 0x40fcb8), and the key's drives aren't
  used, where the program looks for a BIF whose
  drives aren't 1, and which isn't found, under `CD0:` (0x40fd8e to
  0x40fdb1) ([key.md](formats/key.md#in-reluva)). Every BIF of the
  install's key has drives 1 and one `.` in its name, and every alias of
  the shipped `swkotor.ini` is under `.\`.
- **The archive readers take, on their own, some files the program turns
  away:** an ERF, MOD or HAK with any of the three signatures, whatever
  kind of file it is, and a key with no BIFs and no resources, none of
  them among the game's; and an ERF, MOD or RIM with no resources, as 14
  of `lips/` and 4 of `rims/` are ([erf.md](formats/erf.md#in-reluva),
  [rim.md](formats/rim.md#in-reluva), [key.md](formats/key.md#in-reluva)).
  The order of search turns them away as the program does
  ([resources.md](formats/resources.md#archives)).
- **They turn away some it would read**, none of them among the game's:
  - a string table of a version but `V3.0`, as no other is known, and one
    whose entries or text run past its end, where the program checks only
    where a string's text starts, and passes such a string over or reads
    it short ([tlk.md](formats/tlk.md#in-reluva));
  - a table whose cells run past its end, which the program doesn't
    check; a binary table whose first column label is `DEFAULT:`, or
    whose labels the program would count otherwise than they're laid
    out; a text table whose quoted label runs past its line into more
    labels than were counted, which the program would overrun; and a
    text table of more than 16,777,216 cells
    ([2da.md](formats/2da.md#in-reluva));
  - a GFF with a struct or field reached twice, fields whose data adds up
    to more than the field data, or nesting over 1,024 deep
    ([gff.md](formats/gff.md#in-reluva)).
- **A key's resource ids are split 12 and 20 bits**, BIF and index, as
  BioWare's document has it, not 10 and 14 as the program splits them;
  the two differ only past 1,024 BIFs or 16,384 resources in one
  ([key.md](formats/key.md#in-reluva)).
- **An ini line cut to nothing by a NUL names no section**, where the
  program's name for it is whatever bytes its buffer holds from before
  (0x5e7541 to 0x5e7567). The shipped `swkotor.ini` has none
  ([files.md](formats/files.md#in-reluva)).
- **A BIF's table is read when one of its resources first is**, not as
  the key loads (0x40fe2b) ([key.md](formats/key.md#in-reluva)).
- **An ERF's resource is found by its whole id**, not by its low 14 bits
  (0x40e49e); the two are the same in every file of the game
  ([erf.md](formats/erf.md#in-reluva)).
- **A binary table's labels are found wherever they lie.** The program
  keeps each label's place as 16 bits counted from the first column
  label, so its lookups by label would miss one that starts 65,536 bytes
  or more after it, and could find it when asked for another (0x412f8e,
  0x41373e). Reluva's `columnIndex()` and `rowIndex()` find it. No table
  of the game's comes near: `globalcat.2da`'s last label starts 4,825
  bytes after the first ([2da.md](formats/2da.md#behaviour)).
- **GFF is written in one layout**, the one 9,891 of the game's 11,136
  files use, so a file read and written again can differ in its bytes,
  though not in what it holds ([gff.md](formats/gff.md#in-reluva)).

## Bugs fixed

- **A 2DA's word or binary column label over 255 bytes is read whole**,
  where the program overruns its 256-byte buffer (0x4140b5), and **a
  quote left open at a text table's end** stops there, where the program
  reads past the table ([2da.md](formats/2da.md#in-reluva)). None of the
  game's tables has either: they're all binary, and no label of theirs is
  that long.
- **An ini line that is a key with no `=` is passed over**, where the
  program would read its value from address 1 (0x5e768e) *(inferred)*;
  the shipped `swkotor.ini` has none
  ([files.md](formats/files.md#in-reluva)).

## Not yet as the original

- **The game isn't played yet.** Reluva recognises it and imports it,
  but the engine only plays the logos and shows the main menu. What comes when is in
  [PLAN.md](PLAN.md#phases).
- **Saved games' archives** (`GAMEINPROGRESS:`, a save's SAV as the
  module's) and the menus' `mainmenu.rim` and `chargen.rim` aren't added
  yet.

## Additions outside the game

- **The data viewer** (`reluva-viewer`, the engine's pages) shows the
  game's textures, fonts, models, walkmeshes, areas, files as text,
  sounds and films. It isn't the game's drawing: its creatures, the way
  it lights and culls, and which meshes it leaves out are its own
  choices ([PLAN.md](PLAN.md#decisions)), until phase 5 draws as the
  game does.
