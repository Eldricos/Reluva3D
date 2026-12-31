# Rogue Squadron 3D: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and may
  not be used.

## Sources

- **The game's files:** an install and an image of the retail CD
  ([README.md](README.md#the-install-and-the-cd)).
- **`Rogue Squadron.EXE`** (2,492,928 bytes, whole-file MD5
  `90c93d09196bc09d391f935ee3d0b0da`): its imports and strings, its code
  where a run stopped or a setting was read, and the program run in
  Reluva's x86 emulator. It's neither packed nor encrypted, and is loaded
  at `0x400000`.
- **The game's readme** on the CD: its version, controls and requirements.
- **What versions there were:** search results' summaries of news and
  download pages. Nothing here rests on them but the list of releases.
- **Not used, and not to be:** `rs3d`, a public repository with readable C
  source of this program; decompilations of MusyX, Factor 5's sound
  library; and the code of mods that patch the program
  ([PLAN.md](PLAN.md#decisions)). None was opened.
- **Could be used for facts**, not used so far: published notes on the
  model format (`HOB`), once their terms have been checked.

## Methods

- The CD image read as ISO 9660, and its files compared with the
  install's by MD5.
- The two containers read by throwaway scripts, every entry checked for
  its bounds and against its neighbours.
- The program run in the emulator, first by a throwaway host, now by
  `reluva-tool factor5 host`: input sent at set seconds, a picture kept
  every second or so, the files it opened and the calls it made logged,
  and its own log read. Where it stopped or misbehaved, the code there
  was disassembled and read.

## The tools

`reluva-tool factor5 host` runs the retail program
([systems/hosting.md](systems/hosting.md#in-reluva)); `files` lists a
folder's files. `reluva-tool sith disasm` disassembles any program from an
address on.

## Working files not included

The CD's extracted files, the scripts, and the trial's host with its logs
and pictures, kept outside the repository.
