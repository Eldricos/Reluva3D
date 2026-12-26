# Commander Keen: plan

## Goal

Commander Keen episodes 1 to 5, each played from the player's own files
from its title screen to its ending, with its menus, saves, sounds and
music, and moving as the original does. The copy this is planned from is
a later CD of the five games:

| Game | Game id | Release on the CD |
|---|---|---|
| Marooned on Mars | `keen1` | 1.31, EGA |
| The Earth Explodes | `keen2` | 1.31, EGA |
| Keen Must Die! | `keen3` | 1.31, EGA |
| Secret of the Oracle | `keen4` | Apogee's 1.4, EGA |
| The Armageddon Machine | `keen5` | Apogee's 1.4, EGA |

Episode 6 and Keen Dreams aren't on this CD and aren't part of this plan.
The engine leaves room for them, and for the games' other releases.

### What the files show

Every file is read; [formats/](formats/) has a page for each kind.

- **They are two engines.** Episodes 1 to 3 share one, and episodes 4 and 5
  another, with hardly a file format in common. The first makes sound on
  the PC speaker only; the second has AdLib sounds and music too.
- **Much of each game's data is in its program,** packed
  ([episodes 1 to 3](formats/vorticons-program.md),
  [4 and 5](formats/galaxy-program.md)).
