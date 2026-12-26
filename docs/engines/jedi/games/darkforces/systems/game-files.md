# Dark Forces: the game's files

> **Status:** partial · **Code:** `src/engines/jedi/detection.cpp`, `src/engines/jedi/game_files.cpp` · **Checked against:** the original running in DOSBox, and its files · **Confidence:** from the code unless marked

## Overview

What an install and the CD hold, how the releases are told apart, and how
the program finds a file. A player can put a file of their own in place of
one of the game's by leaving it beside the program.

## How it works

Addresses are in `DARK.EXE` (1,172,219 bytes, MD5
`43f1d2f9aed67613515a15de03ab4d35`), as it's loaded.

### The CD and the install

The CD holds the installer and `CD.ID` at its top, and the whole game in
its `DARK` folder *(published)*:

| Files | What they hold |
|---|---|
| `DARK.EXE`, `DOS4GW.EXE` | The program, and the DOS extender it runs on |
| `DARK.GOB` | The levels, models and palettes, and most of the text, fonts and lists |
| `SOUNDS.GOB`, `TEXTURES.GOB`, `SPRITES.GOB` | Sounds and music, wall and screen pictures, sprites |
| `LFD/*.LFD`, 44 of them | The cut scenes, menus and briefings |
| `LOCAL.MSG` | The program's own messages |
| `IMUSE.EXE`, `IMUSE.INI` | Setting up the sound card, and what was chosen |
| `JEDI.CFG` | The player's settings |

The installer's *Full* install copies all of it, 67 MB. *Standard* copies
9 MB, the program and the sounds, and leaves the levels, textures, sprites
and cut scenes to be read from the CD *(published)*. *Custom*, and *Add / Remove Modules* later, choose among
levels, textures, cut scenes, sprites and sound, as `INSTALL.EXE`'s own menus say. `DARKPILO.CFG`, the
players' agents, is written in play.

### Finding the CD

At `0x1f182`. `DRIVE.CD`, beside the program, holds a drive's letter. The
program looks there for `CD.ID`, a line reading `Dark Forces Version`
and a word after it; with no `DRIVE.CD`, it tries drives D to Z, and
writes the letter it found the CD at. Without a CD it asks for one, and
won't start.

The digital edition has `CD.ID` beside the program, and a `DRIVE.CD`
naming the drive the program is on, so it finds its CD there
*(published)*. A copy with both starts without a CD *(confirmed)*.

### Finding a file

At `0x1f60d`, which nearly everything is opened through:

1. **Loose files.** As it starts (`0x1fa01`), the program lists what's in
   each of these folders, and takes a name from the first that has it: its
   own folder; `LFD` in it; the CD's `DARK`; and the CD's `DARK\LFD`.
2. **The GOBs.** One the player named on the command line, then
   `DARK.GOB`, `SOUNDS.GOB`, `TEXTURES.GOB` and `SPRITES.GOB`.

So a loose file wins over the one in a GOB, and one beside the program over
one in `LFD` *(confirmed)*: with a second `LOGO.LFD`, in other colours,
beside the program, the original showed that one.

`dark -g` keeps a list of every file opened, in `DARKOPEN.LST`: a loose one
by its path, one from an archive as `>GOB1FILE7>cutscene.lst`, the GOB's
place in the list and the file's place in it *(confirmed)*.

### A player's own levels

`dark -u<file>` names a GOB (`0x1e59a`), which comes before the game's own. Any file in it wins over the
game's: a level of the same name, or a `JEDI.LVL` with a list of its own
([lvl.md](../formats/lvl.md)). The agent menu offers as many missions as that list has.
After the last of a list shorter than the game's 14, the original plays that mission again, with
the scenes of the one that would follow (`0x196ae`).

The other switches *(from the code)*: `-l<level>` starts in that level, without the menus
(`0x10574`); `-c0` leaves the cut scenes out, and `-c1` has them (`0x18c67`); `-g` keeps the list above.

### The opening, and a loose `CUTSCENE.LST`

The program starts with scene 10 (`0x105c0`) of `CUTSCENE.LST`, the list
of cut scenes. `DARK.GOB` holds one, so an install as it was sold plays its
opening: the LucasArts logo, the Star Wars logo, the text crawl, the ship
over the planet, and the title with its credits. That's the list in the
changed copy's `DARK.GOB`; the original's is still to be read
*(inferred)*.

Some players' copies have a `CUTSCENE.LST` beside the program, and
`LFD/GEARUP.LFD`. Neither is the game's *(confirmed)*:

- **The list** is the same as `DARK.GOB`'s, but for one scene more, 41,
  `gearup`, between the ship and the title, which moves from 41 to 42.
