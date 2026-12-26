# Avoid the Noid: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files,** version 1.1: `NOID.EXE` (106,292 bytes, MD5
  `6559aa513f6fb521bd2c02a944cd7a88`) and 31 data files.
- **The program,** disassembled with Capstone, following its calls and
  jumps from its start.
- **The original running,** in DOSBox 0.74-3, as EGA, CGA and
  Hercules: the title,
  the credits and all 12 screens, with its songs and speaker recorded.
- **Published notes,** read for facts only:
  - SFProd's page on the game's cheats
    (<https://sfprod.shikadi.net/games/noid.htm>).
  - TASVideos submission 3553 (<https://tasvideos.org/3553S>).
  - PKWARE's `APPNOTE.TXT`, for the packing.
  - The ModdingWiki's pages on AdLib's songs and instruments, linked from
    [adlib-song.md](../../common/audio/adlib-song.md#sources-and-checks).
  - PixelatedArcade and Eli's Software Encyclopedia, for its releases.

## Methods

### Addresses

Written `segment:offset` in the program as loaded, whose first byte is
`0x1800` into `NOID.EXE`. `DS` is segment `0x1131`.

### The program

Turbo C 2.0, not packed. Of 70 KB of code:

| From | To | What |
|---|---|---|
| `0069:0000` | `0a04:0000` | The game: about 116 functions, 39 KB |
| `0a04:0000` | `0a50:0000` | Loading sounds, and the speaker |
| `0a50:0000` | `0b1a:0000` | The unpacker |
| `0b1a:0000` | `0c5c:0000` | The AdLib driver |
| `0c5c:0000` | `0e25:0000` | Drawing, fades and the speaker's tunes, in assembly |
| `0e25:0000` | `1131:0000` | Turbo C's library |

### Checking against the published notes

SFProd's changes to version 1.1's bytes, and TASVideos' addresses for the
random numbers and floor 29's code, fall in this copy where they should. So
they describe the same program.

### Seeing every floor and hearing every song

The game was run on copies of the player's `NOID.EXE`, each with a few
bytes changed so that it starts on the screen wanted, or plays the song or
tune wanted at the street. DOSBox saved its screen, what was written to the
AdLib's registers, and the speaker's sound. The copies stay out of the
repository, as the game does.

- **Floors:** each screen was compared, pixel by pixel, with Reluva's.
- **Songs:** the registers written, in order and in time, were compared with
  `AdLibSequencer`'s.
- **Tunes:** each note's pitch and start, measured in the recording, were
  compared with the table's.
- **Fades and movement:** films of the game played by sent keys, on copies
  whose random numbers start from a known seed. Every picture in a film was
  looked for in what Reluva shows for the same keys, or the other way round
  ([screens.md](systems/screens.md#sources-and-checks),
  [player.md](systems/player.md#sources-and-checks),
  [noids.md](systems/noids.md#sources-and-checks)). When exactly a key
  reached the game isn't known, so each was tried at every frame around its
  time until what follows matched.
- **Sound in play:** the same films, with what DOSBox played. The pictures
  gave the time of each frame, and then the runs of steady pitch in both
  were lined up. Sampled sounds were found by their shape
  ([sound.md](systems/sound.md#sources-and-checks)).
- **A rocket's hit:** the routine that decides it (`06d2:0a5a`) was run by
  itself in the Unicorn CPU emulator, on sprites placed at random, and its
  count compared with Reluva's.
- **Speed of the sampled sounds:** effect 2, made from its bits at many
  speeds, was looked for in recordings with DOSBox at several speeds; the
  best match gives the speed it played at.

### Playing by program

The access code and where the roof's keys go change with each game. So for
films of the ending, a program read them, and where the player was, from the
memory of the DOSBox it ran, and pressed the keys that led there. It wrote
down when, so the films could be compared as the others were.

For a whole game, the program gave each key in the frame that Reluva's run
has it in, which the game's clock in memory tells. At the end of each frame it
compared the game's state there with Reluva's: the random numbers' state, the
screen, the pizzas, Noid Avoiders and keys, and the place, speed, storey and
animation of the player and of every Noid, rocket, plane and balloon.

## The tools

`reluva-tool help noid` lists the engine's commands
(`src/engines/noid/tools/`).

| Command | What it does |
|---|---|
| `check <game folder>` | Reads everything in the files, and lists it with checksums |
| `files <game folder>` | Lists the files, with the size and CRC-32 of what each packed one holds |
| `page <game folder> <page> <out.png> [key...]` | Draws a page of the data viewer, after the keys given |
| `play <game folder> <seconds>:<key>... <seconds>:quit [--floor <0-11>] [--shots <folder>] [--sound <WAV file> [--speaker]]` | Plays the game with keys at given times, from the title or a given screen, and says when each floor is reached, each pizza lost and the game won. Saves what was seen or heard |
| `pictures <game folder> <output folder>` | Saves every picture, sprite and floor as a PNG |
| `sounds <game folder> <output folder>` | Saves every song, tune and speaker sound as a WAV |
| `unpack <game folder> <output folder>` | Unpacks each packed file, and each part of the music's |

## Working files not included

- **The disassembly:** made again with any disassembler from `NOID.EXE`.
- **The unpacked pictures and songs:** `reluva-tool noid unpack`.
- **The recordings and pictures of DOSBox's screen:** made again as above.
