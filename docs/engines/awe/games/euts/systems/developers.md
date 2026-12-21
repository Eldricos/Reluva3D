# Evil Under the Sun: the developers' mode

> **Status:** done · **Code:** `src/engines/awe/game/scene_developer.cpp`, `src/engines/awe/game/story.cpp` (`Story::conditions`), `src/engines/awe/euts/euts.cpp` · **Checked against:** the code (`euts.exe` against `motoe.exe`); `awe page-shot` with `-3d` · **Confidence:** from the code unless marked

## Overview

Orient Express's mode, typed into the same box
([../../motoe/systems/developers.md](../../motoe/systems/developers.md)):
F12, `semagewa`, Enter. What differs is a fourth list, the lists shown
one at a time, the frame rate's place and the build's name. Its main
menu's nine developers' buttons have the condition `debug`, which never
holds, so the mode doesn't show them.

## How it works

**The switch** is `[0x48c084]`, 1 in the file, cleared by the code
(`0x434743`, from F12 at `0x4195c2`), and then the scene's objects are
tested again (`0x437370`, Orient Express's `0x436280`). The box is Orient Express's, at
the same places (`0x434400`, draw `0x434780`, clicks `0x434ae0`, keys
`0x4341b0`).

**`debug`** (`0x408b70`) fails as `demo` does, mode or not: the
developers' walk test, close-up test and acts 2 to 8 on the main menu
stay hidden. `master` reads the switch as Orient Express's does
(`0x408d93`).

**F** (`0x4193a1`) flips the frame rate (+0x1ac). It is drawn at
(5, 5), not centred, and only while no list is shown (`0x417c71`).

**Ctrl and S, T, A or C** (`0x41948a`) flip one list and clear the
other three, so one shows at a time; and with Ctrl held, P, S and L
open nothing ([saves.md](saves.md)).
- T (+0x160) and S (+0x164): the number and text tags, as Orient
  Express's; the numbers leave out names holding `.ac3`.
- C (+0x15c): the act's Completion Conditions (`0x425450`), cut into
  clauses as when they're counted ([acts.md](acts.md)), each from (5, 0)
  down in "debug text", or "debug text with alpha" (128 of 255) if it
  holds now.
- A (+0x16c): the characters' animations, as Orient Express's.

**The build** reads "9.24.07 - Beta 5 Build" (`0x418045`), at Orient
Express's place.

**The act**: a digit on the main menu sets the act Play starts
(`[0x48c088]`, `0x4195f9`); A to H set a letter the acts don't use.

## In Reluva

- The lists in the order the values were first set
  ([../../motoe/systems/saves.md](../../motoe/systems/saves.md#the-lists)).
- `DeveloperMode` with `fpsCentred` false, `oneList` true and this
  game's build; `Story::conditions` gives the clauses and whether each
  holds, which `conditionsLeft` counts.
- The letters A to H on the main menu change nothing, the act's name
  being read without them (`GameFlow::actLetters`).

## Sources and checks

- The code at the addresses above, side by side with `motoe.exe`'s.
- `awe page-shot <install> scenes out.tga -3d start:06 f12 s e m a g e w a
  enter ctrl+c` and the same with `ctrl+t`, `ctrl+s` and `ctrl+a`, under
  `xvfb-run`: the box with "SEM" typed, the build at the top, then each
  list.
