# Carmen Sandiego: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- **No other project's code was read.** One search found no published
  description of these files.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

One copy of the English DOS release, "IBM Version 1.1": 15 files in one
folder.

| File | Size | MD5 | What it is |
|---|---|---|---|
| `CARMEN.EXE` | 119,257 | `7a9c0d1ad2785a5ae860d84e33b53cff` | The program |
| `CAR4.DAT` | 119,946 | `410efae41a4c91908fe5d0314a20fef4` | Interface pictures, texts, instruments |
| `COUNTRY.DAT` | 305,267 | `842496a8b6c6dbcd1e14ad58ae7b45d3` | The places |
| `DOSSIERS.DAT` | 18,076 | `2bdf30421cb1476072a82b5ccd6bbec2` | The suspects' portraits |
| `BUBBLE.DAT` | 570 | `4ca3f94ca3c174c2cf1a33444e0395c6` | Small pictures |
| `DIGISND1.DAT` | 11,995 | `47520b960bf962bc5c29ccdec49b45bf` | Digitised sounds |
| `DIGISND2.DAT` | 93,975 | `1a2e765a3096a12680178246d7015e16` | Digitised sounds |
| `IBM_SND.DAT` | 10,383 | `1b86456cc799164a1f80c0beae427b8c` | PC speaker sounds and tunes |
| `MIDISND.DAT` | 14,038 | `755c15ea70bb144ba6d50ea3e55d5ccb` | Tunes for sound cards |
| `DETECTIV.DAT`, `HALLFAME.DAT`, `SAVEGAME.DAT` | 554, 482, 6,241 | Change with play | What the game writes |
| `INSTALL.EXE` | 10,525 | `9b46a5aaf0f628b52ef2bde1d050a496` | The installer: it only copies the files |
| `INSTALL.PDM`, `DESKTOPD.CFG` | 4,227, 55 | Not needed | For Tandy's DeskMate |

## Methods

- **The data files** were compared with each other, then with the parts of
  the program that load them. A prototype in Python read every resource
  first; Reluva's readers were written from the format pages, and what they
  give was compared with the prototype's.
- **The program** was unpacked ([formats/program.md](formats/program.md)),
  then disassembled a segment at a time with Capstone. Running through a
  segment in order loses its place where there's data between the
  functions, so a function is best disassembled from its own start.
- **The original** was run in DOSBox 0.74, as a VGA computer: from the
  title, through signing up an agent, to cases won and lost in every way,
  one won at every rank, and one saved and gone on with.
- **The rules of a case** were read from the code a function at a time,
  each written out as short steps with the library's functions by name.
  Then the original was played by a script, which read its memory in DOSBox
  after each press: the [case](formats/saves.md#a-saved-case), the four
  places, and the random number. Reluva was given the same random number
  and the same presses, and compared at each. A number drawn too often, too
  seldom or out of turn shows at once, as all that follow differ.
- **The screens** were photographed there, in files that keep the 256
  colours' own numbers and their palette. Each was looked for among every
  screen Reluva showed when it was played the same way, by comparing
  numbers and colours both, with the pointer left out by its own shape.
- **The sounds** were recorded there too: by DOSBox's recording of its own
  output, on a Sound Blaster, on an AdLib and on the speaker, and by its log
  of what's written to the FM chip. For the log each tune was put in the
  place of the title's, in a copy of the files.
- **The title's stars** gave the seed of the original's run: of the 65,536
  there can be, one strews them where the photographs have them, once
  100 numbers are drawn that are for the joins between the places.

### The program's modules

Addresses are segment:offset in the unpacked program, with its start at
segment 0. Its data segment (DS) is 17d6. What each does is *(from the
code)*.

| Segment | Bytes | What it does |
|---|---|---|
| 0000 | 5,728 | Starting, the display and sound (13a6), the main loop |
| 0166 | 6,480 | Searching (000a), the end of a case (04f7), promotions (07f7), the Capture Robot (0b17, 104e), clues and warnings (12fb), taking turns (17ea), the encyclopedia question (185a) |
| 02fb | 512 | The case's thief (0008): the pronouns and the name (0046), the dossier (0099), and the trail (01a0) |
| 031b | 736 | The places, and the joins between them (0004, 0096) |
| 0349 | 4,016 | The roster and the Hall of Fame (read 05e7, written 04fa), saved cases (read 068b, written 07cb) |
| 0444, 0560 | 14,512 | Acme's building; the Chronoskimmer (0560:0000), the start of a case (11c4), a trip (166a), the dossiers (1a5c), the evidence computer (1b03) |
| 07cf | 1,328 | Personnel |
| 0822 | 848 | Texts written out (000c) and loaded (00a4) |
| 0857 | 45,920 | The library, for five displays: resource files (b052, b1aa), pictures (ab63) and sets of them (1d4a), choosing a string (0480), random numbers (0370), words on the command line (2eb9), windows and input |
| 138d | 10,400 | Microsoft's C runtime |
| 1617 to 1726 | 7,152 | Sound drivers, some of them Covox's |

About 34 KB of it, the segments before 0857, is the game's own rules and
screens. Of the library, only the results have to be matched.

### The developers' shortcuts

Both make the original quicker to compare with, and are *(from the code)*:

- **`lkg` on the command line** adds the country and the era to each clue
  (0166:150b, 0166:17b6).
- **A new agent whose name starts with `lkg` and a digit from 1 to 7**
  starts at a higher rank, one case short of a promotion (07cf:0328).

Two more words on the command line: `bypass` starts the game without
checking for enough memory, and the sound's are in
[systems/sound.md](systems/sound.md#the-devices).

## The tools

`reluva-tool help carmen` lists the engine's commands
(`src/engines/carmen/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool carmen files` | Lists every file in a game's folder, with its size |
| `reluva-tool carmen texts` | Lists every text in the program, with its offset in the data segment |
| `reluva-tool carmen font` | Writes words in the game's font |
| `reluva-tool carmen list` | Lists every resource of the game's files: its file, id, size and what it is |
| `reluva-tool carmen check` | Reads every resource, and says what can't be read |
| `reluva-tool carmen extract` | Writes the pictures, texts, sounds and tunes out as PNG, text, WAV and MIDI files |
| `reluva-tool carmen page` | Writes a page of the [data viewer](README.md#the-data-viewer) as a PNG |
| `reluva-tool carmen play` | Plays the game without a window, by keys and clicks at the times given, or once the screen is still, and writes its screen as PNGs and its sound as WAV files |
| `reluva-tool carmen tunes` | Lists what each tune writes to AdLib's chip, by checksum, and writes it out with the tune as a WAV file if asked |
| `reluva-tool mz-info` | Unpacks the program, and writes out its memory if asked |
| `reluva-tool mz-disasm` | Shows the program's instructions, from any segment:offset in these pages |

## Working files not included

- **The unpacked program and its disassembly.** The two last commands above
  make them again from your own copy.
- **The Python prototypes.** The format pages say all that they did, and
  the commands above do the same.
