# Paganitzu: story, title and menu

> **Status:** done · **Code:** `src/engines/paganitzu/ui/title.cpp`, `src/engines/paganitzu/ui/title_look.cpp`, `src/engines/paganitzu/ui/story.cpp`, `src/engines/paganitzu/ui/scene.cpp`, `src/engines/paganitzu/render/reveal.cpp` · **Checked against:** the original running · **Confidence:** confirmed unless marked

## Overview

Before and between games a part shows its makers' logos, its story and a title
with a menu. That's a program of its own, such as Part 1's `paga1.001`, which
starts the game and is started again when the game ends. The parts go the same
way, with other pictures and pages ([Part 2](#part-2s-pictures-and-pages),
[Part 3](#part-3s-pictures-and-pages)). Addresses are in 1.01's `paga1.001`, but
in those two sections. What's
written is all [messages](../formats/messages.md), given here by their numbers.

## How it works

### Between the programs

Each program ends by starting the next, and tells it what it needs in a line of
text, `PAGA1.TMP`:

| Written by | When | What |
|---|---|---|
| The title (`0000:1c45`) | A game starts | The graphics, `-E` or `-C`; `-Q` for no sound; the joystick's limits |
| The game (`73c1` in `paga1.002`) | The last life lost, or *Quit* | The same, and `-KSTITLE` with the score, `-KSSCORE` |
| The game (`767b`) | Room 20 left, or the code 589 | The same, and `-KSEND` with the score |

Part 2 does the same with `PAGA2.TMP`, and has a third such message, `-KSMID`,
for its [scene after room 10](ending.md#part-2s-middle-scene). In Part 3 the
line is in `PAGA3.TMP`, and after room 20 the game starts `paga3.018`, the
ending, which goes on to the title's program.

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

### Part 2's pictures and pages

In `paga2.001`, from `0000:0b01` on.

| | Part 1 | Part 2 |
|---|---|---|
| The story | One picture, `P1_BACKE`, and six pages | Three pictures, and seven pages: `P2IMAGE3` with 1 and 9, `P2ALFALE` with 17 and 28, `P2DOORE` with 40, 53 and 63 |
| Its text | Over the picture | In a part of each picture kept free for it: 48, 30 to 287, 173; then 0, 20 to 168, 160; then 140, 30 to 316, 160 |
| Each picture | Comes in as a spiral | The same, over the whole screen, and over the last one |
| The makers | 285 | 67 |
| The gleam | Ends in a star, and rests | Four pictures at 32, 39, round and round without a rest (`0000:3142`) |
| About the game | Al's portrait, with 303 and 320 | The dagger, `P2_DAG3E`, which comes in at 112, 10 and goes on to 200 (`0000:31c0`), with 85 and 102 |
| How to order | 339; 396 and 389 with a picture; 358; 380 | 132; 151 with a picture of cards; 173 |
| The prompt under a page | 407 | 200 |
| A name for the scores | 408 | 121 |

### Part 3's pictures and pages

In `paga3.001`, segment `0000`.

| | Part 3 |
|---|---|
| The story (`0a9b`) | Four pictures over the whole screen, and nine pages: `SKULLE` with 1, 7 and 12, `OMIALDAG` with 16, `ALDEAD` with 19 and 23, `GUTS1E` with 28, 39 and 49 |
| Its text | In a part of each picture: 0, 34 to 319, 86; 0, 150 to 319, 199; 45, 14 to 300, 60; 152, 33 to 315, 141 |
| The makers | 56 |
| The gleam | On five letters of the name (`13f0`), each by itself: five pictures of 25 x 25 pixels from `P3TITANI`, and back. Each letter starts with a chance of 1 in 50 a step (`3320`) |
| About the game (`27b7`) | The skull, `OMISKULL`, at 205, 5, which stays there, with 74 and 91 |
| How to order (`283e`) | 110; 129 with a picture of cards; 151 with the same |
| The prompt under a page | 178 |
| A name for the scores (`447a`) | 179 |

The [name typed](score-and-lives.md#the-high-scores) is in a box of another
colour in each part: blue, red and magenta, and Part 3's begins 3 pixels further
left.

### On CGA

The programs are the same, and take another way where they draw. Which library a
part has its pictures in is on [their page](../formats/picture-libraries.md).

| | EGA | CGA |
|---|---|---|
| Colours | 16 | 4. Black, green, red and brown in play, and in Part 1's ending and the title after it; elsewhere black, bright cyan, bright magenta and white. In Parts 2 and 3 the title is in the dim ones of these after the story |
| A screen goes | By fading | At once in Part 1. In Parts 2 and 3 every fifth line turns black, then the ones beside them, in five steps of a tick (`0746:43f3` in `paga2.001`) |
| Pictures and boxes | Start at whole bytes, 8 pixels apart | The same, a byte being 4 pixels |
| The title's window | 40, 136 | Black, with places of its own for each page |
| The gleam | Runs over the name | None |
| Letters | Outlined in black | The same, in the [message's own colour for CGA](../formats/messages.md) |
| Part 3's walls and worlds, as they change | The colours flash | The background is black and white by turns for half a second (`0000:9135` in `paga3.002`) *(from the code)* |

Messages have places of their own for CGA where EGA's wouldn't fit: 291, 296 and
297 are Part 1's three pages under the title, 73, 78 and 79 Part 2's, and 62, 67
and 68 Part 3's.

## In Reluva

*Graphics* in the game's options has `Artwork` load one set of pictures or the
other. What's drawn asks `Artwork` which it is, and has a colour for each
(`Ink`).

`TitleLook` has what differs from part to part. `Game` goes from `playStory` to
`Title`, the game, `Ending` and the title again, in place of the two programs
and their file. `Scene` has the page that the next picture is made on, the ways
it appears and the fades. `revealPieces` gives the pieces in which a picture
appears, in order.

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

- **Where the facts come from:** each part's `.001` at the addresses above.
- **How it was checked:** the original was filmed in DOSBox, and Reluva's
  screen laid over the film's: the logos where they stop, the story's first
  four pages, the title, its menu, the scores and the four ordering screens are
  the same, every pixel. See
  [Part 1's TESTING.md](../games/paganitzu1/TESTING.md#against-the-original).
- **Not in a film:** the story's last two pages, the two about the game, and
  the spiral half way. *(from the code)*
- **Part 2's** was filmed as well: its logos, the whole story, the title, its
  scores and makers, the pages about the game and on ordering, and the name
  typed were all found in Reluva's ([Part 2's
  TESTING.md](../games/paganitzu2/TESTING.md#against-the-original)).
- **Part 3's** was filmed alike ([Part 3's
  TESTING.md](../games/paganitzu3/TESTING.md#against-the-original)). What isn't
  in Reluva's is the gleam, which comes by chance, and moments at which the
  original was still drawing.

- **CGA's** were filmed in each part: the story, the title and all its pages,
  and a name typed. Every picture that stays is in Reluva's, but for the arrows'
  blinking, the scores themselves and the name's letters.

## Open questions

None.
