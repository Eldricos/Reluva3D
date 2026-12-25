# Clue: Master Detective: the game's files

> **Status:** decoded · **Code:** `src/engines/cluemd/detection.cpp` · **Checked on:** the English release for DOS, one copy, its 23 files · **Confidence:** confirmed unless marked

## Overview

The game came on floppies. Their `INSTALL.BAT` copies every file to a
folder, `\CLUE`, and changes none, so the floppies and an installed copy
hold the same.

## Layout

| File | Bytes | What it is |
|---|---|---|
| `EGACLUE.EXE` | 76,532 | The game for EGA |
| `CGACLUE.EXE` | 72,056 | The game for CGA |
| `TDYCLUE.EXE` | 75,052 | The game for the Tandy. It names the `.EGA` files, so its pictures are EGA's *(from the code)* |
| `CLUE.EXE` | 24,604 | Asks for the pointing device and the graphics, then starts one of the three |
| `TITLE.EGA`, `ALIVE.EGA`, `DEAD.EGA`, `BOARD.EGA` | 14,299 to 20,202 | [Screens](pictures.md#the-screens) for EGA |
| `TITLE.CGA`, `ALIVE.CGA`, `DEAD.CGA`, `BOARD.CGA` | 16,000 each | The same for CGA |
| `CARDS.EGA`, `CARDS.CGA` | 34,720, 17,360 | [The cards](pictures.md#the-cards) |
| `SPRITES.EGA`, `SPRITES.CGA` | 46,592 each | [The figures](pictures.md#the-figures) |
| `CHARSET` | 1,016 | [The font](pictures.md#the-font) |
| `DRVKEY.EXE`, `DRVJOY.EXE`, `TDYKEY.EXE` | 1,307 to 2,432 | Drivers: the keyboard or a joystick acting as the mouse |
| `INSTALL.BAT` | 2,775 | Copies the files |
| `INSTALL.PIF`, `CHKLIST.MS` | 967, 189 | Not the game's: Windows' and Microsoft's virus checker's, of 1996 |

The text and the board are inside the three programs:
[program.md](../research/program.md).

### Telling it from the 1998 game

Clue: Murder at Boddy Mansion has a `CLUE.EXE` too. Its folder has a `Data`
folder and no `EGACLUE.EXE`, and this one's the reverse.

## In Reluva

- **Recognised** by `EGACLUE.EXE` and `BOARD.EGA`: this release by the first's
  size and hash, any other as *unknown release*, by the two names.
- **Read:** the `.EGA` files, `CHARSET` and `EGACLUE.EXE`. The CGA files will
  be, for the CGA look ([PLAN.md](../PLAN.md)). Nothing else is needed.
- ***Verify Game Files*** checks each file Reluva reads. In this release each
  must be the same to the last byte. In another, the program must be as
  long as its header says, and the cards, the figures and the font as long
  as the game needs: the length of this release's, which it reads into
  memory of a fixed size (0152:1f24, 0152:16ab, 0ca8:149b).
- **Commands:** `reluva-tool cluemd files` lists a folder;
  `reluva-tool cluemd verify` checks one.

## Sources and checks

- **Where the facts come from:** the files; the names in the three programs,
  unpacked; `INSTALL.BAT`.
- **How it was checked:** `EGACLUE.EXE` played in DOSBox from a folder of
  these files. The tests `cluemd.unit.detection` and `cluemd.gamedata`
  ([TESTING.md](../TESTING.md)).

## Open questions

- Whether other releases exist (other disk sizes, another language, a UK
  title), and what their files are.
