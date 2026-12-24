# Star Trek: New Worlds: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **The mission scripts are Reluva's own.** The original keeps its
  missions' logic in `STNW.exe` as script nodes; Reluva's scripts follow
  that logic in a format of their own. Their messages are Reluva's words
  for what the game's say; the objectives and fail conditions are the
  game's own strings, by id ([mission-scripts.md](systems/mission-scripts.md)).
- **`game.ini` is kept in Reluva's saves folder,** not the install: the
  campaign's progress and Game Options' screen size are written there.
  Until there is one, the install's own `game.ini` is read as the game
  came ([level.md](formats/level.md#gameini)).
- **The game's mouse cursors are the system's pointer,** given the game's
  pictures, rather than drawn into its frames: they look the same and
  follow the mouse at the display's own rate. Over the bars round the
  game's picture the system's own arrow shows
  ([interface.md](systems/interface.md#mouse-cursors)).
- **Pause and losing the focus are the launcher's.** The game freezes a
  mission when its window loses the focus; in Reluva the launcher's pause
  does it (sound, time and held keys with it), as its display settings
  say, and its Pause key is Pause/Break ([interface.md](systems/interface.md#keys)).
- **No CD check before a movie.** The game wants its movie to open for
  reading and not for writing; Reluva plays the movies from the game
  folder's `MOVIES` folder, or the folder itself ([media.md](formats/media.md#movies)).
- **Two routing rules are Reluva's:** a move sent again to the goal of the
  last keeps its shut crossings, and a building's own footprint closes its
  nodes with a ring round it. With the game's rules as traced, J3's Taubat
  tank and J4's Metar patrols are held for good
  ([movement.md](systems/movement.md#routes)).
- **The alpine water's teal tint near the camera** is left out: the
  exe has it, a recording shows none ([rendering.md](systems/rendering.md#environment-maps)).
- **The briefing's voice runs at its pitch and length.** The recordings'
  clips play 1.13 times as long; not followed ([briefings.md](systems/briefings.md#timing-and-text)).

## Bugs fixed

None yet.

## Not yet as the original

- **Multiplayer:** Multiplayer Setup is shown as the game shows it with no
  DirectPlay; hosting and joining aren't there ([front-end.md](systems/front-end.md)).
- **Some of each script can't be said yet:** each mission's script ends
  with what its format can't express ([mission-scripts.md](systems/mission-scripts.md)).
- **The burst's last pulse** and **the climb's end** are open conflicts
  between the code and the recordings
  ([research/traces-2026-11-13-to-20.md](research/traces-2026-11-13-to-20.md),
  [research/traces-2026-11-21.md](research/traces-2026-11-21.md)).
- **A cancelled site's refund** is its cost, as an aborted build order's;
  the game's refund isn't traced ([construction.md](systems/construction.md#in-reluva)).

## Additions outside the game

- **The data viewer** (`reluva-viewer`, and behind Tab on the main menu):
  pages for the game's missions, models, maps, textures, sounds, strings
  and fonts, with their own keys ([README](README.md#using-it)).
- **Game Controls:** the launcher can move any of the game's keys, mouse
  buttons and wheel turns, in its menus, movies, a mission's briefing and
  play, to other keys, buttons or a controller. The game has no key
  settings of its own. Two of its controls, Ctrl with the left or right
  button (zoom at the pointer), have nothing listed until bound.
- **Savestates** for the tests and headless runs, which the game hasn't
  ([saves.md](systems/saves.md)); the launcher offers no saves, as the
  game has none.
- **`reluva-tool newworlds`:** commands for the game's files and for
  playing missions headless ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-tools)).
