# The Crystal Key: mods

> **Status:** done · **Code:** `src/engines/ishell/content.cpp`, `src/engines/ishell/game/runtime.cpp` (`find`, `readDocument`), `src/engines/ishell/release_files.cpp`, `src/engines/ishell/tools/content.cpp` · **Checked against:** an import of the English 1.1 release, with the content check below · **Confidence:** confirmed

## Overview

Reluva is the game's program, so a mod is a folder of files read in
place of the game's own of the same names
([content-system.md](../../../../../common/content-system.md)). A mod
can also replace a document of the archive, by putting it loose in
`Content`. There is no program of the game's to patch, and the game has
no mod system of its own to switch between.

## How it works

The title reads its documents from one archive,
`Content/MEDIADB.DBB` with its index ([mediadb.md](../formats/mediadb.md)).
It reads its films, pictures, scenes and sounds as files by their names,
in any case. Those are in `Content/Media` and its folders, and the
pointers are in `Scripts` ([files.md](../formats/files.md)). The
release has no document loose in `Content`. The game keeps one file of
the player's own there, `gmsv.tab`, which is its table of saved games
([tables.md](../formats/tables.md)).

## In Reluva

- **Where files are found** (`Runtime::find`): each lookup tries the
  profile's layers first, the highest first, and then the release
  (`findLayeredPath`). That covers the films, pictures, scenes and sounds
  a document names, and the pointers' pictures. A file a choice is made
  against is hidden in its layer, and the one below is found.
- **Documents** (`Runtime::readDocument`): a document loose in a layer's
  `Content` (`Content/001_Main.k`, in any case) is read in place of the
  archive's. Without one, the archive's is read. Since the release keeps
  every document in the archive, a loose one can only be a mod's. A mod
  can add a document of its own in the same way.
- **What a profile plays** (`startContent`): without a profile, the
  official layers the game is set to play. With one, its mods' folders,
  and the files its scripts write above them.
- **Saves:** a profile's saved games are its own `gmsv.tab`, in its save
  folder.
- **Where a mod's files go** (`contentLayout`): the release's folders at
  its top (`Content`, `Plugins`, `Scripts`), as it spells them.
- **The release's files** (`officialFiles`): the 1,068 files of the game
  as Reluva imports it, signed by their first 5,000 bytes and their
  size. Those are the install's files and the ones taken from both CDs.
- **The player's own** (`secretFiles`): `Content/gmsv.tab`, the saved
  games, is never kept in a mod made from a copy of the game.
- **Scripts** (`scriptLimits`): a mod's Lua scripts may write any file
  of the game's but a script, as no program of the game's runs.

## Sources and checks

- **Unit tests** (`ishell.unit.runtime`, *mods' folders*): a mod's loose
  `main.k` and `Second.K` are read in place of the archive's. One hidden
  by a choice gives way to the archive's. A mod's file is found before the
  game's, in any case.
- **With the game's files:** `reluva-tool ishell content-check <game folder>`
  is the `content` game-files step ([TESTING.md](../TESTING.md)). It
  starts the title through the profile's layers, and starts the game as
  the launcher does. With an empty profile the game takes the same 1,069
  files as with none. A test mod's `Content/001_Main.k`, a copy of the
  archive's first document, is the document read. A rival's
  `Content/Media/instmx`, chosen against, is taken from the release.
  Safe mode plays the release alone, and the game's folder and the mods
  are unchanged after.
