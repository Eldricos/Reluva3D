# Dark Forces: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- **Other rebuilds of the game aren't read,** for facts or for code: they
  follow `DARK.EXE`'s own ([PLAN.md](PLAN.md#decisions)).
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and may
  not be used.

## Sources

- **A player's copy:** the English release with levels a fan has changed.
  What's changed in it, and what's as it was sold, is in
  [game-files.md](systems/game-files.md#a-copy-with-changed-levels).
- **`DARK.EXE`:** 1,172,219 bytes, MD5 `43f1d2f9aed67613515a15de03ab4d35`,
  a 32-bit DOS/4GW program (LE), not packed. The digital edition's is the
  same file.
- **`IMUSE.EXE`:** the sound's setup, which holds iMUSE itself,
  `IMUSE.ENG`, and a driver for each sort of card (`.MDR` for music, `.WDR`
  for sounds). The game loads the first and the two chosen.
- **The original running,** in DOSBox, with scripted keys and screenshots,
  and its music and sound recorded.
- **Published listings** of a later CD
  ([DOS Days](https://dosdays.co.uk/topics/Games/game_dark.php)) and of the
  digital edition
  ([GOG Database](https://www.gogdb.org/product/1421404433)): their files'
  names, sizes and dates or MD5s, and nothing of what they hold.
- **The [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs)**
  (Borckmans, Kok, Novikov, Lovejoy), for the files' layouts: facts only,
  in our own words, each checked on the files. Their text may not be copied.

## Methods

- **Addresses** in these pages are `DARK.EXE`'s own, as its header has it
  loaded: code from `0x10000`. Those marked `IMUSE.ENG`'s are for that file
  loaded at `0x10000` too.
- **The program** was read with a disassembler, once its two parts were
  loaded and relocated as the header says.
- **A binary file's layout** was worked out by comparing every file of its
  kind, then checked by reading them all to their ends: a layout isn't
  taken as known while one is left over or runs short.
- **A text file's** is in the calls to `sscanf` (`0x8eeb6`) that take its
  lines apart, whose patterns say what is needed and in which order.
- **Which file the original opens** is in the list it keeps with `dark -g`
  ([game-files.md](systems/game-files.md#finding-a-file)). Copies differing
  by one file show which of two it takes.
- **A cut scene's pictures** were compared by grabbing DOSBox's window many
  times a second, bringing each grab back to 320 by 200, and looking for the
  same picture, every pixel, among those Reluva shows at that time in the
  scene. Copies of the game with a `CUTSCENE.LST` of our own play the scenes
  that belong to missions.
- **The menus** were given the same keys, typing and clicks in both, by
  scripts, and a picture taken after each was compared, every pixel. A copy
  of the game with a `DARKPILO.CFG` of our own shows the menu with as many
  agents, and as far in the game, as wanted.
- **The player's files** were read by changing one thing at a time in the
  original's menus and comparing the bytes before and after.
- **The levels' pictures** were compared without playing. DOSBox was stopped as
  each level began, and its memory saved. The program's own routine for drawing
  (`0x50574`) was then run on that memory by a processor emulator, with the
  camera's numbers changed, and its picture read back. What had moved since the
  level started was first put where the files have it. The same emulator gave what
  the smaller routines, such as the square root, answer to numbers of our own.
- **The levels walked in** were compared the same way. From the memory at a mission's
  start, the emulator ran what the program does in each frame: the player's keys
  (`0x2ad50`), their moves (`0x2d17c`), and the tasks of the chutes and elevators,
  with the clock moved on by hand and the enemies taken out. Reluva was given the same
  keys and the same time. After each frame the player's numbers, every sector's
  heights, light and vertices, and every switch were compared.
- **The fights** were compared the same way, with the enemies left in and all of the
  program's tasks run, from the same chance. Every object was compared too. To win a
  mission a script played the original, seeing where its enemies were; the
  keys it pressed were then given to Reluva.
- **Its music** was compared as the messages the General MIDI driver sends,
  which DOSBox records to a file: note by note, with the instrument, volume
  and pan each had. A driver for FM doesn't show them.
- **The missions' music** was compared by running the original's music engine and driver in the processor
  emulator, on the memory of a mission saved in DOSBox. The state was changed at chosen times by the
  program's own routine (`0x241c4`), the timer's (`0x10136` in `IMUSE.ENG`) called for each step of
  6,944 microseconds, and what went to the card's port written down. The numbers the program picked by
  chance were given to Reluva.
- **Its sounds** were looked for in DOSBox's own recording by the shape of
  each sound's file, which gives when it plays, how loud on each side, and at
  what speed.

## The tools

`reluva-tool help jedi` lists the engine's commands
(`src/engines/jedi/tools/`).

| Command | What it does |
|---|---|
| `files <game folder>` | Lists every file in the folder, with its size |
| `list <archive>` | Lists the files in a `.gob` or an `.lfd` |
| `extract <archive> <name> <out>` | Writes one of them out |
| `formats <game folder> [kind]` | Reads every file of a game's archives, or of one kind, and says what each is; `-q` for the counts alone, `-hash` for a checksum of each kind |
| `scenes <game folder> [first]` | Plays the cut scenes without a window or waiting, and says when each came on and what it showed; `--shots <folder> <ms>` for a picture every so often, `--wav <file>` for the sound, `--music <file>` for the notes |
| `frames <game folder> <level> [<place>]...` | Draws a level from places in it, and tells a checksum of each; `--shots <folder>` for the pictures, `--empty` without what stands in it, `--scale <n>` and `--wide <columns>` for larger and wider ones |
| `menus <game folder> <action>...` | Does things in the menus without a window, and tells a checksum of what's shown |
| `music <game folder> <mission> <mood>:<ms>...` | Plays a mission's music without a sound, `stalk` or `fight` for so long each, and tells each MIDI message and marker; `--picks <n>,...` for which places to take, `--volume <n>`, `--speed <times>` |
| `play <game folder> <level> <keys>:<frames>...` | Plays a mission without a window, from what the player's hands do, and tells where they are, what's heard and what's said; `--keys <file>` for keys from a file, `--difficulty <1 to 3>`, `--dice <n>` for where the chance starts, `--armed` for all the weapons, `--machines` and `--objects` for what moves, `--shots <folder>` for pictures, with `--scale`, `--wide` and `--between <n>` for more and others than the original's |
| `page <game folder> <page> [keys...] <out.png>` | Draws a page of the data viewer after some keys |

## Working files not included

The disassembly, the scripts that read the files and compare the recordings,
DOSBox's settings, the screenshots and the recordings. Any disassembler that
loads LE programs makes the first again from a copy of `DARK.EXE`.
