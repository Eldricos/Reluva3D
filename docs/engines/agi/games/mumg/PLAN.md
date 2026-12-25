# Mixed-Up Mother Goose: plan

## Goal

The English MS-DOS release on Sierra's AGI interpreter, version 2.915
(Sierra On-Line, 1987), played from its own files with no DOS and no
original disk to insert: the title, choosing a child, the whole of Mother
Goose Land with every rhyme put right, its music, its menus, saving and
loading, and the ending.

### What the files show

From a first look at a folder copied from the floppies. Where the resources
are and how a script is laid out are on their own pages
([formats/](formats/resources.md)); the rest move to theirs in phase 2.
Addresses in `agi` are offsets into the program after its 512-byte header.

- **The game is data for a general interpreter.** `agi` is the interpreter
  (39,424 bytes), `agidata.ovl` its data and the `*_graf.ovl` and
  `*_objs.ovl` files its drawing code for each kind of display. The game is
  in `logdir`, `picdir`, `viewdir`, `snddir`, `vol.0` to `vol.2`, `object`
  and `words.tok`.
- **The interpreter isn't encrypted** in this copy, so it can be read as it
  is. `sierra.com`, the loader, asks for the original disk; the game
  doesn't need it.
- **The copy is whole.** Every resource the directories name was read to
  its end: 73 scripts, 49 pictures, 100 views (1,519 cels) and 53 sounds.
- **The interpreter's own tables give the script language.** In
  `agidata.ovl`: `0x61d` has 174 actions and `0x8f5` has 19 conditions,
  each with its code's address and its arguments. The program's reader of
  actions (`0x2c4`) refuses any number past 173. With these tables all 73
  scripts decode to their last byte, every jump landing on a command.
- **The game uses 117 of the 174 actions and 11 of the 19 conditions.**
- **The player types almost nothing:** a name for a new child, and "yes" to
  start again, the only one of `words.tok`'s 28 words the scripts look for.
  They never use the interpreter's own inventory, and `object` is all but
  empty.
- **The music is written in parts.** 38 of the 53 sounds have three
  melodic parts, 12 use the noise part as well, and 3 have one part.
- **Which rhyme lacks what is drawn at random** as a game starts, by the
  main script (script 0), from the interpreter's generator (`0x4f40`).
- **The scripts ask what machine they're on.** 11 of them test for a
  Hercules display *(published)*, and two look at the kind of computer.
- **Text has no font of its own but for Hercules** (`hgc_font`). On other
  displays the letters are the computer's own *(inferred)*.
- **A save is five blocks** after a 31-byte name. The one that came with
  this copy (`MGSG.1`) has 1,505, 3,913, 5, 220 and 16 bytes. The second is
  91 records of 43, one for each thing on the screen *(inferred)*.
- **The original runs in DOSBox** (0.74-3) from these files, with `agi`
  started directly: through the title, the list of saved games, loading
  `MGSG.1`, walking, and the menu. So what Reluva does can be compared with it.
- **`c` isn't the game's.** It holds the text of the floppies' install
  scripts and pieces of the other files, run together. Detection leaves it
  alone.

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (done, December 2026): the template
   (`cmake/NewEngine.cmake`, engine `agi`, "AGI"), in the family layout with
   this game as `mumg`; the standard pages; the rows in the READMEs' tables; detection of this
   release, and of others by their files as unsupported ones;
   `metadata/mumg.ini`; Verify Game Files, reading every resource's header.
   Gate: *Add Game...* finds the game, and a missing or damaged volume is
   named.
2. **The files** (next): readers in `formats/` for the directories and
   volumes, scripts, pictures, views, sounds, words, objects and saves, each
   with its page and unit tests on data made in code; `reluva-tool agi`
   commands to list, print and check each kind; the game-files test
   (`RELUVA_MUMG`). Gate: every resource read to its end by the tool.
3. **Drawing** (after 2): pictures with their priority, views on them, text and
   its windows, and the data viewer's pages for pictures, views, sounds,
   scripts and words. The 8 x 8 letters go in `src/graphics/`, drawn for
   Reluva. Gate: all 49 pictures the same, pixel for pixel, as the original
   interpreter draws them in DOSBox, shown one by one by a script of our own.
