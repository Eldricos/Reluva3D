# Part 1's title program: an address map

A working note on `paga1.001`, version 1.01, unpacked: 149,730 bytes, made of
compiled BASIC and pcxLib, a library of Genus Microprogramming's. Everything
here is read from the code. What it adds up to is on the pages of the
[title](../systems/title.md), the [ending](../systems/ending.md) and the
[high scores](../systems/score-and-lives.md#the-high-scores).

1.02's leaves out one of the four screens on how to order, so what follows it is
at other places. It hasn't been mapped.

## Modules

| Segment | What it is |
|---|---|
| `0000` | The first BASIC module: the title. Code to `7550` |
| `0755` | The second: the ending. Code to `2640` |
| `09b9` | The BASIC runtime |
| `15b8`, `15d6` | pcxLib's effects: which one, the size of its squares, its delay; showing a picture with it |
| `16f8`, `1718`, `1991` | Pictures loaded and freed; the display; pictures of the program's own |
| `19ee`, `1aab`, `1b97` | Parts of pictures copied |
| `1cac` | Data |

## The first module's routines

| Address | What it does |
|---|---|
| `0030` | Reads `PAGA1.TMP`, the font, and goes where it says |
| `05a5` | The logos; `0ab0` the story, whose pages wait at `0fbe` |
| `1113` | The title: its pictures and its windows |
| `1a32` | The menu; `1c45` starts the game |
| `1e59` | The scores, then the makers from `23d0` on |
| `263d` | About the game |
| `26c4` | How to order; `2a12` shows a page of it |
| `2c8a` | Back to DOS; `399b` its screen of text |
| `2cfd` | The loop at a menu or a page: keys, joystick, the arrows; the gleam |
| `3220` | A step of the gleam |
| `3407`, `345a` | Al's portrait, with a page beside it |
| `375e` | Asks for Enter under a page |
| `3883` | Waits for any key; Esc goes to the title |
| `3f7d` | Writes the first table of high scores |
| `406a` | Takes a score: `437e` the name, `46be` its place |
| `4824` | Stops with a message if a picture failed |

Its procedures:

| Address | What it does |
|---|---|
| `495d` | Waits for a key, or half a minute |
| `4a52` | Writes a text: 1 outlined, 100 typed letter by letter |
| `5001` | The colours: 0 all black, 1 fades in, 2 fades out, 3 a slow glow of white |
| `538a` | A box with a frame |
| `5827` | Shows a message by its number |
| `597d` | Waits some seconds |
| `59c3` | Asks for the joystick to be held still, and takes its limits |

## The second module's procedures

| Address | What it does |
|---|---|
| `0033` | Writes a message in black, to take it away |
| `018e` | The ending: `0d11` the sphere rises, `0f46` the pillar sinks, `10e1` the sphere speaks, `1576` it fades |
| `1b32` | Whether to see it again |
| `1bc7`, `1ca3` | A move of the sphere: where it is, or over the pillar |
| `1ebb` | Draws the sphere, for a tick; `20b5` its glow |
| `2154`, `224e` | Lightning, the short and the long; `234b` a flash, `2455` thunder |

## Variables

| Address | What it holds |
|---|---|
| `00c8`, `00ca` | EGA, CGA |
| `00cc` | Sound |
| `00ce` to `00d4`, `00d6` | The joystick's limits; whether it's used |
| `00d8` | The score |
| `00dc` | From `PAGA1.TMP`: 1000 to go to the title, 2000 to the ending |
| `032e` | 100 when a score has just been taken |
| `03d0` | The menu's item, from 1 |
| `03e2` | How long no key has come at the menu, in turns of 10 ticks |
| `048e` | The gleam's step, from 1 |
