# Star Trek: Legacy: the key bindings (`input.map`, `user.map`)

> **Status:** decoded · **Code:** `src/engines/stlegacy/formats/key_map.cpp` · **Checked on:** 1.0, 1.1 and 1.2, their `Input.map` · **Confidence:** the reader and its tables from the code, what the channels drive past them as far as noted

## Overview

`Input.map`, in the install's top folder, says which keys and mouse
buttons drive each of the program's input channels: `pitch_up`,
`throttle_warp`, `left_click` and the like. At start-up the program
opens `user.map`, a player's own, and else `input.map` (0x4cc010; the
names by `fopen`, so in any case on Windows), and reads it by
read_one_mapping_file (0x4cba30, its messages' name). 1.0's file has 162
blocks of 157 channels and 574 inputs (550 of the keyboard, 24 of the
mouse); 1.1's and 1.2's, the same file, 119 blocks of 119 channels and
398 inputs. No release ships a `user.map`.

## Layout

The file is text, read a line at a time of up to 511 bytes (0x4c9dc0):

- `#` starts a comment, to the end of the line; a line with nothing
  else, or only white space, is passed over.
- A **block** starts with a line whose first word is a channel's name,
  read by `sscanf("%s {")`: what follows the word is not read, so the
  game's `name mappable {` is the channel `name`, and a `{` touching the
  name is part of it. The channel is looked up by name in any case
  (0x4cb600, `_stricmp`).
- Its **lines** are read by `sscanf(" %1[+-] %s %s")`: `+` or `-`, a
  device (`keyboard`, `mouse`) and one of its inputs, by name in any case
  or by its number when it starts with a digit (0x4ca3e0, `atoi`). At
  most 8 (0x4caa3d).
- The block ends at a line whose **first character** is `}`; a `}` after
  white space isn't one, and is read as a bad line.

What a block's lines mean depends on the channel's type (+0x24 of its
record in the table at 0x73be00, 0x38 bytes each):

| Type | Channels | Lines |
|---|---|---|
| 0, an axis | `cursor_x`, `cursor_dx`, `mouse_wheel` | the first is the axis, its sign the axis's (`-` turns it over: 0x4cbbfb); the rest as below |
| 1, held | `pitch_up`, `control`, `left_hold` | each `+` input held and each `-` one not (0x4ca9b0 keeps a mask of the input's bit and whether it's `+`) |
| 2, a click | `left_click`, `left_double_click` | the same, taken as a press |

A held channel named `..._plus` or `..._minus` also drives the axis of
its name without it, or that name and `_delta` (0x4cbcd1). The flight's
channels the game window looks up (0x544ba0, 0x548290: `pitch_up` to
`pitch_right`, `throttle_up`, `throttle_down`, `throttle_toggle_fullstop`,
`throttle_warp`) are found by name at their widget's making (0x4cafe0).

**Errors.** An unknown channel is logged and its block passed over, to
the first `}` character (0x4cbb50, by `fgetc`). A bad line in a held or
click channel's block loses that binding, and the reading goes on from
the line after it, so the block's lines left are read as blocks; in an
axis's it stops the file (0x4cbc26). An input of a name the device
hasn't is logged and left out (0x4ca459); when it is the block's last,
the binding is lost.

**The keyboard's names** are the program's own, by DirectInput number
(0x73ec44): `W`, `One`, `Equal`, `Backspace`, the modifiers `Shift`,
`Control` and `Alt` (either side), and `LeftShift`, `RightCtrl` and the
like. The cursor keys are the grey ones (`GreyUpArrow`, `GreyHome`);
`UpArrow`, `Home`, `Insert` and the like are the keypad's, `GreyPlus` and
`GreyMinus` its `+` and `-`.

## In Reluva

- `stlegacy::parseKeyMap` (`src/engines/stlegacy/formats/key_map.h`)
  reads a file into its blocks, each with its channel's name and lines,
  as the program's reader takes them, without the program's channel
  table: a block with a bad line, or more than 8, is left out, its lines
  listed as unread, and reading goes on after its `}`. For an axis the
  program would stop there; the game's files have no such block.
- `stlegacy::keyMapKey` gives Reluva's key code for a keyboard name, or 0
  for the keys Reluva has none for (F13 on, the Japanese keys and
  `Key110` and the like): those are never held. An input by number isn't
  taken, nor the mouse's.
- `stlegacy::Game` reads `user.map`, else `input.map`, when it opens a
  mission, and holds a channel while any of its blocks is held
  ([native-game.md](../systems/native-game.md#the-players-keys)).
- `reluva-tool stlegacy keys <game folder>` reads both files: their
  blocks, channels, inputs by device and the keyboard's names Reluva has
  no key for.

## Sources and checks

- **Where the facts come from:** `Legacy.exe` 1.0's reader, by a linear
  disassembly at the addresses above, its messages, and its tables of
  channels (0x73be00) and of the keyboard's names (0x73ec44); the files,
  counted.
- **How it was checked:** `reluva-tool stlegacy keys` in the gamedata
  `data` step, on 1.0, 1.1 and 1.2: every block read, none left out; 4
  of 1.0's keyboard inputs and 3 of 1.1's have no key in Reluva.
  `stlegacy.unit.data` reads a file made for it, with a comment, a word
  after a name, a sign touching its device, an input by number, a short
  line, a ninth line and a `}` after white space.

## Open questions

- How an axis channel's lines after the first are taken, and the type 2
  channels' presses, which Reluva has no use for yet.
