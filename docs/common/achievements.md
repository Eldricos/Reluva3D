# Achievements

## What it is

Reluva's own achievements, which need no network, account or outside
library. In `src/common/achievements.cpp`, for any engine:

- `parseSet` reads a game's set of achievements from its text;
- `Session` judges it while the game runs, and knows whether the game is
  still played fairly;
- `UnlockStore` keeps what was earned.

`src/common/play_files.h` tells whether the files that decide how a game
plays are a known release's.

In `src/engines/`, for the programs that run games:

- `achievement_sets.cpp` holds the sets built into the program;
- `achievement_run.cpp` starts a game's session, fair or casual, and tells
  the player what happens in it;
- `fair_saves.cpp` keeps fair play's saves apart.

The whole design, with what is still to be built, is in
[achievements.md](../achievements.md).

## What Reluva supports

- **Sets** in the format below, tested on facts the engine gives by name.
- **Fair and casual play.** A fair session can become casual, with a
  reason, and never fair again. Each achievement can be earned both ways,
  and the two are kept apart.
- **Unlocks that survive** a failed save (kept, and written with the next)
  and another copy of Reluva saving to the same file.
- **Seeing them:** a message over the game for each unlock, and the
  launcher's *Achievements* window (*More...*).

- **Refusing fair play,** with every reason: developer features in the
  build, `RELUVA_` environment variables, and what the game's engine gives.
- **Saves of their own** for fair sessions.

Seventeen games have achievements so far, first sets, and have been checked for
fair play: Harbinger (`ds9harbinger`,
[its page](../engines/stharbinger/systems/achievements.md)), Need for
Speed III (`nfs3`, [its page](../engines/nfs/games/nfs3/systems/achievements.md)),
Need for Speed II SE (`nfs2se`,
[its page](../engines/nfs/games/nfs2se/systems/achievements.md)),
Murder on the Orient Express (`motoe`,
[its page](../engines/awe/games/motoe/systems/achievements.md)), And Then
There Were None (`attwn`,
[its page](../engines/awe/games/attwn/systems/achievements.md)), The
Mystery of the Mummy (`shmummy`,
[its page](../engines/phoenixvr/games/shmummy/systems/achievements.md)),
Star Trek: Generations (`stgenerations`,
[its page](../engines/stgenerations/systems/achievements.md)), Clue
(`clue`, [its page](../engines/clue/systems/achievements.md)), Ultimate
Yahtzee (`yahtzee`, [its page](../engines/yahtzee/systems/achievements.md)),
Jinx at the Sphinx (`jinx`,
[its page](../engines/scoobydoo/games/jinx/systems/achievements.md)),
LEGO Alpha Team (`legoalphateam`,
[its page](../engines/netimmerse/games/legoalphateam/systems/achievements.md)),
LEGO Island (`legoisland`,
[its page](../engines/legoisland/systems/achievements.md)), Jedi Knight
(`jk`, [its page](../engines/sith/games/jk/systems/achievements.md)),
Mysteries of the Sith (`mots`, [its page](../engines/sith/games/mots/systems/achievements.md)),
Elite Force (`stvef`,
[its page](../engines/idtech3/games/stvef/systems/achievements.md)), The
Fallen (`ds9fallen`,
[its page](../engines/unreal/games/ds9fallen/systems/achievements.md)) and
Midtown Madness 2 (`mm2`,
[its page](../engines/age/games/mm2/systems/achievements.md)).
The testbed has a made-up set and a cheat, to try them with.

## The format

A set is text in UTF-8, built into the program from
`src/engines/<engine>/achievements/<game-id>.ini`. A line starting with `#`
is a comment.

```ini
[first-win]
title=First Win
description=Win a race
points=5
when=race.finished becomes 1 and race.place = 1
```

| Key | What |
|---|---|
| `[id]` | Lower-case letters, digits and hyphens. Unlocks are kept under it, so it never changes once players have the set |
| `title`, `description` | What the player reads: Reluva's own words, not the game's |
| `points` | A whole number, 0 or more |
| `hidden` | `1` keeps the description from the player until it's earned; optional |
| `when` | The conditions, joined by `and`, that all have to hold on one tick |

A condition is a fact, a test and a whole number, with spaces between:

