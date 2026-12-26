# Fable: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The copy studied:** the English CD, `DISK.ID` "FABLE V1.00E", label
  `FABLE_ENGLISH`, as a disc image (a cue sheet and its track), and an
  install made from it by its setup, with its `FABLE.CFG`.
- **The CD's files:** `SETUP.INI`'s list of sound cards and their IDs;
  `AUTORUN.EXE`'s registry key; the program's strings (its credits).
- **The program running** on Reluva's DOS machine, headless
  (`reluva-tool dos-run`, `reluva-tool dos play`): what it asks of DOS,
  DPMI, the BIOS, MSCDEX and the mouse driver, and its screens.
- **Published:** Ralf Brown's Interrupt List and Tenberry's DOS/4GW
  documentation for the interrupts, as
  [the DOS machine](../../../../common/dos/machine.md#sources-and-checks)
  lists them.

## Methods

- **What it asks for:** `RELUVA_DOS_TRACE=1 reluva-tool dos-run` prints
  every interrupt with its registers, and the files opened; a call the
  machine refused, or an instruction the processor hadn't, named what
  to add next (its far pointer loads, `JCXZ` with the address-size
  prefix, the font's address, the country, the mouse's event handler).
- **Its code:** `dos-run`'s `-memory` writes the machine's memory at
  the end; disassembled with a general disassembler at the addresses the
  trace gave (the handler 0Ch was given, at 11619Dh), it showed how the
  game takes the mouse's place and buttons, and the ranges it sets.
- **Its screens:** scripts for `reluva-tool dos play` move the pointer,
  click and press keys at given times of the machine's, and save the
  screen; pictures of the same moment, with and without an input, show
  whether the game took it.

## The tools

- `reluva-tool dos-run <folder> FABLE.EXE <seconds> [picture.ppm]
  -writes <folder> -cd <folder>/CD -label FABLE_ENGLISH [-every s]
  [-memory file]`
- `reluva-tool dos play <game folder> <saves> <script> --frames <folder>`

## Working files not included

The disassembly and the memory dumps, which hold the game's code, and
the screenshots, which hold its pictures, stay out of the repository.
