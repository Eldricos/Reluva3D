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
   framed ([formats/sequences.md](formats/sequences.md)): the program
   reads them itself. Vanna's GSM 6.10 voice, which this phase left
   undecoded, plays in the viewer too since Phase 5's decoder.
4. **A hosted spike** (done): `Wheel3.exe` run in the x86 interpreter,
   and `reluva-tool artech run` saying how far it gets, the frames it
   draws and the first function it calls that isn't stood in for
   ([systems/hosting.md](systems/hosting.md)). The gate is passed: the
   copyright screen, both intro movies and the main menu drawn, at the
   game's own speed. Getting there took most of Phase 5's stand-ins:
   INI files, GDI's regions and fonts, `mmio`, Video for Windows' codecs
   on Reluva's Indeo 5 decoder, DirectX 6's Direct3D, a DirectDraw
   clipper's clip list, and the CD's check passed; and `PulseEvent` made
   to hold with three threads.
5. **Windows and DirectX stood in for** (done): what the rest of the
   game calls, found as `run` goes further into it; the audio codecs
   (`acmStream*`) on a GSM 6.10 decoder written from the published ETSI
   standard, for Vanna's voice; the fonts its installer would have put
   in Windows' folder. Each in the shared code (`src/emulation/x86/`,
   `src/audio/`), with its page in
   [docs/common/](../../../../README.md#shared-common). Given clicks and
   keys by `run`, the game goes through a Normal Game's set-up to the
   first puzzle's board. It took: the GSM decoder, the same to the bit
   as libgsm on all 6,125 of `Vanna.dat`'s sounds
   ([gsm610.md](../../../../common/audio/gsm610.md)); MSACM32's streams
   on it; TrueType fonts a program adds, found on this computer for
   Windows' folder; DirectInput's event notification, which the game's
   input thread waits on; and `run`'s `-click`, `-key` and `-sound`
   ([systems/hosting.md](systems/hosting.md)).
6. **Playing it** (done): the engine plays the game, its program on a thread of
   its own, its frames shown, input passed on, its sound on the mixer;
   its settings and high scores kept in a save folder. `artech::Player`
   (`src/engines/artech/host/player.cpp`) runs it; the window holds the
   mouse and passes on its movement, from which the game keeps its own
   pointer. Checked by running the engine on the import with input
   given at times: through the set-up to the first puzzle, a spin
   ($600) and a letter called (T, twice). Not checked yet: a whole
   game, and the records the game keeps at its end.
7. **A full playthrough** (under way), checked against recordings of the
   original by the checklist in
   [TESTING.md](TESTING.md#a-playthrough-by-hand), with a game-files test
   going through its menus and a match. So far: the game-files test
   (`artech.gamedata.*`), its runs on a fixed clock that repeats exactly
   (`run -fixed-clock`, the date stood in for too), the intro movies
   skipped, the Options set and a game played with them, Help's pages turned, Exit
   answered and the program closed by its credits, the records kept
   from one run to the next, and a 5-round Normal
   Game played through by `run`'s clicks and typing: Tom spinning,
   calling consonants, buying vowels, landing on Free Spin, the Jackpot
   and the Prize, and solving each puzzle, the computer players taking
   their turns, a Bonus Question answered, and the Bonus Round won, the
   game's records kept in `wheel.ini`; and a second, short match that
   lands on $10,000 and Bankrupt, answers a Bonus Question wrong and
   loses the Bonus Round; 3-round games for two
   people and for three, the last a tie, two a computer player ends
   ahead, and one it ends tied with the person; the Short 10 and
   Extended 20 Minute Games left to their timers, one paused and
   resumed, quit and not quit, and a 4 Round Game
   played through; a Solo Game
   played through, and
   one left until its free spins run out, in each of the ten places
   too; a tournament played to its
   end, its Bonus Round won and, in another, lost on time, and its
   Hurry-up Round played by all three; Career Statistics; and the Contestant Exam, passed, failed and
   timed out, its introduction's sound kept
   ([TESTING.md](TESTING.md#the-game-files-test),
   [systems/play.md](systems/play.md)). Compared with four recordings of
   the original: what the match shows matches, now that Indeo 5's
   transparency masks are decoded for Vanna's movies
   ([indeo5.md](../../../../common/video/indeo5.md#transparency)). Not
   yet: the checklist's other items (TESTING.md). The puzzle draw is worked out from the code, so a
   script can be aimed at the puzzles it needs
   ([systems/play.md](systems/play.md#how-the-puzzles-are-drawn)).

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | An engine for a family of games, `artech`, with the game `wof2003` in `games/` | The data files and the program's own names (`LE_DATA_*`, `LI_FONTS_*`, `C:\Work\Wheel3\code\Pc3d\`) show a library of Artech's own, not one made for this game, which their other games of the time may share *(guessed)* |
| December 2026 | Run the game's own `Wheel3.exe` in the x86 interpreter, with Windows and DirectX stood in for, as LEGO Island and Ultimate Yahtzee are; a gate after the spike (Phase 4) | It's a 565 KB program drawing through DirectDraw (and Direct3D 3, reached from it), calling nothing that the shared stand-ins can't be made to do. Hosting it plays as the original by construction; rewriting its rules and its sequences from our own reverse engineering would take far longer and could only come close |
| December 2026 | Direct3D 3 (DirectX 6) stood in for as Direct3D 7's device, as DirectX 5's is, with its own methods beside | The program draws through `IDirect3DDevice3`, which the survey didn't see: it asks `IDirectDraw4` for `IDirect3D3` ([systems/hosting.md](systems/hosting.md)). DirectX 6's device takes the same arguments as DirectX 7's for most of its methods, so one device serves both |
| December 2026 | Until Phase 5's GSM decoder, `acmStreamOpen` answers that no codec converts the format | The game goes on without the voice, as it would on Windows without the codec, and the spike reaches the menu |
| December 2026 | Fonts in Windows' folder are this computer's: Windows', macOS's or Linux's own, else Liberation's for Arial, Times New Roman and Courier New; no font is shipped | Arial and Impact came with Windows, LCDD and Bank Gothic with other programs: none is ours to give, and the game names them by file in Windows' folder. Liberation's are made to Arial's measurements, so text sets the same |
| December 2026 | `run` clicks by moving the mouse to the screen's corner first, then to the point | The game's pointer is its own, from the mouse's movements ([systems/hosting.md](systems/hosting.md#the-mouse-and-the-keyboard)), so a move only reaches a known point from the corner, where it's held |
| December 2026 | The CD's `Ir50_32.dll` (Indeo 5), `Iac25_32.ax` (Indeo audio), DirectX installer and `INF1.exe` (Infogrames' product registration) aren't run | Reluva has its own Indeo 5 decoder, stands in for DirectX itself, and the registration isn't part of the game |
| December 2026 | An import takes the CD's movies too, into the game's folder | The game's setup leaves them on the CD, so an install can't play them without it; 604 MB is small for a disk today, and the game then runs with no CD. `INF1.exe` is left out |
| December 2026 | Open-source tools for InstallShield's cabinets or Indeo may be read as descriptions of the formats, never copied, and every fact is checked against these files | CONTRIBUTING.md: every line is Reluva's own |
