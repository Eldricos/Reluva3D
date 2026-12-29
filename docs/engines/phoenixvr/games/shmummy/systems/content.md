# The Mystery of the Mummy: mods

> **Status:** done · **Code:** `src/engines/phoenixvr/content.cpp`, `src/engines/phoenixvr/game/folder.cpp`, `src/engines/phoenixvr/release_files.cpp`, `src/engines/phoenixvr/tools/content.cpp` · **Checked against:** the English CD and an install from it, with the content check below · **Confidence:** confirmed

## Overview

Reluva is the game's program, so a mod is a folder of files read in
place of the game's own of the same names
([content-system.md](../../../../../common/content-system.md)). There is
no program of the game's to patch, and no mod system of its own to
switch between.

## How it works

The game finds every file by its name from its own folder
(`data/Courier8_14.tga`) or from a level's (`level1` and its
`inter.tga`), in any case, as [game-files.md](game-files.md) says. It
keeps a few files of the player's own in its folder: its settings and
saved games.

## In Reluva

- **Where files are found** (`Folder`): each lookup tries the profile's
  layers first, the highest first, and then the release
  (`findLayeredPath`). A level's folder is a name in the game's folder,
  not a place on disk, so a layer can replace one file of a level and
  leave the rest to the release. A file a choice is made against is
  hidden in its layer, and the one below is found.
- **What a profile plays** (`startContent`): without one, the official
  layers the game is set to play; with one, its mods' folders and the
  files its scripts write, above them.
- **Saves:** a profile's saved games are its own, in its save folder.
  The game keeps no other settings of its own there.
- **Where a mod's files go** (`contentLayout`): the release's folders at
  its top (`data`, `level1` to `level5`, `Setup`), as it spells them.
- **The release's files** (`officialFiles`): the 1,406 files of the CD's
  game folder and of a Full install from it, signed by their first 5,000
  bytes and their size. An install's files are the CD's, but for `sh.ini`
  and the uninstaller's log.
- **The player's own** (`secretFiles`): `sh.ini`, which names the CD's
  drive; `Setup/shremove.hst`, the uninstaller's log, which names the
  player's folders; and the save slots and loading picture the game
  writes in `data/`. None is kept in a mod made from an install.
- **Scripts** (`scriptLimits`): a mod's Lua scripts may write any file
  of the game's but a script, as no program of the game's runs.

## Sources and checks

`reluva-tool phoenixvr content-check <game folder>` is the `content`
game-files step ([TESTING.md](../TESTING.md)). It plays the main menu's
script through the profile's layers, and starts the game as the
launcher does, through its logos. With an empty profile the game takes
the same 1,365 files as with none. A test mod's copy of
`data/EN/Sprites/GameFailedTransp.tga`, which the main menu reads, is the
file opened, and a rival's `data/EN/Sprites/Loading.tga`, chosen
against, is taken from the release. Safe mode plays the release alone,
and the game's folder and the mods are unchanged after.
