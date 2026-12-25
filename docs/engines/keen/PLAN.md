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

From a first look at the CD's two folders, `k1inst` (episodes 1 to 3) and
`k4inst` (episodes 4 and 5), with throwaway readers. Each fact moves to
its own page, with its source, in phases 1 and 2.

- **The set is complete.** The files are loose, with no installer to take
  apart. Episodes 2 and 3 have no sound or help files because theirs are
  inside `KEEN2.EXE` and `KEEN3.EXE`; episode 1's are beside it.
- **They are two engines.** Episodes 1 to 3 share one, and episodes 4 and 5
  another, with hardly a file format in common. The first makes sound on
  the PC speaker only; the second has AdLib sounds and music too.
- **Every program is packed with LZEXE 0.91,** and unpacks whole. Unpacked,
  episodes 4 and 5 are the sizes published for Apogee's 1.4 releases
  (263,488 and 266,096 bytes), not GT Interactive's.
- **Much of each game's data is in its program:** the tiles' properties
  and the text screens in all five; the sounds in episodes 2 and 3; the
  graphics' index and dictionary, the maps' index and tiles' properties
  and the sounds' index and dictionary in episodes 4 and 5.
- **The published layouts hold for every data file,** but for one point.
  Everything below unpacks to the size its own tables give:

  | Episodes | What was read |
  |---|---|
  | 1 to 3 | The tiles, pictures and sprites, all 57 levels, the endings' pictures and episode 1's previews, and 60 sounds each |
  | 4 | 115 pictures, 3 masked ones, 397 sprites, 2,949 tiles of 16x16, 20 maps, 52 sounds for the speaker and for AdLib, 6 songs |
  | 5 | 93 pictures, 3 masked ones, 346 sprites, 3,251 tiles of 16x16, 15 maps, 64 sounds for each, 14 songs |

  The exception: in episodes 4 and 5 the 8x8 tiles' two chunks have no
  size before them, as the 16x16 ones haven't, where the write-up says
  only those lack it. So each write-up is checked, not trusted. Levels
  drawn from what was read look right (episode 1's first level and world
  map, episode 3's world map).
- **Episodes 4 and 5 hold five recorded demos each,** as their last
  graphics chunks: the level, then keys and how long each was held
  *(published)*. None was seen in episodes 1 to 3, which only showed
  their title and text screens when left alone.
- **All five run in DOSBox 0.74,** and the running game's memory can be
  read from outside it, so the original's state can be compared with
  Reluva's.
- **The code to read** is about 280 to 310 functions in each of episodes 1
  to 3, and about 750 in each of 4 and 5, Borland's C library among them
  (counted by how functions start, so roughly).
- **`ckhint.exe` and `gghint.exe`** are the publisher's hints in a shareware
  text reader; `orderfrm.txt` is an order form of March 2001. No game uses
  them.

### What Reluva hasn't got yet

- An LZEXE unpacker, or a reader for DOS programs.
- EGA's planar pictures and 16-colour palette.
- The PC speaker.
- A way to write an AdLib's registers. The chip is there (Nuked OPL3),
  but only behind the MIDI player.
- 320x200 shown as a monitor showed it, 4:3. Pictures are shown with
  square pixels, so these would look too wide.

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (next): the template
   (`cmake/NewEngine.cmake`, engine `keen`, "Commander Keen") in the
   family layout, with a folder for each game; the standard pages; the
   rows in the READMEs' tables. An LZEXE unpacker in `src/common/`. All
   five recognised, alone or several to a folder as on the CD, and each
   imported into a folder of its own.
   Gate: the CD's two folders give five games in the launcher, and a
   damaged or missing file is named by Verify Game Files.
2. **The files:** a reader and a format page for each format, with unit
   tests on data made in code; `reluva-tool` commands that check every
   file; the data viewer's pages for tiles, sprites, levels, pictures,
   text, sounds and music. In shared code, EGA pictures, the PC speaker
   and AdLib's registers.
   Gate: every file of the five games read to its end, recorded by the
   game-files test, and the sounds and songs compared with DOSBox's.
3. **The original beside Reluva:** a harness, in a `keen-re` folder of
   `tools/`, that runs an original in DOSBox, gives it keys, and writes
   down its state each time the game steps (Keen's place and speed, the
   view, the objects, the score). Then the clock, the order things are
   done in and how random numbers are made, read from the programs.
   Gate: the same keys twice give the same record from the original.
4. **Episode 1:** drawing and scrolling, Keen's walking, jumping, pogo and
   shooting, the world map, each creature and object, the menus, the
   status and text screens, saving, high scores and the ending.
   Gate: a scripted run of the first level gives the original's record
   step for step; then the game played from start to ending.
5. **Episodes 2 and 3:** what each adds to episode 1's engine: its
   creatures, its rules, its tables and its ending.
   Gate: each played from start to ending.
6. **Episode 4:** the second engine: its graphics cache, tiles in two
   layers with moving ones, slopes, poles and ledges, objects run from the
   program's own table of actions, the control panel, help and story
   screens, the opening's giant letters, AdLib music and sounds, saving.
   Gate: the five demos end where the original's do, with the same record;
   then the game played from start to ending.
7. **Episode 5:** what it adds to episode 4's.
   Gate: as episode 4's, with its own five demos.
8. **The launcher checklist and playthroughs:** every item of the
   [launcher checklist](../../launcher-integration.md#checklist) for each
   of the five games; the engine tests; a whole playthrough of each by a
   person, compared with the original.

Phases 4 and 6 are the big ones. Phase 6 needs nothing from phases 4 and 5,
so it could come first if episode 4 is wanted sooner.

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
  - **Episodes 4 to 6's original source,** or anything made from it. A copy
    was found in 2013 and
    [wasn't cleared for release](https://forums.duke4.net/topic/6773-commander-keen-source-codes-finally-found)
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
  picture *(inferred)*, which differs from one machine to another. Records
  are compared step by step with the original's own count of time, not by
  the clock. How the demos keep time has to be found first.
- **Episodes 1 to 3 have no demos** to check with, so scripted keys have to
  do. If keys sent from outside don't land on the same step twice, they're
  put in the game's memory instead.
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
