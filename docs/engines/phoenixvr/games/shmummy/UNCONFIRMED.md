# The Mystery of the Mummy: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **Level 3's torches burning out.** Read from game.exe's code; in
  Reluva, played from a save edited by hand
  ([timers.md](systems/timers.md#the-torches)). Settled by letting them
  burn out in the original.
- **Level 2's parcel and level 3's oil lamp.** Their callbacks read
  from game.exe's code; in Reluva, the parcel opened and the lamp made
  ([items.md](systems/items.md)). Settled by doing the same in the
  original.
- **Level 5's picture grid.** Read from game.exe's code; in Reluva,
  solved in level 5 without a window
  ([puzzles.md](systems/puzzles.md#the-griddlers)). Settled by solving it
  in the original, and with the cheat's hot spot at its top right.
- **Level 4's listeners.** Read from game.exe's code; in Reluva, level 4
  played through without a window
  ([timers.md](systems/timers.md#the-listeners)). Settled by their
  animations' events coming one a frame in the original.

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
- **Where `Play_Sound` finds its file** (2026-12-19). The level's
  folder: level 5's lamp lit at the book opened
  `C:\Install\Level5\ogon1.wav` ([sound.md](systems/sound.md)).
- **The jump keys** (2026-12-19). `A` in level 2's slider went to the
  same warp, the screens the same to the pixel
  ([interpreter.md](systems/interpreter.md#the-commands-that-end-the-lines)).
- **Level 3's divan** (2026-12-19). Played and saved in each, the saves
  the same but for the header and the times: the Save button goes back
  to the room first, whose test resets the puzzle
  ([menus.md](systems/menus.md#one-panel-over-another)); the menus
  choose the pointers a save keeps ([pointers.md](systems/pointers.md));
  a callback set ends in 0 ([save.md](formats/save.md)).
- **Level 3's torch and the gauge** (2026-12-19). Made and lit in each:
  the screens and the items the same, an item keeping the cell it was
  made with ([inventory.md](systems/inventory.md)); the gauge filled by
  the same rule, its numbers apart by the frames' lengths
  ([timers.md](systems/timers.md#the-gauge)).
- **Level 4's bombs and letters' board** (2026-12-19). The cellar's and
  the salon's gauges run out to the same death and screens; the board
  spelled through, its letters the same at every pixel and the save
  after the same but for the header and the times
  ([puzzles.md](systems/puzzles.md#the-letters-board)). On the way, a
  load's sounds after its way back to the room
  ([saves.md](systems/saves.md#the-context)), the menus letting go of the
  sprite carried and the room's pointers put back each frame
  ([pointers.md](systems/pointers.md#which-is-shown)), and the gauge's
  callback none ([timers.md](systems/timers.md#the-gauge)).
