# Mysterious Journey II: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **No LithTech or No One Lives Forever source code is read,** nor
  anything written from it: the copies in public came without a licence
  that allows it, as far as is known ([PLAN.md](PLAN.md#decisions)). Names
  come from the game's own files.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and
  may not be used.

## Sources

- **The game's files:** images of the North American release's three CDs,
  and a folder it was installed to.
- **Its programs,** disassembled: `Lithtech.exe`, `SndDrv.dll`,
  `server.dll`, and `CSHELL.DLL` and `OBJECT.LTO` from `Game.rez`. The
  first is loaded at 0x400000; addresses in the docs are there.
- **Its programs running in Reluva's emulator,** in a trial
  ([hosting-trial.md](research/hosting-trial.md)).

The original hasn't been seen running on Windows.

## Methods

- **The archives** were worked out from their bytes: every field was
  checked against all six ([rez.md](formats/rez.md#sources-and-checks)).
- **The CDs' cabinets** were told by their first bytes, XORed with the
  value that makes them a cabinet's, then unpacked by cabextract and
  7-Zip, run as programs. The files were compared with the installed ones
  ([cabinets.md](formats/cabinets.md#sources-and-checks)).
- **The programs** were read for what they import, how they load each
  other, and whether anything stands in the way of running them.

## The tools

`reluva-tool help lithtech` lists the engine's commands
(`src/engines/lithtech/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool detect <folder>` | says which release a folder holds |
| `reluva-tool lithtech files <folder>` | lists every file, with its size |

## Working files not included

- **The programs' disassembly:** make it again with `objdump -d -M intel`
  on each program, `CSHELL.DLL` and `OBJECT.LTO` copied out of `Game.rez`
  by the layout in [rez.md](formats/rez.md).
- **The scripts** that read the archives and compared the CDs with the
  install.
- **The trial's host,** which ran `Lithtech.exe`. It was made to be thrown
  away: the proper one is the plan's phase 2.
