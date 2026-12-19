# The Mystery of the Mummy: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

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

## Seen running, not traced in the code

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
  `install=2` in `sh.ini` means isn't known. Run, the original read
  only `data\EN\msgs.txt` from the CD up to level 1's hall, where the
  install's copy is empty
  ([research/running.md](research/running.md#what-was-seen)). Settled by
  playing the imported game through without the CD
  ([game-files.md](systems/game-files.md#the-cd-and-the-install)).
- **Hot spots are yaw and pitch ranges, in radians.** From their values
  and the scripts' tests; settled once the panorama is drawn with them
  ([tst.md](formats/tst.md)).

## Guessed

None.

## Settled

How each was settled is in [research/running.md](research/running.md):
`game.exe` run in Reluva's x86 emulator.

- **A saved game's layout** (2026-12-19). A save made by the original
  in level 1 and one by Reluva are the same to the byte but for what the
  game leaves unset, its own folder and the time; each loads in the other
  to the same place ([save.md](formats/save.md)).
- **The boxes that ask** (2026-12-19). The box to leave drawn over the
  panel, as Reluva draws it, the same at every pixel; the box to load a
  game, and OK loading it ([menus.md](systems/menus.md)). The box to save
  over a game wasn't opened.
- **A saved game's picture** (2026-12-19). Made smaller by averaging
  blocks (0x435ce0), as Reluva does; blended with the menu and captioned
  the same at every pixel ([saves.md](systems/saves.md)).
