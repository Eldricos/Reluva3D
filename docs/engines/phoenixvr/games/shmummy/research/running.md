# Running the original

`game.exe` can be run in Reluva's own x86 emulator, with no window, to
see what it does where its code alone doesn't settle a question. This
page is how, and what has been seen so.

## The command

```bash
reluva-tool phoenixvr original <game folder> <writes folder> [moves file] [-frames N] [-mhz N] [-files] [-calls] [-at hex,...]
```

`src/engines/phoenixvr/tools/original.cpp`. The game folder is an
install (the one with `game.exe` and `sh.ini`); nothing in it is
written. Drive C: is the folder holding it, its writes going to
`<writes>/c`; drive D: is a CD-ROM drive labelled `TMOTM_CD`, holding
the game folder as `The Mystery of the Mummy`, which is what the game
looks for at start-up (0x40a4c0, the label at 0x47dbb4). The screen is
640 x 480 in 16 bits (5-6-5). The clock is the instructions run, a
millisecond for 100,000 (a 100 MHz machine; `-mhz` sets another), and
the time slept: a run with the same moves comes out about the same. A
frame of the game's is some 6 to 8 million instructions, so at 100 MHz
the gauges and timers run out in few frames: level 4's salon, 60
seconds, was lost in three rooms, and at 1,000 MHz played through.

A moves file's lines are `<frame> <verb> <arguments>`, done as that
frame is shown:

| Verb | What |
|---|---|
| `move x y`, `click x y` | Steer the game's pointer there; `click` then presses and lets go 3 frames on |
| `press`, `release` | The left button |
| `key k`, `keydown k`, `keyup k` | A key: `key` held 3 frames, as the game reads the keys' state once a frame |
| `shot file.png` | The screen |
| `where`, `peek hex...` | The pointer's place, as a pixel and as its own two numbers, −1 to 1; words of memory |
| `face yaw pitch` | The view turned there, in degrees: the floats at the engine's +0x48 and +0x4c (0x438d1f) |
| `nudge dx dy n` | The same move of the mouse, from the screen's middle, each of n frames |
| `watch n` | Each of n frames: the view, the pointer (+0x94a4, +0x94a8), mode 2's speeds (+0x54, +0x58) and the mode (+0x94c8) |
| `end` | Stop |

`-files` lists the files opened, `-calls` the calls to Windows, `-at`
the frames that reach the addresses given.

## Driving it

- **The mouse is relative.** `WM_MOUSEMOVE` gives the move since the
  last one, and the cursor is put back at the window's middle
  (0x43f862). The pointer, the engine's +0x94a4 and +0x94a8 from −1 to
  1, moves by about 1.6 times across and 1.2 times down the cursor's
  distance from (320, 240), a frame or two later. So the tool steers by
  reading the pointer's place and moving again until it's within a
  pixel, every 3 frames.
- **A click is a press held over a button and let go over it**
  (0x404240), so the release comes 3 frames after the press.
- **Text pictures are files.** The boxes that ask, tips, messages, the
  notebook's page and the held item's name are written as TGAs in
  Windows' temporary folder and read back (0x405c70): without
  `C:\WINDOWS\TEMP` the boxes show only their buttons.
- **The save's picture** is a copy of the desktop (`GetDC(0)`,
  0x40b910); the tool gives the emulator the screen for it.

The emulator was given what the game imports and lacked: WINMM's
`mmio` functions, SHELL32's special folders, `GetTempPathA`,
`GetKeyboardState`, MSVCRT's `remove` and a `FILE`'s `_flag` word, which
the game reads itself (0x44ac6b)
([windows.md](../../../../../common/x86/windows.md)).

## What was seen

Each against Reluva's run of the same, compared in 5-6-5.

- **The boxes that ask.** The main menu's box to leave is drawn over the
  panel's buttons, which stay under it (its slots 43 to 49, the panel's
  64 to 81); the general menu's is the same as Reluva's at every pixel.
  That was so once Reluva reduced the text pictures after writing them,
  as the game's files are; before, 1 in a channel apart.
- **Level 1's first message**, "I should read the letter", the same but
  for the pointer; gone by frame 480.
- **A save.** Made in level 1's hall in each, the files are the same to
  the byte but for the three header bytes the game doesn't set, the
  sounds' folder (the original writes its own, `C:\Install\`) and the
  note's time. The picture: its blend with `LoadMenuClear.tga` (as the
  file has it, not reduced) and its `Courier9_17` caption the same at
  every pixel; where the screen alone shows, a quarter of the pixels 1
  apart in a channel, as the emulator's `GetDIBits` widens 5-6-5 by
  rounding where Reluva repeats the top bits, as the recordings' Windows
  did. The game's averaging (0x435ce0) and blend (0x436ae0) are Reluva's.
