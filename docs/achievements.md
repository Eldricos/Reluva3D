# Achievements: design

> **Status:** proposed; none of it is built. The rules of
> RetroAchievements quoted here were read in December 2026.

How Reluva could give its games achievements, through
[RetroAchievements](https://retroachievements.org) (RA below) where its
rules allow, and how an achievement is kept to fair play.

## Goals

- Achievements for every game Reluva supports, one game at a time: a game
  without them says why, as with [Continue Game](launcher-integration.md#continue-game).
- An achievement counts as earned only in **fair play**: no cheats, debug
  features, altered game files or changed speed.
- The launcher and the engines don't depend on RA: sets of Reluva's own
  work without an account or a network.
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

These decide how much of the RA part can be built. They go to `RAdmin`, by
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
engine ──state, ticks, fair play reports──> achievement service ──> display
                                                  │
                                    ┌─────────────┴─────────────┐
                              Reluva's own sets          RetroAchievements
                              (no network)               (HTTPS, an account)
```

- **The service** is shared code. It owns the session: the set, the fair
  play state, the unlocks. Engines never see which backend is in use.
- **[rcheevos](https://github.com/RetroAchievements/rcheevos)** judges the
  triggers for both backends. It is C, under the MIT licence, and goes in
  `third_party/` at a fixed release with its licence and a README, as the
  others there do. It has two layers: `rc_runtime` judges triggers it is
  given, for Reluva's own sets; `rc_client` adds RA's login, sets and
  unlocks. It makes no network connections itself.
- **HTTPS** goes in a backend, behind an interface the tests can stand in
  for. Today libcurl is used only by the update checks
  (`src/gui/desktop_integration.cpp`) and is optional: a build without it
  has Reluva's own sets only, and the launcher says so.

### Reluva's own sets

A text file for each game, built into the program as
[game details](launcher-integration.md#game-details) are: a stable id,
title, description, points and trigger for each achievement. Triggers use
RA's syntax, so there is one way to write them and a set of ours could be
offered to RA later.

Titles, descriptions and badges are Reluva's own work. A game's pictures
and text aren't used ([CONTRIBUTING.md](../CONTRIBUTING.md)).

## What an engine provides

### Game state

rcheevos reads a flat range of addresses. What is behind it depends on how
the game runs:

| How it runs | Games | The state |
|---|---|---|
| The original program, in the x86 emulator | `jk`, `mots`, `nfs3`, `nfs2se`, `legoisland`, `legoalphateam`, `jinx`, `yahtzee` | The emulator's memory, read only (`src/emulation/x86/cpu.h`): one flat arena from address 0 |
| A rewritten engine | `ds9harbinger`, `stgenerations`, `clue`, `ds9fallen`, `mm2`, `motoe`, `attwn`, `shmummy` | A block of state the engine fills in |
| The game's own logic, in an engine of Reluva's | `stvef` | A block as above, filled from the game's code: a DLL in single player, a QVM in Holomatch |
| Not playable yet | `botf`, `newworlds` | None: the reason is shown |

- **From the emulator's memory,** an address holds for one release of a
  game. Each set names the releases it was made for, and others get none.
  Fixed addresses are preferred: what a game allocates may not land in the
  same place each run, and has to be followed from a fixed pointer.
- **From a rewritten engine,** the block is a contract. Its layout has a
  version and a page in the engine's docs; fields are added at the end,
  and never moved or given another meaning. It holds what the player did
  (the scene, the score, a mission finished), not how the engine works.
- **Reading never changes the game,** and nothing outside it can write
  through this interface.

### Ticks

The service judges the triggers once for each step of the game's
simulation, never for each frame shown: a trigger can count ticks, so a
faster display would otherwise change what it asks.

- The engine calls it from the thread that owns the game's state, between
  steps. Most games run in the emulator have a thread of their own.
- Each game's docs give its rate, and where in its loop the tick is.
- A paused game doesn't tick. RA's client still needs its idle call then,
  which the service makes.
- Network replies and the display are on other threads; they pass messages
  to the service, and never touch the game's state.

### The hook

`MetaEngine` declares what a game supports, in
`GameplayCapabilities`, with a reason where it doesn't. It is an *Offer or
explain* item of the [launcher checklist](launcher-integration.md#checklist),
added there when the hook is.

## Fair play

A session is **fair** or **casual**, chosen before the game starts and
shown as it does.

- Fair can become casual at any time, with the reason shown. Casual never
  becomes fair without starting the game again.
- Reluva's own sets keep both kinds of unlock, marked apart.
- With RA, fair play is its hardcore mode where Reluva is approved for it;
  otherwise only casual unlocks are sent, however the session is played.

What Reluva itself offers is **refused** in a fair session. What the game
does by itself, and Reluva can only notice, **drops** it to casual.

| What | Now | In a fair session |
|---|---|---|
| Debug keys, *Developer:* settings | Off in player builds (`RELUVA_DEVELOPER_KEYS=OFF`), else behind *Developer Mode* | A build that has them can't start one |
| The data viewer, `reluva-tool` (memory pokes, scripted input) | Programs of their own | They have no achievements |
| `RELUVA_...` environment variables that change a run | Read by some engines | Refused, but for those that only affect speed of emulation, as `RELUVA_NO_JIT` |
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
| `nfs3` | Bits of one value in memory, `0x6fd4fc` ([physics.md](engines/nfs/games/nfs3/systems/physics.md)) |
| `nfs2se` | Codes typed in the menus, checked at `0x404df4` ([host.md](engines/nfs/games/nfs2se/systems/host.md)); what they do isn't recorded |
| `stvef` | Single player starts with `sv_cheats` at 1, as set in `src/engines/idtech3/eliteforce/sp_game_host.cpp`, so that value alone can't tell whether a cheat was used |
| `stgenerations` | Two names for a saved game are noted as cheats in the [research notes](engines/stgenerations/research/frontend.md); whether Reluva's engine acts on them isn't checked |
| `shmummy` | A key that skips level 2's slider puzzle ([controls.md](engines/phoenixvr/games/shmummy/systems/controls.md)), and `Griddlers_Cheat` for level 5's ([puzzles.md](engines/phoenixvr/games/shmummy/systems/puzzles.md)) |
| The others | Not looked for |

### Game files

Fair play needs the files that decide how a game plays to be a known
release's, by hash: programs, scripts, levels, rules.
[Verify Game Files](launcher-integration.md#verify-game-files) isn't
enough by itself. It accepts a release it doesn't know, checking only that
the files are there, and some of its tests only read an archive through.
Each game gets a list of these files for each release its set names.

Hashing a large game takes time, so a result can be kept with each file's
size and time. That is a convenience a player could fool, like the rest of
what is on their computer.

### Saved games

A save made after cheating, loaded in a fair session, would undo the rest.
A game run in the emulator loads its saves itself, and Reluva can't know
from every format how one was made. So fair and casual sessions **keep
separate save folders**, which needs nothing from the save's format:

- A fair session gets a `GameTarget::savePath` of its own, with only what
  fair sessions wrote.
- When a session drops to casual, the fair folder is copied before the
  game goes on. When it ends, what the game wrote since goes to a casual
  folder and the copy goes back as the fair one. A mark on disk lets the
  next start finish this after a crash.
- Saves from before, restored backups and imported ones are casual. A
  fair folder edited by hand isn't detected: hashes kept beside it would
  only tell of damage.
- The rules on [data safety](gameplay-integration.md#stage-7-launcher-additions-and-data-safety-rules-and-decisions)
  hold: no save is deleted, and a failure leaves what was there.

A set's counts have to be saved with the game's progress if a trigger
spans more than one sitting. Sets avoid that at first: triggers are read
from the game's state alone.

## The launcher and the display

- **In the game's details:** its achievements, locked and unlocked, fair
  or casual, and why it has none.
- **Starting it:** the choice of fair or casual, with every reason it
  can't be fair listed at once.
- **While playing:** a message for the session's kind, each unlock, and a
  drop to casual with its reason. It is drawn by the backend over the
  picture, so an engine does nothing for it. Screenshots leave it in.
- **RA's account:** off until the player signs in.

### Privacy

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

- **The service,** without a network or a window: fair to casual, never
  back; each refusal and its reason; saves kept apart, through a drop, a
  crash and a full disk.
- **RA's side,** against recorded replies: sign-in, a refused token, a
  lost connection, unlocks kept and sent later.
- **Each game:** its state block or addresses, on data the tests make; a
  test that every listed cheat drops the session, with the game's own
  files where it needs them.
- **Every game** offers achievements or gives a reason, as the
  *capability reasons* test does for the rest.
- **By hand:** each achievement earned once, on each release its set
  names, and recorded in the game's `TESTING.md`.

## Phases

Each is useful without the next.

1. **Ask RA** the [questions above](#questions-for-retroachievements).
   Nothing in phases 2 to 4 waits for the answers.
2. **Fair play:** the session's two kinds, the refusals, separate saves,
   and the file lists and cheats of the two pilot games.
3. **The service, with Reluva's own sets,** for `nfs3` (in the emulator,
   with its cheats known) and `ds9harbinger` (rewritten, and the only DOS
   game). They test both kinds of state.
4. **More games,** each with its cheats looked for, its files listed and
   its set tested. The checklist item is added here.
5. **RA in casual mode,** for games with a set there.
6. **RA's hardcore mode,** if RA allows it for Reluva: its list of
   requirements gone through, then the application.

## Decisions to take

- **Harbinger as a pilot.** It hasn't been played on its discs in Reluva
  yet; `clue` could stand in for it, without being a DOS game.
- **Fair or casual by default,** once a game has both.
- **Whether a fair session needs the original's controls,** or any the
  player binds. This design allows any.

[consoles]: https://raw.githubusercontent.com/RetroAchievements/rcheevos/master/include/rc_consoles.h
[consoleinfo]: https://raw.githubusercontent.com/RetroAchievements/rcheevos/master/src/rcheevos/consoleinfo.c
[unsupported]: https://docs.retroachievements.org/developer-docs/unsupported-emulators-and-cores.html
[recomps]: https://docs.retroachievements.org/general/recomps-and-decomps
[hardcore]: https://docs.retroachievements.org/general/hardcore-compliance-requirements
