# Evil Under the Sun: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and
  may not be used.

## Sources

- **The game's files:** the retail English release, three CDs, and the
  game as its setup installs it.
- **The executable:** `euts.exe` (679,936 bytes): its strings (in
  UTF-16, as it uses the wide Windows calls), its import table, and its
  code, disassembled whole as the other games' were; functions are named
  in the docs by their address.
- **The game's DLLs:** `granny2.dll` 2.7.0.15, `binkw32.dll` 1.8s and
  `mss32.dll` 7.0r, by their version resources. `granny2.dll`'s code read
  where its files differ from 2.6's, and both it and `binkw32.dll` run in
  Reluva's x86 interpreter to check Reluva's decoders.

## Methods

The survey behind [PLAN.md](PLAN.md):

- **The files' first bytes and extensions**, for what each kind is.
- **The executable's strings and imports**, for its file names, paths,
  script words and systems.
- **Reluva's own readers** over the install: `reluva-tool awe
  files-check` (`-gr2`, `-bik`, `-sound`), `ac2-dump` over every scene,
  and `script-check` over the text.
- **Granny 2.7's differences** ([../../formats/gr2.md](../../formats/gr2.md#granny-27-evil-under-the-sun)):
  each found where the files failed to read or the checker's comparison
  with the DLL differed, then read in the DLL's code (its magic table
  through the bytes of the two magics, the quaternions' decoding through
  their table of ranges), or settled by the DLL's own results where the
  code wasn't read (the `D3I1` formats, the identity curves, past the
  last knot).

## The tools

`reluva-tool help awe` lists the engine's commands
(`src/engines/awe/tools/`).

## Working files not included

- **The installed game:** installed from your own CDs, or imported.
- **The disassembly of `euts.exe`:** one instruction a line, about
  177,000 lines, the strings (8-bit and UTF-16) and imports an
  instruction refers to beside it (`pefile` and Capstone, 32-bit).
