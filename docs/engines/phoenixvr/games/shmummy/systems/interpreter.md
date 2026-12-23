# The Mystery of the Mummy: running the scripts

> **Status:** partial · **Code:** `src/engines/phoenixvr/game/interpreter.cpp`, `src/engines/phoenixvr/game/game.cpp` · **Checked against:** game.exe's code; level 1 walked in Reluva, warp to warp; level 2's slider skipped by its jump key · **Confidence:** confirmed unless marked

## Overview

The game is its scripts ([script.md](../formats/script.md)): `game.exe`
runs a level's lines as the player enters a warp, points at its hot
spots and clicks them. This page is how it runs them: the values, the
conditions, the commands and when each of a test's parts runs. What the
commands themselves do is on the pages of what they drive (the look,
[panorama.md](panorama.md); the pointers, [pointers.md](pointers.md));
the sprites and the picture's animations, [sprites.md](sprites.md);
the messages, [messages.md](messages.md); the sounds, [sound.md](sound.md);
the rest is still to come.

## How it works

### The lines

- **Kept as text** (+0xa108) and run from one line to another (0x4390a0,
  from the line after the first to the one before the last): each line
  is cut into words (0x43ac60), and a line with none is passed over.
- **The words** (0x43ac60): spaces and tabs between; a run of letters,
  digits, `_`, `.`, `+`, `-`, `[` and `]` is one word (0x43adc0); `:`,
  `,`, `(` and `)` are each a word of their own (0x43ada0); and a run of
  `=`, `!`, `<` and `>` is one (0x43ad80), so `a>=3` is `a`, `>=` and
  `3`.
- **An assignment**: if the first word, as written, is a variable's
  name, the second must be `=`, or the error "Syntax error ('var' =
  'value')"; the third is taken as a value (below) and set (0x4398d0).
- **A condition**: otherwise the first word is put in upper case
  (`_strupr`); `[IFAND]` and `[IFOR]` are weighed (below) and run the
  lines up to their `[ELSE]` or `[ENDIF]`, or from `[ELSE]` to
  `[ENDIF]` (0x43a4b0, which finds them, nested, with 0x43a5c0). An
  `[ELSE]` or `[ENDIF]` with no condition open is the error "Syntax
  error (%s unexpected)", and ends the lines.
- **A command**: else the word is looked for among the engine's commands
  (0x480a18), then among the game's (0x47ea10), in upper case; one not
  there is reported and the next line runs. A command is called with its
  words but the parentheses and commas (its name first), and says
  whether the lines go on: those that answer 1 end them, and every block
  they're in.

### Values

A word's value (0x439950) is, in order:

1. if it starts with `_`, the constant of that name, as written (the
   table at 0x480b90): `_OFF` and `_FALSE` 0, `_ON` and `_TRUE` 1;
   `_BLEND_ALPHA`, `_ADD`, `_AVERAGE` 0 to 2; `_CURSOR_STATIC`, `_BOUND`,
   `_FOLLOW` 1 to 3; `_IN_EVENT`, `_OUT_EVENT`, `_CLIC_EVENT` 0 to 2;
   `_ON_IDDLE` 0, `_ON_TEST` 1; `_ON_WARP` 0, `_ON_SCREEN` 1;
   `_FADE_OUT` 0, `_FADE_IN` 1; `_FILTER_NONE`, `_AUTO`, `_ALWAYS` 0 to
   2; and 80 `_KEY_` names for Windows' key codes (`_KEY_ESCAPE` 27,
   `_KEY_A` 65, `_KEY_NUM0` 96, `_KEY_F1` 112, `_KEY_LSHIFT` 160 ...);
2. a variable of that name (0x439850): the variables are a list (+0xa114,
   +0xa110 of them) of names up to 31 letters and a float each, matched
   as written, case and all;
