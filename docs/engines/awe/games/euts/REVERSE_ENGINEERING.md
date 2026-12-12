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
- **The executable:** `euts.exe` (679,936 bytes): so far its strings (in
  UTF-16, as it uses the wide Windows calls) and its import table. Its
  code is to be disassembled whole as the other games' were.
- **The game's DLLs:** `granny2.dll` 2.7.0.15, `binkw32.dll` 1.8s and
  `mss32.dll` 7.0r, by their version resources.

## Methods

The survey behind [PLAN.md](PLAN.md):

- **The files' first bytes and extensions**, for what each kind is.
- **The executable's strings and imports**, for its file names, paths,
  script words and systems.
- **Reluva's own readers** over the install: `reluva-tool awe
  files-check` (`-gr2`, `-bik`, `-sound`), `ac2-dump` over every scene,
  and `script-check` over the text.

## The tools

`reluva-tool help awe` lists the engine's commands
(`src/engines/awe/tools/`).

## Working files not included

- **The installed game:** installed from your own CDs.
