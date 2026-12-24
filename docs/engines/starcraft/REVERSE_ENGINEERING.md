# StarCraft: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- **Leaked source is never used,** and the projects that rebuild this
  program aren't read: [PLAN.md](PLAN.md#decisions).
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** an English install patched to 1.05, and the image
  of a US CD dated 11 March 1999.
- **The program:** `StarCraft.exe` (MD5
  `94fbbb84e729312a4e00300e74ed7b46`) and `storm.dll` (MD5
  `4181d56837585d1e4027073929975368`), disassembled with Capstone, and run
  in Reluva's x86 emulator.
- **Published:** "The MoPaQ File Format" by Justin Olbrantz, for the
  archives' layout.

## Methods

- The archives were read with a throwaway reader, and names tried from
  what the program, its tables and its texts mention.
- The program was run in a throwaway host with a script of keys and
  clicks, its screen saved each second. Where it stopped, the code that
  refused was found from its last calls to Windows.

## The tools

`reluva-tool help starcraft` lists the engine's commands
(`src/engines/starcraft/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool starcraft files` | Lists a folder's files and their sizes |

## Working files not included

- The extracted archives and the disassembly.
- The throwaway reader and host, which the engine's own will replace.
