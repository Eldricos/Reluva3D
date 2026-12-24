# Star Wars: Starfighter: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** an install of the English (US) 1.0 release, and an
  image of its CD.
- **The programs:** `Europa.exe` and the `LEC*.dll` libraries: their
  imports, exports, strings, and the code at a few places.
- **The retail program running** in Reluva's x86 emulator
  ([PLAN.md](PLAN.md#the-gate)). The original on Windows hasn't been
  watched.
- **Published write-ups:** none used so far. The
  [EuropaTools](https://git.computernewb.com/modeco80/EuropaTools) project
  says it documents the engine's formats. Its format pages may be used for
  facts, each checked on the game's files; its code may not be copied, and
  isn't read.

## Methods

- The packfiles were worked out from their bytes, and the layout checked by
  reading each to its end ([formats/pak.md](formats/pak.md)).
- The CD's image was read as ISO 9660 and its cabinet unpacked, and the MD5s
  the cabinet gives compared with the installed files.
- The registry's keys come from the installer's script, `setup.inx`, and
  were tried by running the program with them.
- The trial gave the program timed key presses, and kept a picture every
  second or two, each looked at by eye.

## The tools

`reluva-tool import` lists what a CD or image installs, and `reluva-tool
starfighter pak` a packfile's files. The surveys were made with throwaway
scripts, the rest to be replaced by commands in phase 4. `reluva-tool
starfighter host` runs the program with timed keys, and keeps pictures and
sound.

## Working files not included

- The trial's host, its pictures and logs. The `host` command does what
  it did.
- The files unpacked from the packfiles and the cabinet: any copy of the
  game gives them again.
