# The Mystery of the Mummy: sprites and the picture's animations

> **Status:** partial · **Code:** `src/engines/phoenixvr/game/sprites.cpp`, `src/engines/phoenixvr/game/game.cpp` · **Checked against:** game.exe's code; level 1's safe played in Reluva · **Confidence:** confirmed unless marked

## Overview

Over a warp's picture the scripts put small pictures of their own,
*sprites*: the safe's sixteen tiles, a dial's needle, a thing on a
table that can be taken. A sprite is a Targa picture, or a run of them
as its frames, loaded by name; it's shown in a *slot*, in the warp at a
yaw and pitch or on the screen at a place, its frames played. A shown
warp sprite can have a script of its own, its `[stest]`, run as the pointer comes
over it, leaves and clicks it. The warp's picture has animations of its
own too ([vr.md](../formats/vr.md)), played by `Play_Animbloc`. And
`Event` runs a test's part from another script.

## How it works

### Loading

- **`Sprite_Load(name, file[, frame[, hotX, hotY]])`** (0x447500,
  0x43d8b0) loads the level's picture `file` as the sprite's frame
  `frame`. The sprites are a table of 256 (+0xa5b4, 0x44 bytes each: the
  name in upper case, 64 letters, then its pictures); one not there is
  added. With no frame given (−1) the sprite is loaded afresh, its one
  picture frame 0. The hot point, the pixel put at the sprite's place,
  is the one given if both are, else the picture's middle. Four
  arguments are an error.
- **`Sprite_Load(name)`** (0x43dc00), with the name alone, lets the
  sprite go.
