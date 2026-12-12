# Jedi Knight: player settings (`.plr`)

> **Status:** partial · **Code:** `src/engines/sith/controls.cpp` · **Checked on:** US retail, one player's file as the game wrote it in Reluva's emulator, before and after a change on Setup's Controls page (the maintainer's, December 2026) · **Confidence:** the line forms confirmed; the meanings of the numbers inferred from the defaults unless marked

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
2 (D/A, keypad 3/1: sliding) and 8 (Page Down/Page Up: pitching up and
down, the maintainer's check). The rest, by their default keys: 3 the Alts, 4 X and keypad +, 5 C,
6 the Shifts, 7 Caps Lock, 9 Home and keypad 5, 10 the Ctrls, 11 Z and
keypad 0, 12 Space, 13 to 22 the digits 1 to 0, 23 F9, 25 R and `]`,
26 `[`, 27 Enter, 28 `/` and G, 29 `.`, 30 `'` and E, 31 `;` and Q, 32 F,
33 Tab, 34 `=`, 35 `-`, 36 V, 37 F1, 38 T, 39 F11, 40 F12, 41 `` ` ``,
42 to 45 F5 to F8, 56 to 58 F4 to F2. Their names, the Controls
page's, are listed in `keyFunctions()` (see In Reluva).

Mysteries of the Sith's file *(one player's, the maintainer's,
December 2026)* is `version 2`, with ten `taunt 0` to `taunt 9` lines
after `sabercam`, and the same line forms. Its functions follow Jedi
Knight's through 45 by their default keys, but function 2's ways are
turned round (A and keypad 1 have 0x2, D and keypad 3 0x6), and its last
three, F4, F3 and F2, are 59 to 61 where Jedi Knight's are 56 to 58.
Its Controls page's names (its jkstrings.uni) settle the rest: the same
order, Roll, Fire 3 and Fire 4 again without a function, `SLIDE_K` Left
(so 0x2 slides left, as the defaults have it), the weapons named for
both of each slot's (`SELECT0` the Carbonite Gun), and `ACTIVATE0` to
`ACTIVATE19` functions 42 to 61: Jump, Speed, Seeing, Pull, Healing,
Persuasion, Blinding, Absorb, Protection, Grip, Destruction, Deadly
Sight, Far Sight, Projection, Saber Throw, Push, Chain Lightning, then
the bacta tank, IR goggles and field light. Its joystick inputs number differently (272 to 275 for the
sliding and pitch lines, 296 to 298 for the fire and jump buttons'
second lines).

## In Reluva

`src/engines/sith/controls.cpp` reads and writes the keys' lines, with
a table of functions for each game: each function the Controls page lists is a launcher action (functions 0, 1, 2
and 8 one each way), named as the page names them (jkstrings.uni,
`FORWARD` to `ACTIVATE16`; the page's Roll, Fire 3 and Fire 4 have no
function in the file, and 24 none on the page). A change takes out the
lines of the keys an action loses and adds a line after the function's
last for each it gains, `bind <function> <scan> 0x2` (0x6 the other way);
every other line stays as it was, CRLF included. A key on any other
function's 0x2 or 0x6 line is taken. An axis's own line's input is an
axis, not a key, even where the number is a key's (`bind 1 12 0xd`, 12
also being Minus). The player is the one `registry.txt`'s `playerShortName` names
(type 1, the name's bytes in hex: `726f65` for roe), else the only one.
It's looked for as the emulator's drive C finds it: in the save folder,
where the game's own writes go, then in the install (a player made
before Reluva, or in a copied install); a change is always written to
the save folder, the install left as it was.
No function gets more than eight lines, or the number it had: the
Controls page takes eight bindings for an action *(the maintainer's
check)*, and as it isn't known which lines count, all of the function's
do.

## Sources and checks

The maintainer's player file, saved before and after removing the Up
and Down arrows from forward and back on the Controls page: the change
took out `bind 0 200 0x2` and `bind 0 208 0x6` and nothing else
*(confirmed)*. The scan codes are DirectInput's; the functions' meanings
above are from their default keys.

## Open questions

- Whether the eight-binding limit counts an axis function's two
  directions, and its mouse and joystick lines, together.
