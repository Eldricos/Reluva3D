# Family Feud: questions (`.ff`)

> **Status:** decoded · **Code:** `src/engines/familyfeud/formats/questions.h` · **Checked on:** all 76 files of the release at hand · **Confidence:** confirmed unless marked

## Overview

The questions, their answers and what each answer scores: `qs1.ff` to
`qs46.ff` for the rounds, and `fq1.ff` to `fq30.ff` for Fast Money. A file
holds two sets of five questions, so there are 460 and 300. `flags.ff`
([flags-ff.md](flags-ff.md)) keeps which sets have been asked.

## Layout

Every character is stored with 33 added, so that a space is `A`. What ends
a line isn't: CR and LF, as DOS writes them. The numbers are a character
each, with the same 33 added.

A file is ten questions, one after another, the first set's five first:

| Part | What |
|---|---|
| a line | The question, without how it opens. The game keeps its first 79 characters |
| a character | How it opens: 0 to 5, one of the six openings in `menu.exe` ([menu-exe.md](menu-exe.md#words)). 0 is none |
| a character | How many answers it has: 2 to 12 in the files, and the game has room for 15 *(from the code)* |
| for each answer | A character, its points, then a line, the answer. The game keeps the first 59 characters |

Nothing follows the last answer.

### Answers

An answer is a pattern that a typed one is held against:

- a capital is itself, and **a small letter** any one letter;
- **`~`** parts two wordings, either of which will do;
- **`+`** begins words that are enough by themselves;
- **a space at the start** means the whole of what's typed has to fit.

How the game holds one against the other:
[answers.md](../systems/answers.md).

Every question's answers are in falling order of points. Half of them have
two with the same.

## Behaviour

- **CR is dropped,** wherever it is, and LF ends a line, as C's text files
  have it. The end of the file ends a line too (`0x4352`). *(from the code)*
- **A file that's missing** is passed over, and the next number tried
  (`0x2dae`). *(from the code)*
- **In one game in three** the set's fifth question takes the first's place
  (`0x3215`). That's in the game, not in the file.

## In Reluva

- **Read** by `readQuestions` (`src/engines/familyfeud/formats/questions.cpp`).
  It refuses a file that's cut short, a question with no answers or too
  many, and an opening the game hasn't, saying which question it is. The
  original checks none of them.
- **The viewer's** Questions page shows each file's.
- **`reluva-tool familyfeud questions <folder> qs|fq <n>`** prints one.

## Sources and checks

- **Where the facts come from:** the loader in `menu.exe` (`0x2dae`, and its
  line reader at `0x4352`). ModdingWiki's page
  ([listed](../REVERSE_ENGINEERING.md#sources)) agrees on the layout.
- **How it was checked:** `reluva-tool familyfeud check` reads all 76 files
  to their last byte. The original's own loader, run by itself, makes the
  same of all 152 sets
  ([how](../TESTING.md#against-the-originals-own-code)). Files made up in
  `familyfeud.unit.questions`, whole, damaged and cut at every length.
