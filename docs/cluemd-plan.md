# Clue: Master Detective: plan

The plan for a new engine, before any of its code. The game is Virgin
Mastertronic's for DOS, 1989: ten suspects, twelve rooms and eight weapons.
It isn't the Windows game of 1998, which the [`clue`](engines/clue/README.md)
engine runs.

Phase 1 makes the engine's folders. This page then moves beside the new
README as `PLAN.md`, and the facts under [What was found](#what-was-found)
go to their own pages.

## Goal

Play the DOS game as it was, from the player's copy, with Reluva's own code:

- the title and the study scenes, the choice of players, the board, every
  menu and window, the walk round a room, and the ending;
- 3 to 10 players: people taking turns at one computer, and computer players
  at the game's three levels;
- saved games that the original can load, and its own loaded;
- everything on the
  [launcher checklist](launcher-integration.md#checklist), done or
  explained.

**Left out:**

- **Importing.** The floppies' `INSTALL.BAT` only copies every file to a
  folder, so *Add Game...* on that folder is enough. The game's README says
  so.
- **The Hercules edition**, sold apart and not in this copy.
- **The Amiga, Atari ST and Apple II games**, which are other programs.

### What was found

From a copy of the PC release, December 2026. Its programs were unpacked and
disassembled, and `EGACLUE.EXE` was played in DOSBox 0.74-3. Addresses are
`segment:offset` in `EGACLUE.EXE` unpacked, from its first byte. What's
unmarked is confirmed.

**The files:**

| File | Size | What it is |
|---|---|---|
| `CLUE.EXE` | 24,604 | Asks for the pointing device and the graphics, then starts the game. Not needed |
| `EGACLUE.EXE` | 76,532 | The game for EGA |
| `CGACLUE.EXE` | 72,056 | The game for CGA |
| `TDYCLUE.EXE` | 75,052 | The game for the Tandy; it names the `.EGA` files, so its pictures are EGA's *(from the code)* |
| `TITLE`, `ALIVE`, `DEAD`, `BOARD` (`.EGA`, `.CGA`) | 14 to 20 KB | Four screens of 320x200 |
| `CARDS` (`.EGA`, `.CGA`) | 34,720, 17,360 | 31 cards of 40x56: the back, the rooms, the suspects, the weapons |
| `SPRITES` (`.EGA`, `.CGA`) | 46,592 each | 182 figures of 32x32: the suspects walking, some with a weapon, and the body |
| `CHARSET` | 1,016 | The font: 127 characters of 8x8, by ASCII code |
| `DRVKEY.EXE`, `DRVJOY.EXE`, `TDYKEY.EXE` | 1 to 3 KB | Make the keyboard or a joystick act as a mouse. Not needed |
| `CHKLIST.MS`, `INSTALL.PIF` | under 1 KB | Microsoft's virus checker's and Windows', of 1996. Not the game's |

**The pictures** are nearly done:

- **The four `.EGA` screens** are run-length coded. A byte of 0x01 to 0x7f
  repeats the next byte that many times; one from 0x81 copies that many
  (less 0x80) as they are. Each file gives 32,000 bytes exactly: 200 lines
  of four 40-byte planes, each line XORed with the one before.
- **The cards for EGA** are four planes each, one whole plane after another.
- **The figures for EGA** are two planes each, 256 bytes in all, so four
  values a pixel. The game colours them for the suspect: Prof. Plum's is
  blue, Mr. Green's green. The colours are still to be found, from the
  drawing at 0bf8:0789.
- **Everything for CGA** is two bits a pixel, uncompressed, its lines in
  order. The drawings are CGA's own: its title is another picture.

**The programs:**

- **The three games** were compiled with Lattice C 3, and packed with
  Microsoft's EXEPACK. They share nearly all their code, and differ in
  how they draw *(inferred)*.
- **Small.** About 56 KB of code in 273 functions. Some 15 KB of that is the
  C library, the drawing and a small copy of GEM's menus and alerts
  *(inferred)*, which Reluva needn't rewrite. The game itself is about 41 KB.
- **They hold the rest of the game's data**: every message and name, and the
  board's squares (from ds:0d02) *(inferred)*, in 14 KB.
- **Input** is the mouse, and the keyboard for names and Enter, as far as
  it was played.
- **Time** is the PC's 18.2 ticks a second (0ca8:067d) *(from the code)*.
- **Sound** is only DOS's bell: nothing else in the code makes any
  *(from the code)*.
- **A saved game** is `\CLUEGAME.CLU`, one to a drive: 3,568 bytes, then 701
  (042c:0093) *(from the code)*. The first part fits a header of 28 bytes
  and ten players of 354 *(inferred)*.
- **Each player** has a table of 11 rows of 30 bytes, a byte for each card,
  cleared at 06f5:2374: the computer players' notebook *(inferred)*.
- **Printing** the notes and the game's history goes to the printer
  *(from the code)*.
- **No copy protection** was met or seen in the programs' text.

**Its random numbers** are weak, which matters to
[a decision](#decisions). Each is the last × 3677 + 3, kept to 15 bits
(0e31:0007), but the game uses only the low 8 (0152:1dbb), and those repeat
every 256 draws. The start is the clock's hundredths of a second (00a4:051d)
*(from the code)*, so there are 100 starts in all, and at most 256 deals for
one choice of players *(inferred)*.

**The code, by part** *(inferred from the text each uses and what calls it)*:

| Segment | Bytes | What | Phase |
|---|---|---|---|
| 0bf8, 0ca8 | 8,500 | Drawing on EGA, the pointer, the menus and alerts | 3 |
| 0152, 0392, 0498 | 12,200 | The screen's parts: cards, notes, the board, typed lines | 3, 4 |
| 0452 | 1,100 | Choosing the players | 3 |
| 0ad1, 0b31 | 2,700 | The figures walking, and the ending | 3, 4 |
| 04b9, 05fb, 097f | 7,200 | A turn: the dice, squares, ways and moves | 4 |
| 0608, 0641, 0649 | 3,600 | Snooping, wrong accusations, answers and the history | 4 |
| 06f5 | 10,400 | The computer players; suggesting and accusing | 4, 5 |
| 042c | 600 | Saving and loading | 6 |
| 0a11 | 3,100 | Printing | 6 |

## Phases

Each ends with something that runs, with its tests and its pages. Each is a
commit or more on `engine/cluemd-new-engine`.

1. **The engine started, and the game recognised** (next).
   - Make the engine `cluemd` from the template, and move this page.
   - Recognise this release by its programs' signatures, and others by their
     files' names, as *unknown release*. Test that this engine and `clue`
     never take each other's folders: both games have a `CLUE.EXE`.
   - *Verify Game Files*, with each file's size and hash.
   - Put the unpacker and the scripts that call the original's functions in
     a `cluemd-re` folder under `tools/`.
2. **Its files read, and a data viewer.**
   - An EXEPACK reader in `src/common/`, with its page: other DOS games
     will need it.
   - Readers for the screens, the cards, the figures and the font, for EGA
     and CGA.
   - The text and the board read from the player's `EGACLUE.EXE`.
   - Pages in `reluva-viewer`, and `reluva-tool` commands to check and
     extract every file. Pages in `formats/` for each.
3. **The screen and the menus.**
   - The four menus, the alerts, typed names, the magnifying glass.
   - From the title and the two study scenes to the choice of players.
4. **The game, for people.**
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
   - The bell; *Fast Game*, *Comments* and the other options; the CGA look.
7. **The launcher, and a playthrough.**
   - Whatever is left of [its checklist](#the-launcher), the basic engine
     test and the game-files test in full.
   - A game by hand to each ending, recorded in the game's testing page.

### How it's checked

- **Against the original's own code.** A script loads the unpacked
  `EGACLUE.EXE` in an emulator (Unicorn, as for
  [Clue](engines/clue/REVERSE_ENGINEERING.md#running-the-code)) and calls one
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
| Verify Game Files | Phase 1, then each file read to its end |
| Saves | `CLUEGAME.CLU` under `GameTarget::savePath` |
| Game Controls | The pointer, its button, Escape and Enter, by the shared `AdventurePointer` (`src/common/adventure_pointer.h`), and an action for each menu command worth a key |
| The game's own controls | `kLauncherOnly`: it has no controls menu |
| Import, Discs Needed, Missing Content | None, as said under [Goal](#goal) |
| Options | *Graphics* (EGA, CGA) and *Random Numbers*, if [decided](#decisions) |
| Documents | None in this copy |
| Players | One set of controls: people take turns |
| Continue Game | Yes, from the saved game |
| Manual pause, frame rate | Both expected, as the game is timed by its clock; offered once checked |

## Decisions

The first five are proposed, and wait for the owner's word.

| Date | Decision | Why |
|---|---|---|
| 2026-12-25 | Rewrite the game; don't run its program | See [Approach](#approach) |
| 2026-12-25 | An engine of its own, `cluemd`, for one game | It shares no code, files or rules with `clue`, but for the board game's |
| 2026-12-25 | Read the text and the board from the player's `EGACLUE.EXE` as the game starts | They're the game's own, so [CONTRIBUTING.md](../CONTRIBUTING.md) keeps them out of the repository |
| 2026-12-25 | Draw random numbers by `common/random.h`, with the original's as an option and for the checks | With the original's, a player soon meets the same deals again |
| 2026-12-25 | EGA first; CGA in phase 6 as an option; no Tandy | EGA is the fullest. CGA has drawings of its own, all read already. The Tandy's pictures are EGA's |
| 2026-12-25 | No importing | The owner's choice: the game came on floppies |

### Approach

**Rewriting** suits this game. It's about 41 KB of plain C code, most of its
files are read already, and Harbinger, the other DOS game, was done so too.
It gives the launcher all it can use: controls, pausing, Continue Game.

**Running its program**, as SimAnt's is, would need a DOS computer made for
it: real mode, DOS and the BIOS, the mouse driver, and EGA's planes and
latches. Reluva has none of these (its 16-bit processor,
[cpu16.md](common/x86/cpu16.md), runs Windows programs). That's more work
than the game, for less in the launcher. It would be worth another look if
several more DOS games were planned.

### Risks

- **The computer players** are the largest part and the least known. They
  come after the game works for people, so they hold nothing else up.
- **Other pressings** may keep their text and board elsewhere in the
  program. They're to be looked for by their shape, not by fixed addresses,
  and a program where they aren't found is reported as such.
- **The rules' fine points** (when a player may snoop, or stay in a room)
  come from the program and from watching it. No official copy of the board
  game's rules has been found yet, and this copy has no manual.
