# Paganitzu: plan

## Goal

The three parts of Paganitzu (Keith Schuler, published by Apogee, 1991,
DOS), played from a copy of their files, with no emulator and no DOS:

- **Part 1**, Romancing the Rose, versions 1.01 and 1.02
- **Part 2**, Quest for the Silver Dagger, version 1.02
- **Part 3**, Jewel of the Yucatan, version 1.02

"Done" is each part played from its title to its ending by a person, every
room behaving as the original's, with its story scenes, messages, sounds,
high scores and saved games, and every item of the
[launcher checklist](../../launcher-integration.md#checklist) done or explained.

### What the files show

Each fact is on its own page, with its source, once its phase is done: the
files' are in [formats/](formats/), and how the parts play in
[systems/](systems/). What's left here is from a first look, with prototypes
that aren't in the repository. Confidence: confirmed unless marked.

- **Each part is a chain of DOS programs.** `PAGA1.EXE` (Turbo C, 17 KB
  unpacked) asks for the graphics, the controller and sound, and starts
  `PAGA1.001`: the title, the story and the menus. That starts
  `PAGA1.002`, the game. Part 3 has `PAGA3.018` as well, its ending. They
  pass choices on in `PAGA1.TMP`, a line of text: `-E` or `-C` for the
  graphics, `-Q` for no sound, and `-KS` and more for the keys or the
  joystick. *(from the code)*
- **All are packed with LZEXE 0.91,** and unpack whole.
- **The game itself is compiled Microsoft BASIC.** Its messages, its
  runtime's error texts and its data files (`BSAVE`, `DRAW` strings) all
  show it. The game's own code is apart from the runtime's: 64 KB in
  Part 1, 81 KB in Part 2 and 75 KB in Part 3, unpacked.
- **The parts are revisions of one program.** Of the runs of 8
  instructions in Part 2's game, addresses and numbers aside, 35% (its
  first module) and 55% (its second) are in Part 1's too; from Part 3 to
  Part 2 it's 40% and 74%.
- **Two releases of Part 1 are at hand.** The folder has 1.01; Part 2's
  `pagsw102.shr`, the shareware's own disk image, has 1.02 whole. They
  differ in the programs, in 16 cells of room 5 (its pipes) and in one
  message.

### What Reluva has, and what's missing

| Needed | Where it stands |
|---|---|
| 8-bit drawing, palettes, the mixer, streams, input actions | In `src/graphics/`, `src/audio/` and `src/common/` |
| PCX pictures | [Read](../../common/graphics/pcx.md), EGA's and CGA's among them |
| PC speaker sound | [Made](../../common/audio/pc-speaker.md), with BASIC's timing |
| The game's own files | [Read](formats/) |
| The programs' own texts | [Read](formats/programs.md), out of their [LZEXE](../../common/lzexe.md) packing |
| The rules | [Known](systems/) and played |
| Title, story, high scores, ending | [Known](systems/title.md) and shown |

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (done): engine `paganitzu`, with
   [`paganitzu1`](games/paganitzu1/README.md),
   [`paganitzu2`](games/paganitzu2/README.md) and
   [`paganitzu3`](games/paganitzu3/README.md) as its games; detection of the
   four releases, with anything else taken as an unknown release. *Gate:*
   **Add Game...** finds each part in its folder, and the tests pass.
2. **The files** (done): a reader for each format, with its page, its unit
   tests on made-up data, a `reluva-tool` command that checks it, and
   pages in the data viewer. PCX and the PC speaker went in as `common/`
   work of their own. *Gate:* every file of the three parts reads, and
   each room drawn matches the original's screen.
3. **Part 1's program, read** (done): the BASIC runtime's calls named, the
   game's variables and subroutines mapped, and a table of the room codes with
   what each does. The notes are in [research/](research/README.md), the
   results on the [systems/](systems/) pages. *Gate:* every room code that
   Part 1 uses is explained.
