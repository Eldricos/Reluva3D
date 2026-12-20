# The Mystery of the Mummy: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **The listeners, one a frame.** Read from game.exe's code; in Reluva,
  level 5's fan slowed to a stop without a window
  ([timers.md](systems/timers.md#the-listeners)). No script has two
  listening at once, so the game's own levels can't show that one is
  taken a frame; level 5's fan, the only one at work, can be seen
  slowing to a stop in the original.

- **The 32-bit pictures with no alpha declared.** game.exe's reader
  keeps their fourth byte as alpha, as for the rest, and Reluva does the
  same ([tga-wav.md](formats/tga-wav.md#behaviour)). None of the 51 has
  been drawn under emulation: level 1's newspaper or matches, carried in
  the hand, would show it.

## Seen running, not traced in the code

- **The script lines the game passes over.** A line in no test, and an
  `[ifand]` left open with the lines after it in its test, were seen
  passed over under emulation, with `logos.lst` changed to have them
  ([script.md](formats/script.md#lines)); which of the reader's passes
  drops them wasn't traced. Reluva does the same. No script of the
  release has either.

## Inferred

- **An install needs nothing from the CD.** An install holds all five
  levels, so the import copies the game's folder and nothing else; an
  install's `sh.ini`, `install=2`, has the game read everything from its
  own folder (0x408b05,
  [game-files.md](systems/game-files.md#the-cd-and-the-install)). Run, the original read
  only `data\EN\msgs.txt` from the CD up to level 1's hall, where the
  install's copy is empty
  ([research/running.md](research/running.md#what-was-seen)). Settled by
  playing the imported game through without the CD
  ([game-files.md](systems/game-files.md#the-cd-and-the-install)).

- **The filter's last row takes black.** What the game reads past its
  big picture is Windows' doing: on Windows NT, fresh pages after an
  allocation of 2.3 MB, zeros; under emulation, the next allocation
  ([panorama.md](systems/panorama.md#the-filter)). Settled by a
  screenshot of the original on Windows, its last row against the row
  above.
- **The panels follow the pointer drawn.** The game's panels take the
  pointer's place on a mouse message, before that message's move;
  under emulation they stayed a move behind. That the message from the
  pointer put back at the middle brings them up to it on Windows is
  inferred ([menus.md](systems/menus.md#the-buttons)). Settled by a tip on
  Windows after a move of one count, against the pointer.

## Guessed

None.

## Settled

How each was settled is in [research/running.md](research/running.md):
`game.exe` run in Reluva's x86 emulator.

- **A message's count in a saved game** (2026-12-20). With level 1's
  `msgs.txt` changed to give the hall's first message `&3` and another
  `&5`, a save made after the first was shown kept 2 and 5 for them and
  −1 for the rest, as Reluva's does
  ([text.md](formats/text.md#behaviour)).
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
- **Level 3's torches burning out** (2026-12-19). Left to burn from the
  same save: the warning at 1080 seconds, its box the same at every
  pixel, and at 1200 the same death and screen
  ([timers.md](systems/timers.md#the-torches)).
- **Level 2's parcel and level 3's oil lamp** (2026-12-19). Opened and
  made in each, the saves the same but for the header and the times
  ([items.md](systems/items.md)).
- **A panorama's faces** (2026-12-19). Reluva's rooms drawn from them
  are the original's at every pixel, but for the floats of a view set by
  hand, in rooms of every level ([vr.md](formats/vr.md#a-panoramas-faces)).
- **Hot spots are yaw and pitch ranges, in radians** (2026-12-19). The
  original tests the pointer's angles against them in radians, either
  order, the shorter way round by π (0x44a690); every click Reluva aimed
  by them reached the same test in the original
  ([tst.md](formats/tst.md)).
- **Level 5's picture grid** (2026-12-19). Solved by drags in each, the
  saves the same; the cheat's hot spot, at the grid's top right, set the
  same 899 cells, and the grid drawn after it is the original's at every
  pixel ([puzzles.md](systems/puzzles.md#the-griddlers)).
- **Looking round, mode 2** (2026-12-19). The same moves of the mouse in
  each: the pointer held at an edge turns the view as long as it's
  there, and the view and pointer are the original's at each step
  ([panorama.md](systems/panorama.md#the-pointers-modes)).
- **A movie's end and its skipping** (2026-12-19). The original's logos,
  run: a click doesn't skip them, the space bar does, and at either end
  the next screen follows the last frame drawn, nothing between, as in
  Reluva ([movies.md](systems/movies.md#playing-one)).
- **Level 1's first message cut short** (2026-12-19). Shown in each: cut
  after the same words, its text the same at every pixel
  ([messages.md](systems/messages.md)).
- **A tip's box** (2026-12-19). The main menu's "Options" in each: its
  edge, its cyan and its letters the same at every pixel, in 5-6-5, once
  at the same place ([menus.md](systems/menus.md#the-buttons)).
- **The item in the hand's place** (2026-12-19). Level 3's hammer in
  each, by its middle: in the same place against the hand pointer
  ([pointers.md](systems/pointers.md)).
