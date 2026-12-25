# Achievements: design

> **Status:** the shared core, the messages, the launcher's list and the
> shared part of fair play are built
> ([common/achievements.md](common/achievements.md)); the rest is proposed.
> Harbinger, Need for Speed III, Need for Speed II SE, Murder on the Orient
> Express, And Then There Were None, The Mystery of the Mummy, Star Trek:
> Generations, Clue, Ultimate Yahtzee, Jinx at the Sphinx, LEGO Alpha Team,
> LEGO Island, Jedi Knight, Mysteries of the Sith, Elite Force (single
> player), The Fallen and Midtown Madness 2 have first sets, not final, and
> have been checked for fair play; the testbed has a made-up one.
> The rules of RetroAchievements quoted here were read in December 2026.

How Reluva gives its games achievements of its own, how they are kept to
fair play, and how [RetroAchievements](https://retroachievements.org) (RA
below) could be added beside them, if it takes Reluva.

## Goals

- Achievements for every game Reluva supports, one game at a time: a game
  without them says why, as with [Continue Game](launcher-integration.md#continue-game).
- An achievement counts as earned only in **fair play**: no cheats, debug
  features, altered game files or changed speed.
- The system is Reluva's own, whole without RA: no account, no network,
  none of RA's code. RA could be added, or never be, without changing it.
- Playing without achievements stays exactly as it is.

**Not a goal: proof against a determined cheat.** Reluva is open source
and runs on the player's computer, so a player can build a changed copy or
edit its memory from outside. The design stops ordinary cheating and makes
the rest deliberate. It doesn't inspect other programs, load a driver or
hide code.

## What RetroAchievements allows

| Rule | What it means for Reluva | Source |
|---|---|---|
| Its systems include MS-DOS (26) and "Standalone" (102), and no Windows | Every game but Harbinger (DOS) has no system to belong to | [rc_consoles.h][consoles] |
| DOS emulators are listed as unsupported | Harbinger can't be connected yet, though the library has a DOS memory map and hash | [unsupported emulators][unsupported], [consoleinfo.c][consoleinfo] |
| Recompilations, decompilations and unofficial ports: casual mode only, no approval needed | Hardcore, RA's fair play mode, is closed to whatever RA counts as a port | [recomps and decomps][recomps] |
| Those use the original game's existing set, and can't have a separate one | A game with no set on RA has nothing to connect to | [recomps and decomps][recomps] |
| Triggers are judged by RA's own sets, through its library, never written again locally | Reluva doesn't copy RA's sets into its own | [recomps and decomps][recomps] |
| Hardcore needs approval, six months after the first public release | The time starts with Reluva's first public release | [hardcore requirements][hardcore] |
| An unapproved client's hardcore unlocks are made casual | Player builds don't offer hardcore until it's approved | [hardcore requirements][hardcore] |

### Questions for RetroAchievements

These decide whether the RA part can be built, and nothing else. They go to `RAdmin`, by
a message on RA's site, short and written by a person, as RA asks.

1. Is a game whose original program runs in Reluva's x86 emulator an
   emulated game or an unofficial port? And one whose engine is rewritten?
2. Can Windows games have sets? Is that what "Standalone" is for, and how
   does a game get in?
3. For a rewritten engine, may a set read a documented block of game
   state, rather than the original's memory?
4. Does starting from a game's own save (Continue Game) count as "quick
   resume", which has to drop to casual?

## The parts

```text
engine ──facts, ticks, fair play reports──> session ──> display
                                              │   └────> unlocks (a file)
                                        Reluva's own set
```

- **The core** is shared code, `src/common/achievements.cpp`: the set, the
  session and the unlocks ([its page](common/achievements.md)).
- **The engine** gives facts, says when a step has passed, and reports what
  breaks fair play.
- **The display** is the launcher's and the backend's.

### Reluva's own sets

A text file for each game, in [the core's format](common/achievements.md#the-format),
built into the program as [game details](launcher-integration.md#game-details)
are. Its conditions are on named facts (`race.place`), not on addresses in
memory, so one set serves a game run in the emulator or rewritten, in every
release.

Titles, descriptions and badges are Reluva's own work. A game's pictures
and text aren't used ([CONTRIBUTING.md](../CONTRIBUTING.md)).

### RetroAchievements, if it is added

It would be a part of its own beside the session, taking the same ticks
and fair play reports. It shares no sets with Reluva's: RA's sets test
memory addresses, and are judged by its library,
[rcheevos](https://github.com/RetroAchievements/rcheevos) (C, MIT licence).

- **Memory.** A game in the emulator can give RA its memory, read only. A
  rewritten engine has none of the original's; what RA would take instead
  is among the [questions](#questions-for-retroachievements).
- **HTTPS** goes in a backend, behind an interface the tests can stand in
  for. Today libcurl is used only by the update checks
  (`src/gui/desktop_integration.cpp`) and is optional: a build without it
  has Reluva's own achievements only.
- **An account,** off until the player signs in.

## What an engine provides

### Facts

The engine answers for each fact by name. Where it finds them depends on
how the game runs:

| How it runs | Games | Where facts come from |
|---|---|---|
| The original program, in the x86 emulator | `jk`, `mots`, `nfs3`, `nfs2se`, `legoisland`, `legoalphateam`, `jinx`, `yahtzee` | The emulator's memory (`src/emulation/x86/cpu.h`) |
| A rewritten engine | `ds9harbinger`, `stgenerations`, `clue`, `ds9fallen`, `mm2`, `motoe`, `attwn`, `shmummy` | The engine's own state |
| The game's own logic, in an engine of Reluva's | `stvef` | The game's code: a DLL in single player, a QVM in Holomatch |
| Not playable yet | `botf`, `newworlds` | None: the reason is shown |

- **From the emulator's memory,** an address holds for one release of a
  game. The engine has a table of them for each release it knows, and
  other releases get no achievements. Fixed addresses are preferred: what
  a game allocates may not land in the same place each run, and has to be
  followed from a fixed pointer.
- **A fact's meaning doesn't change** once a set uses it. Each game's docs
  list its facts, with where each address or rule came from.
- **Reading never changes the game.**

### Ticks

The session is judged once for each step of the game's simulation, not for
each frame shown: a fact that changes and changes back between two frames
would otherwise be missed, or not, by the speed of the display.

- The engine calls it from the thread that owns the game's state, between
  steps. Most games run in the emulator have a thread of their own.
- Each game's docs give its rate, and where in its loop the tick is.
- A paused game doesn't tick.
- The display may be on another thread: what the session tells it is passed
  on as a message, never by touching the game's state.

### The hook

`MetaEngine` declares what a game supports, in
`GameplayCapabilities`, with a reason where it doesn't. It is an *Offer or
explain* item of the [launcher checklist](launcher-integration.md#checklist).

## Fair play

A session is **fair** or **casual**, chosen before the game starts and
shown as it does.

- Fair can become casual at any time, with the reason shown. Casual never
  becomes fair without starting the game again.
- Casual is what a game starts as: fair play begins without the player's
  saves, so it is asked for (*Fair Play*, in the game's *Achievements*).
- A game asked to be fair that can't be doesn't start, and says why. It
  isn't started casually instead: the player would find out too late.
- Both kinds of unlock are kept, apart.
- With RA, fair play would be its hardcore mode where Reluva is approved for
  it; otherwise only casual unlocks would be sent, however the session is
  played.

What Reluva itself offers is **refused** in a fair session. What the game
does by itself, and Reluva can only notice, **drops** it to casual.

The first and third rows are checked for every game. The rest are each
game's own, and until its engine answers for them
(`MetaEngine::fairPlayProblems`) the game can't have a fair session.

| What | Now | In a fair session |
|---|---|---|
| Debug keys, *Developer:* settings | Off in player builds (`RELUVA_DEVELOPER_KEYS=OFF`), else behind *Developer Mode* | A build that has them can't start one |
| The data viewer, `reluva-tool` (memory pokes, scripted input) | Programs of their own | They have none but the testbed's |
| `RELUVA_...` environment variables | Read by some engines | Refused, but for `RELUVA_NO_JIT`, `RELUVA_PERF` and `RELUVA_SOFTWARE_CURSOR`, which change nothing in a game |
| The game's own cheats | Work as in the original | Dropped, or refused where the engine is Reluva's |
| Mods, and patches Reluva doesn't know | `stvef` has a *Mod* setting, and its menus change it while it runs | Refused at the start, dropped if changed later |
| Game files that aren't a known release's | *Verify Game Files* finds some | Refused |
| Slow motion, a changed time scale | `stvef` has `timescale` | Dropped, except where the game sets it itself |
| The frame limit | Kept in each game's safe range | Allowed |
| Settings for picture, sound, controls | | Allowed, unless a game's docs say one makes it easier |
| Multiplayer | | No achievements at first |

### The games' own cheats

Each game needs a list of its cheats, with where each was found, before it
can have a fair session. "None found" is an answer; "not looked for" isn't.

| Game | What is known |
|---|---|
| `jk`, `mots` | Words typed in a level, through the chat key; those of Mysteries of the Sith are [listed with their handlers](engines/sith/games/mots/README.md#its-cheats) |
| `nfs3` | Codes typed in the menus, 21 names and `GO` with a number: they give cars and a track, or change how cars drive ([its page](engines/nfs/games/nfs3/systems/achievements.md#cheats)). Each one that does something drops the session |
| `ds9harbinger` | None found: no codes, no options, and debug flags nothing sets ([cheats.md](engines/stharbinger/research/cheats.md)). Reluva's own *Developer: Start Scene* setting works from `reluva.ini` with developer features off, so it is refused |
| `motoe` | A developer mode behind a code, which Reluva's engine doesn't have ([its page](engines/awe/games/motoe/systems/achievements.md#cheats)) |
| `attwn` | Keys in the original's main menu that choose the act a new game starts at, which Reluva's engine doesn't have ([its page](engines/awe/games/attwn/systems/achievements.md#cheats)) |
| `nfs2se` | Codes typed in the menus, 17 names and `GO` with a number: they give cars and a track, or change the race ([its page](engines/nfs/games/nfs2se/systems/achievements.md#cheats)). Each one that does something drops the session |
| `stvef` | Single player's commands, given by a key bound to one, and its makers' settings ([its page](engines/idtech3/games/stvef/systems/achievements.md#cheats)). They do nothing in a fair session |
| `stgenerations` | Two names for a saved game, which Reluva's engine doesn't have ([its page](engines/stgenerations/systems/achievements.md#cheats)). Its own `story` and `combat` settings work from `reluva.ini` in any build, so they are refused |
| `shmummy` | Keys that skip level 2's slider puzzle and level 4's start, and a hot spot that solves part of level 5's grid ([its page](engines/phoenixvr/games/shmummy/systems/achievements.md#cheats)). They do nothing in a fair session |
| `ds9fallen` | Commands given by a key bound to one, F8 (which skips a level) among them, a console, and settings ([its page](engines/unreal/games/ds9fallen/systems/achievements.md#cheats)). They do nothing in a fair session |
| `clue` | A command-line word that makes every roll a six, which Reluva's engine doesn't have ([its page](engines/clue/systems/achievements.md#cheats)) |
| `yahtzee` | None found ([its page](engines/yahtzee/systems/achievements.md#cheats)). A match loaded from a save earns nothing, as it could be loaded until the dice were kind |
| `jinx` | None found ([its page](engines/scoobydoo/games/jinx/systems/achievements.md#cheats)). Its makers' `Scooby.ini`, and Reluva's settings for it, can name the culprit, so they are refused |
| `legoalphateam` | A password that turns on its makers' Puzzle Editor, which can't be typed in a fair session, and settings of theirs in `Config.txt`, which are refused ([its page](engines/netimmerse/games/legoalphateam/systems/achievements.md#cheats)) |
| `legoisland` | A word that turns on its makers' keys, `OGEL`, and three keys of theirs that work without it ([its page](engines/legoisland/systems/achievements.md#cheats)). They do nothing in a fair session |
| `jk` | 18 words typed in play, which do nothing in a fair session, and its makers' menus, which *Level Select* and `commandline` open and so are refused ([its page](engines/sith/games/jk/systems/achievements.md#cheats)) |
| `mots` | Sixteen words typed in play, which do nothing in a fair session, and its makers' menus, which *Level Select* and `commandline` open and so are refused ([its page](engines/sith/games/mots/systems/achievements.md#cheats)) |
| `mm2` | None found, but its program is encrypted and can't be read ([its page](engines/age/games/mm2/systems/achievements.md#cheats)). **U** in Reluva's menus for it opens every race and car, and does nothing in a fair session |

### Game files

Fair play needs the files that decide how a game plays to be a known
release's, by hash: programs, scripts, levels, rules.
[Verify Game Files](launcher-integration.md#verify-game-files) isn't
enough by itself. It accepts a release it doesn't know, checking only that
the files are there, and some of its tests only read an archive through.
Each game gets a list of these files for each release its set names, made
from the game itself. A changed file can be put where it is read before the
right one, or a needed one taken away, so the files are looked up as the
engine does and counted, not only hashed one by one.

| Game | Release | Where the list is |
|---|---|---|
| `nfs3` | Classics (US), with or without the CD's Voodoo3 patch | [achievements.md](engines/nfs/games/nfs3/systems/achievements.md#the-files-that-decide-how-the-game-plays) |
| `nfs2se` | US CD, and an install from it | [achievements.md](engines/nfs/games/nfs2se/systems/achievements.md#the-files-that-decide-how-the-game-plays) |
| `ds9harbinger` | English (DOS), both CDs | [discs.md](engines/stharbinger/formats/discs.md#the-files-that-decide-how-the-game-plays) |
| `motoe` | English 1.0 | [achievements.md](engines/awe/games/motoe/systems/achievements.md#the-files-that-decide-how-the-game-plays) |
| `attwn` | English | [achievements.md](engines/awe/games/attwn/systems/achievements.md#the-files-that-decide-how-the-game-plays) |
| `shmummy` | English | [achievements.md](engines/phoenixvr/games/shmummy/systems/achievements.md#the-files-that-decide-how-the-game-plays) |
| `stgenerations` | English, 2 CDs | [achievements.md](engines/stgenerations/systems/achievements.md#the-files-that-decide-how-the-game-plays) |
| `clue` | 2.0, US and UK, and 2.2 | [achievements.md](engines/clue/systems/achievements.md#the-files-that-decide-how-the-game-plays) |
| `yahtzee` | English, French and German CD editions | [achievements.md](engines/yahtzee/systems/achievements.md#the-files-that-decide-how-the-game-plays) |
| `jinx` | English CD | [achievements.md](engines/scoobydoo/games/jinx/systems/achievements.md#the-files-that-decide-how-the-game-plays) |
| `legoalphateam` | English CD, installed | [achievements.md](engines/netimmerse/games/legoalphateam/systems/achievements.md#the-files-that-decide-how-the-game-plays) |
| `legoisland` | English 1.0, imported from its CD | [achievements.md](engines/legoisland/systems/achievements.md#the-files-that-decide-how-the-game-plays) |
| `jk` | US 1.0, its install or an import from its CDs | [achievements.md](engines/sith/games/jk/systems/achievements.md#the-files-that-decide-how-the-game-plays) |
| `mots` | US 1.0, its install or an import from its CD | [achievements.md](engines/sith/games/mots/systems/achievements.md#the-files-that-decide-how-the-game-plays) |
| `stvef` | 1.2, with or without the Expansion Pack | [achievements.md](engines/idtech3/games/stvef/systems/achievements.md#the-files-that-decide-how-the-game-plays) |
| `ds9fallen` | English | [achievements.md](engines/unreal/games/ds9fallen/systems/achievements.md#the-files-that-decide-how-the-game-plays) |
| `mm2` | English | [achievements.md](engines/age/games/mm2/systems/achievements.md#the-files-that-decide-how-the-game-plays) |

Hashing a large game takes time, so a result can be kept with each file's
size and time. That is a convenience a player could fool, like the rest of
what is on their computer.

### Saved games

A save made after cheating, loaded in a fair session, would undo the rest.
A game run in the emulator loads its saves itself, and Reluva can't know
from every format how one was made. So fair and casual sessions **keep
separate save folders**, which needs nothing from the save's format:

- A fair session gets a `GameTarget::savePath` of its own, with only what
  fair sessions wrote. Settings a game keeps there start afresh too.
- What was won in the game's own install, before it was added to Reluva, is
  kept from a fair session as well (`x86::Win32Process::Drive::leftOut`).
- When a session drops to casual, the fair folder is copied before the
  game goes on. When it ends, what the game wrote since goes to a casual
  folder and the copy goes back as the fair one. A mark on disk lets the
  next start finish this after a crash.
- If the copy can't be made, the fair saves all become casual.
- Saves from before, restored backups and imported ones are casual.
  Restoring a backup leaves the fair saves as they are. A
  fair folder edited by hand isn't detected: hashes kept beside it would
  only tell of damage.
- The rules on [data safety](gameplay-integration.md#stage-7-launcher-additions-and-data-safety-rules-and-decisions)
  hold: no save is deleted, and a failure leaves what was there.

An achievement that counts over more than one sitting would need its count
saved with the game's progress. Sets don't have them: conditions are on the
game's state alone.

## The launcher and the display

- **In the game's details:** whether it has achievements, or why not; in
  *More...*, the list of them, locked and unlocked, fair or casual.
- **Before starting it:** the choice of fair or casual, beside the list,
  with every reason it can't be fair at once.
- **While playing:** a message for the session's kind, each unlock, and a
  drop to casual with its reason. It is drawn by the backend over the
  picture, so an engine does nothing for it. Screenshots leave it in.

### Privacy, with RetroAchievements

Reluva's own achievements stay on the player's computer. With RA added:

- The password is sent once and never stored; RA's login token is.
- The token stays out of diagnostic reports, logs, backups and library
  exports. A report lists a game's merged settings, leaving out keys by
  their prefix (`src/gui/launcher_maintenance.cpp`), so the token is kept
  in a file of its own, not in `reluva.ini`.
- Signed in, Reluva sends RA what its library needs: the account, the
  game's hash, unlocks and, as RA has it, what is being played. The
  launcher says so before the first sign-in. RA asks an approved client to
  publish a privacy policy.
- Requests name Reluva and its version, never another client.

## Testing

- **The core** has `common.unit.achievements`: a set's text and its errors,
  earning, fair to casual and never back, a store that can't save.
- **Fair play:** each refusal and its reason; saves kept apart, through a
  drop, a crash and a full disk.
- **RA's side,** if added, against recorded replies: sign-in, a refused
  token, a lost connection, unlocks kept and sent later.
- **Each game:** its facts, on data the tests make; a
  test that every listed cheat drops the session, with the game's own
  files where it needs them.
- **Every game** offers achievements or gives a reason, as the
  *capability reasons* test does for the rest.
- **By hand:** each achievement earned once, on each release its set
  names, and recorded in the game's `TESTING.md`.

## Phases

Each is useful without the next, and only the last needs anything of RA.

1. **The core:** sets, sessions and unlocks. Built.
2. **Seeing them:** the engine's hook, sets built into the program, the
   message over the game and the list in the launcher. Built, and tried on
   the testbed.
3. **Fair play:** the refusals and separate saves. Built, and tried on the
   testbed.
4. **The pilot games:** `nfs3` (in the emulator, with its cheats known) and
   `ds9harbinger` (rewritten), each with its file list and cheats. They
   test both ways of finding facts. Both games' lists, cheats and facts
   are done, and their sets are first ones
   ([nfs3](engines/nfs/games/nfs3/systems/achievements.md),
   [ds9harbinger](engines/stharbinger/systems/achievements.md)).
5. **More games,** each with its cheats looked for, its files listed and
   its set tested. Begun with `motoe`, `attwn`, `shmummy`,
   `stgenerations`, `clue`, `stvef`, `ds9fallen` and `mm2` (rewritten), and
   `nfs2se`, `yahtzee`, `jinx`, `legoalphateam`, `legoisland`, `jk` and
   `mots` (in the emulator), which have first sets
   ([motoe](engines/awe/games/motoe/systems/achievements.md),
   [attwn](engines/awe/games/attwn/systems/achievements.md),
   [shmummy](engines/phoenixvr/games/shmummy/systems/achievements.md),
   [stgenerations](engines/stgenerations/systems/achievements.md),
   [clue](engines/clue/systems/achievements.md),
   [nfs2se](engines/nfs/games/nfs2se/systems/achievements.md),
   [yahtzee](engines/yahtzee/systems/achievements.md),
   [jinx](engines/scoobydoo/games/jinx/systems/achievements.md),
   [legoalphateam](engines/netimmerse/games/legoalphateam/systems/achievements.md),
   [legoisland](engines/legoisland/systems/achievements.md),
   [jk](engines/sith/games/jk/systems/achievements.md),
   [mots](engines/sith/games/mots/systems/achievements.md),
   [stvef](engines/idtech3/games/stvef/systems/achievements.md),
   [ds9fallen](engines/unreal/games/ds9fallen/systems/achievements.md),
   [mm2](engines/age/games/mm2/systems/achievements.md)).
6. **RA, if it agrees:** casual mode for games with a set there, then its
   hardcore mode, after its list of requirements and an application.

## Decisions to take

- **The first sets.** None has been earned by a person playing yet, so
  they aren't final until they have.
- **Whether a fair session needs the original's controls,** or any the
  player binds. This design allows any.

[consoles]: https://raw.githubusercontent.com/RetroAchievements/rcheevos/master/include/rc_consoles.h
[consoleinfo]: https://raw.githubusercontent.com/RetroAchievements/rcheevos/master/src/rcheevos/consoleinfo.c
[unsupported]: https://docs.retroachievements.org/developer-docs/unsupported-emulators-and-cores.html
[recomps]: https://docs.retroachievements.org/general/recomps-and-decomps
[hardcore]: https://docs.retroachievements.org/general/hardcore-compliance-requirements
