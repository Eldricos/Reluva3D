# Battlegammon: plan

## Goal

The English Windows release (Cosmi, 1999, one CD, build `696CDR061899001`),
imported from its CD and played from its own files with nothing installed:
the logos and opening film, the three islands and their boards, each in
2-D and 3-D with the home zone left or right, one or two players, the
three computer levels, doubling, undo, saving and loading, the pieces'
deaths, the victories, the help and the credits.

### What the files show

From a first look at the CD's image, a folder it was installed to, and the
manual. Each fact moves to its own page, with its source, in phase 1.

- **The game is a Macromedia Director 6 title.** `Battlegammon.exe` is
  Director's general player ("Director 6.0"), with a small movie at its end
  that matches `Start.dxr` and plays `Battlegammon.dxr`. The game is in four
  movies (`.dxr`) and 11 cast files (`.cxt`). They are "protected", which
  only leaves out the scripts' text: nothing in them is compressed as a
  whole or encrypted.
- **The scripts are small.** 191 handlers, 11.5 KB of bytecode, nearly all
  of it in `backGammonAPI.cxt`. They use 47 kinds of instruction and about 30
  of Director's own commands and functions. A script of our own
  disassembles all of them, with their names.
- **The rules and the computer player are in one library.**
  `Xtras/Notify.x32`, linked on 12 April 1999, adds 25 commands to Lingo
  (`bgStart`, `bgNextStep`, `bgGetRollDice`...), and lists each with its
  parameters. The scripts only show what it answers. About 28 KB of it, 85
  functions compiled without optimisation, is the game's: the rules and
  the flow from 0x10001510 to 0x1000791e, the choice of moves from
  0x1000a3e5 to 0x1000bd71. The rest is the C runtime and Macromedia's
  interface.
- **Its chance is Visual C++'s `rand()`** (0x1000bd90), seeded from
  `GetTickCount` (0x10001a21) as a game starts, as one is loaded, and in
  the code that passes the turn (0x10004372). With the clock fixed, a game
  repeats.
- **The drawing asks for little.** The main movie is 640 x 480, with 154
  frames and nothing past sprite channel 83. Its sprites and the 101 film
  loops use four inks: Copy, Matte, Background Transparent and Blend. The
  3,577 bitmaps are of 8, 16 or 32 bits, but for three of 1 bit.
- **Films are AVI files:** seven, 320 x 240, Cinepak with PCM sound, which
  Reluva plays already. The 27 sounds are in the casts, by their sizes
  not compressed *(inferred)*.
- **Other files are simple.** Twelve `.cfg` text files give each piece's
  place on every point of each board and view. A saved game (`.bbg`) is 592
  bytes, written field by field (0x1000227c). The help is a Windows Help
  file.
- **The installer installs almost nothing:** the icon, the manual, a note
  and the uninstaller. The game plays from the CD. `_SETUP.1` holds the
  manual, a registration program and another game, Meteor; no part of
  Battlegammon.
- **A prototype draws the boards.** From the notes above it has drawn the
  island menu, all three boards with their pieces, dice and doubling cube,
  and the setup screen. They haven't been compared with the original.

### What Reluva has already

| Needed | Shared code |
|---|---|
| The CD's image, by its long names | [cd-images.md](../../../../common/cd-images.md) |
| The manual, from `_SETUP.1` | [installshield-z.md](../../../../common/installshield-z.md) |
| Films | [avi.md](../../../../common/video/avi.md), [cinepak.md](../../../../common/video/cinepak.md) |
| The help | [winhelp.md](../../../../common/winhelp.md) |
| Windows' system palette | [system-palette.md](../../../../common/graphics/system-palette.md) |
| `rand()` | [random.md](../../../../common/random.md) (`msvcRand`) |
| The library's own code, run as a check | [the x86 emulator](../../../../common/x86/README.md) |

Director itself is new: its files, its score and stage, and Lingo.

## Phases

Each phase ends with something that runs, is tested and is committed.
Phase 6 needs only phase 1, so it can go on beside phases 3 to 5.

1. **The engine's start** (next): the template (`cmake/NewEngine.cmake`,
   engine `director`, "Director"), in the family layout with this game as
   `battlegammon`; the standard pages; the rows in the READMEs' tables; the
   facts above on their own pages.
2. **Detection and import:** `kVariants` for this release, keyed on
   `Battlegammon.dxr` and `Xtras/Notify.x32`. *Add Game...* on the CD or a
   copy of it. *Import Game...* from the CD, its image or a folder: the
   movies, casts, films, `.cfg` files, library, help and icon, with the
   manual out of `_SETUP.1`. The installed folder alone has no game in it,
   so `missingParts` asks for the CD. Gate: the game imported from its
   image, and Verify Game Files naming a missing and a damaged file.
