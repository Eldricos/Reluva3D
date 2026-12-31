# Star Trek: New Worlds: mods

> **Status:** done · **Code:** `src/engines/newworlds/content.cpp`, `src/engines/newworlds/game_files.cpp` (`GameFiles`), `src/engines/newworlds/formats/cat_archive.cpp` (`setFiles`), `src/engines/newworlds/release_files.cpp`, `src/engines/newworlds/tools/content.cpp` · **Checked against:** the English retail install and the CD's six movies, with the content check below · **Confidence:** confirmed

## Overview

Reluva is the game's program, so a mod is a folder of files read in
place of the game's own of the same names
([content-system.md](../../../common/content-system.md)). A mod can also
replace a member of the `.cat` archives, by putting a file at the
member's name. Reluva runs none of `STNW.exe`'s code, so there is no code
to patch. The game has no mod system of its own to switch between.

## How it works

The game keeps its data in 24 `.cat` archives at the top of its folder
([cat.md](../formats/cat.md)). A member has a name
(`str/eng/miss/rom01.stb`) and a number, the archive's in its top byte,
and the game finds members both ways: a mission's models by number, its
tables by name. The engine also reads `STNW.exe` as data (the front
end's pictures and words), the mission lists `kapla.rse` and `level.dat`,
`MEDIA/startrek.wav`, the sounds and music under `MEDIA` by their names,
and the movies in `MOVIES` or the folder's top ([media.md](../formats/media.md)).

## In Reluva

- **Where files are found** (`GameFiles::find`): each lookup tries the
  profile's layers first, the highest first, then the game's folder
  (`findLayeredPath`). A file a choice is made against is hidden in its
  layer, and the one below is found. A layer's `.cat` archives are opened
  with the game's, by name, so a mod can add one or stand in for one.
- **Sounds and music** (`GameFiles::mediaFiles`): found by their stem
  anywhere under a layer as in the game's folder, a layer's first.
- **Members of the archives** (`GameFiles::findMember`,
  `CatArchive::read`): a file in a layer at a member's name, in any case,
  is read in place of the member, by name and by number alike, as the
  archive keeps the member's place. A member inside a container (a
  texture of a texture set) can be replaced on its own; a whole
  container can't, as the game doesn't read one whole. A file of the
  game's own folder is never a member's.
- **Choices** (`ContentLayout`, per-resource choices): a choice can name
  a file of the game's folder, such as `level.dat`, or a member's file in
  a layer.
- **What a profile plays** (`startContent`): without a profile, the
  official layers the game is set to play. With one, its mods' folders,
  and the files its scripts write above them.
- **Saves:** the game has none; `game.ini` keeps the campaign's progress
  in the profile's save folder ([saves.md](saves.md)).
- **Where a mod's files go** (`contentLayout`): the game's folders at its
  top, `MOVIES`, and the folders its members are named in (`fnt`,
  `game`, `geo`, `lbp`, `map`, `mdl`, `stnwsfx`, `str`); and the game's
  own kinds of file (`*.cat`, `*.dat`, `*.rse`, `*.wav`, `*.mp3`,
  `*.bik`). `STNW.exe` isn't a mod's: a package with a program is laid
  out by hand.
- **The release's files** (`officialFiles`): 661 files, signed by their
  first 5,000 bytes and their size: the install's 655 files, but for
  those below; and the CD's six movies in `MOVIES`.
- **The player's own** (`secretFiles`): `game.ini`, the screen size and
  the campaign's progress; `Uninst.isu`, which the installer writes for
  that machine; and `SHRINKER.ERR`, the log the CD's movie player leaves
  at install. None is kept in a mod made from a copy of the game.
- **Scripts** (`scriptLimits`): a mod's Lua scripts may write any file
  of the game's but a script, as no program of the game's runs; they may
  read up to 256 MiB, an archive or a movie whole, and 8,192 files.

## Sources and checks

- **Unit tests** (`newworlds.unit.content`, *layers*): a mod's
  `LEVEL.DAT` and music found first; a member's file read in place of the
  member by name and by number, one inside a texture set too, and the
  others left as they were; a mod's file that isn't an archive left out;
  one hidden by a choice, and one without layers, giving way to the
  archive's.
- **With the game's files:** `reluva-tool newworlds content-check <game
  folder>` is the `content` game-files step ([TESTING.md](../TESTING.md)).
  It starts the game through the profile's layers as the launcher does:
  the archives opened, the mission lists read and the front end loaded.
  With an empty profile the game takes the same 658 files as with none,
  28 of them opened. A test mod's `fnt/fe8pt.fif`, the front end's font,
  copied from `fedgui.cat`, is the file opened from it. A rival's
  `level.dat`, chosen against, is taken from the release. Safe mode plays
  the release alone, and the game's folder and the mods are unchanged
  after.
