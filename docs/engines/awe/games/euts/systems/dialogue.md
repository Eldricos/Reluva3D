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

## Sources and checks

- `euts.exe`'s code at the addresses above.
- The install's tables, voices and event files counted by a script
  against the columns above (12 December 2026).
- `tests/engines/awe/unit/euts.cpp`: a row of `Act03.txt`, the
  condition, `shuffle`.
