# Knights of the Old Republic: random names

> **Status:** partial · **Code:** `src/engines/odyssey/kotor/names.h` · **Checked against:** `swkotor.exe` read as a file, and the 1.0 release's three LTR files and `namefilter.2da` · **Confidence:** from the code unless marked

## Overview

The game makes up names a letter at a time, from an LTR file's odds of
each letter by the two before it ([ltr.md](../formats/ltr.md)).
Character creation's name screen has a Random Name button.

## How it works

### Choosing the file

0x70a190 takes a race, by a jump table at 0x70aa40: `human`, `dwarf`,
`elf`, `gnome`, `halfling` or `halforc`, one of `elf` and `human` at
random, or `animal` for 0xffff; and a byte of flags: 1 asks for a man's
first name (`m`), 2 for a woman's (`f`), 4 for a last name (`l`).
Joined, these name the files; the install has only `humanm`, `humanf`
and `humanl`.

### Making a name

0x709c60 makes one name. Each letter takes a draw of the program's
`rand()`, times 1 / 32767 (the float at 0x756a00), and is the first
letter whose value in its row is above the draw. A letter's number is a
to z for 0 to 25, `'` for 26 and `-` for 27 (0x709db9).

1. The first letter from the single table's start row, the second from
   the start row for the first letter, the third from the start row
   for the first two. If any can't be had, the three are drawn again.
2. Then, for each next letter, a draw for the letter and a second,
   `rand() % 12`. If the second is no more than the name's length, or
   the name is one short of the longest it may be, the name ends: its
   last letter from the end row for its last two. If the end row gives
   none, the name is thrown away.
3. Otherwise the next letter is from the middle row for the last two. If
   that gives none and the name has more than 3 letters, its last
   letter is taken off and the two before it give the next; with 3 it's
   thrown away.
4. A name thrown away starts again from the first letter; after 5 the
   program gives up with an empty name (0x709eb9, 0x70a01d).
5. The first letter is made a capital (0x709edb).
6. The name is looked for in `NameFilter`'s `Name` column, the whole
   name with case ignored (0x5e3020); if it's there, another is made
   (0x70a131). The 1.0 release's table has three rude words.

So a name has at least 4 letters and at most 12, as the second draw is
never above 11. The single table's middle and end rows and the double
table's are copied in but not used here.

## In Reluva

- `LetterTable` (`formats/ltr.h`) reads an LTR file, and `makeName()`
  (`kotor/names.h`) makes a name as above, with the game's draws taken
  from Reluva's own random numbers, 0 to 32767 as `rand()` gives them.
  Reluva bounds the retries of the first three letters, for a table
  that never gives three.
- The name screen's Random Name gives a first name for the character's
  sex from `humanm` or `humanf`, a space and a last name from `humanl`,
  cut to 24 characters. **Guessed:** what the screen asks for, which
  is in code that can't be read.

## Sources and checks

- **Sources:** `swkotor.exe` read as a file, at the addresses above;
  the 1.0 release's `humanm.ltr`, `humanf.ltr`, `humanl.ltr` and
  `namefilter.2da`.
- **How it was checked:** `odyssey.unit.chargen`'s `names` case, with an
  LTR file made in the test whose names can only be "Abc", e's and "n";
  the game-files test's `menus` step prints four names from each file
  from a set seed; the name screen drawn after Random Name.

## Open questions

- What the name screen asks 0x70a190 for: a first name alone, or with a
  last name, and joined how.
- What a recording of the original's Random Name gives, to set beside
  these.
