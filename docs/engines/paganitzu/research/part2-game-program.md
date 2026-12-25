# Part 2's game program: an address map

A working note on `paga2.002`, version 1.02, unpacked: 191,040 bytes, made
of compiled BASIC and a little C. Everything here is read from the code. The
rules it adds up to are on the [systems/](../systems/) pages.

## Modules

| Segment | What it is |
|---|---|
| `0000` | The first BASIC module, `P2_MC`: the game |
| `0cee` | The second, `P2_MD`: procedures. Code to `579b` |
| `1482` | The BASIC runtime, the same as Part 1's: its calls are 6 bytes further on than [there](part1-game-program.md#the-runtimes-calls) |
| `1e21` | The floating point's routines |

## The first module's routines

Reached by `GOSUB` and `GOTO`, as BASIC lines are; an address is where the
code starts.

| Address | What it does |
|---|---|
| `0030` | Reads `PAGA2.TMP`, the pictures, the rooms and the tables |
| `0698` | A new game |
| `06f8` | Goes on after the middle scene |
| `0756` | A room's start: `0add` levers and burners, `0ca5` crawlers and wraiths |
| `1128` | The main loop; from `120c` on, the rooms' events |
| `125c` | Whether the lava's time has come |
| `12bc` to `3646` | The events of each room ([below](#the-rooms-events)) |
| `1c0a` | Al slips |
| `1dc2`, `1e92`, `2778`, `28a2` | A hint's sign rises, and sinks |
| `1fc6` to `236e` | The visitor comes; `2384` takes the hat |
| `29eb` | The visitor tells the hint; `2fbc` skipped with Esc |
| `2f4a` | The visitor goes |
| `302e` | The visitor plays about; `3108` leaps, `3274` looks around |
| `3675` | Al dies |
| `37e2` | Keys and joystick; `39ed` the menu's answers |
| `3c11` | A half step of Al |
| `3dcb` | What's in Al's way |
| `4214` | A boulder into lava |
| `4b78` | The way out: `4dbd` and `4e01` to the ending, `4e0e` to the middle scene |
| `4e1c` | The creatures, each in turn; crawlers and wraiths from `519b` |
| `5bd1` | A crawler's tail; `5eb6` one that can't move |
| `6241` | A burner |
| `6658` | A wraith beside a lever |
| `696c` | An amulet put down; `6987` and `69b8` its times |
| `6a61` | It goes off; `6be4` what it takes |
| `6cd6`, `6ebf` | Sparkling gems |
| `70f0` | Lava |
| `71c7` | A boulder pushed |
| `74c3` | Ends a half step at once |
| `74da`, `7536` | A life less, a life more |
| `75c9` | The amulets on the panel |
| `76e4` | The score: carrying from `7737` |
| `77f6`, `786c`, `790c`, `7ae5` | The room's number, the lives, the bonus, the keys on the panel |
| `79b2` | A key taken |
| `7b5b` to `7d31` | A digit, 0 to 9 |
| `7d36` | Pause |
| `7dfe` | After loading a saved game; `7e5f` a point of the bonus less |
| `7eb7` | Codes |
| `804e` | The hint: `8204` and `8298` the mouth, `84f2` the bonus left out, `85a4` its messages |
| `93c1` | Counting points, from `95df` |
| `9831` | To the title |
| `9aeb` | To the ending |
| `9da5` | To the middle scene |
| `a0f5` | Draws the room again |
| `a359` | Cells that turn |
| `a50c` | The panel |

### The rooms' events

Where each room's own part starts:

| Rooms | Addresses |
|---|---|
| 1 to 5 | `12bc`, `12eb`, `131a`, `161c`, `164b` |
| 6 to 10 | `1679`, `1857`, `1886`, `18b4`, `18e3` |
| 11 to 15 | `1911`, `1976`, `19a4`, `19d2`, `1a01` (its walls `1a48`, the dream `1bbb`) |
| 16 to 20 | `333c`, `3525`, `35ea`, `3618`, `3646` |

## The second module's procedures

| Address | What it does |
|---|---|
| `00fd` | The menu, its questions, saving and loading, and the entry of a code |
| `1e92` | A wait, or a sound by its number; the sounds from `1ec9` |
| `22da` | Draws a cell by its number |
| `48b5` | A box with a frame |
| `53b0` | Writes a text in the game's letters |

## Variables

What's saved, from `3618` on, is in the table on
[saved games](../formats/saves.md#a-saved-game): word *n* is at
`3618 + 2n`. The rest that matter:

| Address | What it holds |
|---|---|
| `5d2c` | The rooms' table 21, the order of the cells |
| `5eae`, `6030` | Their tables 22 and 23: where a cell is on the screen |
| `6306`, `6308` | EGA, CGA |
| `630a` | Whether the joystick is used |
| `630c` to `6312` | The keys Up, Down, Left, Right as the program holds them |
| `6314` | Sound |
| `63aa` to `63b0` | Whether Up, Down, Left, Right are held |
| `63b2` to `63b8` | Enter, Space, Esc, F1 |
| `68a2`, `68a4` | Not to be killed; points doubled |
| `68ae` | The creature whose turn it is |
| `68b2` | Whether the room has gems left to sparkle |
| `68b8` to `68bc` | What cells turn from, into, and by |
| `68be` | When the half began |
| `68ea` | Al is half way through a step |
