# Evil Under the Sun: dialogue

> **Status:** partial · **Code:** `src/engines/awe/game/dialogue.cpp`, `src/engines/awe/game/conditions.cpp` (shared), `src/engines/awe/games.h` (`DialogueTables`), `src/engines/awe/euts/euts.cpp`, `src/engines/awe/euts/script.cpp` (this game's) · **Checked against:** the code (`euts.exe`), the English install's 12 dialogue tables, 3,953 voices and 1,635 event files · **Confidence:** from the code unless marked

## Overview

Conversations are Orient Express's
([../../motoe/systems/dialogue.md](../../motoe/systems/dialogue.md)): parts,
threads and nests of lines from tab-separated tables, each line with its
voice, conditions and commands. What differs so far (the dialogue manager itself is still to be compared): the tables have no
Act column and name each line's recording, the `talk` condition takes the
conversation without an act, and a new script verb, `shuffle`, plays one
of a conversation's parts at random.

## How it works

### The tables

| What | File (`euts.exe`) |
|---|---|
| Loaded first, with every act's | `text\dialogue\gen_poirot.txt`, `gen_comments.txt`, `gen_characters.txt` (`0x419d00`) |
| The act's | `text\dialogue\act%02d.txt` (`0x423e78`) |
| The act's comments | `text\dialogue\com_act%02d.txt` (`0x423ea9`); no release has one |
| A line's events | `text\dialogue\Events\%s_%s_%s.txt`: name, act, code (`0x43d40e`) |

### The columns

`Name, Con., Thr., Nest, Speaker, Target, Line, Line Translation,
Condition, Repeat, Prevent, Event, Povent, Duration, Optional, Notes,
Name01, Name02`: Orient Express's without the Act, and two more at the
end. The loader (`0x43a3d0`) makes the act itself, `"%ca"` with the
name's first character (`0x43a656`): `MOVAct03`'s is `Ma`, `0AHPF`'s `0a`.
That is the act in the event files' names: 1,634 of the 1,635 in the
install are named so (`MOVAct03_Ma_aaa.txt`); the other,
`dia_hilary1_01a_aaa.txt`, is left over from an earlier layout and no
line asks for it.

### Voices

A line's recording is `sound\vo\%s%s.wav` with Name01 and Name02
(`MOVAct03` and `02`: `MOVAct0302.wav`), not a name made from the codes.
Of the 3,895 lines that name one, 3,879 are in the install; the other 16,
most of them `gen_poirot`'s, play as lines with no voice.

### The `talk` condition

`talk <name> <code>` (`0x408fd5`): with three words the code is the
third, and the act empty; four words are still read, the third the act.
The dialogue manager looks a conversation's progress up by its name and
part alone (`0x43b280`, `0x43b180`, `0x43af90`), so the act doesn't
matter. Every `talk` condition in the scenes has three words.

### The `act` condition

Its acts are `01A`, `01B`, `01C`, then `2` to `8` (`acts.txt`), and the
conditions numbers (`act >04`, `act 7`). `act` reads the first two
characters of each as a number (`0x43f4d0`) and the letter as 1 whatever
is written (`0x43f510`), then compares as Orient Express's does
(`0x408644`): `act 1` holds in all three of act 1's parts.

### `shuffle`

`shuffle <name> <letter> <n>` (`0x409bc0`, run by `0x409c40`): of the n parts from
the letter on, tests each with `talk <name> <part>`, then picks
`rand() % n` until a part not yet heard, or once if all were, and plays
it as `talk <name> <part>` would.

### The manager

Orient Express's dialogue manager, with these changes (euts.exe 0x43b6f0
on):

- **Two players.** Any speaker whose name contains `poirot` or
  `hastings` is a player. Neither is ever the character talked to
  (0x43b6f0). Poirot's lines are colour 6 and Hastings' 8; the others
  alternate 9 and 10 as in Orient Express, but a player's line leaves
  that alternation where it was (0x43cdd0).
- **Goodbyes.** A part that already has an exit thread (`3`) keeps it;
  a goodbye is only made for a part without one (0x43bdbd–0x43be2d).
- **The finale.** There's no `act >07a` test. In act 8, a part whose
  name contains `movsolves`, `8hpdr` or `8ahdr` gets `gen_sumexit`'s
  first goodbye (0x43c26e). The box is 160 pixels in window 0 for every
  talk (0x43ba28); there's no taller finale box.
- **Greetings.** `nogreet` holds for the first part only; the parts that
  `+` goes on to play their openings (0x43ba31).
- **Alternatives.** The alternative a talk asks for counts for one line:
  every line's end sets it back to "at random" (0x43d506).
- **`advance`** finishes only the threads not yet heard (status 0),
  where Orient Express's finishes them all (0x43caa0).
- **`interrupt`**, a new Povent word (0x43d5b6, 8 uses). It ends the
  part as `advance` does, but puts the part's unheard threads by
  (status 2) instead of finishing them. A put-by thread isn't offered
  (0x43cc07), and counts as heard for the `talk` condition. When a later
  part runs dry, the game looks back from the part before it, down to
  part a, for the latest part with threads put by. It sets them back to
  status 0 at their first line and starts that part, instead of going on
  to the next (0x43cb00). Part a never looks back.

Not yet in Reluva:

- the choices laid out in columns (x from 40, a new column when y
  reaches 745);
- no skipping while the Event runner walks or turns someone (0x43ed10);
- a dry run skipping the Event column;
- movie subtitles' own manager.

## In Reluva

- `DialogueTables::actColumn` false: the columns after the name read one
  to the left, and the act made as the game makes it, so the event files
  and the conditions find it.
- `DialogueTables::voiceColumns`: the 17th and 18th columns the
  recording's name (`DialogueLine::voice`).
- The `talk` condition with three words takes the act its tables give
  the name (its first character and `a`): the same lookup as the game's,
  which ignores the act.
- `GameFlow::actLetters` false: the `act` condition reads the first two
  characters as the number and the letter as 1.
- `euts::verb` runs `shuffle`, with the C library's `rand()`.
- The manager's changes are `DialogueRules` fields: `partner`,
  `playerColour`/`partnerColour`, `playersContained`,
  `playerKeepsColour`, `finaleExit`/`finaleParts` (`finale` is
  `act 8`, `finaleBox` 0), `exitKept`, `greetFirst`, `alternativeOnce`,
  `advanceOpen` and `interrupt`.

## Sources and checks

- `euts.exe`'s code at the addresses above.
- The install's tables, voices and event files counted by a script
  against the columns above (12 December 2026).
- `tests/engines/awe/unit/euts.cpp`: a row of `Act03.txt`, the
  condition, `shuffle`, a talk through the players' colours,
  `interrupt` and the look back, and the finale's goodbye.
- The install's tables: `gen_sumexit` and the finale's part names exist
  (14 `MOVSolves`, 178 `8HPDR` and 388 `8AHDR` mentions), and 8 rows
  carry `interrupt`.