- **Episodes 4 and 5 hold five recorded demos each**
  ([graphics](formats/galaxy-graphics.md#demos)): the level, then keys and how
  many steps each was held. Episodes 1 to 3 have none.
- **All five run in DOSBox 0.74,** and the running game's memory can be
  read from outside it, so the original's state can be compared with
  Reluva's. Its screens, its sound and what it writes to an AdLib can be
  recorded there too, and were, to check the readers.
- **The code to read** is about 280 to 310 functions in each of episodes 1
  to 3, and about 750 in each of 4 and 5, Borland's C library among them
  (counted by how functions start, so roughly).

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (done): the engine in the family layout, with a
   folder for each game; an [LZEXE unpacker](../../common/lzexe.md) in
   `src/common/`; all five recognised, alone or several to a folder as on
   the CD, and each imported into a folder of its own; every file checked by
   Verify Game Files.
   Gate: the CD's two folders give five games, and a damaged or missing
   file is named by Verify Game Files. The game-files tests hold it to that.
2. **The files** (done): a reader and a format page for each format, with unit
   tests on data made in code; `reluva-tool` commands that check and export
   every file; the data viewer's pages for tiles, sprites, levels, pictures,
   text, sounds and music. In shared code,
   [EGA pictures](../../common/graphics/ega.md),
   [the PC speaker](../../common/audio/pc-speaker.md) and
   [AdLib's registers](../../common/audio/adlib.md).
   Gate: every file of the five games read to its end, recorded by the
   game-files test, and the sounds and songs compared with DOSBox's. Two
   songs, one AdLib sound and nine of the speaker's were; the pages say how
   close they came.
3. **The original beside Reluva** (done): a harness,
   [tools/keen-re/](../../../tools/keen-re/README.md), that runs an original
   in DOSBox, gives it keys, and writes down its state each time the game
   steps (Keen's place and speed, the view, the objects, the score). Then
   the clock, the order things are done in and how random numbers are made,
   read from the programs: [episodes 1 to 3](systems/vorticons-steps.md),
   [4 and 5](systems/galaxy-steps.md).
   Gate: the same keys twice give the same record from the original. They do
   in all five, as do the demos of episodes 4 and 5.
4. **Episode 1** (done, but for a whole game played by a person): drawing and
   scrolling, [Keen's](systems/vorticons-keen.md) walking, jumping, pogo and
   shooting, [the map](systems/vorticons-map.md), each
   [creature](systems/vorticons-creatures.md) and
   [thing](systems/vorticons-tiles.md), the
   [menus, windows, texts and ending](systems/vorticons-menus.md),
   [saving and high scores](formats/vorticons-saves.md).
   Gate: a scripted run of the first level gives the original's record
   step for step; then the game played from start to ending. Runs of every
   level do, and so does a whole game, whose keys a program found.
5. **Episodes 2 and 3** (done, but for a whole game of each played by a
   person): what each adds to episode 1's engine. In 2 its
   [creatures](games/keen2/systems/creatures.md), and [the weapons, cities and
   endings](games/keen2/systems/weapons.md); in 3 its
   [creatures](games/keen3/systems/creatures.md),
   [map](games/keen3/systems/map.md), and [Mortimer's machine and the
   ending](games/keen3/systems/mortimer.md). Gate: each played from start to
   ending. A program played both so, and the original went the same way step
   for step.
6. **Episode 4** (done, but for a whole game played by a person): the second
   engine: tiles in two layers with [slopes](systems/galaxy-steps.md#clipping)
   and moving ones, objects run from the program's own table of
   [states](systems/galaxy-steps.md#states), [Keen's](systems/galaxy-keen.md)
   poles and ledges, its [creatures](games/keen4/systems/creatures.md) and
   [map](games/keen4/systems/map.md), the
   [menus](systems/galaxy-control-panel.md), the [opening, story, help and
   ending](systems/galaxy-title.md), music and sounds,
   [saving](formats/galaxy-saves.md). Gate: the five demos end where the
   original's do, with the same record; then the game played from start to
   ending. They do, and a scripted game went the same way in both, step for
   step.
7. **Episode 5** (done, but for a whole game played by a person): what it adds
   to episode 4's: its [creatures and fuses](games/keen5/systems/creatures.md),
   its [map](games/keen5/systems/map.md) with elevators and a teleporter, and
   its ending. Gate: as episode 4's, with its own five demos. They end as the
   original's do, and a scripted game went the same way in both, step for step.
8. **The launcher checklist and playthroughs** (the checklist done, but for a
   controller, which nobody has tried; the playthroughs next): every item of
   the [launcher checklist](../../launcher-integration.md#checklist) for each
   of the five games; the engine tests; a whole playthrough of each by a
   person, compared with the original. What to play, and what has been checked,
   is in each game's `TESTING.md`.

Phases 4 and 6 are the big ones.

### Sources

What [CONTRIBUTING.md](../../../CONTRIBUTING.md) allows, for these games:

- **Used:** the five games' own files and programs; the originals running
  in DOSBox; published write-ups of the file formats
  ([ModdingWiki](https://moddingwiki.shikadi.net/wiki/Commander_Keen_1-3))
  and of the releases
  ([KeenWiki](https://keenwiki.shikadi.net/wiki/Keen_4_Versions)). What a
  write-up says counts as *(published)* until it's checked against the
  files or the program.
- **Never read:**
  - **Episodes 4 to 6's original source,** or anything made from it. A copy was
    found in 2013 and [wasn't cleared for
    release](https://forums.duke4.net/topic/6773-commander-keen-source-codes-finally-found)
    as far as could be found.
  - **The "reconstructed" sources** of episodes 1 to 3 and 4 to 6, and mods
    and ports built on them. They were put together by fans, whose licence
    can't cover id Software's program, and where 4 to 6's came from
    couldn't be settled. Wiki pages that teach from them are left alone
    too.
  - **Other engines for these games** (Commander Genius, Omnispeak) and
    Keen Dreams' source, though each is under the GPL. Nothing needs them,
    and leaving them shows the work was done independently.

### Risks

- **Movement has to be exact.** These games are their jumps: a step's
  rounding or an object's turn out of order changes what a player can
  reach. So the record comes before the game does (phase 3), and each part
  is held to it.
- **Time.** The originals move by how much time went by since the last
  step, which differs from one machine to another. Records are compared step
  by step with each step's length given, not by the clock. Reluva's
  own steps are a fast computer's, 6 ticks each.
- **Episodes 1 to 3 have no demos** to check with, so scripted keys have to
  do. The harness puts them in the game's memory, as keys sent from outside
  land on one step or the next by chance.
- **The games' text can't be in Reluva's code.** Menus, messages and
  level names are read from the player's program, at places known only for
  these releases. Another release needs its own places found, and until
  then it's recognised but may not play.
- **DOSBox isn't the real machine.** Its scrolling, speaker and speed are
  close, not the same. Facts that rest on it alone are marked so in
  `UNCONFIRMED.md`; recordings of real machines would settle them.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | Rewrite the games natively, rather than run their programs | Running them would mean emulating a whole DOS machine (real mode, EGA, timers, AdLib), which Reluva isn't for; its 16-bit processor is for Windows programs and has no real mode. The programs are small enough to read whole |
| December 2026 | One engine, `keen`, in the family layout, with `vorticons/` for episodes 1 to 3 and `galaxy/` for 4 and 5 | They are one series on one CD, and share the EGA, controls, detection and launcher work. The two folders keep apart what the two programs don't share. The names come from the games' titles, *Invasion of the Vorticons* and *Goodbye, Galaxy!* |
| December 2026 | Each episode is a game of its own in the launcher | Each has its own program, saves and high scores, and starts alone. Settings can still be made for all of them at once |
| December 2026 | Tables and text are read from the player's program; only behaviour is written in C++ | No game text or data may be in the repository, and reading the tables gives the original's own numbers |
| December 2026 | Episode 1 first, then 2 and 3, then 4 and 5 | It's the smallest program, its engine carries two more games, and the harness is proved on it before the larger engine |
| December 2026 | LZEXE, EGA pictures, the PC speaker, AdLib's registers and 4:3 go in the shared folders | Many DOS games of the time need them |
| December 2026 | Only the CD's five releases are supported to begin with | They're the ones that can be checked. Others can be added to the table as copies turn up |