- **The scene** is Kyle arming himself. It's from the game's demo, which a
  later CD has in its `LECDEMOS` folder: a file of the same name, date and
  size, 626,773 bytes. Players shared how to put it back in 1995
  ([Usenet](https://groups.google.com/g/comp.sys.ibm.pc.games.action/c/vlczgUkEHEA)).

The original, run in DOSBox with the two files and without, played the
whole opening both times, and the added scene only with them. Its list of
files opened named `C:\cutscene.lst` with them, and `DARK.GOB`'s without.

### Telling the releases apart

`DARK.EXE` is the same file in the digital edition's five languages, and so
are `SPRITES.GOB` and 30 of the cut scenes. `DARK.GOB` is each language's
own *(published)*:

| Language | `DARK.GOB`, bytes |
|---|---|
| English | 14,244,049 |
| German | 14,244,612 |
| French | 14,270,792 |
| Italian | 14,263,615 |
| Spanish | 14,266,354 |

The English CD's files have the digital edition's sizes: `DARK.EXE`, the
four GOBs, `LOCAL.MSG`, `IMUSE.EXE` and all 44 cut scene archives
*(published)*.

`DARK.EXE` calls itself *Version 1.0 (Build 1)*, `CD.ID` *1.0 (Build 2)*.
On the CD both `CD.ID` and `DARK.GOB` are dated 22 March 1995, a month
after the last of the rest, so an earlier CD with another `DARK.GOB` may
exist *(inferred)*. Reluva would take it for an unknown
release.

### A copy with changed levels

The copy most of these pages were worked out from is the English release
with changes *(confirmed)*:

| Files | Against the digital edition |
|---|---|
| `DARK.EXE`, `SOUNDS.GOB`, `SPRITES.GOB`, `TEXTURES.GOB`, `LOCAL.MSG`, `IMUSE.EXE`, `CD.ID`, `DRIVE.CD`, and the 44 cut scene archives in `LFD` | The same, by the MD5 of each whole file |
| `DARK.GOB` | 11,979,602 bytes. Headers in all 14 levels say a fan's editor (WDFUSE 2.10 to 2.61) wrote them, in 2021 and 2022 |
| `DFBRIEF.LFD`, beside the program | Added: the briefings, with more objectives in missions 3 and 12. It wins over the one in `LFD` |
| `CUTSCENE.LST`, `LFD/GEARUP.LFD` | Added: the opening's extra scene |
| `DOS4GW.EXE` | DOS/32A, a later DOS extender |
| `IMUSE.INI`, `JEDI.CFG` | A player's own settings |

## In Reluva

- **Recognised** by `DARK.EXE` and `DARK.GOB`, and checked file by file:
  `src/engines/jedi/detection.cpp`. Neither `CUTSCENE.LST` nor `GEARUP.LFD`
  is asked for.
- **Finding a file** is in the original's order, so that added files work
  with no case of their own: `GameFiles`
  (`src/engines/jedi/game_files.h`). It looks for the archives themselves
  that way too, as `0x1dbda` does.
- **What's left on the CD** the launcher asks for, by the names of the release's 50 files (`lackOf`,
  `src/engines/jedi/detection.h`). Without any but a cut scene's, *Discs Needed* has the player add the CD, and
  *Import Game...* puts its `DARK` folder and the install into one, the install's own files first. Without cut scenes
  alone the game is played, and *Missing Content* says so.
- **Your Own Levels**, in the game's options, names the GOB that `-u` does, and
  `reluva-tool jedi play` has `--gob`. A list shorter than the game's ends with the agent menu.
- **`CD.ID` and `DRIVE.CD`** aren't asked for or read: Reluva has no use
  for the CD's drive.

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the addresses given; the
  copy's own files; the later CD's file listing on
  [DOS Days](https://dosdays.co.uk/topics/Games/game_dark.php), names, dates
  and sizes; and the digital edition's, names, sizes and MD5s, on
  [GOG Database](https://www.gogdb.org/product/1421404433) (its build
  58015249479568168), all read December 2026.
- **How it was checked:** the original, run in DOSBox with files added and
  taken out, by its screens and by `DARKOPEN.LST`; every file of the copy
  hashed against the listing; and Reluva's order by `jedi.unit.archives`. A GOB with one level
  and a list of its own was played by both to its end, and is by `jedi.engine`.

## Open questions

- What the original `DARK.GOB`'s `CUTSCENE.LST` holds, and what else the
  changed copy's levels have changed: a copy as it was sold would settle
  both.
- The changed copy's levels name 13 textures and sprites that none of its
  archives has (`default.bm` and `default.wax` stand in for them,
  [lev.md](../formats/lev.md), [o.md](../formats/o.md)). Whether the
  original's do too isn't known.
- The program can list more folders for a developer (`voc`, `spr`, `3do`
  and eight more, with a switch on its command line, and those named by
  `JEDIPATH`): not worked out further.
