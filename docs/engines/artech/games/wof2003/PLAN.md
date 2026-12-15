# Wheel of Fortune 2003: plan

## Goal

The English retail release played from its own files, as the original
plays: the intro movies, the menus, solo, normal and tournament play
against computer players and people at the same machine, every wedge of
the wheel (Bankrupt, Lose a Turn, Free Spin, the Prize and $10,000
wedges, the Jackpot), the Bonus Question and the Bonus Round, Vanna's
voice and the movies of the prizes, and the high scores kept from one
session to the next.

## Phases

Each phase ends with something that runs, is tested and is committed.

1. **The engine's start** (done): the template, the engine's and the
   game's pages, this plan, and a survey of the retail files
   ([research/first-survey.md](research/first-survey.md)).
2. **Detection and import** (done): the English release recognised by
   `Wheel3.exe` and `Data/wheel.dat`, others by their names; and
   *Import Game...* from the CD: InstallShield 6's headers read by the
   shared reader, and the files it leaves loose on the CD
   ([installshield.md](../../../../common/installshield.md)), the
   program taken out of the cabinet and the rest copied beside it
   ([systems/game-files.md](systems/game-files.md)).
3. **Readers and the data viewer** (done): the `.dat` archives
   ([formats/dat.md](formats/dat.md)), their UAP sprites
   ([formats/uap.md](formats/uap.md)) and the puzzle files
   ([formats/puzzles.md](formats/puzzles.md)) read, with
   `reluva-tool artech` commands to list and take them out; the data
   viewer showing the pictures, sprites, sounds, movies and puzzles; the
   225 movies checked through the shared AVI and Indeo 5 decoders
   ([indeo5.md](../../../../common/video/indeo5.md)). The sequences only
   framed ([formats/sequences.md](formats/sequences.md)), and Vanna's
   GSM 6.10 voice not decoded: both are for Phases 4 and 5, where the
   program reads them itself.
4. **A hosted spike** (next): `Wheel3.exe` run in the x86 interpreter, a
   `run` command of `reluva-tool artech` saying how far it gets and what it calls
   that isn't stood in for. The gate: its intro movies and first menu
   drawn, at a usable speed.
5. **Windows and DirectX stood in for:** the about 40 functions it
   imports that the shared stand-ins don't have yet
   ([first-survey.md](research/first-survey.md#the-program)): video
   codecs (`ICLocate`, `ICSendMessage`) on Reluva's Indeo 5 decoder,
   audio codecs (`acmStream*`) on a GSM 6.10 decoder written from the
   published ETSI standard, `mmio` files, regions and fonts in GDI, INI
   files; DirectDraw at 800 × 600 in 16-bit colour, DirectSound,
   DirectInput; the CD's check passed. Each in the shared code
   (`src/emulation/x86/`, `src/audio/`), with its page in
   [docs/common/](../../../../README.md#shared-common).
6. **Playing it:** the engine plays the game, its program on a thread of
   its own, its frames shown, input passed on, its sound on the mixer;
   its settings and high scores kept in a save folder.
7. **A full playthrough**, checked against recordings of the original
   by the checklist in [TESTING.md](TESTING.md#a-playthrough-by-hand),
   with a game-files test going through its menus and a match.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | An engine for a family of games, `artech`, with the game `wof2003` in `games/` | The data files and the program's own names (`LE_DATA_*`, `LI_FONTS_*`, `C:\Work\Wheel3\code\Pc3d\`) show a library of Artech's own, not one made for this game, which their other games of the time may share *(guessed)* |
| December 2026 | Run the game's own `Wheel3.exe` in the x86 interpreter, with Windows and DirectX stood in for, as LEGO Island and Ultimate Yahtzee are; a gate after the spike (Phase 4) | It's a 565 KB program drawing in 2D through DirectDraw, calling nothing that the shared stand-ins can't be made to do. Hosting it plays as the original by construction; rewriting its rules and its sequences from our own reverse engineering would take far longer and could only come close |
| December 2026 | The CD's `Ir50_32.dll` (Indeo 5), `Iac25_32.ax` (Indeo audio), DirectX installer and `INF1.exe` (Infogrames' product registration) aren't run | Reluva has its own Indeo 5 decoder, stands in for DirectX itself, and the registration isn't part of the game |
| December 2026 | An import takes the CD's movies too, into the game's folder | The game's setup leaves them on the CD, so an install can't play them without it; 604 MB is small for a disk today, and the game then runs with no CD. `INF1.exe` is left out |
| December 2026 | Open-source tools for InstallShield's cabinets or Indeo may be read as descriptions of the formats, never copied, and every fact is checked against these files | CONTRIBUTING.md: every line is Reluva's own |
