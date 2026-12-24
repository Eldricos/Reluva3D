# Known differences from the original (Star Trek: New Worlds)

The single-player campaign plays from the game's front end; the data
viewer (`reluva-viewer`) shows the game's data
([README](README.md#where-it-stands)).
These are the differences known so far.

## By choice

- **The mission scripts are Reluva's own.** The original keeps its
  missions' logic in `STNW.exe`; Reluva's scripts are written from what the
  recordings showed. Their messages are Reluva's own words for what the
  game's messages say; the objectives and fail conditions are the game's
  own strings ([mission-scripts.md](mission-scripts.md)).
- **The build menu is a numbered list,** not the game's row of buttons
  ([game.md](game.md#controls)).
- **`game.ini` is kept in Reluva's saves folder,** not the install: the
  campaign's progress and Game Options' screen size are written there.
  Until there is one, the install's own `game.ini` is read as the game
  came.
- **The game's mouse cursors are the system's pointer,** given the game's
  pictures, rather than drawn into its frames: they look the same and
  follow the mouse at the display's own rate. Over the bars round the
  game's picture the system's own arrow shows.
- **Pause and losing the focus are Reluva's.** The game freezes a mission
  when its window loses the focus; in Reluva the launcher's pause does it
  (sound, time and held keys with it), as its display settings say, and
  its Pause key is Pause/Break.

## Not yet as the original

- **Not modelled yet:** the playbook (a double click with units selected),
  selecting buildings, units defending themselves, and units building: a
  building goes up by itself once placed ([game.md](game.md#controls)).
- **Figures the recordings can't give are placeholders:** speeds, camera
  distances, build times, costs, power, mining, crew growth and more. The
  full list, with where each value came from, is in
  [game.md](game.md#placeholders).
- **Not scripted:** where the starting colonies, units and enemies are, the
  timing of attacks, how close "approach" is, and exact amounts. R8 has no
  script, as it has no recording. Where a Romulan recording's beat had no
  event of its own, the script uses a timer
  ([mission-scripts.md](mission-scripts.md#how-far-they-go)).
- **The starting colonies are approximations,** placed where the recordings
  put them ([colony.md](colony.md)).

## Additions outside the game

- **The data viewer** (`reluva-viewer`): pages for the game's missions, models, maps, sounds,
  strings and fonts, with their own keys ([README](README.md#using-it)).
- **Game Controls:** the launcher can move any of the game's keys, mouse
  buttons and wheel turns, in its menus, movies, a mission's briefing and
  play, to other keys, buttons or a controller. The game has no key
  settings of its own. Two of its controls, Ctrl with the left or right
  button (zoom at the pointer), have nothing listed until bound.
