# LEGO Island: achievements

> **Status:** partial · **Code:** `src/engines/legoisland/host/island_progress.*`, `src/engines/legoisland/host/fair_play.*`, `src/engines/legoisland/host/play_files.*`, `src/engines/legoisland/achievements/` · **Checked against:** English 1.0's `LEGO1.DLL`, its code and as it runs in Reluva · **Confidence:** from the code unless marked

## Overview

What Reluva reads of a player's progress from the game's own program, for
[Reluva's own achievements](../../../common/achievements.md). The original
has none. This page gives the endings away.

## How it works

| Fact | What it is |
|---|---|
| `registered` | 1 once a player is signed in, new or from the register book |
| `character` | Who is played: 1 Pepper, 2 to 5 the others in the score cube's order. 0 before one is chosen |
| `act` | 1 to 3 |
| `vehicle` | What is ridden or driven: 1 the skateboard, 2 the bicycle, 3 the motorcycle, 4 the ambulance, 5 the tow truck, 6 the dune buggy, 7 the jet ski, 8 the helicopter. 0 on foot, and for anything else |
| `pizza`, `towing`, `ambulance`, `jetskirace`, `carrace` | The best score any character has in that job or race: 1 yellow, 2 blue, 3 red, as on the score cube. 0 for none |
| `scored`, `red` | How many of the score cube's 25 squares have a score, and how many a red one |
| `scored-by-one`, `red-by-one` | The same for the character with the most: 0 to 5 |
| `jetski`, `helicopter`, `dunebuggy`, `racecar` | 1 once it has been built |
| `built` | How many of the four have been |
| `ending` | 2 once the good ending is reached, 1 the bad one |

They belong to the player signed in, and the game saves the scores, the
builds and the act with that player. None has a value until the game has set
itself up.

### Where they are

All of them are in `LEGO1.DLL`'s memory. Reluva knows English 1.0's by its
header (linked 0x33eff23c, 0x121000 bytes), and gives no facts for another.
Addresses are at the DLL's own base, 0x10000000.

| What | Where |
|---|---|
| The program's object | Its pointer at 0x10101590 (0x100b0110) |
| What the player walks or drives as | The program's object `+0x88` (0x10015790), told by its class |
| The game's state | The program's object `+0x9c` (0x10015760) |
| How many parts the state has, and the list of them | State `+0x4`, 16 bits, and `+0x8` (0x1003b93a) |
| The character, the act | State `+0xc`, a byte, and `+0x10`, from 0 (0x1003cc14) |

Each part has its class's function table first, which tells it from the
others. The game makes a part when it is first needed.

| Part | Class | What Reluva reads |
|---|---|---|
| `InfocenterState` | 0x100d93b0 | `+0x78`: the first letter of the name signed in (0x1003973b) |
| `PizzaMissionState` | 0x100d7408 | Best scores from `+0x28`, 0x20 apart (0x10038404) |
| `TowTrackMissionState` | 0x100d7fd8 | Best scores from `+0x1c`, 2 apart (0x1004cc4f) |
| `AmbulanceMissionState` | 0x100d72a0 | Best scores from `+0x1a`, 2 apart (0x100366c1) |
| `JetskiRaceState`, `CarRaceState` | 0x100d48c0, 0x100d54c0 | Best scores from `+0xc`, 6 apart (0x10016818) |
| The four builds | 0x100d66e0 | Their name at `+0x40` (0x10025e4b), and a byte at `+0x4d`, 1 once built (0x100249bd) |
| `LegoAct2State` | 0x100d5438 | `+0x8`: 0x68 when the Brickster has wrecked everything (0x10051ccf) |
| `Act3State` | 0x100d5138 | `+0x8`: 2 when the Brickster is caught (0x100730b1), 3 when he wins (0x100730dc) |

Scores are 16 bits, for characters 1 to 5 in turn.

The Information Center then shows a film from `INTRO.SI`: its fifth object,
`GoodEnd_Movie`, for Act 3's 2, and its fourth, `BadEnd_Movie`, for the
other two (0x1006f4ce, 0x1006f4fe, 0x1006f3ce).

### When they're read

As each frame is shown. A player taken from the register book brings
progress made before, which earns nothing: Reluva is told just before the
game loads it, at its one call to do so (0x1003a40c).

### Cheats

All are keys the makers left in the retail game, handled at 0x100557c0:

- **Typing `OGEL`** turns on a keyboard of theirs until the game ends. `G`
  and a digit goes to an act, or to either ending of Act 3 (0x10055a5d);
  `*` on the numeric keypad changes the character; others move the camera,
  play animations and change the drawing.
- **`Z`** sets off every plant and building near the player, without the
  word (0x100562ea).
- **`+` and `-` on the numeric keypad** put the islanders in front of the
  player one by one, also without it (0x10056459).

Its other keys are the game's: Escape, the space bar, Pause and F12, which
saves.

## In Reluva

In a fair session:

- **The makers' keys do nothing.** Once `LEGO1.DLL` is loaded, the word
  begins with a letter no key has, and the table of what each key does has
  nothing for the other three. Escape, the space bar, Pause and F12 stay.
- **Players in the game's own folder** (`Players.gsi`, `History.gsi`,
  `G0.GS` and so on) aren't read, so everyone signs in anew in the
  session's own saves.

No setting is refused: turning by the frame and the frame rate are how the
original could be played too. They do change how fast the player turns.

What can't be stopped: a saved game can be edited, but what it holds earns
nothing by being loaded. An achievement that counts, like ten red bricks,
could then be earned with one more.

The set is `legoisland.ini`: 29 achievements.

### The files that decide how the game plays

A fair session needs these as a known release has them (`play_files.cpp`;
`reluva-tool legoisland play-files <game folder>` prints their digests). A
world or a script in the save folder is what the game would open first, so
it is the one checked.

| Kind | Files |
|---|---|
| Programs | `ISLE.EXE` and `LEGO1.DLL` |
| Worlds | `WORLD.WDB` and every `.dta` in `lego/data`, 20 files |
| Scripts | The CD's 26 SI archives |

English 1.0 is known, as imported from its CD.

## Sources and checks

- **Where the facts come from:** `LEGO1.DLL`'s code, at the addresses
  given, and its memory as it ran. Its class names are in the DLL.
- **How it was checked:** the `legoisland.unit.achievements` tests, whose
  made-up game earns the whole set, and the
  [game-files test](../TESTING.md#the-game-files-test)'s `progress`.
  In December 2026, `run -progress` saw a player sign in, the motorcycle
  ridden, and Act 3 and its helicopter reached by the makers' keys. With
  `-fair` those keys did nothing. A saved game edited to hold different
  scores for each job gave the facts expected, earned nothing as it loaded,
  and showed the same squares and colours on the game's score cube.
  In Reluva itself, a fair session showed "In the Book" as a player signed,
  ignored `OGEL`, `G`, `3`, had an empty register book with players saved in
  the game's own folder, and refused a game with one world file changed.
- **Confidence:** from the code. The two endings' films, the builds and a
  job scored in play haven't been seen with these facts.

## Open questions

- No person has earned the set by playing yet.
- How hard a red brick is in each job for a person, and so how many points
  the score cube's achievements should give.
