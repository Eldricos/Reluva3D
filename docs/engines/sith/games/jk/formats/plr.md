# Jedi Knight: player settings (`.plr`)

> **Status:** partial · **Code:** none (the game reads and writes them itself) · **Checked on:** US retail, one player's file as the game wrote it in Reluva's emulator, before and after a change on Setup's Controls page (the maintainer's, December 2026) · **Confidence:** the line forms confirmed; the meanings of the numbers inferred from the defaults unless marked

## Overview

Each player's options and controls, as text: `player\<name>\<name>.plr`
in the player's folder (in Reluva, the target's save folder). The game
reads and writes it itself; when in a session it writes it isn't
recorded.

## Layout

One setting a line, `name value` (`version 1`, `diff 1`,
`fullsubtitles 0`, `disablecutscenes 0`, `rotateoverlaymap 1`,
`drawstatus 1`, `crosshair 0`, `sabercam 0`, `autoPickup 1`,
`autoSwitch 3`, `autoReload 0`, `multiAutoPickup 15`,
`multiAutoSwitch 3`, `multiAutoReload 3`, `autoAim 1`), then `flags=24`,
then the controls, one binding a line, until `end.`; after it
`numCutscenes N` and the N cut scenes seen, `<file> 1`.

A binding is `bind <function> <input> <flags>`, with a fourth number,
a float, for an axis:

- **function**: what the binding does, 0 to 58 in the file seen. Several
  lines may give one function inputs.
- **input**: below 256, a key by its DirectInput scan code (17 W, 200 Up,
  57 Space, 157 Right Ctrl). From 256, not keys: the mouse's buttons and
  the joystick's, by the functions they come with (256 with fire, 257
  with the second fire).
- **flags**: 0x2 on every key's line; 0x4 with it (0x6) for the key that
  drives an axis function backwards (31 S for function 0, whose 17 W has
  0x2). 0x1 for an axis's own line (`bind 1 12 0xd 0.400000`, `bind 8 13
  0x9 0.300000`, `bind 8 14 0x1 4.000000`), its float the sensitivity;
  0x8 with it there, meaning unknown.

The functions with keys both ways (0x2 and 0x6) in the defaults are 0
(W/S, keypad 8/2: forward and back), 1 (Left/Right, keypad 4/6: turning),
2 (D/A, keypad 3/1: sliding) and 8 (Page Down/Page Up: looking down and
up). The rest, by their default keys: 3 the Alts, 4 X and keypad +, 5 C,
6 the Shifts, 7 Caps Lock, 9 Home and keypad 5, 10 the Ctrls, 11 Z and
keypad 0, 12 Space, 13 to 22 the digits 1 to 0, 23 F9, 25 R and `]`,
26 `[`, 27 Enter, 28 `/` and G, 29 `.`, 30 `'` and E, 31 `;` and Q, 32 F,
33 Tab, 34 `=`, 35 `-`, 36 V, 37 F1, 38 T, 39 F11, 40 F12, 41 `` ` ``,
42 to 45 F5 to F8, 56 to 58 F4 to F2. Their names are the Controls
page's, not recorded here yet.

## In Reluva

Nothing reads or writes it: the game does, in the emulator. The
launcher's actions for Jedi Knight are the emulated joysticks' axes and
buttons, which this file's joystick lines then give to functions.

## Sources and checks

The maintainer's player file, saved before and after removing the Up
and Down arrows from forward and back on the Controls page: the change
took out `bind 0 200 0x2` and `bind 0 208 0x6` and nothing else
*(confirmed)*. The scan codes are DirectInput's; the functions' meanings
above are from their default keys.

## Open questions

- The functions' names, and which the Controls page lists.
- Which player the game starts with, for a launcher to know whose file
  to keep in step.
- Mysteries of the Sith's `.plr`, whose functions may differ.
