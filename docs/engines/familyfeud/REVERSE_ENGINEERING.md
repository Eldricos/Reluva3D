# Family Feud: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source;
those whose page isn't written yet are in
[PLAN.md](PLAN.md#what-the-files-show).

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The player's copy:** `menu.exe`, 69,372 bytes, MD5
  `b2419a8e5a75b5ab3569374b194da564`, and its data files.
- **The original running,** in DOSBox, with scripted keys and screenshots.
- **Published pages:** ModdingWiki's, listed with who wrote them in
  [PLAN.md](PLAN.md#sources). The question files had been worked out first,
  and its pages agree. The fonts' layout is from its page, checked on both
  files.

## Methods

- **Addresses** in these pages are in `menu.exe`, from the start of its
  code: 0x200 less than the place in the file.
- **The program** was read with a disassembler. It isn't packed.
- **Single routines** were run by themselves, on a bare 16-bit processor
  with no DOS, to see what they answer
  ([PLAN.md](PLAN.md#checking-against-the-original)).
- **What a game writes** was seen by comparing two folders the original had
  been played in with an untouched copy: only `flags.ff` had changed, as
  neither game got as far as its champions.

## The tools

`reluva-tool help familyfeud` lists the engine's commands
(`src/engines/familyfeud/tools/`).

| Command | What it does |
|---|---|
| `files <game folder>` | Lists every file in the folder, with its size |

## Working files not included

The disassembly, the prototypes that read the files, and the screenshots.
Any disassembler makes the first again from a copy of `menu.exe`.
