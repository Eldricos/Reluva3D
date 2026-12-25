# Part 1's game program: an address map

A working note on `paga1.002`, version 1.01, unpacked: 161,024 bytes, made
of compiled BASIC and a little C. Everything here is read from the code. The
rules it adds up to are on the [systems/](../systems/) pages.

1.02's is the same map up to `0000:4637`. There, in pushing a boulder, it has
a test of the dark flag more, of 10 bytes, so the rest of the first module is
10 further on. The second module and the keyboard's are the same bytes, and
the segments from `0986` on are one higher.

## Modules

| Segment | What it is |
|---|---|
| `0000` | The first BASIC module, `P1_MC`: the game. Code to `7afd`, then tables of places for errors and lines |
| `0986` | The second, `P1_MD`: procedures. Code to `4df6` |
| `0fb9` | The keyboard's interrupt, written in C |
| `1068` | The BASIC runtime |
| `1a06` | The C library's and the floating point's routines |
| `1dfa` | Data |

## The first module's routines

Reached by `GOSUB` and `GOTO`, as BASIC lines are; an address is where the
code starts.

| Address | What it does |
|---|---|
| `0030` | Reads `PAGA1.TMP`, the pictures, the rooms and the tables |
| `0413` | A new game |
| `04d2` | A room's start |
| `0b23` | The main loop; from `0c63` on, the rooms' events |
| `2575` | Turned to stone |
| `2702` | Killed by a spider |
| `284a` | Dead: the loop until a key |
| `28e9` | A drawing in the loop while dead |
| `298b` | Keys and joystick; the menu's answers |
| `2cf2` | A half step of Al |
| `355f` | The end of Al's turn |
| `3584` | What's in Al's way; the wig from `3931`, then the way out, to `3e70` |
| `3e76` | Sparkling gems |
| `418b` | Water |
| `44d1` | A boulder pushed |
| `488a` | Ends a half step at once |
| `4965` | The creatures, each in turn; spiders from `4a45` |
| `51e2` | Spikes; `55ab` a spear through Al |
| `59b2` | A snake; `5dc2` its shot |
| `60b8` | A trapped spider |
| `62ce` | A life less; `6319` the game's end |
| `632a` | A life more |
| `63ce` | The score: carrying, and its digits on the panel |
| `64e0`, `6556`, `65f6`, `67b5` | The room's number, the lives, the bonus, the keys on the panel |
| `669c` | A key taken |
| `682b` to `69d2` | A digit, 0 to 9 |
| `6a06` | Pause |
| `6af0` | After loading a saved game |
| `6b23` | Codes |
| `6c60` | An inscription |
| `6fc3` | Counting points |
| `7350` to `73bc` | Errors: loading, saving, no such file |
| `73c1` | To the title |
| `767b` | To the ending |
| `7935` | Draws the room again |

`6aba` saves the game as `P1_GAME.SAV`, without a number. Nothing reaches
it.

## The second module's procedures

| Address | What it does |
|---|---|
| `00c9` | The menu, its questions, saving and loading, and the entry of a code |
| `1b85` | Waits some seconds |
| `1bcb` | Two puffs, and Al at a pad's other end |
| `1c7b` | Shows a message by its number |
| `1e01` | Waits for a key, or some seconds |
| `1eb3` | A puff of dust |
| `1f1f` | Draws a cell by its number |
| `2ac0` | A sound by its number |
| `2c9a` | The panel on the left |
| `2d79` | A box with a frame; with four 0s, the text on ordering from `326c` on |
| `3836` | Writes a text in the game's letters |
| `3a59` | Draws one of a scene's tiles |

## Variables

What's saved, from `3618` to `3c75`, is in the table on
[saved games](../formats/saves.md#a-saved-game): word *n* is at
`3618 + 2n`. The rest that matter:

| Address | What it holds |
|---|---|
| `3c76` | The rooms file |
| `5c20` | Its table 21, the order of the cells |
| `5da2`, `5f24` | Its tables 22 and 23: where a cell is on the screen |
| `616a`, `616c` | EGA, CGA |
| `616e` | Sound |
| `6170` to `6176`, `6178` | The joystick's limits; whether it's used |
| `62d2` to `62d8` | The keys Up, Down, Left, Right |
| `62da` to `62e2` | Enter, Space, Esc, F1, F6 |
| `62e4` to `62ee` | Ctrl, A, L, Tab, P, Alt |
| `62f0`, `62f2` to `6304` | Del; the digits 1 to 9 and 0 |
| `6a74` | The creature whose turn it is |
| `6a76`, `6a78` | Not to be killed; points doubled |
| `6a7c` | When the half began |
| `6a94` | The creatures' picture, 1 to 6 |
| `6b76` | Al is half way through a step |
| `6b7e` | What the menu answered |

## The runtime's calls

Named by what they do, and by the values the game gives them, against
Microsoft's published description of the statements.

| Address in `1068` | Statement |
|---|---|
| `8e6c`, `8e8f` | `GOSUB`, `RETURN` |
| `8eb7`, `8ebe` | `ON … GOSUB`, `ON … GOTO`, with their table in the code after the call |
| `82e9`, `82be` | A procedure's start and end |
| `42c6`, `420a`, `3b14`, `934e` | `PUT`, `GET`, `LINE`, `DRAW` |
| `8873`, `888d` | The points those take |
| `84fe`, `8318`, `83b7`, `8344`, `7835` | `SCREEN`, `COLOR`, `CLS`, `LOCATE`, `PRINT` |
| `9760`, `4a5c` | `SOUND`, `PLAY` |
| `97e4`, `92ca` | `TIMER`, `RND` |
| `1d71`, `1d86` | `STICK`, `STRIG` |
| `162c`, `173f`, `1f0c`, `1eb4`, `607a` | `OPEN`, `CLOSE`, `BLOAD`, `BSAVE`, `DEF SEG` |
| `8092`, `810f`, `200e` | `ON ERROR`, `RESUME`, `RUN` or `CHAIN` |
| `7c77`, `7cb4`, `7c3e` | Joining, comparing and setting strings |
| `7dea`, `7dd3`, `7d1d`, `7d2d`, `7f38` | `MID$`, `RIGHT$`, `LEN`, `ASC`, `STR$` |