- **The game's own** (0x4095d3, 0x40962c): at its start game.exe loads
  `GameFailed` from `Sprites\GameFailedTransp.tga` and `Loading` from
  `Sprites\Loading.tga`, in the language's folder (0x40ab80, so
  `data\EN\`), and `UserMsg`, `UserMsg2` and `UserMsg3` from
  `data\UserMsg*.tga`, which the release has no files for. The levels'
  `LoadBack` shows `GameFailed` when Sherlock dies. Reluva loads the two
  there are with each level's sprites.
- **`Sprite_LoadV(name, file, ...)`** (0x434500) loads it as
  `Sprite_Load` does, then numbers the name: its place in a list of the
  names so loaded (0x48ee38, 0x48ee3c of them), added the first time,
  and the variable of that name set to the number. So a script can keep
  which sprite is where in a variable (level 1's five seals).

### Showing

- **`Sprite_Warp(slot, name, yaw, pitch[, first[, last[, loop[,
  rate]]]])`** (0x447850, 0x43de50) shows the sprite in warp slot
  `slot`, at the angles given in degrees; **`Sprite_Screen(slot, name,
  x, y, ...)`** (0x447630, 0x43dd20) on the screen, at a pixel of the
  640 x 480 window. Of the frames, `first` and `last` are 0 when not
  given, `loop` −1 and `rate` 25 a second.
- **The name** is taken as written, not as a value; `""` empties the
  slot, and a name no sprite has leaves it as it was. With the slot
  alone the slot is emptied; `Sprite_Warp()` with nothing empties all
  the warp's.
- **`Sprite_WarpV` and `Sprite_ScreenV`** (0x434820, 0x434a40) take,
  for the name, a value: the number `Sprite_LoadV` gave. A number
  without a name empties the slot.
- **Going to a warp** (0x438a30, 0x43d490) empties every warp slot and
  forgets which the pointer was over; the screen's stay.
- **Showing a panel or taking it away** (`Display`, 0x40c4aa,
  0x40c59c) empties screen slots 0 to 100, the gauge's (100) with them
  until its next frame; the slots past 100 stay. Showing one already
  shown, or any while the inventory is locked, doesn't.
- **`Sh_Sprite_Cursor(sprite, frame, ...)`** has the pointer carry a
  sprite's frame ([pointers.md](pointers.md)); with nothing, none.

### Frames

Each frame (0x44be50) a shown sprite's frame goes on by the time
passed times its rate; once rounded (half away from 0) it's past
`last`, it goes back to `loop`. With `loop` below 0 nothing runs, so a
sprite shown with its slot, name and place alone stays on `first`. The
frame drawn is the rounded one: the drawer rounds it the same way
before it picks the picture (0x442640, the record's +0x2c, through
`_ftol`).

### Drawing

Over the view (0x44bf90): the warp's sprites, from the last slot to the
first, each where its angles are seen less its hot point; then the
screen's, the same way round; then the pointer (which is the warp's
slot before the scripts' first, +0x18c8) and what it carries. The hot
points go with the window's size, by its width over 640 and its height
over 480, as the pointers' do; the software drawer draws the pictures
at their own size, each blended by its alpha as the pointer is
([pointers.md](pointers.md#where-its-drawn)). The game keeps 17 screen slots before the
scripts' (slot *n* is its 17 + *n*: the first 17 drawn before the
others) *(inferred)*: they're none the scripts can reach.

The game's own screen sprites, its panels' and its boxes', take their
slots from a count (0x47ce20) that starts at 40: under the scripts'
slots 0 to 22, and each lower one over a higher one.
As it sets up, the frame's text takes 40 to 42 (0x408d04) and the three
boxes that ask theirs after (each button three or more, then the box's
picture, 0x4034a0, 0x42b939), kept for good. A panel takes its slots
from where the count is when it's shown (0x4277fd, its buttons by
0x4034a0), and gives them back when it's taken away: `Display` puts the
count back as it was before the panel before, then keeps it (0x40c4f9,
0x40c510; the list at +0x3bc). So every panel's slots are above the
boxes', and a box that asks is drawn over any panel *(inferred: from
the count's path, the order not seen)*. Panel 10 counts from 0 while
it's shown (0x42bd18). A sprite's
own scale (+0x18d4, +0xd4) is set only by renderer calls no command
makes, so is taken as 1 *(inferred)*.

### Its script: `[stest]`

The script's reader keeps `[stest]:n` as test *n* + 0x2000 (0x43bcbc),
which no hot spot reaches: it is warp slot *n*'s sprite's. Each frame,
after the hot spots (0x43a9f1, 0x43d650), the pointer is tested
against each shown warp sprite (0x44bbf0: within its picture, placed
at its point less its hot point, in pixels not sized to the window;
from its left to its left plus its width, both taken, and the same down,
0x44bc7c to 0x44bc9c, so a column past its right edge and a row past
its bottom count; the width and height are the TGA's, the hot point
their halves cut down, 0x44b7e0),
and the `[out]`s, `[in]`s and a click's lines run as a hot spot's do
([interpreter.md](interpreter.md#when-a-test-runs)), but a sprite's
click that ends its lines doesn't stop the next sprite's. A sprite
under the pointer shows the hot-spot pointer as a hot spot does
(+0xa5a8). A hot spot with a test under the pointer takes the click
first (0x449b92), so a sprite in front of one doesn't get it.

### `Event(n[, kind])`

`Event` (0x448830, 0x438fd0) runs warp test *n*'s part from another
script: `kind` 0 (`_IN_EVENT`), the first test *n* with an `[in]`, its
`[in]`; 1 (`_OUT_EVENT`), its `[out]` the same way; 2 (`_CLIC_EVENT`, as
when not given), the first test *n*'s `[clic]`, or its unmarked lines
if it has none, whatever else it has. It answers 0, so the lines after
it run. Level 2's sliding tiles' `[stest]`s each set which was clicked
and then run `Event(199)`, the test that moves it.

### `Play_Animbloc(name, var[, value[, rate]])`

(0x447410, 0x43c310.) Plays the warp picture's animation `name`
([vr.md](../formats/vr.md)), `rate` frames a second (25 when not
given), its first at once; and when its last is put in, sets the
variable `var`, as written, to `value` (0 when not given). An
animation already playing isn't started again. Each frame (0x43c550),
if a frame's time has passed since the last, the next is put in: one
at most each frame. **`Stop_Animbloc(name, _, flag)`** (0x447490,
0x43c4c0) stops it if `flag` is 0; any other `flag` clears only a byte
of the animation's entry (+0x38, 0x43c537) that nothing reads, so it
does nothing. No script uses it.

An animation the picture hasn't, its name matched with case, does
nothing and says nothing (0x43c4a4); its variable stays as it was.
Level 4 asks for two that aren't there, `wood` in `warpcca.vr` and
`desk` in `warpDBD.vr`; Reluva reports them, as a help to whoever
looks into a level.

## In Reluva

`src/engines/phoenixvr/game/sprites.cpp`: `Sprites` holds the 256 and
the two kinds of slot; `load` and `add` are `Sprite_Load`, `close` its
one-argument form, `show` and `hide` the slots, `hideWarp` the going,
`step` the frames, `draw` the drawing and `under` the test of what the
pointer is over; `number` and `numbered` are `Sprite_LoadV`'s list.
`src/engines/phoenixvr/game/game.cpp` gives the commands above
(`Sprite_Load`, `Sprite_LoadV`, `Sprite_Warp`, `Sprite_Screen`, their
`V`s, `Sh_Sprite_Cursor`, `Play_Animbloc`, `Stop_Animbloc`, `Event`),
runs the `[stest]`s after the hot spots (`Interpreter::hover` with
`sprites`) and puts the animations' frames in the warp's picture.

## Sources and checks

- **Where the facts come from:** `game.exe`'s code, read with objdump,
  at the addresses given ([research/game-exe.md](../research/game-exe.md#sprites-and-animations));
  the scripts, read.
- **How it was checked:** in Reluva, level 1's safe: its sixteen tiles
  drawn in its windows, and three clicks on its down arrow turned the
  first from 0 to 9, 8 and 7. The unit tests (`phoenixvr.unit.sprites`,
  `phoenixvr.unit.game`, `phoenixvr.unit.interpreter`): loading, frames
  and hot points; the slots, emptied each way; the frames' run and
  loop; the drawing and what the pointer is over; `Event`'s kinds; a
  sprite's `[stest]` run by a click; `Sprite_ScreenV`'s number.

## Open questions

- Whether `Sprite_Load`'s files are always the level's: those the
  scripts name are all in their level's folder *(inferred)*.
