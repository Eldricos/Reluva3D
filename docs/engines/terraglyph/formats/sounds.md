# TerraGlyph: the sound files (`.DAT`)

> **Status:** decoded · **Code:** `src/engines/terraglyph/formats/sounds.cpp` · **Checked on:** the English GSP CD's three files, all 1,067 sounds read (December 2026) · **Confidence:** layout confirmed; behaviour from the code unless marked

## Overview

The game's sounds are in three files in the CD's `scooby` folder, each
opened as the game starts (0x435221):

| File | Sounds | Of what |
|---|---|---|
| `MUSIC.DAT` | 17 | The music: stereo, 20 minutes |
| `SFX.DAT` | 282 | The effects, 9 minutes |
| `VOICE.DAT` | 768 | The voices, 43 minutes |

They are read from the CD's `scooby` folder
([game-files.md](../systems/game-files.md#finding-the-cd)).

Each file is a header, the sounds one after another, then a table of
their names. Every part starts on a 2 KB block. Numbers are
little-endian.

## Layout

### The header

Read at 0x43d2d0, 0x800 bytes; the rest of the block is zeros.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | 1, or the program says "Invalid sound data file" (0x43d331) |
| 4 | 4 | How many sounds |
| 8 | 4 | Where the table is: after the last sound |
| 12 | 4 | 0 |

### The table

0x44 bytes a sound, in the order of the sounds in the file. The program
sorts them by name as it reads them (0x43d406).

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Where the sound's header is |
| 4 | 64 | Its name, ended by a zero: `Room.What_CHARACTER`, as `Sign_In.SHAGGY.Type_Name` |

After a name's zero, the rest of its 64 bytes are left over from the
names before it, as the tool that wrote the file had them.

### The entries

Each sound is an 8 KB header, then its samples, then up to two blocks
of bytes no one reads, which are left over from other sounds. The
program reads the header at 0x445b0b (effects) and 0x446d92 (streamed
sounds):

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | The samples' size, in bytes |
| 4 | 4 | Samples a second: 22,050, but for 25 sounds at 44,100 |
| 8 | 1 | Channels: 2 in the music, 39 effects and a voice, else 1 |
| 9 | 1 | Bits a sample: 16 |
| 10 | 1 | 0 |
| 11 | 1 | Its volume: 100 in all but 13 effects, as water and ripples, which have 64 to 90 *(from the code)* |
| 12 | 1 | 1 if the sound loops, else 0 |
| 13 | 1 | Lip shapes a second: 12, 15 or 30, or 0 with none *(from the code)* |
| 14 | 2 | How many lip shapes |
| 16 | that | The lip shapes, a byte each |

The rest of the 8 KB is zeros, and the samples start at 0x2000:
plain PCM, interleaved when stereo.

The lip shapes last as long as the sound, to within a tenth of a
second in most voices: 19 at 12 a second for a voice of 1.54 s, 64 at
30 for one of 2.13 s. The program copies the count, the rate and the
shapes (0x443ce0), and the shape shown is the one at the rate times
the sound's place in seconds, while there are that many (0x443b96)
*(from the code)*. The 11th byte is the sound's volume: one other
than 100 is logged as "volume set lower", and DirectSound is given
the byte, scaled by the volume setting, times 100, less 10,000, in
hundredths of a decibel (0x445d1d). So 100 is full, and each point
below it a decibel less *(from the code)*.
Their low four bits are 0 to 6, and some have 0x70, 0x80, 0x90 or
0xA0 added. Perhaps those are the mouth and something else, an
expression *(guessed)*.

A sound that loops is played again from its start when it ends: an
effect with DirectSound's looping flag (0x445e38), a stream by going
back to its first sample (0x446769). Nine of the music's 17 loop: the
rooms', and the Quit screen's. The title's and the films' play once.

## Behaviour

### Where the game starts a sound

The program doesn't start the samples at 0x2000. It reads the first
0x800 bytes. Then it takes the lips' count plus 16, rounds it up to a
whole block, reads the rest of the header if that is bigger, and reads
the samples from where its reading has got to (0x445b16, 0x446dc2).
For every sound but one, that is 0x800 bytes in. So it plays 0x1800
bytes of the header's zeros before the sound, and stops 0x1800 bytes
before the sound's end: 0.14 s of a sound at 22,050 a second in one
channel, half that in two or at 44,100. The one is the voice with
5,017 lip shapes, whose samples it starts at 0x1800.

A recording of the game agrees *(confirmed)*. In the Guest Book,
Shaggy's "type your name" voice (`Sign_In.SHAGGY.Type_Name`) matches
the file's samples, 0.988 alike with the music under it, up to 0x1800
bytes before its end. From there it matches nothing.

## In Reluva

`SoundFile` (`src/engines/terraglyph/formats/sounds.h`) reads the
header and the table, and each sound's header and samples when asked.
It gives the samples as written, from 0x2000, or as the game plays them
(`SoundSamples::kPlayed`). The hosted game reads the files itself, so it
plays them as the original does.

`reluva-tool terraglyph dat-list <file>` lists a file's sounds with
their headers. `reluva-tool terraglyph dat-sound <file> <entry>
<file.wav>` writes one, named or numbered, as a WAVE file, and lists
its lips. `-played` gives the samples the game reads.

## Sources and checks

- **Where the facts come from:** the three files of the English GSP CD;
  `Scooby.exe`'s code at the addresses given; a recording of a run in
  the Guest Book.
- **How it was checked:** `reluva-tool terraglyph dat-list` read all
  1,067 sounds of the three files, each with its samples inside its
  entry. Read from 0x2000, each sound ends near silence, and the bytes
  after it are unrelated. `terraglyph.unit.sounds` checks the reader on
  a file built in the test.

## Open questions

- What the 11th byte does, if anything: the code that reads it hasn't
  been found.
- What the lip shapes' values stand for, and what the high bits add.
