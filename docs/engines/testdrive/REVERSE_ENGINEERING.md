# Test Drive: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files,** the EGA disk's: 33 of them, 328 KB.
- **The program,** `TDEGA.EXE`, unpacked and disassembled. Its MD5, packed,
  is `93e5a236278e61d4586401276d4cb347`. Addresses are in it unpacked: code
  from 0; data is given as its place in the data segment, which starts at
  `0xc9a0`, as `DS:0x2b71`.
- **The original running** in DOSBox 0.74-3, as an EGA computer: the
  intro, the cars' pages, and driving until the engine blew.
- **The original's driving running alone** in an emulator (see Methods).
- **Published:** [DOS Days' page on the game](https://dosdays.co.uk/topics/Games/game_td.php),
  for the disks' files, their sizes and dates, the keys, and how the disk
  check works.
- **Not found:** any published description of this game's files. The
  [Stunts Wiki](https://wiki.stunts.hu/wiki/Resource_file_format)
  describes those of a later game from Distinctive, whose shapes look
  alike. Rewrites and disassemblies of Distinctive's games on GitHub
  haven't been read, and aren't to be, for their code.

## Methods

- **Unpacking** was checked by the files' own sums: every `.PES` gives the
  length and the CRC-16 it states, and `TDEGA.EXE` unpacks to its end with
  its whole relocation table read.
- **Pictures** were drawn and compared, pixel by pixel, with the original's
  screen in DOSBox ([pes.md](formats/pes.md#sources-and-checks)).
- **The driving** was run from the unpacked program, without the rest of
  the game: a stage set up by the program's own code (`0x1f4e`, `0x1f93`),
  then its tick (`0x3b1f`) called over and over, with a script of keys
  answering its keyboard calls. The gear, revs, speed and place on the
  road, read after each step, come out the same every time. Reluva's own
  driving is to be checked against that.

## The tools

`reluva-tool help testdrive` lists the engine's commands
(`src/engines/testdrive/tools/`).

| Command | What it does |
|---|---|
| `files` | Lists a game folder's files, with their sizes |

## Working files not included

- **The unpacked program and its disassembly,** made with a short Python
  script for EXEPACK and Capstone.
- **The driving run alone,** a short Python script on Unicorn, as described
  under Methods.
- **The pictures as sheets,** and the pictures of the original's screen.
