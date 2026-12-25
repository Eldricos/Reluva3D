# Family Feud: typing an answer, and whether it counts

> **Status:** done · **Code:** `src/engines/familyfeud/game/typed_line.h`, `src/engines/familyfeud/game/matcher.h` · **Checked against:** the original's own code · **Confidence:** confirmed unless marked

## Overview

Answers are typed, and the game forgives a good deal: extra words, one
letter for another, a letter doubled or swapped with the next. What counts,
and as which answer, follows from the order it tries things in. So the order
is part of the rules, oddities included.

## How it works

### Typing

In `0x411a`, and with a clock in `0x439d`. Keys that are already waiting are
thrown away first; the cursor shows a quarter of a second later.

- **Any key with a character** is added, small letters as capitals. That
  goes for Esc and Tab too, which show nothing *(from the code)*.
- **Backspace** takes back the last one. **Return** ends the answer.
- **An answer is 34 characters at most,** as the line is full then, and 17
  in Fast Money. A name is 15.
- **With a clock,** the game takes one key in each sixteenth of a second,
  and shows the seconds left. The answer is given up a sixteenth after 0
  shows.
- **After Return,** each run of spaces becomes one, and one space is taken
  off each end.

An empty answer is held against the board as any other is, and is wrong.

### An answer's pattern

What the marks in a question file mean
([ff.md](../formats/ff.md#answers)), as `0x7b04` has them:

- A small letter stands for any one letter, or for the end of what was
  typed.
- `~` parts wordings.
- `+` starts the words that are enough by themselves.
- A space at the start means the whole of what's typed has to fit. Without
  one, it's enough that it starts with the pattern: `CARS` counts for
  `CAR`.

### Holding one against the other

One pattern against one typed answer, in `0x80f2`:

1. The first wording is held against what's typed, letter by letter.
2. It fits when it comes to its end, at `~`, `+` or the last letter. If the
   whole has to fit, what's typed must end there too.
3. When a letter differs, the next wording is tried from the same word. If
   that wording has a `+`, only what's after the `+` is.
4. When no wording is left, the typed answer's next word is tried, with the
   first wording again.

So words typed before an answer never matter, and words after it only where
the whole has to fit.

### The tries

`GO TO` at the start is left out first. Then each of these is held against
every answer on the board in turn, from the top, and the first that fits is
the one given:

| Try | What's changed |
|---|---|
| 1 | Nothing |
| 2 to 19 | One pair of letters for another, everywhere it comes: one of the program's 18 at a time |
| 20 to 33 | One letter for another, everywhere: one of its 14 at a time |
| 34 | Letters doubled made one, in the pattern as well |
| 35 on | Two letters next to each other swapped: for each answer in turn, each place in the word |
| Last | Everything but letters, digits, `+` and `~` left out, spaces too, in the pattern as well |

Both tables are in `menu.exe` ([menu-exe.md](../formats/menu-exe.md#words)).

**In tries 1 to 33,** an answer with a `+` is first tried one wording at a
time, all of it, without the `+`. If none fits, it's tried from what comes
after its first `+` and the spaces there. Such an answer never has to fit
whole. The others are tried as they are.

**In the later tries** the answer is held as it is, `+` and all: it fits as
soon as what's before a `+` does. A space at its start is a letter like
others, and nothing has to fit whole.

### Oddities

All are kept, as which answers count is the game:

- **If the last answer on the board is one the whole has to fit, there's
  only the first try.** That holds for 130 of the 760 questions, whose
  answers have to be spelt right.
- **Swapping the last letter** swaps it with the end of the text, so an
  answer also counts with its last letter left out.
- **After that swap** one more is made, which adds the character kept two
  places past the end. There's only one if it was taken back with Backspace.
- **A letter tripled** becomes two, not one. Of two marks next to each other
  the second stays.
- **An answer taken in any try but the first and the last stays respelt.**
  Fast Money shows it so ([fast-money.md](fast-money.md)).

## In Reluva

- **`TypedLine`** is an answer as it's typed. It keeps what Backspace has
  taken back past the end, which the original's matcher can come upon.
- **`Matcher`** is `0x7b04`, try by try in the same order, oddities
  included. Its letters to exchange come from the player's `menu.exe`.
- **`reluva-tool familyfeud match`** tells which answer a typed one counts
  as.
- **`Stage`** asks for it: the keys, the line on the screen and the seconds
  left ([screens.md](screens.md)).

## Sources and checks

- **Where the facts come from:** `menu.exe`, at the addresses given.
- **How it was checked:** Reluva's matcher and the original's own gave the
  same for every answer tried, over all 760 questions
  ([how](../TESTING.md#against-the-originals-own-code)). Before that, a
  model of these rules had given the same for 28,560 answers, over all 760 questions, right
  and wrong and misspelt in every way above, and left the same letters
  behind. So did its two typing routines, for 480 answers typed with keys
  at random
  ([how](../TESTING.md#against-the-originals-own-code)). The order's
  effect was seen in the running game: `POLITCS` counts as a question's
  answer about litter, not its one about politics.
