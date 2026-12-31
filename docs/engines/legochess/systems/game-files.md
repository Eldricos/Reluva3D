# LEGO Chess: the game's files

> **Status:** partial · **Code:** `src/engines/legochess/detection.cpp`, `src/engines/legochess/legochess.cpp` · **Checked against:** the English CD's image, an install made from it, and the program's code · **Confidence:** confirmed unless marked

## Overview

Where the game's files are, how the English release is told from others,
what the program does without its CD, and how Reluva imports the game so
it needs none.

## How it works

### The install and the CD

The CD keeps most of the game in two InstallShield archives
([installshield-z.md](../../../common/installshield-z.md)). Unpacked, each
file is byte for byte the install's.

| File | Where | What |
|---|---|---|
| `Lego Chess.exe` | install; CD `main.z` | The game's program |
| `KLIB_Software_PlugIn.dll`, `KLIB_Glide_PlugIn.dll`, `KLIB_DirectX_PlugIn.dll` | install; CD `main.z` | Its three renderers |
| `RCBOOK.BOK` | install; CD `main.z` | The computer's opening book |
| `Graphics/`, `menus/`, `Advisors/`, `sounds/`, `staunton/`, `tutorial/`, `profiles/` | install; CD `main.z` | Pictures, the advisors' films, sounds and music, the Traditional set, the lessons and puzzles, and the players' folder with its readme |
| `Text.txt` | install; CD `_setup.lib` | The game's words on screen. The rest of that archive is the installer's own |
| `pirates.res`, `western.res`, `tutorial.res` | install; CD's top | The models, animations, textures and sounds of the two LEGO sets and the tutorial (171 MB) |
| `readme.txt` | install; CD's top | The readme |
| `DeIsL1.isu` | install only | The uninstaller's record |
| `intro/` | CD only | The 22 films (the two logos, the introduction, the ending, and for each story three rounds' introduction, win and loss), and two still pictures (165 MB) |

The installer's script copies the three `.res` archives in a block of
their own, after a test, so a smaller install that leaves them on the CD
is likely *(inferred)*.

### Without the CD

- **The check** as the program starts: no drive labelled `LEGOCHESS` gets
  a message to insert the CD, with Retry and Cancel; Cancel ends the
  program (0x407269 to 0x407293).
- **The archives.** With `western.res` in the install, all three are
  opened there; without it, all three are opened on the CD (from
  0x4072c5). If any of the three doesn't open, the program stops with
  "MISSING CDROM" (0x407457 to 0x407471). It can't be played without them.
- **The films** are only looked for on the CD (0x40bde0). One that isn't
  there is passed over, and nothing that asks for a film looks at whether
  it played. Run with an empty CD of the right name, the game goes
  straight to its menus. By the code, the stories go on without them too;
  that hasn't been played.

### Telling releases apart

One release has been seen, the English one. Its window is titled
"LEGO Chess V 2.05" (0x477464); the program's version resource says
1.0.0.1. The installer names the game in six more languages, and those
releases' files aren't known.

## In Reluva

### Recognising it

- **The English release** by `Lego Chess.exe` and `Text.txt`: their sizes,
  and the MD5 of their first 5,000 bytes (`kVariants` in
  `src/engines/legochess/detection.cpp`). `Text.txt` holds the words shown,
  so it tells the language. The `.res` archives don't take part, so an
  install without them is still recognised, and can say what it lacks.
- **Any other** by those two files' names, as an unknown release.

### Importing it

*Import Game...* (and `reluva-tool import`) takes the CD's image
(`.cue` or `.iso`), a copy of the CD, an install, or a folder with an
install and either beside it. It makes one folder that is both the
install and the CD, so the game needs no CD to run (about 370 MB):

| Taken from | Copied to |
|---|---|
| An install | As it is, players and saved games too, without `DeIsL1.isu` |
| The CD's `main.z` | Unpacked, as the installer lays it out |
| `Text.txt` in the CD's `_setup.lib` | Beside the program |
| The CD's `.res` archives and `readme.txt` | Beside the program |
| The CD's `intro/` | `intro/`, beside the program |

- A file both have comes from the install.
- The import waits while the program, its text or an archive is missing,
  and says which. Films that are missing are only noted.
- `main.z` is taken for this game's only if it holds `Lego Chess.exe`, as
  other games' installers have an archive of that name.
- An image is read by its long names, which the films have.

### What's missing

- **Discs Needed** (`missingParts`) for a folder without all three `.res`
  archives: the game can't start from it.
- **Missing Content** (`missingContent`) for one without all 22 films: it's
  added, and its details say how to get them. Both rules are in
  [launcher-integration.md](../../../launcher-integration.md#files-left-on-the-cd).

### Verify Game Files

- **For the English release:** the program, its text, renderers, opening
  book and the three archives, each by its size and the MD5 of its first
  5,000 bytes, and each film that's there by its size.
- **For another:** the program, its text and the archives are there.
- **Not checked:** the loose pictures, sounds and lessons, and what's
  inside an archive past its start.

## Sources and checks

- **Where the facts come from:** the CD's image, an install made from it,
  both compared file by file; the installer's archives and the strings and
  bytes of its script (`SETUP.INS`); the program's code, at the addresses
  given; and the program run in Reluva's x86 emulator with an empty CD,
  and with none.
- **How it was checked:** imported from the image alone, from a copy of the
  CD, and from the install and the image together, the game is the same 900
  files each time, byte for byte the install's and the CD's films.
  `legochess.unit.import` and `legochess.unit.detection` check the same
  rules on made-up files; `legochess.gamedata.release`, the real import.

## Open questions

- The other languages' files, to add them to `kVariants`.
- Which setup types leave the `.res` archives on the CD, if any do.
- What uses the two still pictures beside the films, `Chess Bumper01.bmp`
  and `Chess Bumper02.bmp`.