3. the number it starts with (`sscanf`'s `%f`).

A word none of these is "unknown token". Every name the six scripts use
as a variable is declared, in the case it's written, so names matched
as written lose nothing (`reluva-tool phoenixvr script-check`).

### Conditions

`[IFAND]:` and `[IFOR]:` (0x4399f0, 0x439f50), the `:` needed ("':' is
missing"), are followed by conditions with `,` between. A condition is
one word, which holds if its value isn't 0, or three: two values and
`=`, `!=`, `<`, `>`, `<=` or `>=` between, compared as floats. Two or
four words are "unknown condition". `[IFAND]` holds if each does,
`[IFOR]` if any does; all are weighed, none skipped once the answer is
known. A word without a value ends the weighing, with the answer as it
stood: `[IFAND]` yes so far, `[IFOR]` no.

### The commands that only count

`Add`, `Sub`, `Mul` and `Div(var, a, b)` (0x448950, 0x448a90,
0x448bd0, 0x448d10) set the variable `var` to `a` and `b`'s sum,
difference, product or quotient; `var` must be a variable, or "unknown
token", and three arguments, or "number of parameters error (3)". `And`
and `Or` (0x448e50, 0x448fb0) do the same with whole numbers, their
fractions cut off (0x45fa10), bit by bit. `Not(var)` (0x449110) sets it
to 1 if it's 0, else 0.

`Console_Message(0, variable)` (0x4122c0), with both words and the
first 0, writes `[VAR]: variable = value` to the game's log, the value
with two places (`%.2f`, through 0x438750); level 4's clock and hole
use it. Reluva reports it as a script's line.

### The commands that end the lines

- **`End`, `End_Script`, `Quit_Script`** (0x446d50), with no arguments,
  end the script (0x43ab20: what's loaded let go, and the run flag, +8,
  cleared): the levels' last warps, after `Save_Context`, and the logos'
  script; with arguments they're reported and do nothing.
- **`Break`** (0x448920) ends the lines, nothing more.
- **`Goto_Warp(picture)`** (0x446d90, 0x438af0) goes to the warp at
  once (below) and ends the lines; **`Go_Back`** (0x446de0, 0x438e00)
  goes back to the warp before.
- **`Set_Jump_Key(key[, warp])`** (0x446e20, 0x43f490) doesn't end the
  lines: it ties a key, by its Windows key code (`_KEY_A`), to a warp,
  or unties it with no warp; key 0 unties them all (0x43f350, 164 keys).
  Another count is reported ("no parameter expected (1 or 2)"). Each
  frame after the keys are read (0x43f380, from 0x43ec79), a key pressed
  that has a warp is let go and goes there: `_BACK` by `Go_Back`, any
  other by `Goto_Warp`, unless it's the warp the player is in (by case).
  Level 2's slider ties `A` to `warp2enigma1.vr`, its way past it, and
  level 4 `S` to `warpCAG.vr`.
- **`Sh_Goto_Warp(picture)`** (0x412c40), the levels' way, doesn't: it
  leaves the picture's name (0x48bf38) and an event (3, 0x40ce00) for the
  game's loop, so the lines after it run first. The event holds only a
  pointer to that one buffer, read when the loop handles it (0x40d344),
  so of two calls in one run the last name wins, for both events. The
  loop then goes by `Goto_Warp`'s own worker, through the engine's table
  (0x438af0, its slot at 0x476410), which doesn't ask whether it's the
  warp the player is in: that warp is loaded again, and its `[test]:-1`
  run again. Fourteen lines in the levels go to the warp they're in,
  after a change in it, such as level 1's second seal taken in
  `warpbb.vr` and level 3's mirrors turned. A picture that is one of the
  panels (+0x1d0 of the engine; `letter_inventory.vr`, the menus) isn't
  a warp: the panel is shown at once (0x40c430), by its name as written
  (strcmp). Level 1's first warp loads the level's sprites and pointers
  and then goes on with `sh_goto_warp (warpaa.vr)`.

### Going to a warp

`Goto_Warp` (0x438af0) finds the warp by name (in upper case, the list
at +0xa11c; one it can't find or open is "Unable to open the warp file
'%s'", 0x4809d4), and loads its picture, a
panorama (0x4460a0) or a still (0x446320), and its hot spots. The
warp before, its view and its pointer are kept for `Go_Back`, ten deep
(+0xa1d8, +0xa124). A still's view is put straight on (yaw 0, level),
and the pointer with it; a panorama's view keeps the way it looked. The
view's clip is let go (0x438a30), and the warp's test -1 run: its
`[in]`, if it has one; if not, its lines before any mark.

### When a test runs

Each frame (0x4497a0), with the pointer's angles:

1. **Which hot spots** it's over (0x44a690), each kept from the frame
   before: come over, left, or as it was. Over any, the hot-spot pointer
   is shown ([pointers.md](pointers.md#which-is-shown)).
2. **The `[out]`** of every hot spot it left, in the `.tst`'s order:
   hot spot *n* is `[test]:n`.
3. **The `[in]`** of every one it came over. What these lines answer
   doesn't stop the others.
4. **A click** (+0x94a0, cleared once seen): the buttons held, either,
   as the window's last button message gave them, only when they change
   (0x43f917, 0x43e230). So the press is the click, seen by the next
   frame, and letting go makes none; a press let go before the frame
   comes is lost. A press over a panel's button doesn't reach it
   (0x437dc0, 0x40b3d0); one that goes to another warp isn't the
   buttons' there ([menus.md](menus.md#the-buttons)). For each hot spot the
   pointer is over, the test's `[clic]` if it's marked; if not, its lines
   before any mark, but only if it has neither `[in]` nor `[out]` (so
   `[test]:1` with only `sh_goto_warp (warpae.vr)` goes there, and a test
   with only `[in]` and `[out]` does nothing). A click that ends its
   lines ends the checking.
5. **The sprites' `[stest]`s**, the same way round, for the sprites the
   pointer is over, but only if no hot spot with a test took the click
   ([sprites.md](sprites.md#its-script-stest)).

`Event(n[, kind])` runs a test's part from another script
([sprites.md](sprites.md#eventn-kind)).

### A frame's order

The script's loop (0x43a9b5 to 0x43aa06) runs, each frame:

1. **The frame** (0x43fb80): the game's hook (0x427210): the panels'
   and the box's buttons with the mouse (0x40b294, 0x40b2b8), then the
   events waiting (0x40d230), so a warp `Sh_Goto_Warp` asked for loads
   here, in the frame after its click; then the timers and the rest of
   the hook; the animations (0x43c550); the drawing, the hook after it
   (0x43fc02) and the sounds (0x43fc15).
2. **The hot spots and the sprites' tests** (0x4497a0, 0x43d650), above.
3. **The view and the keys** (0x43ecb0).
4. **The window's messages** (0x43fad0): the mouse's moves and buttons
   come in only here, so a frame sees them as they were when the frame
   before ended.

So the panels' buttons see the mouse before the hot spots do, in the
same frame.

## In Reluva

`src/engines/phoenixvr/game/interpreter.cpp`: `Interpreter` holds the
variables, finds values (`evaluate`, `constant`), weighs conditions
(`holds`), runs lines (`run`) and the parts as above (`enter`, `click`,
`hover`), with the commands by name (`define`); `defineCoreCommands`
gives the counting and ending ones. The script's reader
(`formats/script.cpp`) already made the lines into statements, so
nothing is cut into words as the game runs.

`src/engines/phoenixvr/game/game.cpp`: `Game` is a level played: its
script read, its first warp entered, each step the look, the hot spots
and the warp to go to, and the view and pointer drawn. A press is a
hot spot's click, as the game's is; one let go within a step still
counts, where the game's let go before its frame is lost, by choice:
at 60 steps a second only a press under about 17 ms is, and a
touchpad's tap, its press and letting go come together, always would
be. Of the commands
it knows the warps' (`Sh_Goto_Warp`, `Goto_Warp`, `Go_Back`, `Set_Jump_Key`), the look's
(`Set_View_Clip`, `Cursor_Mode`, `Cursor_Set_Speed`) and the pointers'
(`Load_Cursors`, `Cursor_Load`, `Cursor_Close`, `Cursor_Set`,
`Sh_Cursor_Set`), the sprites' and animations' and `Event`
([sprites.md](sprites.md#in-reluva)), `Display_Message`
([messages.md](messages.md)), the `SH_` sounds' and music's
([sound.md](sound.md)), the items' and `Display`
([inventory.md](inventory.md)), and the movies'
([movies.md](movies.md)), and `Call`, `Load_Letters`, `Main_Menu` and
`Exit_Game` ([menus.md](menus.md)), and `Save_Context` and
`Load_Context` ([saves.md](saves.md)), the puzzles' ([puzzles.md](puzzles.md)), and the
gauge's and the timers', run each step after the hot spots ([timers.md](timers.md));
any other is reported once and passed over. The
engine plays the game with it as the original does, the logos, the
main menu and the five levels in turn ([menus.md](menus.md#how-the-game-runs)),
60 steps a second ([panorama.md](panorama.md#how-fast-it-steps)), until
`Exit_Game` or the window is closed.

## Sources and checks

- **Where the facts come from:** `game.exe`'s code, read with objdump,
  at the addresses given ([research/game-exe.md](../research/game-exe.md#the-scripts-runner));
  the scripts, read and counted.
- **How it was checked:** in Reluva, level 1 started: the black warp's
  lines, then the hall (warpaa), with the hand over its hot spots; a
  click on hot spot 2 went to the stairs (warpah). `reluva-tool phoenixvr
  script-check` reads all six scripts and finds every name used as a
  variable declared. The unit tests (`phoenixvr.unit.interpreter`,
  `phoenixvr.unit.game`): values and constants, assignments, nested
  conditions with each comparison, the counting commands, the ends, the
  parts each way round, the hover's order, and a level walked: a
  deferred goto, one to where it is loading it again, a click's goto and `Go_Back`; the jump keys set, cleared and
  pressed. In level 2's slider, `A` went to `warp2enigma1.vr`.
