# X-Wing Alliance: music (`.IMC`)

> **Status:** decoded · **Code:** `src/engines/xwing/formats/music.cpp` · **Checked on:** English 1.0, all 51 files · **Confidence:** confirmed unless marked

## Overview

The music, in `MUSIC/` and its folders, 22050 Hz and stereo. A piece is
in parts, and the game moves between them as what happens changes: the
player for it is LucasArts' iMUSE. The sound is
[VIMA](../../../../../common/audio/vima.md), as the movies'.

## Layout

Numbers are big-endian throughout.

### Blocks

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `MCMP` |
| 4 | 2 | How many blocks |
| 6 | 9 each | A block: how it's coded (1 byte), its size unpacked and its size here (4 bytes each) |
| | 2 | How long the names are: 10 |
| | 10 | `NULL` and `VIMA`, each with a zero: the codings 0 and 1 |
| | | The blocks |

The first block isn't coded, and is the [map](#the-map). The rest are
VIMA, 8192 bytes unpacked each but for the last. The program reads the
table at `0x57cee0` and a block at `0x57d2d0`. It knows a second way to
code a block (`0x57ea60`), which no file has *(from the code)*.

### The map

`iMUS` and a size, `MAP ` and its size, chunks, then `DATA` and the
sound's size. A chunk is a tag, its size and:

| Chunk | Numbers, 4 bytes each |
|---|---|
| `FRMT` | Where the sound starts, 1, bits a sample (16), rate (22050), channels (2) |
| `TEXT` | A place, and a string |
| `REGN` | Where a part starts, and how long it is |
| `JUMP` | From, to, its hook, how long to fade in milliseconds |
| `STOP` | Where the sound ends |

Places are bytes from the start of the first block, unpacked.

## Behaviour

A jump is taken at its place if its hook is the one asked for, which it
uses up, else the music goes on (`0x5853b0`) *(from the code)*. A piece that
loops has a jump of hook 0 near its end, and none is asked for then.

The game's pieces are in a table of states at `0x5f22ec`, 76 bytes each,
and pieces between them in another at `0x5f2b40` *(from the code)*:

| Offset | Size | Field |
|---|---|---|
| 0 | 32 | The piece's name |
| `0x20` | 4 | How it's changed to |
| `0x24` | 4 | Its number, from 1100; from 2000 for those between |
| `0x28` | 24 | The state's name, such as `ChalReb` |
| `0x40` | 4 | The one to go on to |
| `0x44` | 4 | How many hooks |
| `0x48` | 4 | How long to fade in milliseconds, 800 for 0 |

A piece with hooks has jumps from its start to its other parts: six in
the challenge's, two in the panic's, the confident's, the climax's and
the family room's. Each time a state starts, the game asks for the next
of them, then for none, so it begins at another part (`0x57f82a`).

In flight the state follows the fight (`0x4effe0`), in the family's
music in a family mission and in the Rebels' otherwise *(from the code)*:

| State | When |
|---|---|
| Intro | Before any fight, or with the nearest enemy far off |
| Waiting | No enemy left |
| Success, failure | The mission is won or lost |
| Panic | A missile coming, the hull nearly gone, a starship close, or far outnumbered |
| Climax | One goal left |
| Confident, challenge | By how the two sides' numbers compare |

## In Reluva

`parseMusic` (`src/engines/xwing/formats/music.h`) reads the sound, and
the parts, jumps and names in its frames. The data viewer's Music page
draws the sound with its parts and jumps, and plays it from start to end.
`reluva-tool xwing formats <install> -only .imc` reads them all.

## Sources and checks

- **Where the facts come from:** the files compared, and the program at
  the addresses above.
- **How it was checked:** all 51 read to their last byte, every block
  decoding to its size. The coding itself was compared with the original
  player's output through the movies ([movies.md](movies.md)); the music
  wasn't, nor heard by anyone. `xwing.unit.formats` reads a map made in
  the test.
