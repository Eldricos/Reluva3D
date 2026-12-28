# The Mystery of the Mummy: saved games (`Slot<n>.sav`)

> **Status:** decoded · **Code:** `src/engines/phoenixvr/formats/save.cpp` · **Checked on:** games saved and loaded by Reluva; a file laid out by hand from game.exe's code; saves made by the original run under emulation, in each level · **Confidence:** confirmed unless marked

## Overview

A game saved in slot *n* (0 to 5) is two files side by side:
`Slot<n>.sav`, everything needed to go on, and `Slot<n>.tga`, the
slot's picture, with the level and the time written on it
([saves.md](../systems/saves.md)). The game keeps them in
`C:\TMOTM\data\` on Windows NT, 2000 and XP, and in its own folder's
`data\` on Windows 95 and 98 (0x408380); it also asks Windows for the
shared documents folder, but doesn't use it.

## Layout

Little-endian throughout. A *string* is its length (32 bits) and then
its bytes, with no NUL. The game writes its fields one after another in
this order (0x4326f0, then 0x40f5e0), and reads them back in the same order
(0x431bf0 for the header and the slot, 0x4103d0 for the rest). Each field
was checked in both.

| Part | What it holds |
|---|---|
| Header, 12 bytes | `SH02` and a NUL; 3 bytes the game doesn't set (whatever was on its stack); the version, a float, 1.5 |
| Slot | strings `User<k>` (shown nowhere) and `Slot<n>`; the month, day, year, hour and minute it was saved, 32 bits each |
| Level | 32 bits, from 0 |
| Variables | a count, then each of the level's declared variables: its name (string) and value (float), −1 for one the interpreter didn't know |
| Warp | string: where the general menu was opened from |
| View and options | yaw, pitch and zoom (floats, the renderer's +0x48 to +0x50); the music's and the sounds' volume (floats); the filter (32 bits) |
| Pointers | `_ON_TEST`'s and `_ON_IDDLE`'s pointers (0x47ce00, 0x47ce04); the sprite carried by the pointer (string, empty for none), its place and frame (32 bits each) |
| Sounds | a count, then each sound played over and over: its path (string, `<root>\<level>\<file>`, 0x47dc8c: the root 0x48b9d4, the level's name from 0x47dae8, `Level1` to `Level5`; the root ends in `\`, so `C:\PROGRA~1\DREAMC~1\THEMYS~1\\Level1\<file>` from the release installed where it goes, [saves.md](../systems/saves.md#the-sounds-paths)), the volume (float) and 0 |
| Music | the same: the music playing, the volume and its loops |
| Gauge | shown (a byte); the variable it fills (string); the event it runs when full (32 bits); its slot, 100, and its pictures, 11 (32 bits each); the seconds it takes and the seconds since shown (floats); the time it last moved (32 bits, not read back); 16 bytes of a callback (none 0, 0, 0, −1; all 0 if it was never shown); the warp it goes to when full (string) ([timers.md](../systems/timers.md#the-gauge)) |
| Torches | level 3's two: five bytes (each lit, the warning given, each burnt out), the time they burn (float, 1200 when the game starts, 0x408d82), each stick's steps made (32 bits each), each stick's name now (two strings, empty for none) ([timers.md](../systems/timers.md#the-torches)) |
| Messages | a count, then each of the level's messages' times left (32 bits), −1 for one with none ([text.md](text.md)) |
| Items | a count and the items shown, then a count and the others (0x422260) |
| Notebook | a count, then each note: Windows' `SYSTEMTIME` (eight 16-bit numbers: year, month, day of the week, day, hour, minute, second, millisecond), then its message, from 0 (0x42d200) |
| Puzzles | a count, then each: its name (string), its mode (32 bits), a count and its steps' names (strings), a count and each step's value when done (32 bits each) (0x42fa40, [puzzles.md](../systems/puzzles.md)) |

Nothing comes after the puzzles.

An item (0x4232a0) starts with its kind (32 bits): 1 an item, 2 a kind
whose items weren't looked into, 3 a parcel holding others (0x424c10).
Then: whether it's kept from level to level (a byte); its state, its line
of `items.txt`, its column and row in the grid, the uses left, a number
that is 1 when the item is made, and a frame (32 bits each); its name
(string); and its two callbacks, 16 bytes each, as they were in the game's
memory (none is 0, 0, 0, −1, 0x41f00c; one set, its function and 0, 0,
0, 0x41f24a). The column and row are where its making put it, the first
free cell, even for an item not shown, which doesn't take the cell
(0x41ee88, 0x41efd5); used up, it keeps them. Seen in level 3's saves of
the original's, the torch's items made and used.
A parcel adds a count and each item in it: a name (string) and a number.
The second kind adds a number, a count and names, and a count and items
that each have a name, a number and 16 bytes of a callback.

A slot's header is checked when it's listed and when it's loaded
(0x431cc4, 0x4332e2): `SH02` with its NUL, and the version exactly 1.5.
Anything else is taken as no game. The three bytes in between aren't
looked at.

## Behaviour

- **The picture is a file of its own:** `Slot<n>.tga`, 135 x 120, 32
  bits, rows from the top (0x436800); see
  [saves.md](../systems/saves.md#saving).
- **The time is the computer's local time** (`GetLocalTime`, 0x432b4a).
  Its seconds and day of the week aren't kept in the slot.
- **The messages-on option isn't in the file**, though `Load_Context`
  sets it back: a load takes whatever the last `Save_Context` of that run
  left (0x40f0c0).
- **The callbacks are memory addresses**, meaningful only to the copy of
  `game.exe` that wrote them: the jumps to the functions (the stick's
  0x40178f). Read, the gauge's is set to the game's own one if it isn't
  0 (0x410fce), and an item's by its name if it isn't, for the eight
  special names (0x422631); a half-made torch keeps the address saved
  ([items.md](../systems/items.md)). The second kind is never made in
  this game: only the readers make it.

## In Reluva

`src/engines/phoenixvr/formats/save.cpp` reads and writes the whole
layout through `Serializer` (common/serializer.h). Writing a file read in
gives the same bytes, apart from the header's three unset bytes, which it
writes as zeros. What Reluva itself writes is in
[saves.md](../systems/saves.md#in-reluva).

A file cut short is refused, and so is one with a number that neither
the original nor Reluva writes, and that couldn't be counted, looked up
or drawn by:

| Value | Taken |
|---|---|
| Variables; the loops; the carried sprite's place; an item's uses left | within 2^24 of 0, past which a float misses whole numbers |
| Yaw and pitch | within about two turns of 0 (the game keeps them within 0 to 2π) |
| Zoom | 0.5 to 2 radians (the game's is 45° to 100°) |
| The volumes of the view and options | 0 to 1 |
| A gauge shown: its two times; the time the torches burn | 0 to 2^24 seconds |
| The torches' steps | 0 to 3 |
| An item's column and row | −1 to 4 (−1 from older versions of Reluva), 0 to 2^24 |

The rest is safe with any value: a filter past the last is taken as the
last, as the game takes it (0x403cb5); a pointer, a sprite's frame, a
message or a puzzle's mode that isn't there does nothing.

## Sources and checks

- **Where the facts come from:** `game.exe`'s code, read with objdump:
  the writer 0x40f5e0 and the reader 0x4103d0, checked field by field
  against each other, and their callees at the addresses given
  ([research/game-exe.md](../research/game-exe.md#saving-and-loading)).
- **How it was checked:** the unit tests (`phoenixvr.unit.save`): a file
  laid out byte by byte as the code reads one, read back and written
  again the same; a bad header or version, a file cut short at any length
  and values no save has refused, and every byte damaged in turn.
  In Reluva: a game saved in level 1's hall and loaded back in a new run.
  Against the original, run in Reluva's x86 emulator: saves made by each
  at the same places, in each level, the same to the byte but for what
  the game leaves unset, its own folder, the times and the gauge, and
  each loaded in the other ([research/running.md](../research/running.md)).

## Open questions

None.
