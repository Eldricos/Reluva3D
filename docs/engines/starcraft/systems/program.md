# StarCraft: its program, and what it needs

> **Status:** partial · **Code:** `src/engines/starcraft/starcraft.cpp` · **Checked against:** the program running in Reluva's x86 emulator, in a trial outside this repository · **Confidence:** confirmed by running it, unless marked

## Overview

`StarCraft.exe` 1.05 and `storm.dll`, untouched, run in the
[x86 emulator](../../../common/x86/windows.md) once it does the few things
listed here.

## How it works

Addresses in `storm.dll` are for the version of 221,184 bytes, at its own
base, 0x15000000.

### What was seen to work

At 640 x 480 in 256 colours:

- the opening movies, the title, the main menu, a new player's name, and
  the campaign and custom game screens;
- a custom game on Challenger: the hatchery picked, a drone started, the
  menu opened, and a save of 137,949 bytes written;
- the Terran campaign's first briefing with its moving portrait, and its
  first mission, where the workers mined and one was picked with the
  mouse.

It drew 100 to 300 frames a second in the menus and games, and about 16 in
the movies.

### Starting

1. Storm makes the table that archives are decrypted with. `DllMain`
   (0x150252f0) makes a different one (0x1500f1a0) when its third argument
   is null, as Windows passes for a library loaded by `LoadLibraryA`. The
   program imports Storm, so the argument isn't null, and with the wrong
   table no archive's files are found.
2. The program opens `StarDat.mpq` and `patch_rt.mpq`, and the archive in
   the CD's `INSTALL.EXE`, on the drive the registry names: `StarCD`, in
   `Software\Blizzard Entertainment\Starcraft`, beside `InstallPath`.
3. Storm accepts the disc (0x150128a5) when its drive is a CD's, with
   sectors of 2,048 bytes and none of its clusters free, and its file
   system is `CDFS`, without the flag for Unicode names on a disc that has
   no Joliet volume.
4. It looks for `Broodat.mpq`, and does without.

### Starting a game

Every game needs a provider, one played alone too. Storm lists `*.snp` in
its own folder (0x15019c60), reads `caps.dat` from an archive in each one
(0x1501a0a0), loads it, and asks its `SnpQuery` what it offers. With none
found, the game says *Error initializing standard.snp*.

### What the player's games write

Under the installed folder: a player in `characters\<name>.spc`, and saved
games in `save\<name>\<game>.sng`.

### What it needs of Windows

All of it is on the branch `common/x86-win98-gaps`; what only `battle.snp`
imports isn't, Battle.net being [out of the goal](../PLAN.md#goal).

| What | Why |
|---|---|
| `DllMain`'s third argument set for a library loaded through imports | [Starting](#starting), 1 |
| A CD drive's size as sectors of 2,048 bytes with none free, and a volume's flags as its disc has them | [Starting](#starting), 3 |
| `FindFirstFileA` listing the installed files of a folder that has written files too | Once `characters\` is written, the providers aren't found, and no game starts |
| `CRTDLL.dll` | Storm imports 20 functions of it, 16 of which are the same in `MSVCRT.dll` |
| 40 functions of `GDI32`, `USER32`, `KERNEL32`, `ADVAPI32`, `VERSION` and others, besides GDI's of `useEraGdi()` and `waveOut` | Imported. In the first trial they did nothing, and few were called; with them done, a custom game started again |

## In Reluva

Not done yet: the engine recognises the game, and doesn't run it.

## Sources and checks

- **Where the facts come from:** `storm.dll`'s code at the addresses
  given, and the files and functions the program was seen to ask for.
- **How it was checked:** by running it with each need met and not met,
  and looking at its screen.

## Open questions

- How it sounds, loading a save, winning a mission, a long game and a
  network game: not tried.
- Some pictures taken during the trial were black or half drawn. Whether
  that was the trial's way of taking them isn't known.
- How `standard.snp` reaches IPX: it imports no network library by name.
