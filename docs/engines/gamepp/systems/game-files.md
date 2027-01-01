# Game++: the game's files, and telling releases apart

> **Status:** partial · **Code:** `src/engines/gamepp/detection.cpp`, `src/engines/gamepp/import.cpp` · **Checked against:** the US retail release's two CDs, an install made from them, and the 1.1 update · **Confidence:** confirmed unless marked

## Overview

Star Wars: Force Commander comes on two CDs and is installed from both.
An install holds everything it plays from but the cut scenes, which it
reads from the second CD.

## How it works

### The release studied

| | |
|---|---|
| Release | English (USA), 1.0; its `Readme.txt` is of 6 March 2000 |
| CDs | Two, a data track each and no CD audio; volumes `FOCOM_1`, `FOCOM_2` |
| Program | `Resource/focom.exe`, 4,943,872 bytes, 2 March 2000; not packed or encrypted |
| Launcher | `Force.exe`, with the display options in `Resource/FocomSetup.dll` |
| Registry | `Software\LucasArts Entertainment Company LLC\Force Commander\v1.0` |

### The 1.1 update

LucasArts' update is of March 2000, a program that holds its files
([update.md](../formats/update.md)):

| File | What it is |
|---|---|
| `Resource/focom.exe` | The program, 4,943,872 bytes as before, compiled anew |
| `Resource/forcecommand/fcv1p1.rpk` | 633 files used instead of the main archive's: 611 scripts, 16 models and animations, 4 pictures, 2 landscapes' maps of where units can go |
| `Force.exe`, `Update1_1.txt`, `Install/Setup.TAB` | The launcher, its notes, setup's texts |

Its notes name only games over the Internet, and say that 1.0's saved games
don't load. Of the 611 scripts, 36 have other lines than before:

- **Between players:** keys that the makers had left in, which threw a
  player out, are gone; a PC waited for is shown sooner, and counts as lost
  later; the two versions don't meet.
- **Reinforcements:** a landing can't be called off until its craft is
  ready, and gives command points back in fewer cases. The command points
  are kept in a second place too, against cheating *(inferred)*.
- **The score:** in three places where an aircraft goes, it counts as its
  owner's loss, and not for who attacked it.

Its scripts call one new command, for which the program has no function.
The program's own changes haven't been followed.

### What's where

| Files | Disc 1 | Disc 2 | Install |
|---|---|---|---|
| The program and its libraries, in `Resource/` | Yes | No | Yes |
| `Resource/forcecommand/forcecommand.rpk`: the game's data, 274,353,056 bytes | Yes | No | Yes |
| `Resource/forcecommand/Voice Lines.rpk`: the speech, 192,701,100 bytes | No | Yes | Yes |
| `Resource/Music/`: the music, 110 MB | Yes | Yes | Yes; its setup's sizes say a minimum install leaves it on the CD *(inferred)* |
| `Resource/Movies/`: the cut scenes, 300 MB | 4 of 18 | All 18 | No |
| `Readme.txt`, and the guides in `Install/` | Yes | No | Yes |

A file both CDs and an install have is the same in each, but for
`AUTORUN.INF`. Setup installs 78 files from the CDs, with their paths
there, and leaves behind the cut scenes, DirectX and its own files. The
game's scripts name all 18 cut scenes, without the `.znm`.

### What setup and the game write

- **`Resource/Focom.ini`**, by setup: the folders the program uses, those
  on the CD drive among them (`RPKDir`, `Movies`, `Music`), and
  `CheckCD`, the drive the CD is asked for in.
- **`Resource/GameFiles/`, `Resource/Players/`, `Resource/Options/`**,
  empty at first: for saves (`save%02d.sav`), players, and `FoCom.opt`.
  Which goes where is guessed from the names *(guessed)*.

### The kinds of file

| File | What it is | State |
|---|---|---|
| `.rpk` | Archive | [Read in full](../formats/rpk.md) |
| `code.bin` | Script | [Read in full, and listed as text](../formats/code-bin.md) |
| `.pro` | Text: an object's id, its parent's, its events; an enumeration's options | [Read](../formats/pro.md), but for three |
| `.rto`, `.3dm` | Models (725), and the id of the one to use | [Read in full](../formats/rto.md) |
| `.rta`, `.3da` | Animations (395), and the id of the one to use | [Read in full](../formats/rta.md) |
| `.hmp`, `.gmp`, `.vmp`, `.foc` | A landscape's heights, slopes, what can be seen, where units can go | [Read in full](../formats/maps.md) |
| `.gtx` | Text | [Read in full](../formats/gtx.md) |
| `.fnt` | Fonts | [Read in full](../formats/fnt.md) |
| `.bmp`, `.tga`, `.wav` | Pictures and sounds, in the usual formats | Readable |
| `.znm` | Cut scenes: gzip of SMUSH's `SANM`, 640 by 480, video `Bl16`, sound `Wave` (VIMA) | [Read in full](../../../common/video/sanm.md) |
| `.imu` | Music: `MCMP` blocks, VIMA among them, holding an `iMUS` file | [Read in full](../../../common/audio/imuse.md) |
| `focom.txt`, `subtext.txt`, `keyboard.txt` | The game's text by number, the subtitles ([sound.md](sound.md)), the keys ([controls.md](controls.md)) | Read in full |

Movies and music are LucasArts' formats of the time, described publicly
([MultimediaWiki](https://wiki.multimedia.cx/index.php/Smush)), so their
readers are shared code.

## In Reluva

- **An install is recognised** by `focom.exe` and its archives, each
  by its size and the hash of its start. With other sizes or hashes it's
  still found, as an unknown release: Reluva says so, and doesn't promise
  it works.
- **A CD isn't taken for an install:** the first lacks the speech, the
  second the rest.
- ***Import Game...*** takes a CD, a copy of one, the folder with one or
  both of their images (cue sheets or `.iso` files), or an install. It
  copies what setup installs, and the 18 cut scenes into
  `Resource/Movies/`, 905 MB in all. It waits until it has what each CD
  alone has. An install can be imported by itself, and is told to be
  without its cut scenes.
- **The 1.1 update** is added to an import by *Add 1.1 Update...*, or to a
  game Reluva imported by *Apply Patch...*, from its `FocomUpdate1_1.exe`.
  Its archive's files then stand in for the main one's. An install by the
  game's own setup isn't offered it: its `Resource/Focom.ini` needs the
  update's line, or the original program would miss the archive. The
  update's own program does that, and Reluva plays the result.
- **Missing Content** in the launcher names the cut scenes when any of the
  18 isn't in the install, and the music when the main menu's isn't: setup
  takes all of the music or none *(inferred)*.
- **Verify Game Files** checks those files, and that each archive
  has its mark at both ends and a whole directory
  ([rpk.md](../formats/rpk.md)), so a copy cut short is named.

## Sources and checks

- **Where the facts come from:** both CDs and the install, compared file
  by file; setup's own lists (`Install/setup.ini`) and the program's text.
- **How it was checked:** the real install is recognised and passes Verify
  Game Files, and neither CD is taken for one. Imported from the images of
  both CDs, the game has every file the install has, the same byte for
  byte, but for two setup writes (`Resource/Focom.ini` and
  `Install/DeIsL1.isu`), and the second CD's cut scenes.
  `gamepp.unit.detection` and `gamepp.unit.import` do the same with
  made-up files.
- **Confidence:** confirmed for the CDs' and the install's files; inferred
  and guessed where marked.

## Open questions

- What a minimum install leaves out, seen in one.
- The files of releases in other languages.
- What the 1.1 update's program does otherwise.