| Test | Holds when the fact |
|---|---|
| `=`, `!=`, `<`, `<=`, `>`, `>=` | compares so with the number now |
| `becomes` | is the number now, and was something else a tick ago |
| `reaches` | is the number or more now, and was less a tick ago |

Every `when` needs a `becomes` or a `reaches`. Without one, a game that
starts with the conditions met, from a finished save, would earn it at
once. Anything else wrong, an unknown key among it, is an error that names
the line.

### Facts

A fact is something true of the game that a player would recognise, as a
whole number: `race.place`, `chapter`. Names are lower-case letters,
digits, dots and hyphens. The engine gives each one's value when asked,
or nothing while it has none. How it knows is its own business: a field of
its own, or an address in an emulated game's memory that differs from one
release to another. The set is the same for all of them. The engine lists
its facts in `GameplayCapabilities::achievementFacts`; a set may use no
others.

### A session

- The program makes it, and gives it to the engine as
  `GameTarget::achievements`: null for a game without a set.
- The engine calls `tick(facts)` after each step of the game's simulation.
  The session asks `facts` for each fact the set uses, once.
- A fact with no value meets no condition, and `becomes` and `reaches`
  start afresh once it has one again.
- `interrupt()` starts them all afresh: for a saved game loaded, whose
  changes aren't the player's doing.
- `becomeCasual(reason)` goes before the tick that could reward what broke
  fair play.
- All of it, the listener too, is on the thread that owns the game's state.

### Fair play

A session is fair when the game's `fair_play` setting is `1` (*Fair Play*,
in its *Achievements*) and nothing stands in the way.
`MetaEngine::fairPlayProblems` gives the game's own reasons. By default it
gives one, that the game hasn't been checked, so an engine overrides it
only once the game's cheats and files have been looked into.

| In the game's folder of saves | What |
|---|---|
| `fair-play/saves` | A fair session's `GameTarget::savePath` |
| `fair-play/before` | A copy of it from when fair play ended, until the session is over |
| `fair-play/open`, `dropped`, `partial` | Marks and a copy under way, for a session cut short |
| `from-fair-play-<number>` | What was saved after fair play ended |
| `fair-play-from-backup-<number>` | The fair saves of a backup that was restored |

- `becomeCasual(reason)` makes the copy before it returns, so the game has
  to be between writes.
- When the engine is gone, the folder in use is moved aside and the copy
  takes its place. After a crash, the next start does it. No save is
  deleted.
- One session at a time may use a game's folder.

### What was earned

One file for every game, `achievements.ini` beside `reluva.ini` and in the
same form: a section for each game (`[<engine>/<game id>]`), and in it
`<id>.fair` or `<id>.casual`, with the Unix time it was first earned.

### Messages

`System::showMessage(title, text)` shows a message over the picture, for
any part of Reluva, from any thread. The SDL backend shows each for 6
seconds, one after another, at the top of the picture and sized to it, in
2D and 3D. A game that shows no new picture has its last one shown again.
The time stops while the game is paused. Screenshots have the message in
them.

### The testbed's

`reluva-viewer testbed` earns made-up achievements from its own keys: Space
turns on its tone, C its cursor. K is its cheat, which does nothing else.
The viewer's launcher lists them under *Testbed Achievements...*, with the
choice of fair play. Fair play needs a build without developer features
(`-DRELUVA_DEVELOPER_KEYS=OFF`).

## Sources and checks

- **Where the facts come from:** the format and the rules are Reluva's own.
- **How it was checked:** the `common.unit.achievements` tests, on a
  made-up game; `common.unit.achievement_sets`, on every set built in, a
  run of the testbed, fair and casual, each refusal and the launcher's
  list; `common.unit.fair_saves`, on a session cut short in each state it
  can be; `common.unit.messages`, on the messages' order, time and box.
- **Confidence:** confirmed.

## Used by

The testbed, Harbinger, Need for Speed III, Need for Speed II SE, Murder on
the Orient Express, And Then There Were None, The Mystery of the Mummy,
Star Trek: Generations, Clue, Ultimate Yahtzee, Jinx at the Sphinx, LEGO
Alpha Team, LEGO Island, Jedi Knight, Mysteries of the Sith, Elite Force,
The Fallen and Midtown Madness 2.
Every other game says in the launcher why it has none.
