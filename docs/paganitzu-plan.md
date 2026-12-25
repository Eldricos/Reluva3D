# Paganitzu: plan

A draft, for review before any code is written. It becomes the engine's
own `PLAN.md` in phase 1: the template that starts an engine
([ADDING_AN_ENGINE.md](ADDING_AN_ENGINE.md)) won't run where the engine's
docs folder is there already.

## Goal

The three parts of Paganitzu (Keith Schuler, published by Apogee, 1991,
DOS), played from a copy of their files, with no emulator and no DOS:

- **Part 1**, Romancing the Rose, versions 1.01 and 1.02
- **Part 2**, Quest for the Silver Dagger, version 1.02
- **Part 3**, Jewel of the Yucatan, version 1.02

"Done" is each part played from its title to its ending by a person, every
room behaving as the original's, with its story scenes, messages, sounds,
high scores and saved games, and every item of the
[launcher checklist](launcher-integration.md#checklist) done or explained.

### What the files show

From a first look at the three folders, with prototypes that aren't in the
repository. Each fact moves to its own page, with its source, as its phase
is done. Confidence: confirmed on every file of its kind unless marked.

- **Each part is a chain of DOS programs.** `PAGA1.EXE` (Turbo C, 17 KB
  unpacked) asks for the graphics, the controller and sound, and starts
  `PAGA1.001`: the title, the story and the menus. That starts
  `PAGA1.002`, the game. Part 3 has `PAGA3.018` as well, its ending. They
  pass choices on in `PAGA1.TMP`, where only the graphics' (`-E`) has been
  seen. *(from the code)*
- **All are packed with LZEXE 0.91,** and unpack whole.
- **The game itself is compiled Microsoft BASIC.** Its messages, its
  runtime's error texts and its data files (`BSAVE`, `DRAW` strings) all
  show it. The game's own code is apart from the runtime's: 64 KB in
  Part 1, 81 KB in Part 2 and 75 KB in Part 3, unpacked.
- **The parts are revisions of one program.** Of the runs of 8
  instructions in Part 2's game, addresses and numbers aside, 35% (its
  first module) and 55% (its second) are in Part 1's too; from Part 3 to
  Part 2 it's 40% and 74%.
- **Rooms** (`.007`) are 16 x 12 cells, a 16-bit code each. A room is 193
  words, as BASIC's arrays start from 0; what word 0 holds isn't part of
  the room *(inferred)*. Parts 1 and 2 have rooms 1 to 23, and Part 3 has
  0 to 29. A code is a kind of thing (a wall, a gem, a spider), not a
  tile's number.
- **Tiles** (`.008` to `.021`, as each part has them) are 16 x 16 pictures
  in BASIC's `GET` layout, 96 or 100 to a file, and digits of 5 x 6. Each
  set comes twice: EGA's 16 colours and CGA's 4. Part 2's `.009` is one
  odd picture, not worked out yet.
- **Large pictures** are PCX files in Genus' `pcxLib` libraries, in both
  EGA (4 planes) and CGA (2 bits) form. All 10 libraries read to their end.
- **Messages** (`.005`) are 56-byte records: a length, the place on the
  screen, a colour, a letter that marks a message's last line, and the
  text. What's after the text is left over from the author's editor.
  *(inferred)*
- **The font** (`.003`) is text: a `DRAW` string for each character, the
  same file in every part.
- **Saved games** (`P1_GAME1.SAV`) are the game's variables written out
  with `BSAVE`: 1,630 bytes in Part 1, 1,898 in Part 2 and 2,974 in
  Part 3. The room as it stands is among them. High scores are text.
- **Sound is the PC speaker's,** through BASIC's runtime. No tune for its
  `PLAY` statement was found in any program, though the statement is linked
  in, so the sounds are likely `SOUND`'s. *(inferred)*
- **The game keeps time by the PC's clock,** 18.2 ticks a second, not by
  the processor's speed. In DOSBox at 3,000, 8,000 and 20,000 cycles the
  bonus in room 1 read 497, 484 and 472 at the same three moments: about
  one point every 12 ticks *(inferred)*.
- **Some of it is random:** the gems that sparkle differ from run to run.
  Which creatures are too isn't known yet.
- **Two releases of Part 1 are at hand.** The folder has 1.01; Part 2's
  `pagsw102.shr`, the shareware's own disk image, has 1.02 whole. They
  differ in the programs, in 16 cells of room 5 (its pipes) and in one
  message.

### What Reluva has, and what's missing

| Needed | Where it stands |
|---|---|
| 8-bit drawing, palettes, the mixer, streams, input actions | In `src/graphics/`, `src/audio/` and `src/common/` |
| PCX pictures | Not on `main`. The `engine/stacademy-start` branch has a reader, of 256 colours and 24 bits; it needs EGA's 4 planes and CGA's 2 bits as well |
| PC speaker sound | Missing: square waves with BASIC's timing. Shared code, as other DOS games need it |
| `pcxLib` libraries, `BSAVE` files, `GET` pictures | Missing. Kept in the engine until another game needs them |

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (next): the template, engine `paganitzu`, with
   `paganitzu1`, `paganitzu2` and `paganitzu3` as its games; each one's
   standard pages; this page moved; detection of the four releases, with
   anything else taken as an unknown release. *Gate:* **Add Game...** finds
   each part in its folder, and the tests pass.