3. **Readers and the data viewer:** Director 6's container, casts,
   bitmaps, sounds, fields, film loops, score, labels and scripts, each
   with a page in the engine's own `formats/`, unit tests on data made in
   code, and `reluva-tool` commands that list, extract and disassemble.
   Viewer pages for casts, the score and scripts. Gate: every member,
   frame and script of all 15 files read to its end.
4. **The stage:** the score played without scripts: channels, the four
   inks and blend amounts, stretching, transitions, tempos and waits, film
   loops, the two sound channels, films on the stage. Gate: the logos and
   the opening film play through to the island menu.
5. **Lingo:** the bytecode run: values, lists, properties, the order of
   events, behaviours and their parameters, puppet sprites and sounds,
   `updateStage` in the middle of a handler. With it, what the scripts use
   of two Macromedia Xtras: FileIO's open and save dialogs, and MUI's
   message boxes. The rest of Lingo is reported by name when a script asks
   for it, never passed over. Gate: every button of the menus and the
   options works, and each of the three boards opens.
6. **The rules and the computer player:** `Notify.x32`'s 25 commands
   written new in C++ from its disassembly: the moves allowed, hits, the
   bar, bearing off, doubling, scoring, undo, the messages, the three
   levels, and `.bbg` files. Gate: on the same clock, thousands of
   positions and whole games come out as they do from the library's own
   code run in the emulator, and a saved game is the same bytes.
7. **The whole game:** both together: dragging and clicking pieces, dice,
   the deaths on each board and view, views changed in play, two players,
   the computer against a player at each level, the victories, another
   game, the credits. Gate: `reluva-tool` plays a game to its end on each
   board, in each view.
8. **The launcher checklist and a playthrough:** every item of the
   [launcher checklist](../../../../launcher-integration.md#checklist);
   the basic engine test on a small made-up movie; the game-files test
   (`RELUVA_BATTLEGAMMON`); then a game on each board played by a person
   and compared with the original.

### Risks

- **The original has to be seen running.** A first search found no
  recording of it. Without one, timings, the exact edges of Matte and Background
  Transparent, blending and transitions stay in `UNCONFIRMED.md`. Wanted: a
  recording at the game's own size, with sound, of the opening, the menus,
  each board in 2-D and 3-D with some pieces hit, a double offered and
  refused, a victory and the credits, and a few saved games.
- **Director's unwritten rules.** The order of events, when a puppet goes
  back to the score, and how `go` acts in the middle of a handler are only
  partly written down. The player's own code in `Battlegammon.exe` settles
  what the manuals don't.
- **The original's faults.** The library has messages for errors of its
  own ("Many possible steps !!!", "It's very long Game"). Each fault found
  is kept, or fixed and listed in `KNOWN_DIFFERENCES.md`; none that ends a
  game is kept.
- **Another Director game will need more.** Versions differ in their files
  and in Lingo. Only what this game uses is done here, but its limits are
  reported, so the next game starts from a list.

## Decisions

All proposed, to be settled before phase 1.

| Date | Decision | Why |
|---|---|---|
| December 2026 | One engine, `director`, in the family layout, with this game as `battlegammon` | The player is a general one and the game is its data. As with `ishell` and `phoenixvr`, the engine is named for the middleware, and many games of the time were made with it. A Director page stays in the engine's folder, as its formats are Macromedia's, not this game's |
| December 2026 | Reimplement the player natively, rather than host `Battlegammon.exe` | The game uses a small part of Director, and a prototype reads its files and draws its boards. Hosting would run 1.1 MB of Macromedia's code, with its own sound mixer and Xtra interface to stand in for, and leave nothing for the next Director game but the same work |
| December 2026 | Run the game's own scripts, with none rewritten in C++ | They hold the game's behaviour, so running them gives the original's, and another title can use the same code |
| December 2026 | Write `Notify.x32` new, and use its own code only to check ours | It is small, and it is the game's logic. Running it instead would need Macromedia's interface built around it, and would leave the rules in a program we can't read or fix. The emulator can call its functions by address, as an answer to compare with |
| December 2026 | Facts from Macromedia's manuals and published write-ups; other players' code never copied | [CONTRIBUTING.md](../../../../../CONTRIBUTING.md). The Archive Team's page on Lingo bytecode and Tonguetwister's written Director 6.5 format notes are the first to read. ScummVM's Director engine and ProjectorRays are open source and allowed as guides, but used last, for a fact nothing else settles, named on its page as *published* and checked against the files |
| December 2026 | Meteor and the registration program are left out | They aren't Battlegammon. By the libraries beside it, Meteor is a 16-bit Windows game *(inferred)*, and would be work of its own |
