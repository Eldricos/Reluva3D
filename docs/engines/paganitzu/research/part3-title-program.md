# Part 3's title and ending programs: an address map

A working note on `paga3.001` and `paga3.018`, version 1.02, unpacked: 132,130
and 146,670 bytes, made of compiled BASIC and pcxLib, as [Part
2's](part2-title-program.md) is. Everything here is read from the code. What it
adds up to is on the pages of the [title](../systems/title.md), the
[ending](../systems/ending.md#part-3s) and the
[high scores](../systems/score-and-lives.md#the-high-scores).

## The title, `paga3.001`

All in segment `0000`.

| Address | What it does |
|---|---|
| `0a9b` | The story |
| `13f0` | The title: its letters, which `33c1` cuts out and `3320` moves |
| `27b7` | About the game; `37d9` the skull beside it |
| `283e` | How to order |
| `447a` | A name typed for the high scores |

Its procedures:

| Address | What it does |
|---|---|
| `4d44` | Waits for a key, or half a minute |
| `4e39` | Writes a text: outlined, or typed letter by letter |
| `53e8` | The colours: all black, and fades |
| `570f` | A box with a frame |
| `5bd8` | Shows a message by its number |
| `5d2e` | Waits some seconds |
| `5d74` | Asks for the joystick to be held still, and takes its limits |
| `7ae0` | The end's last pages, before the scores |

## The ending, `paga3.018`

Segment `0000` has it as far as the fight, and `08dd` the rest.

| Address | What it does |
|---|---|
| `0036` | The ending on CGA: `0517` and `0632` a picture with its text, `070c` a box |
| `03de` | The skull sends Al |
| `0941` | Through time |
| `0b7a`, `109c` | Maria comes, and speaks |
| `144b` | To the hut |
| `17b1`, `1d44` | Devasco speaks, and makes Al a man |
| `206c`, `2671` | The plans, and the week |
| `2916`, `3037` | At night, and back in time |
| `34f2` | The fight: `3d08` the god comes, `4098` the dagger, `537f` the struggle, `4918` the tear |
| `08dd:0d90` | The fight goes on: `1132` the spirit leaves, `19e0` the pit, `2241` it returns, `2783` the leap |
| `08dd:2a89`, `08dd:35c9` | The three talk, and the sunset |
| `4d8e`, `4fc7` | The fire and the river; Al walks in |
| `5251`, `5422` | The two fires; the god in pain |
| `5f8f`, `6095` | The sounds of magic |
| `619b`, `621a` | Yellow fades away, and comes back |
| `6302` | To the title's program |
| `6537` | Shows a message by its number |
| `668d` | The colours: fades, and `686c` to white, `68fd` back |
| `69b5` | Writes a text |
| `6f61` | Waits some seconds |
| `08dd:3ab3` | The spirit hangs in the air |
