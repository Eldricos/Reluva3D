# Game++: the game's files, and telling releases apart

> **Status:** partial · **Code:** `src/engines/gamepp/detection.cpp` · **Checked against:** the US retail release's two CDs, and an install made from them · **Confidence:** confirmed unless marked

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

An official 1.1 patch exists *(published)*: mostly for Internet play, and
saves of 1.0 don't load in it. Its files haven't been seen.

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
`AUTORUN.INF`.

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
| `code.bin` | Script | [Every line found and typed](../formats/code-bin.md) |
| `.pro` | Text: an object's id, its parent's, its events | Readable |
| `.rto`, `.rta` | Models (725) and animations (395), named by an id | Not decoded |
| `.3dm`, `.3da` | The id of the model or animation to use, 4 bytes, as every one of the 1,321 is | Known |
| `.foc`, `.hmp`, `.gmp`, `.vmp` | Landscapes, heights, slopes, what can be seen, by the program's commands *(inferred)* | Headers of `.hmp` and `.gmp` only |
| `.gtx`, `.fnt` | Text and fonts | `.gtx` is text; `.fnt` not decoded |
| `.bmp`, `.tga`, `.wav` | Pictures and sounds, in the usual formats | Readable |
| `.znm` | Cut scenes: gzip of SMUSH's `SANM`, 640 by 480, video `Bl16`, sound `Wave` (VIMA) | Frames counted, not decoded |
| `.imu` | Music: `MCMP` blocks, VIMA among them, holding an `iMUS` file | Structure read, not decoded |
| `focom.txt`, `subtext.txt`, `keyboard.txt` | The game's text by number, the subtitles, the keys | Readable |

Movies and music are LucasArts' formats of the time, described publicly
([MultimediaWiki](https://wiki.multimedia.cx/index.php/Smush)). Reluva's
[SMUSH reader](../../../common/video/smush.md) knows the older, 8-bit kind
only.

## In Reluva

- **An install is recognised** by `focom.exe` and the two archives, each
  by its size and the hash of its start. With other sizes or hashes it's
  still found, as an unknown release: Reluva says so, and doesn't promise
  it works.
- **The first CD isn't taken for an install:** it lacks the speech.
  Importing from the CDs isn't done yet ([PLAN.md](../PLAN.md)).
- **Verify Game Files** checks those three files, and that each archive
  has its mark at both ends and a whole directory
  ([rpk.md](../formats/rpk.md)), so a copy cut short is named.

## Sources and checks

- **Where the facts come from:** both CDs and the install, compared file
  by file; setup's own lists (`Install/setup.ini`) and the program's text.
- **How it was checked:** the real install is recognised and passes Verify
  Game Files, and a copy of the first CD isn't taken for one;
  `gamepp.unit.detection` does the same with a made-up install.
- **Confidence:** confirmed for the CDs' and the install's files; inferred
  and guessed where marked.

## Open questions

- What a minimum install leaves out, seen in one.
- The files of the 1.1 patch, and of releases in other languages.
