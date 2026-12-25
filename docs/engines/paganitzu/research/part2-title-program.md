# Part 2's title program: an address map

A working note on `paga2.001`, version 1.02, unpacked: 151,426 bytes, made of
compiled BASIC and pcxLib, as [Part 1's](part1-title-program.md) is.
Everything here is read from the code. What it adds up to is on the pages of
the [title](../systems/title.md), the
[ending and the middle scene](../systems/ending.md) and the
[high scores](../systems/score-and-lives.md#the-high-scores).

## Modules

| Segment | What it is |
|---|---|
| `0000` | The first BASIC module: the title. Code to `745e` |
| `0746` | The second: the middle scene and the ending. Code to `46be` |
| `0bb2` | The BASIC runtime |

## The first module's routines

| Address | What it does |
|---|---|
| `0b01` | The story |
| `11be` | The title: its pictures and its windows |
| `25d9` | About the game |
| `2660` | How to order |
| `3142` | A step of the gleam; `31c0` the one on the dagger |

Its procedures:

| Address | What it does |
|---|---|
| `47b5` | Waits for a key, or half a minute |
| `48aa` | Writes a text: outlined, or typed letter by letter |
| `4e59` | The colours: all black, and fades, from `50f2` |
| `5211` | A box with a frame |
| `56da` | Shows a message by its number |
| `5830` | Waits some seconds |
| `5875` | Asks for the joystick to be held still, and takes its limits |

## The second module's procedures

Both scenes are in one procedure, from `0033` on:

| Address | What it does |
|---|---|
| `00c0` | The middle scene: `06b4` its colours, `1212` Al leaves |
| `170c` | The ending: `26d4` the dagger flies, `2cdb` hangs in the air, `2f39` strikes; `3b49` how it bobs |
| `3c9d` | A blink |
| `3ee0` | The flames |
| `415f` | Lightning |
| `43f3` | On CGA, wipes a screen away line by line |
