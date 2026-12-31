# TerraGlyph: the objects' file (`object.ini`)

> **Status:** partial · **Code:** `src/engines/terraglyph/formats/objects.cpp` · **Checked on:** the English GSP CD's file (December 2026) · **Confidence:** the keys the program reads from the code; what they do inferred from their values unless marked

## Overview

`object.ini` says what the rooms' objects do: which are exits and where
to, which can be clicked, which need something the player holds, and
which can be picked up. The program reads it from its own folder, or
from the CD's `scooby` folder where it isn't there (0x40ae80)
([game-files.md](../systems/game-files.md#finding-the-cd)). The CD has
the same file in both places: 28,788 bytes, 241 sections.

## Layout

A Windows INI file, read with `GetPrivateProfileString` (0x4408de): a
section an object, named as the art file names it
([art.md](art.md#the-header)), and its keys. `ID` says what the object
is (0x408fd4 to 0x40918d):

| `ID` | How many | What it is |
|---|---|---|
| `clickableobject` | 98 | Something that does a thing when clicked |
| `exitobject` | 86 | A way to another room |
| `simpleobject` | 26 | Just drawn |
| `requiresobject` | 20 | Something that needs a thing held |
| `inventoryobject` | 11 | Something picked up, kept on the toolbar |

### The keys

| `ID` | Key | What it holds |
|---|---|---|
| `clickableobject` | `priority`, `layer` | Numbers: −1000 to 150, and −1 to 3. The layer it's drawn with, and its key there, higher in front ([art.md](art.md#drawing-a-room)) *(from the code)* |
| `exitobject` | `destinationroom` | The room it leads to, as `ROOM_P04_Town` |
| | `rolloveranim` | The cursor over it, as `ANIM_CURSOREU` (up) or `ANIM_CURSOREL` (left) |
| | `movie` | A film to play on the way, by its number, 56 for `BK.056` *(inferred)*, or −1 (0x40ac60) |
| | `scene` | The start of the voices' names to play, as `Town.110B_`, or `<none>` *(guessed)* |
| | `scrappyid` | Scrappy's voice for this way, a name in `VOICE.DAT`, as `Drawbridge.900A_1_SCRAPPY` *(inferred)* |
| | `fred`, `velma`, `daphne`, `shaggy`, `scooby` | How each character goes, as `U` or `TURN_UL` *(guessed)* |
| `requiresobject` | `requiredanim` | The cursor it needs: the thing held, as `ANIM_CURSOROPEN` |
| `inventoryobject` | `toolbaranim` | Its picture on the toolbar |
| | `usecursor` | The cursor while it's held |
| | `pickupanim`, `pickupsfx`, `pickupmovie` | What plays when it's picked up, or `<none>` and −1 |

The program reads only these. Some sections also have `character`,
`direction` and `sequence`, which it never asks for: those words aren't
in it (0x401948 to 0x4029a3 read the others) *(from the code)*.

## In Reluva

`ObjectIni` (`src/engines/terraglyph/formats/objects.h`) reads the
file as Windows does: names in any case, the first of a key given
twice, and a section given twice added to the first. The hosted game
reads it itself. `reluva-tool terraglyph ini-objects <object.ini> [art
file]` lists the objects. Given the art file, it also lists the names
the art file doesn't have.

## Sources and checks

- **Where the facts come from:** the file; `Scooby.exe`'s code for the
  keys it reads; the art file for the names.
- **How it was checked:** `ini-objects` with the art file. Of the 241
  sections, 227 name an object in it. The other 14 are objects the art
  file doesn't have, as `OBJ_P02_TO_P03`. Also missing are one room an
  exit leads to, `ROOM_P02_Souvenir_Shop_Room`, and one animation that
  two objects need, `ANIM_BRAD_ARMOR_HEADBLINKS_A`. The program makes
  objects from the art file's rooms, and the few it makes in code by
  names of its own, none of which is one of the 14, nor can be built
  from its name formats (`OBJ_%s`, `OBJ_%s%s` with a character's name
  and `_BIG_BODY` or `_BIG_MOUTH`). So those sections are never used
  *(from the code)*.
  `terraglyph.unit.text` checks the reader.

## Open questions

- How the program finds an object's section: by its art file name, as
  the names suggest.
