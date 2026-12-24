# And Then There Were None: achievements

> **Status:** partial · **Code:** `src/engines/awe/attwn/progress.*`, `src/engines/awe/game/progress.*`, `src/engines/awe/game/play_files.*`, `src/engines/awe/achievements/attwn.ini` · **Checked against:** `ac.exe`, the game's scenes and text (English), played in Reluva · **Confidence:** from the code (the game's own scripts, and `ac.exe`) unless marked

## Overview

What Reluva's engine tells of the player's progress, for
[Reluva's own achievements](../../../../../common/achievements.md). The game
has none itself, and keeps no score. This page gives the story away.

## How it works

The game keeps its story in tags and items, all of them in its saved games
([saves.md](saves.md)). Every fact is read from those, so a loaded game has
the same facts as when it was saved. A tag taken off by `removetag` is gone,
so those of the machines follow what is in them now.

### The facts

| Fact | From | What it is |
|---|---|---|
| `story.act` | the act | Ten times its number, plus its letter: 11 is 1A, 102 is 10B |
| `story.finished` | tags `projector_moviehello`, `projector_bulb`, `projector_moviehome`, `screenup` | 1 in act 10B once the projector is ready for the last film ([below](#the-end)) |
| `story.lombard-saved` | tag `9a_lombardsaved` | 1 once Lombard has been warned in time |
| `story.vera-saved` | tag `10a_verasaved` | 1 once the marble chunk has been used in Vera's room |
| `guests.gifts` | tags `suspicion_<who>` | How many of Armstrong (the honey), Miss Brent (the juice), Mackenzie (the bear's head stick) and Wargrave (the pipe) have had what they want, 0 to 4. Nothing else in the scripts raises these four's |
| `guests.keyholes` | tags `keyhole_lombard`, `keyhole_mac`, `keyholearmstrong` | How many of the three scenes behind bedroom doors have been watched: two in 1B, Armstrong's in 5A |
| `evidence.rhyme` | tag `rhyme` | 1 once the rhyme over the parlour's fireplace is in the journal |
| `evidence.invitations` | nine `read_...` tags | How many have been read: the letters of Armstrong, Blore, Brent, Lombard, Mackenzie, Rogers, Vera and Wargrave, and Marston's telegram. Rogers's second letter, of the delay, is not one |
| `evidence.books` | seven `read_book...` tags | How many of the seven books in the journal's Books page. *Wargrave on Justice* (`bookwarjust`) has no entry there, and Blore's notebook is no book of the library |
| `evidence.cards` | items | How many of the six cards with a saying on them have been found |
| `evidence.telegram` | tag `read_decodedmessage` | 1 once Marston's message has been decoded and read |
| `evidence.fingerprints` | tags `compare_brent`, `compare_marston`, `compare_rogers` | How many of the three pairs of prints have been compared ([inventory.md](inventory.md)) |
| `puzzle.bookcase`, `puzzle.safe`, `puzzle.deposit-boxes` | tags `bookcasesolved`, `safecombodone`, `depositboxsolved` | 1 once solved ([puzzles.md](puzzles.md)) |
| `machine.parlor-radio` | `test parlorradio` | 1 while the parlour's radio plays: its three valves, its wire and its switch |
| `machine.safe-radio` | tag `owenswarning` | 1 once the safe room's radio has been heard |
| `machine.gramophone` | tags `gramophone_...` | 1 with the record's other side on ([inventory.md](inventory.md#examine)), both valves in and the needle down |
| `machine.projector` | tag `projector_bulb` | 1 with a bulb in it |
| `machine.apple-press` | items `juiceglass`, `ciderglass` | How many of the two have been pressed, 0 to 2 |
| `machine.generator` | tag `generatorfixed` | 1 once it runs again in 6C |
| `island.bees` | tag `smokerused` | 1 once the lit smoker has been used on the hive |
| `island.goats` | tag `thicketgone` | 1 once the goats have eaten the thicket |
| `island.beacon` | item `homingbeacon` | 1 once it has been picked up, by gliding from the ship rock. That can be done before chapter 5's end; if it isn't, 5C is there for it, and ends no other way |

What the machines need is in [script.md](script.md#the-machines).

### The end

The last film runs the line `movie clip-hello, movie credits, reset, scene
mainmenu01` (`0x40e863`). `reset` empties the story, so once the credits are
over nothing tells of it. `story.finished` is therefore 1 as soon as only the
projector's switch is left: the last film in, the home movie out, a bulb, and
the screen pulled down.

### Cheats

| What | Does |
|---|---|
| Ctrl+Shift with a digit or A to H, in the main menu | Set the chapter (`0x41706a`, 0 for the tenth) and the act (`0x41708b`) a new game starts at. No code is asked for. New Game's `act` names none, so it keeps them |

`ac.exe` also has the leavings of a debug mode, none of which can be
reached:

- **The condition `debug`** never holds (`0x40a4db`, answered at
  `0x40ab53`). Four hotspots wait for it: two named `CHEAT`, which cross the
  goat pen and the protected cove, one that gives batteries by the main
  stair and one that gives a sailor boy at the projector.
- **A list of every tag and value** on the screen (`0x415ef0`). Its two
  switches are only ever cleared (`0x415531`, and at each key let go,
  `0x416e60`).

The S key turns over a switch of the scene page's (`0x41714e`) that starts
at 1. Reluva doesn't have it. What it does was not traced.

## In Reluva

- **When:** at the end of each update of the scene page, as
  [Orient Express's](../../motoe/systems/achievements.md#in-reluva) are.
  Loading or starting a game interrupts the session, so what a save holds
  earns nothing.
- **Cheats:** Reluva has no such keys in the main menu, and `debug` never
  holds. Nothing in the game can end fair play.
- **The set** is `attwn.ini`, 25 achievements. Those that give the story
  away keep their descriptions hidden until they're earned.
- `reluva-tool awe game-run <install> -play <route> -progress` plays a route
  and prints the facts as they change and the achievements earned.

### The files that decide how the game plays

A fair session needs these as a known release has them
(`game/play_files.cpp`; `reluva-tool awe play-files <install>` prints a
digest of each kind). A file added or missing counts too.

| Kind | Files |
|---|---|
| Scenes | Every `.ac1` in `Locations`, `Cutscenes` and `Interface/Scenes`: 537 |
| Story text | Every `.act` in `Text` and `Dialogue`, as it's read, unscrambled and by its ordinary name: 479 |

The one release known is the English one. A translation made by players
changes the text files, so it is refused.

## Sources and checks

- **Where the facts come from:** the scripts in the game's scenes,
  chapters and tables, which set the tags, and those `ac.exe` sets
  itself (`read_...`, `compare_...`, `suspicion_...`); the cheats and
  what's left of the debug mode, from `ac.exe`, disassembled.
- **How it was checked:** the `awe.unit.progress` tests, on a made-up
  game; and the `play-files` and `progress` steps of the
  [game-files test](../TESTING.md#the-game-files-test-with-your-own-copy-of-the-game),
  the route's achievements the same when it's saved and loaded after every
  action. In December 2026 a route with detours for what the search leaves
  out earned all 25 in one game, to the credits, both ways. In Reluva
  itself, a fair session earned `childish-verse` by the mouse, the
  original's cheat keys pressed first in the main menu did nothing, and a
  copy with one letter of a script changed was refused.
- **Confidence:** from the code.

## Open questions

- No person has earned the set by playing yet.
- What the S key's switch does in the original.
- The journal's two entries about the films ask for the tags `watch_bbc`
  and `watch_homemovies`, which neither the scripts nor `ac.exe` set, so
  watching them can't be a fact. Whether the entries ever show in the
  original wasn't seen.
