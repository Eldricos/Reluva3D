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
- **The install's files:** `HMIDRV.386`, HMI's sound drivers, each with
  its ID in its header.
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

### Its sound

- **The drivers' IDs.** `HMIDRV.386` holds HMI's drivers one after
  another. Each has a header: its file name (`sb1616s.com`), padded to
  32 bytes, then four doublewords (a size, another, the ID, flags), then
  its description ("HMI DMA Driver For SB16 16 ST"). The SB16's are
  E015h (8-bit mono), E016h (8-bit stereo), E017h (16-bit mono) and
  E018h (16-bit stereo). The Sound Blaster's are E000h, the Pro's E00Fh,
  and the Pro's stereo E001h. Read by listing each name's header with a
  short script *(from the code)*.
- **How the driver uses the card**, by printing every access to the
  card's and the DMA's ports (a print added to the machine for the run,
  not kept): it resets the DSP, sets 11025 Hz with 41h, starts B4h
  (16-bit, auto-initialising, signed stereo) with 4096 samples a block,
  and acknowledges each block's interrupt at 22Fh, every 0.186 s. It
  polls the DMA's count to know where the card is. It sets up the DMA
  channel `DeviceDMA` names *(seen, not traced)*.
- **Its interrupt handler**, at 142389h in `FABLE.EXE`: a crash at its
  `POP DS`, 1423EEh, showed it pushes DS on the host's stack, moves to a
  stack of its own, sends the EOI and lets interrupts in
  ([the DPMI host](../../../../common/dos/dpmi.md#interrupts)).

## The tools

- `reluva-tool dos-run <folder> FABLE.EXE <seconds> [picture.ppm]
  -writes <folder> -cd <folder>/CD -label FABLE_ENGLISH [-every s]
  [-memory file] [-sb 16] [-wav file]`
- `reluva-tool dos play <game folder> <saves> <script> --frames <folder>`

## Working files not included

The disassembly and the memory dumps, which hold the game's code, and
the screenshots, which hold its pictures, stay out of the repository.
