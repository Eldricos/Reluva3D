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
- **The original's driving and its drawing running alone** in an emulator,
  and all the rest of it too (see Methods).
- **Published:** [DOS Days' page on the game](https://dosdays.co.uk/topics/Games/game_td.php),
  for the disks' files, their sizes and dates, the keys, and how the disk
  check works. What was read on the packing is on
  [arc.md](../../common/arc.md#sources-and-checks) and
  [dos-exe.md](../../common/dos-exe.md#sources-and-checks).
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
- **Reluva's readers** were checked against the scripts these pages were
  first worked out with: the program unpacks to the same bytes, and the
  shapes, the roads' lengths and the tunes' notes are as many. Every
  exported picture was looked at.
- **The driving, its pictures, the screens around it and the sound** were
  read from the program's code, written anew, and compared with the original's.

### The driving, compared

With [tools/testdrive-re/](../../../tools/testdrive-re/README.md), on a copy
of the game:

- The unpacked program runs in an emulator without the rest of the game: a
  stage set up by its own code (`0x1f4e`, `0x1f93`), then its tick
  (`0x3b1f`) called over and over, with a script's keys answering its
  keyboard calls.
- Reluva drives by the same script. After every step the whole state is
  compared: speed, revs, gears, the lever, place, steering, tyres, limit,
  every car, the radar, the police and the random numbers' place, 105
  numbers in all. Those of things that aren't there are left out.
- The original's copying of the state for its drawing (`0x2013`), and the
  random number its drawing takes, are done once a step.
- **The scripts** are of four made-up drivers (`reluva-tool testdrive
  drive-run`): one careful, one fast, one who stops for the police, and one
  who presses anything. Two whole games, of 15 stages each, were also driven
  without a new start: 72,485 steps, no differences.
- **The made-up states** are for what drives seldom reach: steep angles,
  crashes, the police at each thing they do, the list of cars full. They
  keep to what the game can come to. A gear ratio no car has, for one,
  gives revs that don't fit the original's 16 bits, and there the two
  differ.
- **Whether it would notice** a difference was tried by changing the
  original's code: one number or one branch at a time, 462 of them. Each
  that can show in a drive was noticed, the last few by states put just at
  their limits. The rest were looked at one by one: they come to the same
  thing, change only what's drawn or heard, or need what no road or car
  has.

### The pictures, compared

With the same tools, `compare.py -pictures`:

- The original's whole loop (`0x1e22`) goes round once after each step, with
  its shapes loaded by its own code from the game's files. The screen is
  then its 320×200 pixels of 16 colours, and Reluva's has to be the same,
  each one.
- Two things stand in for the computer: a plain piece of memory for the
  screen, with the program's own routines for one, or a made-up EGA with
  its planes, latches and registers (`-ega`), which is slower. Both
  give the same pictures.
- **The drives** are the same 100 as for the numbers, with every wreck's
  seven moments, *Game Over* and the dealership: 333,031 steps, no
  differences.
- **Made-up states,** a few steps from each, for what the drives seldom
  bring into sight: 17,305 steps, no differences, but for 414
  pictures left out, in which the original draws shapes that aren't meant: a
  car in the obstacle's place, or the Corvette's digits over 199 miles an
  hour. The wheel is turned only as far as the driving lets it.

### The screens, compared

With the same tools' `screens.py`:

- The whole program runs from its own start in an emulator, with a little of
  DOS under it for its files and its keys, and the made-up EGA. Its clock is
  moved on by its waits alone, and a drive is left out: it's given how it
  ended, how far it went and in how many steps.
- Reluva goes through its screens by the same script. Every picture that
  comes on the screen, the tick it comes at, the car, stage and cars left of
  each drive that's started, and the `SCORES` that's written have to be the
  same.
- The three changes of picture that the original doesn't wait for
  ([screens.md](systems/screens.md#the-originals-own-mistakes)) are made to
  wait, as they do in Reluva.
- **With no keys,** 90 seconds from the start, through a demonstration:
  1,116 pictures, no differences.
- **A made-up player** types this and that wherever a key's asked for, over
  score tables made up too, for 400 seconds each time: 60 runs, with 51,763
  pictures and 195 drives, no differences. Between them they went through all
  of the original's code for these screens (`0x10` to `0x1db3`) but for its
  messages when a file can't be read or written, the disk check, and a few
  branches that nothing, or only a rare key, comes to.

### The sound, compared

With the same tools, whose `speaker.py` stands in for the timer and the
speaker:

- The original's own interrupt for the timer (`0x6a1f`) runs once a tick, and
  the bytes it sends to ports `0x42`, `0x43` and `0x61` say what the speaker
  has: its divisor, or that it's off. That has to be what Reluva gives its
  speaker, at every tick.
- **On the screens** `screens.py` compares it with the pictures. The made-up
  player also pauses, and turns the sound off and on: 60 runs, with 51,079
  pictures and 115,994 notes, no differences.
- **While driving** `compare.py -sound` compares it with the numbers. Of the
  drawing only the radar detector's (`0x35c6`) is run, as that's what beeps;
  with `-pictures` all of it is. The drives are the same 100, with their
  wrecks and the cars after them: 333,031 steps of eight ticks, no
  differences. In made-up states the sound is turned off and on too: 17,714
  steps, no differences.
- **Whether it would notice** was tried with a beep one tick longer in
  Reluva: it did, at the first radar.
- The two were compared as numbers. No one has yet listened to them side by
  side.

## The tools

`reluva-tool help testdrive` lists the engine's commands
(`src/engines/testdrive/tools/`).

| Command | What it does |
|---|---|
| `files` | Lists a game folder's files, with their sizes |
| `check` | Reads every file, and says how much is in each, with a checksum of what was read |
| `drive` | Drives by a script, and prints every number of the state after each of its lines; with `sound`, also a checksum of what the speaker was given at each tick; with `pictures`, that and one of the screen |
| `drive-picture` | Drives by a script, and writes the screen after one of its lines as a PNG |
| `drive-run` | Has four made-up drivers take every car over every stage: how each went, and a checksum of its numbers. Given a folder, it writes their scripts there |
| `play-run` | Plays the game in each car, by a made-up driver's keys, from the intro to the score table: how it went, and checksums of every picture shown and of the speaker's notes |
| `screens` | Goes through the screens by a script of keys and of how the drives end, and prints when each picture comes, with its checksum, and each note of the speaker; given a folder, it writes them there as PNGs |
| `export` | Writes every picture as a PNG, and the cars, the roads, the words, the tunes and the scores as text |
| `viewer-run` | Runs the data viewer without a window, over every page, and gives a checksum of its screens; `-shots` writes them as PNGs |

`reluva-viewer` on the game's folder shows its data
([DEVELOPMENT.md](../../DEVELOPMENT.md#the-data-viewer)). Tab goes on to the next page,
and each has its keys on its bottom line:

| Page | What it shows |
|---|---|
| Pictures | Every shape in every picture file, at its place on the screen |
| Cars | A car from inside, with its figures, its needles and its gear lever; or the page it's chosen on, its window and wheels moving |
| Roads | A stage from above and from the side, and its curves, slopes and what stands there, stretch by stretch. How far a curve turns the road isn't known, so the shape from above is only roughly the road's |
| Tunes | The notes of each, by length and height, with its repeats |
| Tables | The letters and the 16 colours, then the scores |

## Working files not included

- **The unpacked program and its disassembly,** made with a short Python
  script for EXEPACK and Capstone.
- **The changes to the original's code** that the comparison was tried
  with, and the drivers' scripts, which `drive-run` writes again.
- **The pictures as sheets,** and the pictures of the original's screen.
