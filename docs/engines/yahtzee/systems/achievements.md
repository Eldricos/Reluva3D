# Ultimate Yahtzee: achievements

> **Status:** partial · **Code:** `src/engines/yahtzee/progress.*`, `src/engines/yahtzee/progress_watch.*`, `src/engines/yahtzee/play_files.*`, `src/engines/yahtzee/achievements/` · **Checked against:** the English, French and German CD editions' programs, their code and as they play in Reluva · **Confidence:** from the code unless marked

## Overview

What Reluva reads of a match from the game's own program, for
[Reluva's own achievements](../../../common/achievements.md). The original
has none.

## How it works

Every fact is about the match at the table. It has a value only where one
person plays, alone or against computer players, and only in a match
played from its start: a saved match can be loaded again and again until
the dice are kind, so one that has been loaded has none. The next new
match, or **File → Restart Game**, has them again.

| Fact | What it is |
|---|---|
| `match.mode` | 0 Triple, 1 Painted, 2 Classic, 3 Battle, 4 Pyramid |
| `match.over` | 1 once every cell of every card is filled, before the high scores |
| `match.won` | 1 once the match is over with the person's total above every other's. A draw is no win, and nor is a match played alone |
| `match.opponents` | How many computer players, 0 to 3 |
| `match.mr-yahtzee`, `match.mr-dumb`, `match.ms-lower`, `match.ms-smart` | How many of them are that one |
| `match.total` | The person's total, bonuses included |
| `match.upper-bonuses` | How many columns have the upper section's bonus: up to 3 in Triple, else 1 |
| `match.color-bonus` | 1 with Painted's color section's bonus |
| `match.yahtzees` | How many Yahtzees were scored, in any row that took a bonus |
| `match.yahtzee-bonuses` | How many of them were worth a bonus |
| `match.zeros` | How many cells were filled with nothing |
| `match.first-rolls` | How many full houses, straights and Yahtzees were scored after one roll. Not told in Battle |
| `match.color-hands` | Of Painted's rainbow and flush, how many were scored |
| `match.pyramids` | Of the two Pyramid combinations, how many were scored |

### Where they are

The three programs lay their objects out alike. Offsets in the match:

| Offset | What |
|---|---|
| `0x94`, `0x9c`, `0xa0` | What Undo takes back: the player, 0 for nothing, the row and the column |
| `0xb4`, `0xb8` | The roll the plaque showed when it was scored, 2 after the first roll, and the state, 6 after the third |
| `0xc4` | The mode |
| `0x204` | The first of a list of players: the next at `0`, the player at `8` |

In a player, `0xc` is the kind (1 a person, 2 Mr. Yahtzee, 3 Mr. Dumb,
4 Ms. Lower, 5 Ms. Smart) and `0x10` is 0 for a person. The cells start at
`0x14`, three to a row and four bytes each, columns counted from 1, with
-1 in an empty one. The points are kept as multiplied for the column.
Another table like it at `0x17c` is 1 where a cell was filled by a Yahtzee
worth a bonus. The program adds up the cells above 0 (0x414ed0 in the
English one).

Rows 1 to 6 are the numbers, 7 the upper bonus, 9 to 13 the colors,
14 their bonus, 16 and 17 three and four of a kind, 18 the full house, 19
and 20 the straights, 21 the Yahtzee, 22 Chance, 23 the rainbow, 24 the
painted house, 25 the palette, 26 the flush, 27 four of a color, and 28
and 29 the two pyramids.

### When they're read

Reluva has the program tell it at five calls of its own, once the call has
returned:

| What happens | English | French | German |
|---|---|---|---|
| A match begins | 0x410976 | 0x410c86 | 0x407026 |
| The dice are thrown | 0x411176 | 0x411486 | 0x407826 |
| A score is made | 0x414e4e | 0x41512e | 0x40b58e |
| A score is taken back | 0x4177e0 | 0x417ac0 | 0x40df20 |
| A saved match is loaded | 0x416ca2 | 0x416f82 | 0x40d3e2 |

A program with anything else there isn't followed, and the log says so.

### Cheats

None found. The keys that could be some, Ctrl+1 to Ctrl+5, call functions
with nothing in them (0x4157a0 to 0x4157e0), and the INI's settings are
sound, music, advice and hints. **Scoring hints** and the odds shown for a
right click are the game's own help, open to everyone, and allowed.

Undo gives nobody a second chance: throwing the dice clears what it could
take back (0x411784), so a score can't be taken back once the next roll is
seen.

## In Reluva

- **A session:** a match goes on earning nothing after it's loaded, but the
  session stays fair.
- **What the player must do:** a match has to be played in one sitting. The
  longest, Triple, has 39 turns.
- **What can't be stopped:** a player can leave a match that goes badly and
  start another, as with real dice.
- **The set** is `yahtzee.ini`, for all three editions: 26 achievements.

### The files that decide how the game plays

A fair session needs these as a known edition has them (`play_files.cpp`;
`reluva-tool yahtzee play-files <game folder> [en|fr|de]` prints their
digests):

| Kind | Files |
|---|---|
| Programs | The edition's program, the two Windows 95 libraries and the three RenderWare ones in `DLLS`, `MSS32.DLL` and `SMACKW32.DLL` |
| Dice and cups | The 16 shapes in `SCRIPTS` that the programs name |

The English, French and German editions are known, as on the CD or as
installed. `SCRIPTS` has other shapes that no program names; one of them is
called differently once installed. The game's own `FUNSTUFF.TXT` invites players to
change `WAVES` and `TEXTURES`, and those can be: they alter no rule.

## Sources and checks

- **Where the facts come from:** the three programs' code, at the addresses
  given.
- **How it was checked:** the `yahtzee.unit.progress` tests, whose made-up
  matches earn the whole set, and the
  [game-files test](../TESTING.md#the-game-files-test). Its solo matches
  compare the total with the one on the screen, `progress` takes a score
  back, tries to after the next roll, restarts, and loads a saved match in
  each edition, and `opponents` seats the computer players. In December
  2026, in Reluva itself, a fair session's Classic match earned
  `for-the-record` as its last cell was filled, the message over the high
  scores, and an install with a changed `DIE.RWX` was refused.
- **How hard the scores are:** measured with a program that plays close to
  the best there is, in a few hundred matches of each mode with fair dice.
  In Classic it averaged 247, and reached 250 in about two matches of
  five and 300 in one of six. In Triple it averaged 1,758 and
  reached 1,500 in about two of three and 2,000 in one of four. In Painted
  it reached 350 in about half, and won the color section's bonus in about
  one of 15 when it tried for it. In Pyramid it averaged 230.
- **Confidence:** from the code.

## Open questions

- No person has earned the set by playing yet.
