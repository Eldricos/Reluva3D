# Paganitzu: story, title and menu

> **Status:** partial · **Code:** `src/engines/paganitzu/ui/title.cpp`, `src/engines/paganitzu/ui/story.cpp`, `src/engines/paganitzu/ui/scene.cpp`, `src/engines/paganitzu/render/reveal.cpp` · **Checked against:** the original running · **Confidence:** confirmed unless marked

## Overview

Before and between games a part shows its makers' logos, its story and a title
with a menu. In Part 1 that's a program of its own, `paga1.001`, which starts
the game and is started again when the game ends. Addresses are in 1.01's.
What's written is all [messages](../formats/messages.md), given here by their
numbers.

## How it works

### Between the programs

Each program ends by starting the next, and tells it what it needs in a line of
text, `PAGA1.TMP`:

| Written by | When | What |
|---|---|---|
| The title (`0000:1c45`) | A game starts | The graphics, `-E` or `-C`; `-Q` for no sound; the joystick's limits |
| The game (`73c1` in `paga1.002`) | The last life lost, or *Quit* | The same, and `-KSTITLE` with the score, `-KSSCORE` |
| The game (`767b`) | Room 20 left, or the code 589 | The same, and `-KSEND` with the score |

After `-KSTITLE` the logos and the story are left out. After `-KSEND` the
[ending](ending.md) comes first. Both then go to the
[high scores](score-and-lives.md#the-high-scores), and on to the title.

### Before the title

At `0000:05a5`. **Four logos** come in and stop at x = 65: three from the
bottom of the screen, a pixel at a time, to y = 30, 59 and 90, then one from
the right, three pixels at a time, at y = 130. The last waits a second. Esc
goes on at once, and other keys do nothing.

**The story** (`0000:0ab0`) is one picture, at 5, 5, which comes in as a
spiral, and six pages of text on it: messages 228, 236, 245, 254, 263 and 274.
Each page comes in scattered over the last. It stays for 30 seconds
(`0000:495d`) or until a key; Esc leaves the story.

A page's text is outlined in black: each line is written first in the
[font's outlines](../formats/font.md#layout) and then in its colour
(`0000:4a52`). From the first page on, the picture's outermost 5 pixels at the
left and the top are black.

### How pictures appear

A picture is drawn by pcxLib, whose library also has effects for it. Part 1
uses three, by their numbers in the library:

| Number | What it does | Used for |
|---|---|---|
| 3 | Slides in from the right edge of its place | Al's portrait |
| 8 | In squares, round and round from the middle | The story's picture |
| 9 | In squares, in no order | Every page after the first |

The squares are 8 pixels wide, or 16 for a page of text. How long it all takes
is the PC's speed. pcxLib puts a picture at whole bytes, 8 pixels apart: one
at x = 43 shows at 40.

**A screen fades** out before the next, and in again, in three steps of a tick
each, the 16 colours being shown as others (`0000:5001`). First the bright ones
are shown as their dark selves; then white, yellow and light cyan as dark grey,
red and blue, and the rest as black; then white and yellow as blue. After that
all are black. Fading in is the reverse, but that the seven dark colours come
only at its end.

### The title

At `0000:1113`. The title's picture fills the screen, with a window in it, of
239 x 64 pixels at 40, 136, where three pages take turns: the menu, the scores
and the makers (285). They're parts of one page made at the start.

**The menu** (`0000:1a32`) has five items: play, the scores, about the game,
how to order it, and back to DOS. Up and Down move two arrows beside it, round
and round. Enter and Space choose, and Esc leaves for DOS. The arrows blink:
yellow for 8 ticks of 10, then green (`0000:2cfd`).

**Left alone** for 210 ticks, 11.5 seconds, it shows the scores and then the
makers, 138 ticks each, and the menu again. A key among them goes back to the
menu. Scores chosen from the menu stay until a key.

**A gleam** (`0000:3220`) runs over the part's name in four pictures, the last
of them the name as it was, and ends in a star at its last letter, in five: nine
steps of 2 ticks, and a tenth that takes the star away. It comes again with a
chance of 1 in 40 every 2 ticks.

**About the game** (`0000:263d`) is Al's portrait with two pages, 303 and 320.
**How to order** (`0000:26c4`) is four screens, 339, then 396 and 389 with a
picture, 358 and 380. The two pages and the first of the screens wait for Enter
or Space, with arrows beside the prompt; the other screens for any key, though
their prompt (407) asks for Enter. Esc goes back to the title.

1.02 leaves out the screen of 396 and 389.

**Back to DOS** (`0000:399b`) leaves a screen of text on how to order.

## In Reluva

`Game` goes from `playStory` to `Title`, the game, `Ending` and the title again,
in place of the two programs and their file. `Scene` has the page that the next
picture is made on, the ways it appears and the fades. `revealPieces` gives the
pieces in which a picture appears, in order.

- **Pace.** The logos move a pixel in 1.1 ms, or three in 2.5; a picture takes
  0.1 seconds to appear, and the story's 0.17. The original does these as fast
  as the PC manages, and these are near a film of it on DOSBox at 8,000 cycles.
- **Order.** Scattered squares have an order of their own each time, by
  Reluva's own random numbers.
- **A controller** chooses, goes back and moves as Game Controls says
  ([menu](menu.md#in-reluva)).
- **Back to DOS** ends the game: no screen of text is left behind.
- **1.02's screens** for ordering are 1.01's four.

## Sources and checks

- **Where the facts come from:** `paga1.001` at the addresses above.
- **How it was checked:** the original was filmed in DOSBox, and Reluva's
  screen laid over the film's: the logos where they stop, the story's first
  four pages, the title, its menu, the scores and the four ordering screens are
  the same, every pixel. See
  [Part 1's TESTING.md](../games/paganitzu1/TESTING.md#against-the-original).
- **Not in a film:** the story's last two pages, the two about the game, and
  the spiral half way. *(from the code)*

## Open questions

- Parts 2 and 3: this page is Part 1's. They come in phases 6 and 7 of
  [the plan](../PLAN.md#phases).
