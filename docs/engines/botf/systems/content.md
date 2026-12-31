# Star Trek: Birth of the Federation: mods

> **Status:** done · **Code:** `src/engines/botf/content.cpp`, `src/engines/botf/game_files.cpp` (`GameFiles`, `StbofArchive`), `src/engines/botf/release_files.cpp`, `src/engines/botf/tools/content.cpp` · **Checked against:** an import of the English retail release (the install, the CD's `music.snd` and `ENGLISH` folder), with the content check below · **Confidence:** confirmed

## Overview

Reluva is the game's program, so a mod is a folder of files read in
place of the game's own of the same names
([content-system.md](../../../common/content-system.md)). A mod can also
replace a file of `stbof.res`, by putting it loose at its top. The game's
program is encrypted behind SafeDisc's loader and Reluva runs none of it,
so there is no code to patch ([executable.md](../formats/executable.md)).
The game has no mod system of its own to switch between.

## How it works

The game keeps most of its data in one archive, `stbof.res`, a zip of
6,013 members with no folders: pictures, fonts, layouts, menus and
tables ([stbof-res.md](../formats/stbof-res.md)). It reads them by name.
The sound archives, the narration, the movies and `Stbof.ini` are whole
files in the game's folder, its language folder or on the CD
([game-files.md](game-files.md)).

## In Reluva

- **Where files are found** (`GameFiles::find`): each lookup tries the
  profile's layers first, the highest first, then the release
  (`findLayeredPath`). That holds for the name and for the language
  folder's (`ENGLISH/open.avi`); the CD, which is never a mod's, is looked
  in last. A file a choice is made against is hidden in its layer, and the
  one below is found.
- **Members of `stbof.res`** (`StbofArchive`): a file loose at the top of
  a layer, in any case, is read in place of the archive's member of that
  name. The archive lists it too, so a mod can add a member. A file in a
  folder of a layer is not a member, nor is one of the release's own
  files (`GameFiles::findMember`).
- **Choices** (`ContentLayout`, per-resource choices): a choice can name
  a file of the release's folder, such as `sfx.snd`. It can't name a
  member of `stbof.res`: the content system's choices are made against
  the release's files, and `stbof.res` is one file to it. Between two
  mods that both put a member loose, the profile's order decides.
- **What a profile plays** (`startContent`): without a profile, the
  official layers the game is set to play. With one, its mods' folders,
  and the files its scripts write above them.
- **Saves:** the engine saves no game yet; Load Game lists the
  install's.
- **Where a mod's files go** (`contentLayout`): the release's folders at
  its top (`ENGLISH`), the game's own kinds of file (`*.res`, `*.snd`,
  `*.wav`, `*.avi`, `*.mpr`) and the 25 kinds of member `stbof.res`
  holds (`*.tga`, `*.wdf`, `*.fnt`, `*.dic` and the rest).
- **The release's files** (`officialFiles`): 59 files of the game as
  Reluva imports it, signed by their first 5,000 bytes and their size:
  the install's 32 files with bytes in them, but for its saved games and
  those the installer writes; the CD's `music.snd`; and the 26 files of
  its `ENGLISH` folder that the import copies (`open.avi`, the five
  empires' movies and the 20 end-of-game narrations). The install's 12
  empty files, the cab's own, aren't signed.
- **The player's own** (`secretFiles`): `Stbof.ini` and `Uninst.isu`,
  which the installer writes for that machine; `Crash.log`; and the
  saved games (`auto.sav`, `last.sav`, `game0.sav` to `game11.sav`),
  the release's four tutorial games in `game0.sav` to `game3.sav` among
  them, since a player may save over them. None is kept in a mod made
  from a copy of the game.
- **Scripts** (`scriptLimits`): a mod's Lua scripts may write any file
  of the game's but a script, as no program of the game's runs; they may
  read up to 8,192 files, since `stbof.res` alone has 6,013.

## Sources and checks

- **Unit tests** (`botf.unit.translation`, *loose members*): a mod's
  `A.TGA` is read in place of the archive's `a.tga`, and a new one is
  added. One in a folder of the mod isn't a member, and one hidden by a
  choice gives way to the archive's.
- **With the game's files:** `reluva-tool botf content-check <game
  folder>` is the `content` game-files step ([TESTING.md](../TESTING.md)).
  It starts the game through the profile's layers as the launcher does.
  With an empty profile the game takes the same 76 files as with none. A
  test mod's `mnbkgrnd.tga`, the main menu's picture, copied from the
  archive, is the file the menu opens. A rival's `sfx.snd`, chosen
  against, is taken from the release. Safe mode plays the release alone,
  and the game's folder and the mods are unchanged after.
