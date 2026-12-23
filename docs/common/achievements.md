# Achievements

## What it is

Reluva's own achievements, which need no network, account or outside
library. In `src/common/achievements.cpp`, for any engine:

- `parseSet` reads a game's set of achievements from its text;
- `Session` judges it while the game runs, and knows whether the game is
  still played fairly;
- `UnlockStore` keeps what was earned.

The whole design, with what is still to be built, is in
[achievements.md](../achievements.md).

## What Reluva supports

- **Sets** in the format below, tested on facts the engine gives by name.
- **Fair and casual play.** A fair session can become casual, with a
  reason, and never fair again. Each achievement can be earned both ways,
  and the two are kept apart.
- **Unlocks that survive** a failed save (kept, and written with the next)
  and another copy of Reluva saving to the same file.

Not there yet: a launcher list, messages over the game, sets built into
the program, and any engine that uses it. No game has achievements so far.

## The format

A set is text in UTF-8. A line starting with `#` is a comment.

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
release to another. The set is the same for all of them.

### A session

- The engine calls `tick()` after each step of the game's simulation. The
  session asks for each fact the set uses, once.
- A fact with no value meets no condition, and `becomes` and `reaches`
  start afresh once it has one again.
- `interrupt()` starts them all afresh: for a saved game loaded, whose
  changes aren't the player's doing.
- `becomeCasual(reason)` goes before the tick that could reward what broke
  fair play.
- All of it, the listener too, is on the thread that owns the game's state.

### What was earned

One file for every game, in the form of `reluva.ini`: a section for each
game (`[<engine>/<game id>]`), and in it `<id>.fair` or `<id>.casual`, with
the Unix time it was first earned.

## Sources and checks

- **Where the facts come from:** the format and the rules are Reluva's own.
- **How it was checked:** the `common.unit.achievements` tests, on a
  made-up game.
- **Confidence:** confirmed.

## Used by

No engine yet.
