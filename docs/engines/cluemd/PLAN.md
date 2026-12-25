# Clue: Master Detective: plan

The game is Virgin Mastertronic's for DOS, 1989: ten suspects, twelve rooms
and eight weapons. It isn't the Windows game of 1998, which the
[`clue`](../clue/README.md) engine runs. What's known of it is on its own
pages, listed in [README.md](README.md#this-folder).

## Goal

Play the DOS game as it was, from the player's copy, with Reluva's own code:

- the title and the study scenes, the choice of players, the board, every
  menu and window, the walk round a room, and the ending;
- 3 to 10 players: people taking turns at one computer, and computer players
  at the game's three levels;
- saved games that the original can load, and its own loaded;
- everything on the
  [launcher checklist](../../launcher-integration.md#checklist), done or
  explained.

**Left out:**

- **Importing.** The floppies' `INSTALL.BAT` only copies every file to a
  folder, so *Add Game...* on that folder is enough. The game's README says
  so.
- **The Hercules edition**, sold apart and not in this copy.
- **The Amiga, Atari ST, Apple II and Commodore 64 games**, which are other
  programs.

## Phases

Each ends with something that runs, with its tests and its pages. Each is a
commit or more on `engine/cluemd-new-engine`.

1. **The engine started, and the game recognised** (done).
   - This release is known by its program's signature, and others by their
     files' names, as *unknown release*. Tests make sure that this engine
     and `clue` never take each other's folders.
   - *Verify Game Files* checks each file Reluva reads.
   - The unpacker and the scripts that call the original's functions are
     in [tools/cluemd-re/](../../../tools/cluemd-re/README.md).
2. **Its files read, and a data viewer** (done).
   - An EXEPACK reader in `src/common/`, for other DOS games too
     ([dos-programs.md](../../common/dos-programs.md)).
   - Readers for the screens, the cards, the figures and the font, for EGA
     and CGA ([pictures.md](formats/pictures.md)).
   - The text and the board read from the player's `EGACLUE.EXE`
     ([program-data.md](formats/program-data.md)).
   - Pages in `reluva-viewer`, and `reluva-tool` commands to check and
     extract every file.
3. **The screen and the menus** (done).
   - The four menus, the alerts, typed names, the magnifying glass.
   - From the title and the two study scenes to the choice of players
     ([interface.md](systems/interface.md)).
   - A `reluva-tool` command that plays it a step at a time, to compare its
     screens with the original's.
4. **The game, for people** (done).
   - The deal, the dice, the way shown in dots, the doors, the secret
     passages, the walk round a room on the enlarged board
     ([playing.md](systems/playing.md)).
   - Snooping, suggesting, answering by hand or by itself, accusing, the
     notes, the cards, the history, being out, the ending.
   - Several people at one computer, each seeing only their own cards.
   - *Fast Game*, and the original's random numbers as an option.
5. **The computer players** (done).
   - What they work out, where they go, what they suggest and what they say
     ([computers.md](systems/computers.md)).
   - The three levels, which the original has but never uses, as an option.
   - Whole games compared with those of the original's own code, and thousands
     played by a `reluva-tool` command.
6. **The rest** (done).
   - Saved games, the original's layout byte for byte, and *Continue Game*
     (done, [saves.md](formats/saves.md)).
   - *Print Note* and *Print Game* write a text file, as today's computers
     have no printer port. The game's end asks about it too (done,
     [printing.md](systems/printing.md)).
   - The bell, and *Sounds* (done, [interface.md](systems/interface.md#the-bell)).
   - The CGA look, as an option (done, [interface.md](systems/interface.md#cga)).
   - The picture as tall as a monitor of the time showed it, or with square
     pixels, as an option (done).
7. **The launcher, and a playthrough** (done).
   - The rest of [its checklist](#the-launcher): manual pause, a limit to the
     frame rate, and the menus' commands in Game Controls.
   - Whole games in the launcher, to each ending
     ([TESTING.md](TESTING.md#last-checked)).

### How it's checked

- **Against the original's own code.** A script loads the unpacked
  `EGACLUE.EXE` in an emulator (Unicorn, as for
  [Clue](../clue/REVERSE_ENGINEERING.md#running-the-code)) and calls one
  of its functions, given the same state and random numbers as Reluva's.
  The random numbers, the dealing, the ways and whole games between
  computer players are checked so, none different.
- **Against the original running**, in DOSBox: screens compared pixel by
  pixel, and timings by its ticks.
- **By the tests** every engine has, on data the tests make.

The scripts and what they need stay outside Reluva; players need neither.

### The launcher

| Item | Plan |
|---|---|
| Game details | The developer (Dalali Software) from the game's own credits; the publisher and year from published sources, cited |
| Icon | DOS programs have none, so a generated one |
| Name | *Clue: Master Detective* |
| Verify Game Files | Done: by each file's hash, or in an unknown release by reading each to its end |
| Saves | Done: under `GameTarget::savePath`, by names the player chooses |
| Game Controls | Done: the pointer, its button, Escape and Enter, by the shared `AdventurePointer` (`src/common/adventure_pointer.h`); and *Show Notes*, *Show Cards*, *Accuse*, *Save Game* and *Load Game* ([interface.md](systems/interface.md#in-reluva)) |
| The game's own controls | `kLauncherOnly`: it has no controls menu |
| Import, Discs Needed, Missing Content | None, as said under [Goal](#goal) |
| Options | *Graphics*, *Picture Shape*, *Random Numbers* and *Computer Players' Levels* done |
| Documents | None in this copy |
| Players | One set of controls: people take turns |
| Continue Game | Done: from any saved game |
| Manual pause | Done: everywhere, as all the game's waits are by its clock, which stops |
| Frame rate | Done: 30 to 100 a second. It draws no more than 100, and takes as long at any |

## Decisions

These were proposed to the owner, who then said to start phase 1, and phase 4
for the random numbers.

| Date | Decision | Why |
|---|---|---|
| 2026-12-25 | Rewrite the game; don't run its program | See [Approach](#approach) |
| 2026-12-25 | An engine of its own, `cluemd`, for one game | It shares no code, files or rules with `clue`, but for the board game's |
| 2026-12-25 | Read the text and the board from the player's `EGACLUE.EXE` as the game starts | They're the game's own, so [CONTRIBUTING.md](../../../CONTRIBUTING.md) keeps them out of the repository |
| 2026-12-25 | Draw random numbers by `common/random.h`, with the original's as an option and for the checks | With the original's, a player soon meets the same deals again ([program.md](research/program.md#the-random-numbers)) |
| 2026-12-25 | EGA first; CGA in phase 6 as an option; no Tandy | EGA is the fullest. CGA has drawings of its own, all read already. The Tandy's pictures are EGA's |
| 2026-12-25 | No importing | The owner's choice: the game came on floppies |
| 2026-12-25 | The computer players' levels all alike, as in the original, and used by an option (proposed) | The game never tells its computer players their level. Told, *Comp 3* wins no more often than *Comp 1* ([computers.md](systems/computers.md#the-levels)), so there's nothing better to give by default |

### Approach

**Rewriting** suits this game. It's about 41 KB of plain C code, most of its
files are read already, and Harbinger, the other DOS game, was done so too.
It gives the launcher all it can use: controls, pausing, Continue Game.

**Running its program**, as SimAnt's is, would need a DOS computer made for
it: real mode, DOS and the BIOS, the mouse driver, and EGA's planes and
latches. Reluva has none of these (its 16-bit processor,
[cpu16.md](../../common/x86/cpu16.md), runs Windows programs). That's more
work than the game, for less in the launcher. It would be worth another look
if several more DOS games were planned.

### Risks

- **Other pressings** may keep their text and board elsewhere in the
  program. They're looked for by their shape, not by fixed addresses, and a
  program where they aren't found is reported as such.
- **The rules' fine points** come from the program and from watching it. No
  official copy of the board game's rules has been found yet, and this copy
  has no manual.
