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
- **The formats** were checked by reading every resource of the game to its
  end, by a script of our own and then by `reluva-tool agi resources`.

## The tools

`reluva-tool help agi` lists the engine's commands
(`src/engines/agi/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool agi resources <game folder>` | lists every script, picture, view and sound, checking each is whole |

## Working files not included

- **The interpreter's disassembly:** drop the first 512 bytes of `agi`,
  and run `ndisasm -b 16` on the rest.