4. **Part 1 played** (done): moving and pushing, keys and doors, gems, creatures
   and their shots, water and pipes, deaths, the bonus, messages and hints, the
   F1 menu, room codes, saving and loading, and the sounds of all that. *Gate:*
   the same keys, played in Reluva and in the original, give the same saved game
   (see [Checking against the original](#checking-against-the-original)).
5. **Part 1 whole** (done): the logos and story, the title with its menu and
   pages, high scores and the ending. *Gate:* played from title to ending, by a
   script with keys for all 20 rooms
   ([TESTING.md](games/paganitzu1/TESTING.md#against-the-original)).
6. **Part 2** (done), the same way: only what differs was read and written, and
   what both have is shared by the two. *Gate:* the same keys give the same
   saved game as the original, and it's played from title to ending by script
   ([TESTING.md](games/paganitzu2/TESTING.md#against-the-original)).
7. **Part 3** (done), the same way, with its separate ending. *Gate:* as Part
   2's ([TESTING.md](games/paganitzu3/TESTING.md#against-the-original)).
8. **CGA and the joystick** (done): CGA is a setting, the same game with its
   other set of pictures and another ending in Part 3. A controller plays as the
   original's joystick. *Gate:* films of the original on CGA, and one played
   with a joystick, show the same.
9. **The launcher checklist and playthroughs** (the checklist done, the
   playthroughs next): what the launcher offers was tried in a window by script.
   What's left is a whole playthrough of each part by a person, with the list in
   its `TESTING.md`
   ([Part 1's](games/paganitzu1/TESTING.md#a-playthrough-by-hand)).

### Checking against the original

- **The original runs here.** All three parts start in DOSBox without a
  window, take scripted keys and give screenshots. DOSBox is only a tool
  for looking; none of its code is read or used.
- **Saved games are the strongest check.** They hold the game's own
  variables, so a save made by the same keys in both can be compared field
  by field. Part 1's wig falling off and Part 3's curse, moving walls and
  moving way out are the only random things that a save shows, and are left out.
- **Films of its screen,** which DOSBox records, check the drawing and its
  pace, picture by picture; recordings are to check the sounds.

### The launcher checklist, in short

| Item | Plan |
|---|---|
| Import, Discs Needed, Missing content | None: the game came on floppies, and its folder is all of it |
| Several games | `runsSeveralGames` is true: three parts |
| Name, metadata, verify, saves | As every game. The ESRB began in 1994, so the rating stays blank |
| Icon | The programs are DOS ones with no icon: the generated one |
| Remapping controls | Every key and the joystick: done. The game has no controls menu |
| Continue Game | From its five saved games: done |
| Options | Graphics (EGA, CGA): done. Sound is in the game's menu |
| Pause, frame rate | Both offered: done. Everything goes by the system's clock, which the pause stops, and nothing by the screen's rate |

### Risks

- **Keys against the clock.** A key counts only as a half step starts, so the
  same keys give the same game only if they fall in the same halves. Comparing
  with the original means trying the few ways they can have fallen.
- **PCX** is on the `engine/stacademy-start` branch too, whose reader this
  one adds to. Whichever is merged second has to take the first's.

### Sources

- The player's copy of the three parts. Their files' hashes go in the
  engine's detection table (`src/engines/paganitzu/detection.cpp`).
- ModdingWiki's [Paganitzu](https://moddingwiki.shikadi.net/wiki/Paganitzu),
  [level](https://moddingwiki.shikadi.net/wiki/Paganitzu_Level_Format) and
  [graphics](https://moddingwiki.shikadi.net/wiki/Paganitzu_Graphics_Format)
  pages, worked out by K1n9_Duk3, and its
  [PCX Library](https://moddingwiki.shikadi.net/wiki/PCX_Library) page by
  the CTPAX-X Team. Each was checked on the files. The 193-word room and
  its unused word 0 aren't on the level page.
- Cosmodoc's [LZEXE](https://cosmodoc.org/topics/lzexe/) article, for
  unpacking the programs, to read them and for
  [their texts](formats/programs.md). The engine never runs them.
- Microsoft's published BASIC documentation, for `SOUND`, `DRAW`, `GET`
  and `BSAVE`.

A web search turned up no published source code of the game, nor of a
remake. None has been read, and none is to be.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | Write the game anew, rather than host its program | Hosting would need a real-mode PC, with its EGA, CGA, timer and speaker, which the [16-bit emulator](../../common/x86/cpu16.md) leaves out. The game's own code is small, its rules work on cells, and it keeps time by the clock |
| December 2026 | One engine, three games | Each part is a program of its own, with its own folder, saves and high scores, and Part 1 was given away alone. One entry for all three would need them in one folder, where the player's aren't |
| December 2026 | No import | Floppy games: the folder is the game |
| December 2026 | Saves in the original's format | A player's old saves then load, and comparing them is the best check there is |
| December 2026 | Part 1 whole before Part 2 | The parts share a design, so Part 1 settles most of it, and it can be played early |
| December 2026 | Leave out the original's hang, when spikes catch Al under something solid | The game never looks at its keys again; he should die as from any other spikes |
| December 2026 | Leave out the hang of Part 3's room 20, and end every search for an empty cell | A room that never goes on is no rule of the game |
| December 2026 | EGA first, CGA later | The rules are the same; only the pictures differ |