2. **The files:** a reader for each format, with its page, its unit tests
   on made-up data, a `reluva-tool` command that checks it, and pages in
   the data viewer. PCX and the PC speaker go in as `common/` work of
   their own. *Gate:* every file of the three parts reads, and each room
   drawn matches the original's screen.
3. **Part 1's program, read:** the BASIC runtime's calls named, the game's
   variables and subroutines mapped, and a table of the room codes with
   what each does. The notes go in `research/`, the results on the
   `systems/` pages. *Gate:* every room code that Part 1 uses is explained.
4. **Part 1 played:** moving and pushing, keys and doors, gems, creatures
   and their shots, water and pipes, deaths, the bonus, messages and hints,
   the F1 menu, room codes, saving and loading. *Gate:* the same keys,
   played in Reluva and in the original, give the same saved game (see
   [Checking against the original](#checking-against-the-original)).
5. **Part 1 whole:** the title, story scenes, sounds, high scores and
   ending. *Gate:* played from title to ending.
6. **Part 2,** the same way: only what differs is read and written.
7. **Part 3,** the same way, with its separate ending.
8. **CGA and the joystick,** as settings: CGA is the same game with its
   other set of pictures.
9. **The launcher checklist and playthroughs:** the game-files test, and a
   whole playthrough of each part by a person.

### Checking against the original

- **The original runs here.** All three parts start in DOSBox without a
  window, take scripted keys and give screenshots. DOSBox is only a tool
  for looking; none of its code is read or used.
- **Saved games are the strongest check.** They hold the game's own
  variables, so a save made by the same keys in both can be compared field
  by field. Random parts need the original's generator and seed matched
  first, or are left out of the comparison.
- **Screenshots** check the drawing, and recordings the sounds.

### The launcher checklist, in short

| Item | Plan |
|---|---|
| Import, Discs Needed, Missing content | None: the game came on floppies, and its folder is all of it |
| Several games | `runsSeveralGames` is true: three parts |
| Name, metadata, verify, saves | As every game. The ESRB began in 1994, so the rating stays blank |
| Icon | The programs are DOS ones with no icon: the generated one |
| Remapping controls | Every key and the joystick. The game has no controls menu |
| Continue Game | From its five saved games |
| Options | Graphics (EGA, CGA) and sound, in place of `PAGA1.EXE`'s questions |
| Pause, frame rate | To be decided in phase 4: the clock's ticks should make both safe *(inferred)* |

### Risks

- **Creatures' order and randomness.** The puzzles rest on which thing
  moves first. This has to be read from the code, not guessed by eye.
- **BASIC's arithmetic.** The code uses floating point in places, and
  `maths::` and `random::` may round or draw differently. BASIC's own
  random numbers have a published formula, to be written in the engine.
- **CGA's palettes** may change by scene; not looked at yet.
- **PCX** is being added on another branch. Whichever is merged second
  has to take the first's.

### Sources

- The player's copy of the three parts. Their files' hashes go in the
  engine's detection table in phase 1.
- ModdingWiki's [Paganitzu](https://moddingwiki.shikadi.net/wiki/Paganitzu),
  [level](https://moddingwiki.shikadi.net/wiki/Paganitzu_Level_Format) and
  [graphics](https://moddingwiki.shikadi.net/wiki/Paganitzu_Graphics_Format)
  pages, worked out by K1n9_Duk3, and its
  [PCX Library](https://moddingwiki.shikadi.net/wiki/PCX_Library) page by
  the CTPAX-X Team. Each was checked on the files. The 193-word room and
  its unused word 0 aren't on the level page.
- Cosmodoc's [LZEXE](https://cosmodoc.org/topics/lzexe/) article, for
  unpacking the programs to read them. The engine doesn't need it, as it
  never runs them.
- Microsoft's published BASIC documentation, for `SOUND`, `DRAW`, `GET`
  and `BSAVE`.

A web search turned up no published source code of the game, nor of a
remake. None has been read, and none is to be.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | Proposed: write the game anew, rather than host its program | Hosting would need a real-mode PC, with its EGA, CGA, timer and speaker, which the [16-bit emulator](common/x86/cpu16.md) leaves out. The game's own code is small, its rules work on cells, and it keeps time by the clock |
| December 2026 | Proposed: one engine, three games | Each part is a program of its own, with its own folder, saves and high scores, and Part 1 was given away alone. One entry for all three would need them in one folder, where the player's aren't |
| December 2026 | Proposed: no import | Floppy games: the folder is the game |
| December 2026 | Proposed: saves in the original's format | A player's old saves then load, and comparing them is the best check there is |
| December 2026 | Proposed: Part 1 whole before Part 2 | The parts share a design, so Part 1 settles most of it, and it can be played early |
| December 2026 | Proposed: EGA first, CGA later | The rules are the same; only the pictures differ |
