# Avoid the Noid: the screens around the game

> **Status:** done · **Code:** `src/engines/noid/game/` · **Checked against:** the original in DOSBox, film frame by film frame · **Confidence:** confirmed unless marked

## Overview

The game starts with its credits, its title and a scene of the Noid
laughing, over and over until a key is pressed. In play, a bar along the
bottom shows the score, the pizzas and Noid Avoiders left, the time and the
keys. One screen gives way to another by one of eleven fades.

## How it works

### The picture

EGA's 320x200 screen of 16 colours. A monitor stretched it to 4:3, so each
pixel is 1.2 times as tall as it's wide.

In play the EGA's memory holds three of them (`03be:0782`): the one shown, a
hidden one, and a clean one of the floor without anybody. Each frame is
drawn on the hidden one, which is then shown (`0069:1e76`), and whoever was
on the other is cleared from it with the clean one. Fades, boxes, a phone's
scene and anything that changes for good (the status bar, a door, a key, a
trap door) are drawn on the one shown, so DOSBox's films catch those half
drawn. What's only drawn on one of the two flickers, as a ringing phone
does.

**With a CGA** only four [other colours](../formats/pictures.md#with-a-cga)
and the one screen are there. The hidden and the clean one are in ordinary
memory, and don't take turns with it. Instead the game copies to it what
has changed (`0069:0926`): for each figure the place where it was and the
one where it is (`0069:1064`), then the phones that ring (`086a:03a2`).
Then it clears the figures from the hidden one. So nothing flickers, and a
phone stays as its last ring left it. The status bar is kept up to date on
the one shown alone.

**With a Hercules** the hidden screen and the one shown are the same, in
memory (`03be:089f`). The card has [a copy of it](../formats/pictures.md#with-a-hercules),
made at 28 places in the program (`0069:1baf`):

- **After each frame,** before the figures are cleared and the score is
  counted up. So the score shows a frame late.
- **When the status bar's possessions change** (`07b5:0525`). The figures are
  gone from the copy, till the frame is done.
- **When a box opens or closes.** Whoever is on the floor doesn't show with
  the box, for they have been cleared. It stays a frame longer, since what's
  saved from under it is saved after it's drawn (`0069:1aaa`).
- **While a phone's hand and face move,** at each figure typed and blink of
  the computer's box, and at each picture of the title's loop and the
  ending.
- **At every eighth second** of the time counted out at the end, for which
  the game doesn't wait: 2.3 s in all, at 3,000 cycles (`086a:0da4`).

### Time

The game waits for ticks of the BIOS's clock, 18.2 a second. A frame in
play lasts two ticks from the end of the last wait, 109.85 ms
(`0069:000b`), after 16 ms for the EGA to show its other screen, which the
others don't need. Frames after a floor has loaded follow at once until the clock
has caught up.

Other waits, in milliseconds, and the fades' are loops of the processor's,
which the game times as it starts. It times them right up to a PC of about
DOSBox's 3,500 cycles. On a faster one its counter overflows *(from the
code)*: at 9,000 cycles, a wait of 100 ms lasts 40, and the fades take a
quarter longer than below.

### The title

`02ba:09e6` shows, from a black screen, until a key is pressed:

| Screen | Comes by | Stays |
|---|---|---|
| The credits, `CREDITS.XYZ` | the interleaved fade | 15 s at most. A key only skips to the title |
| The title, `NTITLE.XYZ` | specks, over light green; then the columns outward | 10 s at most |
| The Noid, `BNOID.XYZ` | any of the eleven | while it laughs |

The specks leave the sides of the screen to the fade after them. A key
ends either of the two at once.

In the Noid's scene (`02ba:0c36`) its first picture and its second, which
is a part of the first with another face, take turns: four laughs of two
sounds each, a picture for each sound. After half a second the keys pressed
so far are forgotten, and another 3 seconds wait for one.

### The fades

Eleven, in a table at `02ba:0eb8`. One is drawn by `rand() % 11` before
each: a new floor, a box coming and going, the Noid's scene. Each step brings some of the new
screen's rows or columns; a column is 4 pixels wide.

| Drawn | What comes | Steps | Each |
|---|---|---|---|
| 0 | Specks of 8 pixels of a plane, in the order of a generator | 32,768 specks | 0.7 s in all |
| 1 | Rows, from the top and bottom inward | 101 | 21.1 ms |
| 2 | Columns falling, each 1 to 3 rows further at random | to the last | 25.5 ms |
| 3 | Half the pixels from the top, half from the bottom | 200 | 14.3 ms |
| 4 | Rows, from the middle outward | 101 | 21.1 ms |
| 5 | Columns, from the sides inward | 40 | 64.5 ms |
| 6 | Columns, from the middle outward. A key ends it | 40 | 64.5 ms |
| 7 | Columns rising, as 2 falls | to the last | 25.5 ms |
| 8 | Rows from the left, each 1 to 3 columns further at random | to the last | 52.5 ms |
| 9 | The same from the right | to the last | 52.5 ms |
| 10 | From two corners | 81 | 42.6 ms |

The times were measured in DOSBox at 3,000 cycles. The title's specks take
200 draws of the generator to start, then 269 steps of 6.2 ms.

With a CGA the fades are the same, but for two. Fade 0 has 16,384 specks of 4
pixels, every colour at once, and takes 0.19 s (`02ba:0903`). Fade 3 brings
every other 4 pixels, not 8 (`0c7b:000c`). The title comes over
light red, not green.

With a Hercules there are none: the new screen is copied at once, and no
number is drawn for it (`02ba:0e76`).

### Keys

`0525:00eb` reads the BIOS's queue of 15 keys, once a frame, and takes all
of them. A held key counts only as the keyboard repeats it. What each does
is on [the player's page](player.md#keys). Where a key is waited for, a
[joystick's button](controls.md#the-joystick) does as well.

- **F1** shows the help, `HELPSCR.XYZ`, in the middle of the screen
  (`0069:1907`): it comes and goes by a fade, and the game waits for a key.
  A phone's boxes do the same.
- **Esc** stops the game until a key is pressed.
- **F3 to F6, F9 and S** turn [the sound](sound.md#the-keys) on and off.
- **Alt-X** leaves the game.

Keys pressed while a floor loads are forgotten. The first pressed as a box
comes, or while it's there, closes it, and the others are forgotten; one
pressed as it goes away counts in the game.

### Typing the access code

`0299:000b`, on [floor 29's computer](building.md#floor-29s-computer). The
box comes and goes as the others do. Three figures go at 180, 196 and 212
across and 100 down, in the boxes' digits of `FONT.XYZ`. Where the next goes
its last picture, a blank, is inverted every nine ticks. Backspace takes back
a figure, Esc gives up, and Enter counts once there are three. Any other key
does nothing.

### The status bar

`07b5:0533` draws its five pieces, 20 pixels high, at the bottom.

- **Score:** right-aligned in five digits 12 pixels apart, each over the
  last 4 pixels of the one before (`07b5:008f`). It climbs to the player's
  by 9 a frame, and by 53 more while it's over 100 behind (`07b5:0001`).
- **Pizzas:** those left after the one being carried, up to 4, and up to 5
  Noid Avoiders and 3 keys (`07b5:018f`).
- **Time:** minutes and seconds (`07b5:075b`).

Each part is drawn again by itself as it changes, over the white marks that
[tell the player's storey](player.md#drawing).

## In Reluva

- `noid::Session` runs it all, on a `noid::Console`: the PC's screen,
  clock, keyboard and joystick as the game sees them. `noid::Fade` is a fade, and
  `drawStatusBar` the bar.
- `System::setPixelHeight` gives the window its tall pixels.
- The fades and waits last what they do in DOSBox at 3,000 cycles, on any
  PC. Loading takes no time, so nothing shows while it's done.
- On the keypad, the digits type a figure with Num Lock or without.
- What's heard with each screen is on [the sound's page](sound.md).

## Sources and checks

- **Where the facts come from:** the program at the addresses given, and
  films of it made by DOSBox 0.74-3.
- **How it was checked:** on a copy of the program whose random numbers
  start from a known seed.
  - Each of the eleven fades, and the title's two, against a film of it:
    no pixel wrong in any of their steps. A film picture DOSBox caught half
    drawn is between two of them.
  - The whole title loop, by the same seed: the same screens in the same
    order, with the same fade drawn. Its waits last as long, but for the
    time the original spends loading.
  - The help box, and play going on after it and after Esc: no pixel wrong.
  - The computer's box, with its blank blinking and figures typed and taken
    back: the same.
  - As a CGA's: each of the eleven fades and the title's specks against a
    film of it, no pixel wrong.
  - As a Hercules's: the title's loop, and of the 39 pictures a film has of
    the time counted out, 37. The other two were caught half copied.
- `noid.unit.screens` tests the fades, keys, clock, title, boxes, typing and
  the last scene on made-up data, and the `play` step of `noid.gamedata` runs them on the
  game's.

## Open questions

- Whether a key held on a real PC repeats as Reluva's does: after half a
  second, 10.9 times a second, an AT keyboard's own setting.