- **A load.** The original's save and Reluva's, each loaded by the main
  menu's load menu in the original and by Reluva: the hall, facing the
  same way, the frame and its buttons, the same but for the pointer.
- **The CD.** Up to the save in level 1, the only file read from D: is
  `data\EN\msgs.txt` at start-up, by `sh.ini`'s `commonpath`; the
  install's copy is empty.
- **`Play_Sound`'s folder.** Level 5's lamp lit at the book (`warpE3`,
  hot spot 6, holding `I_LAMP2`): the original opened
  `C:\Install\Level5\ogon1.wav`, the level's folder; the screens the
  same.
- **The jump keys.** `A` in level 2's slider: the original went to
  `warp2enigma1.vr`, the screens Reluva's to the pixel.
- **Level 3's divan.** Each brought to the divan from the same save by
  the same steps (`face`, then clicks at the hot spots' places), and
  saved by the notebook's buttons. The saves came out the same but for
  the header and the times once Reluva did three things the original
  did:
  - Save in the general menu takes that menu away first, back to the
    room, whose test −1 runs (resetting `puzzle_divan_open` to 0), and
    only then shows the loading menu (0x40c430)
    ([menus.md](../systems/menus.md#one-panel-over-another)).
  - Showing the menus chooses the scripts' pointers, idle 0 and test 1,
    which the save keeps (0x429430)
    ([pointers.md](../systems/pointers.md)).
  - An item's callback, when set, ends in 0, not −1 (0x41f24a)
    ([save.md](../formats/save.md)).
- **Level 3's torch.** Made and lit the same way: the screens the same
  but for the bottom corner; the items' cells the same once an item kept
  the cell it was made with (0x41ee88)
  ([inventory.md](../systems/inventory.md)). The gauge's numbers differ,
  but by the same rule: in the original the filled part is the seconds
  counted over 1200 exactly, in Reluva 2.85 seconds short. The first
  step after the gauge is shown counts more than its time until 3
  seconds' worth are added up (0x41c62e); the original's first step
  there, its clock counting instructions, was over 3 seconds, Reluva's a
  sixtieth *(inferred)* ([timers.md](../systems/timers.md#the-gauge)).

- **Level 4's bombs.** Left to run out from the same saves, the cellar's
  25 seconds at the level's start and the salon's 60 without the
  curtains: in each, the same message, `warp_c_dead`, `death.4xm` and
  `LoadBack.vr`'s failed screen, the same at every pixel but the
  pointer, which each tool had left elsewhere.
- **Level 4's salon and letters' board.** Played at 1,000 MHz from the
  same save: the board's letters put up the same at every pixel, and
  the save after the whole sentence the same but for the header, the
  times and the gauge's fill, as long as each run took. Four things
  Reluva did otherwise, now as the original does:
  - `Gauge_Show`'s callback, none, is 0, 0, 0, −1 (0x41c9ec)
    ([timers.md](../systems/timers.md#the-gauge)).
  - A load in the level restores the sounds and music after the events
    waiting, its way back to the room under the menus among them
    (events 10 and 11, 0x40f2af): `warpccd`'s `scorpion.wav`, started
    on the way, isn't kept ([saves.md](../systems/saves.md#the-context)).
  - The menus let go of the sprite carried, and its place and frame
    (0x40c51c): the board's letter, carried 40 by 40, is saved as none.
  - In the room the pointers are the scripts' every frame (0x427f0c):
    after holding the spear through the inventory, the pipe and not the
    inventory's hand ([pointers.md](../systems/pointers.md#which-is-shown)).

- **Level 3's torches burning out.** From the save made just after the
  torch was lit, left to burn at 100 MHz: at 1080 seconds counted the
  warning in red, its box the same at every pixel, for 10 seconds; at
  1200 `warp_c_dead`, `death.4xm` and the failed screen, the same but
  for the pointer.
- **Level 2's parcel.** Opened in the inventory with nothing in the
  hand: the ribbon and the four mosaics in the same cells, the parcel
  used up, the save the same but for the header and the time.
- **Level 3's oil lamp.** The bottle put to the lamp: the torches' parts
  used up, the matches left with one use, the gauge hidden; the save the
  same but for the header and the times.
- **Level 5's grid.** Solved by the playthrough's drags, each a press,
  a move and a release (`both.py`'s `drag`): back at `warpF1.vr`, the
  save the same but for the header and the times. The cheat's hot spot,
  5, is at the top right in both, yaw 31.93° to 39.82° though its file
  gives them the other way round: the original takes a range in either
  order, the shorter way round, for pitch too (0x44a690).
- **Level 5's grid after the cheat.** Its 899 cells, peeked at
  0x48c690, are Reluva's: both start `rand` from the same seed. The
  grid's picture, `pieces.tga` in the temporary folder, is written by
  `Griddlers_Draw` through a mapped view of the file and read back as a
  sprite; with views written back to their files when let go, the grid
  shown is Reluva's at every pixel, the last rows of the marks included.

- **Looking round, mode 2.** From the same view, the same moves
  (`nudge`, and the play tool's `nudge`, which prints the view and the
  pointer each step): a count of the mouse moves the pointer 0.005 a
  count, right and down, put on the nearest pixel (1.6 and 1.2 pixels,
  so a count's move is 2 across and 1 down). Pushed past an edge, the
  pointer stays there and the view keeps turning, faster up to 2.5° a
  frame, until the pointer is moved in; then it slows and stops. Right
  and down, with the pitch's clip at 10°: Reluva's view and pointer the
  original's at each of 100 steps, within 0.000002.

- **The movies.** The logos, 326 frames at 25 a second, each shown
  once. A press and its letting go at frame 100 didn't skip them; the
  space bar at frame 200 did, the general menu drawn at the next frame;
  played to their end, their last frame was followed by the menu.

- **A save's sounds in another folder.** Reluva's save in level 4's
  cellar, with `scorpion.wav` and the music `level4tr.wav` playing,
  loaded in the original at `C:\Install\`: written with the installer's
  folder, both missing, the scorpion opened only as the warp's script
  started it again and the music silent; written with *Original game's
  folder* `C:\Install` (the play tool's `original`), both opened.

- **Level 1's first message.** A new game, the intro skipped by the
  space bar: the hall's message cut after its fifth line, "report them
  to my cousin", as Reluva cuts it, the text the same at every pixel.

- **The filter's last row.** The halving (0x44d6a0) reads from the big
  picture at 0xa19000, 1280 x 960, and its last row from 0xc71000, past
  it: there, the emulator's next allocation, the 640 x 480 screen shown,
  its top two rows the same to the pixel as the shot's. The game's last
  row so mixes in the screen's top; Windows NT's pages past a block that
  big are zeros.

- **The notebook's arrows.** A new game's notebook, opened from the
  frame and the general menu with its one entry: the arrows painted on
  the paper showing, their buttons hidden, the same as Reluva's.

- **Where the scripts' pictures are read from.** Level 1's
  `Sprite_Load`s, given bare names, opened `C:\Install\Level1\i_bandage.tga`
  and the rest: the level's folder, the working folder at its start.

- **A tip.** The main menu's "Options" under the pointer: the box, its
  edge and its letters the same as Reluva's at every pixel, in 5-6-5,
  once drawn at the same place. The original's panels had the pointer
  at (387, 115) (0x404240's arguments), where it was drawn at (388,
  114): the place before the last mouse message's move.

- **The item in the hand.** Level 3's hammer carried, in the same place
  against the hand pointer in the original and in Reluva: by its middle.

- **A game folder changed.** For what no file of the release has, the
  game was run on a copy of its folder made of links, the one file
  changed written in place of its link. `logos.lst` with a line in no
  test, before any warp and after one: passed over, its movie never
  opened, no report (0x438750). With an `[ifand]` left open: the lines
  before it run, it and the rest of its test never, the other tests as
  written. A `.tst` that isn't there, as every menu's: reported missing
  by the file log, and nothing else.

- **The listeners.** `logos.lst` changed to `Listen_Anim(V1,1)`,
  `Listen_Anim(V1,3)`, `Listen_Anim(V2,2)`, `Stop_Listen_Anim(V1)`,
  then `V1=1` and `V2=1`: `Event` (0x438fd0) called from the listeners'
  loop (0x402aeb) with 1 on frame 1 and 2 on frame 2, never with 3. The
  count at 0x48b580 was 1 after the first's frame and 0 after the
  second's.

- **A message's count in a save.** Level 1's `msgs.txt` changed to give
  line 13, the hall's first message, `&3` and line 20 `&5`: the save
  made from the general menu after the message was shown kept 2 and 5
  for them, −1 for the other 69; Reluva's save, made the same way,
  kept the same.

- **A still's pointer.** Level 1's safe, reached from a new game by
  `face` and clicks: the pointer moved to 15 places over and beside its
  keys, each shot and its place read (`where`). Reluva's pointer put at
  those places, the shots the same at every pixel, the hand over a key
  and the pipe beside it alike. Asked for the place, the original's
  pointer lands up to a pixel off, the mouse moving it 1.6 pixels across
  and 1.2 down a count; put at the place asked instead, Reluva's
  differed at 8 of them by that pixel, 2 of those over a key's edge.

## Not done yet

None.
