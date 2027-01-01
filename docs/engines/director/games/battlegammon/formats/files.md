# Battlegammon: what is where on the CD

> **Status:** decoded · **Code:** `src/engines/director/detection.cpp` · **Checked on:** the English release's CD, and a folder it was installed to · **Confidence:** confirmed unless marked

## Overview

The game runs from its CD. Its movies, casts, films and library are loose
files there, under long names, and the installer copies none of them.

## Layout

The CD's label is `696BATGAM_BGS`. It has its files' names twice: cut to
8.3 in the ISO 9660 volume, and whole in the Joliet one. The movies use
the whole ones.

### The game

| File | What |
|---|---|
| `Battlegammon.exe` | Director 6.0's player, 1,920,841 bytes, with the movie `Start.dxr` in it at 0x1d173d |
| `Start.dxr` | opens the game's movie |
| `Battlegammon.dxr` | the game: 13 MB, the logos to the boards |
| `Purge.dxr` | gone through after each game won |
| `End.dxr` | the credits |
| `backGammonAPI.cxt` | nearly all the scripts |
| `All AVI.cxt` | the seven films' members |
| `dGOL.cxt`, `dMAR.cxt` | the castle's pieces, gold and marble, and their deaths |
| `dSKU.cxt`, `dCAC.cxt` | the canyon's: skulls and cactuses |
| `dFUT.cxt`, `dCRY.cxt` | the spaceship's: ancient coins and crystals |
| `Dice.cxt` | the dice and the doubling cube |
| `Victory.cxt` | the victories |
| `Deaths.cxt` | 31 bitmaps; no movie links it |
| `AVI/` | seven films, 96 MB |
| `2dGothic.cfg` and 11 more | the pieces' places ([cfg.md](cfg.md)) |
| `Battlegammon.bbg` | a saved game ([bbg.md](bbg.md)) |
| `BG HELP.HLP`, `BG HELP.CNT` | the help, opened by the scripts with Windows' own viewer |
| `BattleGammon Help.HLP`, `.CNT` | the same two files again |
| `BG01.ICO`, `Bg02.ico` | icons |

How the movies follow each other is in
[movies.md](../systems/movies.md).

The casts were linked from a folder of the authors', `G:\4Test6 (No
Missing Sound)\`, and the films from another. The player looks beside the
movie when a path isn't there *(inferred)*.

### `Xtras/`

| File | What |
|---|---|
| `Notify.x32` | the rules and the computer player ([rules.md](../systems/rules.md)) |
| `FILEIO.X32` | Macromedia's: files, and the open and save dialogs |
| `Mui Dialog.x32` | Macromedia's: message boxes |
| `Filextra.x32` | files and folders; no script uses it |
| `MIX32.X32`, `SWADCMPR.X32`, `SWASTRM.X32`, `Sound Import Export.x32` | Macromedia's: sounds in other forms, and compressed ones. The game has none *(inferred)* |

### The films

All are 320 x 240, Cinepak with PCM sound.

| File | Shown |
|---|---|
| `mainmovie.avi` | first |
| `gothic.avi`, `canyon.avi`, `Sci_fi.avi` | going to an island |
| `gotback.avi`, `canback.avi`, `sciback.avi` | coming back from it |

### The installer

`CDSetup.exe` is InstallShield's, its files in `_SETUP.1`, an old-style
`.Z` archive
([installshield-z.md](../../../../../common/installshield-z.md)). It
holds 16 files:

- `BG01.ICO`, the manual (`Battlegammonmanual.PDF`) and a note on reading
  it;
- Meteor, another game of Cosmi's: `METEOR.EXE`, its help, icon and three
  sounds;
- a program to register Cosmi's games, with its libraries and film.

`Aread32.exe`, beside it, installs Adobe Acrobat Reader.

### What an install has

The icon, the manual, the note, and the uninstaller's files. None is
needed to play.

### Telling the release

| File | Size | MD5 of the first 5,000 bytes |
|---|---|---|
| `Battlegammon.dxr` | 13,332,419 | `9db603c455b2685b8f5462eb5f095b6c` |
| `Xtras/Notify.x32` | 229,376 | `4c2872457c3f6fcc67338d14ff2e8770` |

These two hold the game: its movie and its rules.

## In Reluva

`src/engines/director/detection.cpp` recognises the game by the two files
above. Where they are there and aren't these, it is an unknown release.
An install is recognised by the names of its manual and `BG01.ICO`, and
*Discs Needed* asks for the CD.

**An import** takes what the game reads: the movies, the casts, the films,
the `.cfg` files and `Notify.x32`, 34 files. With them come the help, the
icons, the saved game and the manual, unpacked from `_SETUP.1`. That is 43
files and 136 MB, in the CD's own folders. It leaves behind Director's
player, Macromedia's Xtras, the installer, Meteor, the registration
program and Acrobat Reader.

It can be made from the CD, a copy of it, or its image, read by its long
names ([cd-images.md](../../../../../common/cd-images.md)). In a folder
with several of these, the first copy found of each file is taken: from
the folder, then from the folders in it, then from the images.

**Verify Game Files** checks the 34: their sizes, for the release known,
and that each movie, cast and film opens, that a `.cfg` has all its
places, and that the library is one. **Discs Needed** asks for any that
isn't there.

## Sources and checks

- **Where the facts come from:** the CD's image, an installed folder, and
  the names the movies and scripts use.
- **How it was checked:** every file of the image listed and copied out;
  the movies and casts read whole
  ([movies.md](../../../formats/movies.md#sources-and-checks)); the list
  of `_SETUP.1` read from the archive. Imported from the CD's image and
  from a copy of it, the 43 files are the CD's byte for byte, and the
  manual is the installed one.
