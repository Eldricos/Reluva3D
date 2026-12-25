# Mixed-Up Mother Goose: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- **The interpreter's leaked source is never opened,** nor anything made
  from it ([PLAN.md](PLAN.md#decisions)).
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** the English DOS release, from its floppies.
- **The interpreter,** `agi` (39,424 bytes, MD5
  `6d06ba059c8c7487daf2a48fd569363f`), version 2.915, disassembled.
  Addresses in these pages are offsets into it after its 512-byte header.
  Its data is `agidata.ovl` (8,192 bytes, MD5
  `4d32b475a709396828f6958d245e2776`); an address there says so.
- **The original running,** in DOSBox 0.74-3.
- **AGI Studio 1.2.2's help,** as Debian has it, for the names of the
  scripts' commands. It is from the early 2000s, before the interpreter's
  source was found.

## Methods

- **The interpreter** is a plain 16-bit DOS program, not packed or
  encrypted in this copy. It was disassembled with `ndisasm`, and the code
  for a file found by where its name is used.
- **The commands** were found in the interpreter's tables of them
  ([commands.md](formats/commands.md#the-interpreters-tables)). Each one's
  code was read to see what it does with its arguments, and matched with the
  help's page for it.
- **The formats** were read from the code that loads and uses each file.
  They were checked by reading every resource of the game to its end, by a
  script of our own and then by `reluva-tool agi check`, with the same
  counts.

### Comparing with the original in DOSBox

The original's screen is compared with what Reluva draws, pixel for pixel,
with scripts of our own that the original's interpreter runs:

1. Copy the game's folder, and the interpreter `agi` in it as `AGI.EXE`.
2. Write a logic of our own to a new volume, `vol.3`, and put its place in
   the first entry of `logdir`
   ([resources.md](formats/resources.md), [logic.md](formats/logic.md)).
   The interpreter then runs it in place of the game's first script. Made-up
   pictures go in the same way, by `picdir`.
3. The script loads and shows something (`load.pic`, `draw.pic`,
   `add.to.pic`, `show.pic`, `print`...), waits for a key (`have.key`),
   shows the priorities (`show.pri.screen`, which waits for *Enter*), and
   goes on to the next.
4. Run it in DOSBox 0.74-3 with `machine=ega`, `scaler=none` and
   `aspect=false`. Its own screenshots (*Ctrl+F5*) are then the EGA's 320 by
   200 pixels, as colour numbers.
5. Draw the same with Reluva's `Canvas` and `Screen`, and compare. The
   letters are other ones: compare that each is the same shape wherever
   Reluva has that letter.

What was compared so, and what came of it, is on the pages:
[drawing.md](systems/drawing.md#sources-and-checks) and
[text.md](systems/text.md#sources-and-checks).

## The tools

`reluva-tool help agi` lists the engine's commands
(`src/engines/agi/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool agi resources <game folder>` | lists every script, picture, view and sound, checking each is whole |
| `reluva-tool agi check <game folder>` | reads every resource, the words and the items to their ends, with counts and checksums |
| `reluva-tool agi logic <game folder> <number>` | prints a script's code and messages |
| `reluva-tool agi picture <game folder> <number> [colours.png [priorities.png]]` | lists the steps that draw a picture, and writes it and its priorities as PNGs |
| `reluva-tool agi view <game folder> <number> [folder]` | lists a view's cels, and writes each as a PNG |
| `reluva-tool agi drawings <game folder>` | draws every picture, and every view's cels, and prints a checksum of each |
| `reluva-tool agi sound <game folder> <number>` | lists a sound's notes |
| `reluva-tool agi words <game folder>` | lists the words with their groups |
| `reluva-tool agi objects <game folder>` | lists the inventory |
| `reluva-tool agi save <file>` | prints what's in a saved game |

`reluva-viewer <game folder>` opens the data viewer
(`src/engines/agi/pages/`): the pictures, drawn step by step, and their
priorities; the views, playing; the sounds, as a chart of their notes; the
scripts; and the words and items. The keys are at the foot of each page.

## Working files not included

- **The interpreter's disassembly:** drop the first 512 bytes of `agi`,
  and run `ndisasm -b 16` on the rest.
