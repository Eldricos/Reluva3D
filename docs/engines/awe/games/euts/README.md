# Evil Under the Sun

Game id `euts`, on the [AWE engine](../../README.md); its own code is in
`src/engines/awe/euts/`.

## Releases

| Release | Recognised by | State |
|---|---|---|
| English retail, three CDs (`euts.exe`, 27 September 2007) | `euts.exe` and `Text/itemlist.txt` | Playable from a new game to the credits |
| English with patch 1 (January 2008; `euts.exe` 5 December 2007) | its `euts.exe` and the same `Text/itemlist.txt` | The retail release's files but the executable, so as the retail ([systems/releases.md](systems/releases.md)) |
| Any other | the same files, whatever their contents | as the English, untried |

## Where it stands

Phases 1 to 5 of [PLAN.md](PLAN.md) are done: the game is recognised,
imported from its three CDs, and every file is read as the game reads
it: the Granny 2.7 models and animations
([../../formats/gr2.md](../../formats/gr2.md#granny-27-evil-under-the-sun)),
the movies, sounds, pictures and text, and all 355 scenes
([formats/ac3.md](formats/ac3.md)), which the data viewer draws at
1024×768 with their characters. It's Orient Express's code grown on;
phase 3 put what differs from it in the game's table: its dialogue
tables, manager, box and script words
([systems/dialogue.md](systems/dialogue.md)), its characters' heads,
eyes, faces, poses and animation layers
([systems/characters.md](systems/characters.md)), its idles, its
path-finder, its fonts, its movies' colours and timed showings. Phase 4
added its own systems: the drop-down, the inventory, notebook and
scrapbook, the suspects' cards, the chemist's tests, the puzzles and the
menus. In phase 5 the game is played from a new game to the credits, by
the mouse and by the hand, in the game-files test
([TESTING.md](TESTING.md)), and set against a longplay of the
original: the same movies in the same acts, the opening to the second.
Played in a window, every frame drawn, it reaches the credits, and the
launcher starts it at its main menu.

## Using it

Add the installed game's folder (the one holding `euts.exe`) in the
launcher, or import it from the CDs: the first, then *Add other
disc...* for each of the other two.

- **The game:** playable: the launcher starts it at its main menu. What
  it does otherwise than the original is in
  [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md).
- **The data viewer:** `reluva-viewer <entry>` or `reluva-viewer <game
  folder>`: its scenes, pictures, text, sounds and movies.

## This folder

| Page | What's in it |
|---|---|
| This page | Where it stands |
| [PLAN.md](PLAN.md) | The survey, the phases, the decisions |
| [formats/ac3.md](formats/ac3.md) | The scene files |
| [systems/dialogue.md](systems/dialogue.md) | The dialogue tables, `talk`, `act`, `shuffle` |
| [systems/characters.md](systems/characters.md) | Heads, eyes, faces, poses, `anim` |
| [systems/interface.md](systems/interface.md) | Fonts and cursors |
| [systems/acts.md](systems/acts.md) | Acts, their end, `eventsleft`, the loading screen |
| [systems/dropdown.md](systems/dropdown.md) | The drop-down along the top, `topmenu`, the stopwatch |
| [systems/inventory.md](systems/inventory.md) | The inventory, examine and the notebook, `notevalid` |
| [systems/chemistry.md](systems/chemistry.md) | The chemist's tests: the tubes, the book's chapters |
| [systems/puzzles.md](systems/puzzles.md) | The other puzzle screens: the telephone, the sea tractor, the letter, the ring box |
| [systems/timeline.md](systems/timeline.md) | The timeline: the map's pins, the clock, `map_time` |
| [systems/fingerboard.md](systems/fingerboard.md) | The Finger of Suspicion: the suspects' cards, Poirot's actions, `fosvalid` |
| [systems/footprints.md](systems/footprints.md) | Footprints: Orient Express's, left unused; the tracks at Smuggler's End |
| [systems/saves.md](systems/saves.md) | Saved games, the save and load screens |
| [systems/menus.md](systems/menus.md) | The main and in-game menus, the options screen, the settings |
| [systems/developers.md](systems/developers.md) | The developers' mode: the code's box, the frame rate, the lists |
| [systems/releases.md](systems/releases.md) | The releases, and what patch 1 changes |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | Where Reluva knowingly differs from the original |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been confirmed against the original |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was worked out, and the tools |

What the three games share is on the engine's pages
([../../README.md](../../README.md)) and Orient Express's
([../motoe/README.md](../motoe/README.md)), whose code this game's grew
from.

## Terms

- **Hastings, Poirot:** the player is Hastings, in 1940, replaying
  Poirot's case as Poirot ([PLAN.md](PLAN.md#what-the-survey-found)).
