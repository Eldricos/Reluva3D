# Family Feud: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source;
the rules', whose pages aren't written yet, are in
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
- **Published pages:** ModdingWiki's
  [Family Feud](https://moddingwiki.shikadi.net/wiki/Family_Feud),
  [question](https://moddingwiki.shikadi.net/wiki/Family_Feud_Question_Format),
  [flags](https://moddingwiki.shikadi.net/wiki/Family_Feud_Question_Flag_Format)
  and [champions](https://moddingwiki.shikadi.net/wiki/Family_Feud_Save_Game_Format)
  pages, by TheAlmightyGuru and the CTPAX-X Team. The files had been worked
  out from `menu.exe` first, and the pages agree. The fonts' layout is from
  its [ESI Format](https://moddingwiki.shikadi.net/wiki/ESI_Format) page,
  whose viewer's code wasn't used
  ([esi-fonts.md](../../common/graphics/esi-fonts.md#sources-and-checks)).

A web search turned up no published source code of the game. None has been
read, and none is to be.

## Methods

- **Addresses** in these pages are in `menu.exe`, from the start of its
  code: 0x200 less than the place in the file.
- **The program** was read with a disassembler. It isn't packed.
- **Single routines** were run by themselves, on a bare 16-bit processor
  ([Unicorn](https://www.unicorn-engine.org/)) with no DOS: the player's
  `menu.exe` is loaded, a routine is called with its arguments, and what
  it leaves in memory is read. Its calls to DOS to open and read files are
  answered from the game's folder. What was compared so is in
  [TESTING.md](TESTING.md#against-the-originals-own-code).
- **What a game writes** was seen by comparing two folders the original had
  been played in with an untouched copy: only `flags.ff` had changed, as
  neither game got as far as its champions.

## The tools

`reluva-tool help familyfeud` lists the engine's commands
(`src/engines/familyfeud/tools/`).

| Command | What it does |
|---|---|
| `files <game folder>` | Lists every file in the folder, with its size |
| `check <game folder>` | Reads every file to its end, and says what's in it or wrong with it |
| `questions <game folder> qs\|fq <number>` | Prints a question file |
| `pictures <game folder> [output folder]` | Lists every picture and its place, and writes them as PNG files |
| `tunes <game folder>` | Prints the tunes |
| `record <champs.lst or flags.ff>` | Prints the champions, or the sets asked |

`reluva-tool esi-font <file.esi>` prints a font's characters.

## Working files not included

The disassembly, the scripts that run the original's routines, and the
screenshots. Any disassembler makes the first again from a copy of
`menu.exe`.