4. **The interpreter** (after 3): the script machine with the actions and
   conditions this game uses, each page and comment giving the address it
   was read at; the cycle and its speeds; moving, animating and bumping
   into things; changing rooms; keys, menus and the name prompt. An action
   the game doesn't use stops it with its number, rather than pass unseen.
   Gate: from the title through a new child to walking between rooms, with
   the same frames as the original.
5. **Sound** (after 4): the Tandy and PCjr's sound chip as a component in
   `src/audio/`, with its page in `docs/common/audio/`, and the PC speaker's
   single part. Gate: all 53 sounds last as long as in the original, note
   for note.
6. **The whole game** (after 5): every rhyme, carrying and giving,
   the random placing with a seed the tests can fix, saving and loading
   under the player's saves folder, starting again, and the ending.
   Gate: a scripted run from a new game to the ending without an error, and
   `MGSG.1` loaded as the original loads it.
7. **The launcher checklist and a playthrough** (last): every item of the
   [launcher checklist](../../../../launcher-integration.md#checklist), as
   below, and a whole playthrough by a person.

### The launcher checklist

What each item comes to for this game, to be held to in phase 7:

| Item | Plan |
|---|---|
| Game details, title, Verify Game Files, tests that list every game | In phase 1 |
| Icon | A generated one: a DOS program has none. `iconCandidates` still names the game's program |
| Several games | `runsSeveralGames` is true |
| Import, patches and expansions | None: the game is a folder copied from floppies, added with *Add Game...*. The game's docs say so |
| Discs Needed, Missing content | None: there's no CD. A copy without one of its volumes isn't recognised |
| Saves and backups | Under `GameTarget::savePath`. Saves found in the game's folder are copied there the first time; that folder is never written to |
| Remapping controls | Every one: the directions, Enter, Escape, the menu, and the game's function keys, on keyboard and controller |
| The game's own controls | `kLauncherOnly`: it has no controls menu |
| Options | Sound (Tandy or PC speaker). Other displays later |
| Documents | None known yet |
| Continue Game | Offered, from the game's own saves |
| Manual pause, frame rate | Offered if they check out in phase 7; the reason why not otherwise |

### Risks

- **The interpreter's source leaked.** Much of it was found on Space Quest
  II's disks in 2016, and is public. None of it may be used, nor anything
  made from it: see the decisions. Whoever has read it shouldn't work on
  this engine ([CONTRIBUTING.md](../../../../../CONTRIBUTING.md)).
- **Order and timing are the subtle part:** when in a cycle things move,
  animate and are drawn, and what a script sees in between. The answers are
  in `agi`, and side-by-side runs show mistakes.
- **DOSBox isn't the machine.** It settles the picture and the rules. The
  exact sound of a Tandy, a PCjr or a speaker rests on published
  descriptions of the chips, and stays in `UNCONFIRMED.md`.
- **One release has been seen.** Others, and the Amiga, Atari ST, Apple IIGS
  and Macintosh versions, are left out until there's a copy to check.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | One engine, `agi`, in the family layout, with this game as `mumg` | The interpreter is a general one and the game is its data. Sierra made over a dozen games on it. No other has been checked yet, so pages stay in this game's folder |
| December 2026 | Reimplement the interpreter natively, rather than host the original program | It is small, its command tables can be read, and hosting would need an emulated DOS PC that Reluva doesn't have |
| December 2026 | Interpret the game's own scripts, with no rhyme written in C++ | The scripts hold all the rules, so playing them gives the original's behaviour, and another AGI game could use the same code |
| December 2026 | Facts come from this copy's files, its `agi` program and the original running | They answer everything, and each can be given an address or a recording |
| December 2026 | The recovered AGI source is never opened, nor AGILE, which was made with it, nor AGI write-ups from 2016 on. No code of ScummVM's, NAGI's or Sarien's is read | [CONTRIBUTING.md](../../../../../CONTRIBUTING.md). A later write-up may rest on the leaked source without saying so |
| December 2026 | Commands' names come from AGI Studio's help (Debian's copy of 1.2.2) | It is from the early 2000s, long before the source was found, and has a page for each command |
| December 2026 | EGA's 16 colours, with the Tandy's sound, by default; the PC speaker as a choice | The music was written in three parts, and a speaker plays only one |
| December 2026 | No import | The game is a plain folder, with no installer or CD to read |
| December 2026 | Only the commands this game uses, with the version's differences kept in one table | What no game here runs can't be checked. The table is where another AGI game's version would go |
