# The Mystery of the Mummy: the messages

> **Status:** partial · **Code:** `src/engines/phoenixvr/game/messages.cpp`, `src/engines/phoenixvr/game/game.cpp` · **Checked against:** game.exe's code; level 1's first message shown in Reluva and in the original run under emulation · **Confidence:** confirmed unless marked

## Overview

Holmes's thoughts and the game's notes ("Unlocked", "It's locked") are
*messages*: a line of the level's list ([text.md](../formats/text.md)),
written in the game's font into a frame in the screen's bottom right,
for a few seconds, and spoken, when the level has the line's voice.

## How it works

### `Display_Message(n[, seconds[, colour[, font, x, y, width, height]]])`

(0x412740.) Its words are read as `atoi` and `atof` read them, not as
values, so a variable is 0; no script gives more than the time.

- **`n` 0** takes the message away (0x412b10); a line past the list's
  end, or one used up, does nothing, the message shown staying
  ([text.md](../formats/text.md#behaviour)).
- **The time**, 5 seconds when not given (0x412783): with one above 0,
  the message goes once that's past (each frame, 0x40b2f6); with 0 or
  less it stays until another takes its place or `n` 0.
- **A line with text** is also put in the notebook (0x41290e, 0x42c850)
  *(inferred)*, whether or not the messages are shown
  ([notebook.md](notebook.md)).
- **If messages are on** (0x47cdf0, 1 at start), the text is shown
  (0x40c7e0, below) and its voice played: the one before stopped, then
  `level<n>\data\EN\voice\<n>.wav`, four digits (0x41297c, 0x412ad8),
  once. 250 lines of the five levels have one.

### The frame and the text

At start-up the frame, `data\AnimFrame\Frame0010TranspSmall.tga`, 327 x
122, is read (0x409024), as a picture and as the sprite `FrameNotes`.
Its name is made from `Frame%04dTranspSmall.tga` with 10, the pattern's
only use, so the folder's frames 1 to 9 are never read: what they were
made for is not known.
A message (0x40c7e0) is the frame with the text written in it
(0x405610), made a sprite of its own and shown on the screen in one of
the game's own slots (below the scripts' 127): placed by its middle at
the frame's width over 2 plus 313 and its height over 2 plus 357 when
the place isn't given (0x40c809), so its top left is at (313, 357) and
it reaches the 640 x 480 window's right edge. Empty text takes it away.

- **Its slot** is one of three the message takes at start-up from the
  game's own count (0x408ceb), which starts at 40 (0x47ce20); the
  panels' buttons take theirs from the same count (0x4034a8). So
  showing or taking away a panel, which empties the screen's slots 0 to
  100 ([sprites.md](sprites.md#showing)), takes the message away; its
  time goes on counting (0x48bbe8). The recordings show it: level 1's
  "I should read the letter" gone the moment the general menu opens,
  and level 4's powder keg's as the inventory opens. A message put up
  before a close-up's `Display` goes with it: level 4's clock's (96),
  shown by the click that goes there, is gone at once, its voice heard;
  that visit isn't in the recordings *(inferred)*. Going to another warp
  leaves it: neither the loop's event 3 nor `Goto_Warp` and what it
  calls (0x40d344, 0x438af0, 0x438a30, which forgets only the warp's
  sprites) reaches the screen's slots or the message.

- **The font** (`font`, 0 when not given): 0 is `data\Courier8_14.tga`,
  cells of 8 x 14; 1 names `Arial12_14.tga` (12 x 14) and 3 and above
  `Courier9_15.tga` (9 x 15), which the release doesn't have; 2 keeps
  the one before (0x40c899). The picture's cells are read row by row,
  4 across, `!` (33) the first and 255 the last (0x405290, 0x4053c0).
- **Where** (0x4057e0): from 24 across and 42 down (the line 42 / 14,
  the third), the right margin the same 24. A space moves on a cell; a
  `\n` starts a line; a character without a cell takes no room. Before
  each character the rest of its word, up to the next space (for the
  last word, to the text's end, line breaks and all), is measured: if it
  wouldn't end by the margin, a line is started. So a word too long for
  a line starts one at each letter until what's left of it fits. Lines
  past the frame's bottom (122 / 14, 8 lines: five of text) are left out,
  so a long message is cut: level 1's first loses its last words, in the
  original run as in Reluva.
- **The ink** (0x405977): where a cell's blue (its grey, and its alpha)
  isn't 0, the frame's colour times its alpha over 255, plus the
  colour, at most 255, and the cell's alpha in place of the frame's.
- **The colour** (`colour`, 0 when not given, 0x40c830): 0 white, 1
  black, 2 blue, 4 red, 5 grey, 6 cyan, 7 magenta, 8 yellow, and 3 or
  any other green; its bytes are added blue first as the file stores a
  pixel, so 0x0000ff is blue: a button's tip is written by the same
  code in 0xff0000 (0x413b5c, through 0x4057e0), and run, the original drew it red, the
  same as Reluva's at every pixel ([menus.md](menus.md#the-buttons)).

## In Reluva

`src/engines/phoenixvr/game/messages.cpp`: `loadFont` and `drawText` are
the font and the writing, `messageColour` the colours; `Messages` holds
the frame and the message shown, counts its time (`step`) and draws it
over the warp's sprites and under the screen's (`draw`); a panel
shown or taken away hides it, its time still counting (`hide`).
`src/engines/phoenixvr/game/game.cpp` reads the level's list at start
and gives `Display_Message`, its voice played with the sounds
([sound.md](sound.md)). The font and the place given in the script are
taken as not given; no script gives them.

## Sources and checks

- **Where the facts come from:** `game.exe`'s code, read with objdump,
  at the addresses given ([research/game-exe.md](../research/game-exe.md#messages-and-sound));
  the font, the frame and the voices' files; the scripts, read.
- **How it was checked:** in Reluva, level 1's hall: its first message
  in the frame in the bottom right, five lines of white text, wrapped by
  words. The unit tests (`phoenixvr.unit.messages`,
  `phoenixvr.unit.game`): the wrapping each way, a line started, the
  lines left out, a cell's place; the ink; the time; the drawing's place
  and size; hidden, its time going on; `Display_Message` with its voice,
  the time, a line shown once, 0; a panel shown taking it away. Against
  recordings of the original: the hall's first message, its frame, font
  and wrapping the same; a message gone when the general menu opens;
  in level 1, each message's frame up for the time its script gives
  (3, 5 or 6 seconds, measured by its corner frame by frame), two in a
  row kept up as one. Against `game.exe` run in Reluva's x86 emulator, a new game
  started and the intro skipped: the hall's first message cut after
  "report them to my cousin", its text the same as Reluva's at every
  pixel ([research/running.md](../research/running.md#what-was-seen)).

## Open questions

None.
