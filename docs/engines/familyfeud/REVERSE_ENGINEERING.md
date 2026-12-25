# Family Feud: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The player's copy:** `menu.exe`, 69,372 bytes, MD5
  `b2419a8e5a75b5ab3569374b194da564`, and its data files.
- **The original running,** in DOSBox, with scripted keys and screenshots.
- **Published pages:** ModdingWiki's
  [Family Feud](https://moddingwiki.shikadi.net/wiki/Family_Feud),
  [question](https://moddingwiki.shikadi.net/wiki/Family_Feud_Question_Format),
  [flags](https://moddingwiki.shikadi.net/wiki/Family_Feud_Question_Flag_Format)
  and [champions](https://moddingwiki.shikadi.net/wiki/Family_Feud_Save_Game_Format)
  pages, by TheAlmightyGuru and the CTPAX-X Team. The files had been worked
  out from `menu.exe` first, and the pages agree. The fonts' layout is from
  its [ESI Format](https://moddingwiki.shikadi.net/wiki/ESI_Format) page,
  whose viewer's code wasn't used
  ([esi-fonts.md](../../common/graphics/esi-fonts.md#sources-and-checks)).

A web search turned up no published source code of the game. None has been
read, and none is to be.

## Methods

- **Addresses** in these pages are in `menu.exe`, from the start of its
  code: 0x200 less than the place in the file.
- **The program** was read with a disassembler. It isn't packed. All of the
  game's own code has been read ([addresses.md](research/addresses.md)).
- **Single routines** were run by themselves, on a bare 16-bit processor
  ([Unicorn](https://www.unicorn-engine.org/)) with no DOS: the player's
  `menu.exe` is loaded, a routine is called with its arguments, and what
  it leaves in memory is read. Its calls to DOS to open and read files are
  answered from the game's folder. What was compared so is in
  [TESTING.md](TESTING.md#against-the-originals-own-code).
- **Whole games** were played by the original's program in the same way, from
  its start to its end, with what draws, waits and plays sound left out. A
  script gave the keys, the answers and the clock's count for the random
  numbers, and gave the same to a model of the rules, written from these
  pages. Each noted what it did: every wait, tune, answer opened, change
  of score and picture asked for, and the files written.
- **Every picture of a game** was had by letting the original draw, with its
  own graphics library, into what would be a CGA card's memory. That was
  read each time the game waited or asked for a key.
- **What a game writes** was seen by comparing two folders the original had
  been played in with an untouched copy: only `flags.ff` had changed, as
  neither game got as far as its champions.

## The tools

`reluva-tool help familyfeud` lists the engine's commands
(`src/engines/familyfeud/tools/`).

| Command | What it does |
|---|---|
| `files <game folder>` | Lists every file in the folder, with its size |
| `check <game folder> [--without-records]` | Reads every file to its end, and says what's in it or wrong with it; `--without-records` leaves out the two that play changes |
| `questions <game folder> qs\|fq <number>` | Prints a question file |
| `pictures <game folder> [output folder]` | Lists every picture and its place, and writes them as PNG files |
| `tunes <game folder>` | Prints the tunes |
| `record <champs.lst or flags.ff>` | Prints the champions, or the sets asked |
| `match <game folder> qs\|fq <number> <question, 1-10>` | For each line typed, prints the place of the answer it counts as, or 0, and how it's left spelt |
| `play <game folder> <script>` | Plays whole games by the rules, without a screen, and prints what comes of each step |
| `watch <game folder> <script> [<folder for pictures>] [--off] [--mono]` | Shows whole games without a window, and prints each step: a wait or a key with the picture's CRC-32, a tune or its end, the clock started or stopped; and at the end the champions and the questions asked. With a folder, each picture is written there, named by its step |
| `answers <game folder>` | Types every answer to every question, right and misspelt, and prints which one each counts as |
| `game-run <game folder> [<games> [<seed>]]` | Plays whole games with nobody at them, the same every time |
| `viewer-run <game folder>` | Goes through every page of the data viewer without a window |

The last three are the steps of [the game-files test](TESTING.md#the-game-files-test).

### A script for `play`

One thing a line, in the order the game asks for them. If the next line isn't
what the game wants, it says so and stops. The files in the folder are read,
and never written.

| Line | What it is |
|---|---|
| `clock <count>` | The PC's count of ticks, each time a number is drawn from it ([questions.md](systems/questions.md#random-numbers)) |
| `players <1 or 2>` | How many families play |
| `name <text>`, `champion <place>` | A family's name, new or from the list, from 1 |
| `look`, `look space`, `look other` | What the player has pressed by each look at the keyboard, before the computer rings |
| `ring <1 or 2>` | The family that rings first, when two play |
| `answer <text>` | An answer, with a backspace character for Backspace |
| `late <text>` | One not finished in time |
| `choice <1 or 2>` | To play, or to pass |

### A script for `watch`

One thing a line too, as the game asks for them. The game ends with the
script.

| Line | What it is |
|---|---|
| `key <code>` | The key pressed as the game waits for one: its character's code, 256 for the sound's, 257 and 258 for up and down |
| `pressed <code>` | The key pressed by the time the game looks for one, or 0 |
| `ticks <count>` | As `clock` above |

A picture's CRC-32 is of its 320 by 200 pixels, a byte each: 0 black, 1 green,
2 red, 3 yellow.

`reluva-tool esi-font <file.esi>` prints a font's characters.

## Working files not included

The disassembly, the scripts that run the original's routines, the model of
the rules, and the screenshots. Any disassembler makes the first again from a copy of
`menu.exe`.
