# The Mystery of the Mummy: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **A saved game's layout.** Read from game.exe's writer and reader,
  checked against each other; no save made by the original has been read
  ([save.md](formats/save.md)). Settled by loading one in Reluva.
- **The puzzles, the gauge and the timers.** Read from game.exe's
  commands and its frame's hook; in Reluva, level 3's puzzles played
  through and the gauge's pictures seen, from a save edited by hand
  ([puzzles.md](systems/puzzles.md), [timers.md](systems/timers.md)).
  Settled by playing level 3's divan and level 4's bomb in the original.
- **The special items' callbacks.** Read from game.exe's code; in Reluva,
  level 2's parcel opened, and level 3's torch made and its oil lamp
  ([items.md](systems/items.md)). Settled by doing the same in the
  original.
- **Level 5's picture grid.** Read from game.exe's code; in Reluva,
  solved in level 5 without a window
  ([puzzles.md](systems/puzzles.md#the-griddlers)). Settled by solving it
  in the original, and with the cheat's hot spot at its top right.
- **Where `Play_Sound` finds its file.** Read from game.exe's code: the
  working folder a level's start sets, the level's
  ([sound.md](systems/sound.md)). Settled by hearing level 5's lamp lit
  in the original.
- **The jump keys.** Read from game.exe's code; only seen in Reluva
  ([interpreter.md](systems/interpreter.md#the-commands-that-end-the-lines)).
  Settled by pressing `A` in level 2's slider in the original.
- **Level 4's letters' board and the listeners.** Read from game.exe's
  code; in Reluva, level 4 played through without a window
  ([puzzles.md](systems/puzzles.md#the-letters-board),
  [timers.md](systems/timers.md#the-listeners)). Settled by spelling the
  sentence in the original, and by its animations' events coming one a
  frame.
- **The boxes that ask.** Read from game.exe's code; in Reluva, the box
  to leave seen, and the loading and saving menus' in the unit tests;
  none is in the recordings. Where the box is drawn among the screen's
  sprites wasn't worked out, so Reluva draws it over the panel
  ([menus.md](systems/menus.md#open-questions)). Settled by leaving, and
  by saving over a game, in the original.

## Seen running, not traced in the code

- **The panorama's zoom.** The recordings of the original show every
  level's first view at a zoom of about 82.5°, where game.exe's code
  starts at 85° and nothing found changes it; Reluva keeps 85°
  ([panorama.md](systems/panorama.md#open-questions)). The recordings
  are of another release (Wanadoo's, by its logos and credits). Settled
  by the original run on this release, its first view captured.

- **A panorama's faces: four sides, the ceiling, the floor.** Seen in the
  decoded pictures; which side faces which way, and how the ceiling and
  floor are turned, is settled when the panorama is drawn
  ([vr.md](formats/vr.md#a-panoramas-faces)).

## Inferred

- **A message's count is the column a saved game keeps.** The save
  writes each message's second column and `Load_Context` writes it back
  (0x410007, 0x42e270); that it's the count `display_message` counts down
  is read from both, not seen in a save ([text.md](formats/text.md#behaviour)).
- **An install needs nothing from the CD.** An install holds all five
  levels, so the import copies the game's folder and nothing else; what
  `install=2` in `sh.ini` means isn't known. Settled by playing the
  imported game through without the CD
  ([game-files.md](systems/game-files.md#the-cd-and-the-install)).
- **Hot spots are yaw and pitch ranges, in radians.** From their values
  and the scripts' tests; settled once the panorama is drawn with them
  ([tst.md](formats/tst.md)).

## Guessed

- **A saved game's picture is the screen a pixel taken for each, the
  pointer on it.** How 0x40b910 makes it smaller wasn't read. Settled by
  a save from the original ([saves.md](systems/saves.md#in-reluva)).

## Settled

None yet.
