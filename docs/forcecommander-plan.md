# Star Wars: Force Commander: plan

A plan for a new engine, before any of its code. It moves to the engine's
own folder as `PLAN.md` once the engine is started from the template, and
the facts under [What was found](#what-was-found) move to pages of their
own.

## Goal

The US retail release (LucasArts and Ronin Entertainment, 2000), played
from the player's own CDs or install: the 3 tutorial missions, the 21
missions of the two campaigns with their briefings and cut scenes,
skirmish, multiplayer between copies of Reluva, saves and options.

### Two ways to play the game

**A. Native.** Rebuild Game++, the engine the game was made with: its
script machine, the commands the scripts call, and the drawing, movement
and sound behind them.

- For: the game's rules are in script files, not in the program, so they
  are run as they are rather than worked out again. Portable, moddable,
  with a renderer of Reluva's own.
- Against: about 780 commands to stand in for, and those with the game's
  feel in them (finding a path, moving units, collision, what can be seen)
  have to be matched from `focom.exe`.

**B. Hosted.** Run the retail `focom.exe` in the x86 emulator
([common/x86/](common/x86/README.md)), as Jedi Knight and LEGO Island are.

- For: the game exactly, and sooner: nearly all it asks of Windows is
  there already ([what isn't](#what-hosting-it-needs)).
- Against: nothing in it can be improved but what's at its edges (the
  picture's size, input, sound), and it costs far more of the processor.

**Recommendation: both, in that order, with A as the goal.** The hosted
trial is small, tells early whether the copy, its CD check and its
drawing hold any surprise, and gives the original to compare every later
step with, command by command. Then the script machine, up to a
[gate](#the-gate) at the front end, where A is either proven or put off
and B, well under way by then, finished.

The main [README](../README.md) says Reluva runs a game's own code where
its logic is compiled into it. Here it isn't: that's the case for A.

### The gate

After phase 6, A goes on to missions if:

- the front end and its menus run from the game's scripts and look as
  the original's do;
- every script reads to the last line, with no command, expression or
  jump unexplained;
- the commands the first tutorial mission uses are listed, each with
  where in `focom.exe` it's to be traced.

If not, B is finished instead (phases 7 to 9 with `focom.exe` hosted),
and the readers and the viewer stay as its reference.

## What was found

From the two CDs, an install made from them, and `focom.exe`, December
2026. Confidence is in the words of the
[documentation standard](DOCUMENTATION_STANDARD.md#sources-and-confidence).

### The copy

| | |
|---|---|
| Release | English (USA), 1.0; its `Readme.txt` is of 6 March 2000 |
| CDs | Two, a data track each and no CD audio; volumes `FOCOM_1`, `FOCOM_2` |
| Program | `Resource/focom.exe`, 4,943,872 bytes, 2 March 2000, on disc 1 and the same in the install; not packed or encrypted |
| Launcher | `Force.exe`, with the display options in `FocomSetup.dll` |
| On disc 1 | The main archive, `forcecommand.rpk` (274 MB) |
| On disc 2 | The speech, `Voice Lines.rpk` (193 MB), and all 18 cut scenes (300 MB); disc 1 has four of them |
| Installed | All the game reads but the cut scenes, which it plays from the CD |
| Generated | `Resource/Focom.ini`, which tells the program its folders and the CD drive |

An official 1.1 patch exists *(published)*: mostly for Internet play, and
saves of 1.0 don't load in it. This copy hasn't got it.

### The engine

`focom.exe` is Ronin's own engine, which its build paths and class names
call Game++ (`GamePP`), with RE3D for drawing (DirectDraw and Direct3D 7),
DirectPlay for multiplayer, Miles for sound and LucasArts' `Smush.dll`
for cut scenes. No other game on it is known, so it's laid out as an
engine for one game.

**The game is written in Game++'s scripts:** 1,671 of them, 13 MB, for
each unit, building, weapon, mission, computer player, menu and briefing
*(confirmed)*. The program holds what runs them, and the commands they
call, each registered with a name and a line of help *(from the code)*:

| Commands for | How many |
|---|---|
| Drawing: stages, cameras, 2D, models, materials, animations, lights | about 340 |
| Multiplayer | about 165 |
| Messages, saves, players, options, time | about 60 |
| Objects, templates and lists | about 60 |
| Heights, slopes, finding a path, line of sight, movies | about 40 |
| Turrets, finding units, movement, radar and collision | about 50 |
| Text, sound, speech and music | 25 |
| Landscape, weather, particles | about 35 |

The scripts call some 250 of them directly; those used inside an
expression aren't counted yet.

### The files

| File | What it is | State |
|---|---|---|
| `.rpk` | Archive | Read in full; one value unknown, below |
| `code.bin` | Script | Every line found and typed; [what's left](#the-scripts) |
| `.pro` | Text: an object's id, its parent's, its events | Readable |
| `.rto`, `.rta` | Models (725) and animations (395), named by an id | Not decoded |
| `.3dm`, `.3da` | The id of the model or animation to use, 4 bytes | Confirmed on all 1,321 |
| `.foc`, `.hmp`, `.gmp`, `.vmp` | Landscapes, heights, slopes, what can be seen | Headers of `.hmp` and `.gmp` only |
| `.gtx`, `.fnt` | Text and fonts | `.gtx` is text; `.fnt` not decoded |
| `.bmp`, `.tga`, `.wav` | Pictures and sounds, in the usual formats | Readable |
| `.znm` | Cut scenes: gzip of SMUSH's `SANM`, 640 by 480, video `Bl16`, sound `Wave` (VIMA) | Frames counted, not decoded |
| `.imu` | Music: `MCMP` blocks, VIMA among them, holding an `iMUS` file | Structure read, not decoded |
| `focom.txt`, `subtext.txt`, `keyboard.txt` | The game's text by number, the subtitles, the keys | Readable |

Movies and music are LucasArts' formats of the time, described publicly
([MultimediaWiki](https://wiki.multimedia.cx/index.php/Smush)). Reluva's
[SMUSH reader](common/video/smush.md) knows the older, 8-bit kind only.

### The archives

An `.rpk`, all numbers little-endian *(confirmed: every byte of both
archives is accounted for)*:

| Offset | Size | What |
|---|---|---|
| 0 | 16 | `Ronin PakFile`, CR, LF, 0 |
| 16 | 4 | The files' total size, S |
| 20 | S | The files, one after another, not compressed |
| 20 + S | 4 | 0 |
| | 4 | Number of names, then each: id (4), length (4), characters |
| | 24 | The top folder: 16 bytes of 0, date (8) |
| | 4 | Number of folders, then 28 bytes each: number (from 2), 8 bytes of 0, name's id, parent folder's number (the top is 1), date |
| | 4 | Number of files, then 32 bytes each: 8 bytes of 0, name's id, folder's number, date, offset in the archive, size |
| | 4 | Unknown; perhaps a checksum *(guessed)* |
| | 4 | The directory's size, negative: from the last 16 bytes back to 20 + S |
| | 16 | The first 16 bytes again |

A date is the year (2 bytes), then month, day, hour, minute, second and
hundredth, a byte each.

### The scripts

A `code.bin` lists its enumerations, threads, variables (each with a
type and a first value), the files it uses, and its blocks of code. An
object takes what its parent has (`inheritID` in `info.pro`) and changes
what differs *(seen in the files, not traced)*.

A block of code, in 4-byte numbers: how many lines; where the first
starts; the block's length; 0; then where each line starts, counted from
after that 0. A line: 2 bytes of flags, 2 bytes with its length in the low
6 bits, a type (4), a command of that type (4), and its arguments
*(confirmed: 9,869 blocks, 162,970 lines)*.

- **Types with no command:** `0x80` a blank line; `0x81` a comment, its
  text kept from the developers' source.
- **Control flow** *(inferred, from which types come in equal numbers)*:
  `0x9c` and `0x9f` (8,721 each) open and close a condition, `0x9d` its
  "else"; `0xa4` and `0xa5` (1,035 each), and `0xb4` and `0xba` (691
  each), are two other pairs, loops or choices.
- **Still to work out:** how an expression's parts are packed, which
  command each type and number names, and in what order the program runs
  threads, events and messages.

### What hosting it needs

What `focom.exe` imports, and the interfaces it asks for, against what the
emulator has (`reluva-tool media-needs`, `reluva-tool pe-info` and the
source). Nothing of it has been run yet, so more may turn up.

| Library | State |
|---|---|
| DirectDraw 7, Direct3D 7, DirectInput, DirectSound | There |
| `mss32.dll` (Miles), the game's own | Not tried; the copy [Ultimate Yahtzee](engines/yahtzee/README.md) came with runs as it is |
| `Smush.dll`, the game's own | Its start-up runs; it plays through DirectSound |
| KERNEL32, USER32, GDI32, SHELL32 | 11 functions missing of 119: seven that list a process's memory and modules, `CharNextA`, `CharPrevA`, `SetParent`, `ShellExecuteA` |
| MSVCP60 | 18 names missing of 82, most of them strings' and file streams' |
| DirectPlay | `IDirectPlay4A` and `IDirectPlayLobby3A` missing: the emulator has [DirectPlay 3](common/x86/dplay.md). For multiplayer only |

## Phases

Each ends with something that runs, committed with its tests and pages.

1. **The engine's start** (next): made from the template
   ([ADDING_AN_ENGINE.md](ADDING_AN_ENGINE.md)), the release recognised by
   `focom.exe` and the main archive, an unknown one said to be so.
2. **Import and archives:** the `.rpk` reader and a command that lists and
   extracts; *Import Game...* from both CDs, their images or an install;
   the cut scenes taken from disc 2, and asked for when they're missing.
3. **The hosted trial:** `focom.exe` in the emulator, with its own
   `mss32.dll` and `Smush.dll` in it too, as far as the first tutorial
   mission. Then its commands' calls logged by name, to compare with.
4. **What the files hold:** scripts listed as readable text, models and
   animations, landscapes and height maps, fonts, text and sounds, each
   read on every file of the release and shown in the data viewer.
5. **Cut scenes and music**, as shared code for any LucasArts game of the
   time: `SANM` movies (`Bl16`, VIMA) beside the SMUSH there is, `MCMP`
   and `iMUS` music in `src/audio/`.
6. **The script machine:** types, expressions, inheritance, threads,
   events and messages; then the commands the front end calls, drawn
   through `src/graphics/gfx3d.h`. It ends at [the gate](#the-gate): the
   main menu, options and players run natively, compared with the hosted
   game's.
7. **A first mission:** the first tutorial (`T01M01`) from its briefing to
   its end: landscape, units, orders, finding a path, turrets, combat,
   what can be seen, radar, the camera and speech. This is the largest
   phase, and is split into commits by system.
8. **The game:** the other tutorials and both campaigns, the computer
   player, saves, weather and effects, music that follows the action, and
   every item of the
   [launcher checklist](launcher-integration.md#checklist).
9. **Skirmish and multiplayer:** the 31 maps, up to 4 players over UDP
   between copies of Reluva. Each copy plays the same game in step, with
   the program's own check that they agree, so
   [maths](common/maths.md) and [random numbers](common/random.md) have to
   come out the same everywhere from phase 6 on.
10. **Checked through:** both campaigns played to the end by a person
    beside the original, and the 1.1 patch if a copy of it is found.

### What could go wrong

| Risk | What's done about it |
|---|---|
| Expressions or the order of events don't come clear from the files | The program's own reader is there to trace, and the hosted game shows the calls it makes |
| Units move differently from the original's | Movement and path finding are traced, not invented, and checked on the hosted game's recorded positions |
| Some 780 commands is a lot | In the order the scripts need them; those only the developers' tools used are never made |
| There's nothing to compare the picture and the play with | The hosted game gives frames; a recording of the original on a real PC is better still |
| The hosted trial stops on something large | It isn't on native's way: phases 4 to 6 need only the files |

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | Proposed: native as the goal, after a hosted trial, with a gate at the front end | The rules are script data; the hosted game is the reference, and the way out |
| December 2026 | Proposed: engine id `gamepp`, shown as Game++, game id `forcecommander`, laid out for one game | The program's own name for its engine; no other game on it is known |
| December 2026 | Proposed: 1.0 first, 1.1 later | 1.0 is the copy there is |
| December 2026 | No other program's source is read or copied; the scripts' text stays in the player's files | [CONTRIBUTING.md](../CONTRIBUTING.md); the scripts and their comments are the game's |
