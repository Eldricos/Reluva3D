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
4. **The game, for people** (next).
   - The deal, the dice, the way shown in dots, the doors, the secret
     passages, the walk round a room on the enlarged board.
   - Snooping, suggesting, answering by hand or by itself, accusing, the
     notes, the cards, the history, being out, the ending.
   - Several people at one computer, each seeing only their own cards.
5. **The computer players.**
   - The three levels, each function checked against the original's own
     ([How it's checked](#how-its-checked)).
   - Thousands of whole games played by a `reluva-tool` command.
6. **The rest.**
   - Saved games, the original's layout byte for byte.
   - *Print Note* and *Print Game* write a text file, as today's computers
     have no printer port.
   - The bell; *Fast Game*, *Comments* and the other options; the CGA look,
     and the picture as tall as a monitor of the time showed it.
7. **The launcher, and a playthrough.**
   - Whatever is left of [its checklist](#the-launcher), the basic engine
     test and the game-files test in full.
   - A game by hand to each ending, recorded in the game's testing page.

### How it's checked

- **Against the original's own code.** A script loads the unpacked
  `EGACLUE.EXE` in an emulator (Unicorn, as for
  [Clue](../clue/REVERSE_ENGINEERING.md#running-the-code)) and calls one
  of its functions, given the same state and random numbers as Reluva's.
  Tried on the random numbers: 5,000 draws, none different. The dealing, the
  ways and the computer players are to be checked so.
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
| Saves | `CLUEGAME.CLU` under `GameTarget::savePath` |
| Game Controls | Done: the pointer, its button, Escape and Enter, by the shared `AdventurePointer` (`src/common/adventure_pointer.h`). Later, an action for each menu command worth a key |
| The game's own controls | `kLauncherOnly`: it has no controls menu |
| Import, Discs Needed, Missing Content | None, as said under [Goal](#goal) |
| Options | *Graphics* (EGA, CGA) and *Random Numbers*, if [decided](#decisions) |
| Documents | None in this copy |
| Players | One set of controls: people take turns |
| Continue Game | Yes, from the saved game |
| Manual pause, frame rate | Both expected, as the game is timed by its clock; offered once checked |

## Decisions

These were proposed to the owner, who then said to start phase 1. The random
numbers are still to be settled, before phase 4, the first to need them.

| Date | Decision | Why |
|---|---|---|
| 2026-12-25 | Rewrite the game; don't run its program | See [Approach](#approach) |
| 2026-12-25 | An engine of its own, `cluemd`, for one game | It shares no code, files or rules with `clue`, but for the board game's |
| 2026-12-25 | Read the text and the board from the player's `EGACLUE.EXE` as the game starts | They're the game's own, so [CONTRIBUTING.md](../../../CONTRIBUTING.md) keeps them out of the repository |
| Proposed | Draw random numbers by `common/random.h`, with the original's as an option and for the checks | With the original's, a player soon meets the same deals again ([program.md](research/program.md#the-random-numbers)) |
| 2026-12-25 | EGA first; CGA in phase 6 as an option; no Tandy | EGA is the fullest. CGA has drawings of its own, all read already. The Tandy's pictures are EGA's |
| 2026-12-25 | No importing | The owner's choice: the game came on floppies |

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

- **The computer players** are the largest part and the least known. They
  come after the game works for people, so they hold nothing else up.
- **Other pressings** may keep their text and board elsewhere in the
  program. They're looked for by their shape, not by fixed addresses, and a
  program where they aren't found is reported as such.
- **The rules' fine points** (when a player may snoop, or stay in a room)
  come from the program and from watching it. No official copy of the board
  game's rules has been found yet, and this copy has no manual.
