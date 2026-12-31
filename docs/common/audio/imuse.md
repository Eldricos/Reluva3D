# iMUSE music (`.imu`)

## What it is

Recorded music for LucasArts' iMUSE, the system that joins one piece to
the next as a game goes on: samples, with a map of their parts and of the
places to jump between, packed in blocks (`MCMP`). Reluva reads and plays
it in `src/audio/imuse.cpp` (`reluva::audio::ImuseMusic` and
`reluva::audio::ImuseStream`), from Star Wars: Force Commander's player in
`focom.exe` and its 30 files *(from the code)*.

## What Reluva supports

- **Blocks** that aren't packed, and ones packed as [VIMA](vima.md). A
  block is unpacked as it's played, so a long piece takes little memory.
- **Samples** of 16 bits, mono or stereo.
- **The jumps**, with their fades: a piece plays round its loop for ever,
  until it's told to play on (`ImuseStream::setHook`).
- **Not handled:** other ways of packing, and the map's `TEXT` and `SYNC`,
  which are for the game's program. Going from one piece to another is the
  game's to do.

## The format

Numbers are big-endian.

### The packed file

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `MCMP` |
| 4 | 2 | Blocks |
| 6 | 9 each | For each block: how it's packed, as a place in the names (1), its size unpacked (4) and packed (4) |
| | 2 | The names' size |
| | | The names, each ended by a 0: `NULL` and `VIMA` |
| | | The blocks, one after another |

The first block isn't packed, and is the music's header, up to its first
sample. Each other holds samples: 8,192 bytes unpacked, the last fewer. In
the game's files they're all VIMA. The samples of one that isn't packed
are taken to be little-endian, as the program copies them to be played
*(inferred)*.

### The music's header

Chunks, each a tag (4 bytes) and a size (4): `iMUS` holds `MAP ` and then
`DATA`, the samples. `MAP ` holds these. A place is in bytes from the
file's start as unpacked, its header with it.

| Tag | What it holds, 4 bytes each |
|---|---|
| `FRMT` | Where the samples start, 1, bits a sample (16), samples a second (22050), channels (2) |
| `REGN` | A part: where it starts, and its length |
| `JUMP` | Where it's taken, where it goes, its hook, its fade in milliseconds |
| `STOP` | Where the music ends |

`STOP` is 8 bytes past what the blocks hold, and in one file
(`1003 - Tatooine3.imu`) 500 bytes before it: Reluva goes by the blocks.

### How it plays

- **A jump** (`0x6b1250`) is taken when the music reaches it, if its hook
  is 0, unless the game has set the player's own hook to `0x80`; or if its
  hook is the player's. A hook that had its way is set back to 0
  (`0x6b4cc0`).
- **A fade** (`0x6b1327`, `0x6b1550`): what comes after the jump's place
  goes on beneath the new part for the jump's time, or for as long as
  there's any left. The old goes from full to nothing in a straight line,
  and the new from nothing to full.

Of the game's 30 pieces, 25 have one jump, from the end of a loop to its
start, with hook 0 and a fade of 50 to 1,000 ms; the other 5 play through.
Two of the pieces (`1121` and `1123`, Coruscant) have the same samples,
and differ in their maps alone.

## Sources and checks

- **Where the facts come from:** `focom.exe` of Force Commander's US
  retail 1.0, whose addresses these are, and its files.
- **How it was checked:** all 30 files unpacked, to the sample
  (`reluva-tool gamepp music`). In 7 of the 25 loops, the tenth of a
  second after the jump's place is nearly the same sound as the one after
  where it goes (a correlation over 0.95), less than 4 ms off, so the
  places are read right *(confirmed)*. `common.unit.imuse` plays made-up
  music with its jumps and fades, and damaged files. It hasn't been
  listened to, nor compared with the game as it plays.
- **Confidence:** from the code unless marked.

## Used by

- **`gamepp`**: Force Commander's music, in the data viewer
  ([its page](../../engines/gamepp/systems/data-viewer.md)).

## Open questions

- The game's mixer fades in steps of its own pieces of sound; Reluva does
  it by the sample.
