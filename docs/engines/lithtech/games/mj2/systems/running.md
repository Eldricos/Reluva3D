# Mysterious Journey II: running the game's own program

> **Status:** partial · **Code:** `src/engines/lithtech/host/game_process.cpp`, `src/engines/lithtech/tools/run.cpp` · **Checked against:** the original program running in Reluva's x86 emulator · **Confidence:** confirmed unless marked

## Overview

The game is run as it was shipped: `Lithtech.exe` and the game's own
libraries, in Reluva's [x86 emulator](../../../../../common/x86/README.md),
with Windows and DirectX stood in for
([why](../PLAN.md#decisions)). So far a command of `reluva-tool` runs it,
with scripted input, and the launcher can't. This page says what the
program needs, what it does as it runs, and how to run it.

## How it works

### Starting

- **The command line** is the one `MJ2.exe` gives
  ([files.md](../formats/files.md#the-programs)). `+name value` after it
  sets one of the engine's variables: `+screenwidth 640`,
  `+screenheight 480`. `+runworld Worlds\NAME` starts in that world,
  without the logos and the menu. A game started so can't be saved *(seen,
  not traced)*.
- **The archives** are found by a search (`_findfirst`) for each name the
  command line gives.
- **Five files are written out** to the temporary folder and loaded from
  there: `CSHELL.DLL` and `CRES.DLL` (`csh*.TMP`, `cre*.TMP`), the effects'
  library (`cfx*.TMP`) and the game's font (`Fon*.TMP`); `OBJECT.LTO` and
  `SRES.DLL` (`obj*.TMP`, `sre*.TMP`) as a world starts. With no such
  folder the game stops, saying "Could not init ClientFXDB!". On its way
  out it deletes all but the effects' library.
- **The three logos** can be left one at a time by **Escape** or a click.
  Then comes the menu, at 1024 by 768 (`autoexec.cfg`'s) or the size set
  as above.

### What it asks of Windows

| What | How the game uses it |
|---|---|
| The C runtime | `MSVCRT.dll` as Windows XP has it, version 7.0. The game's own `msvcirt.dll`, 7.0.2600.0, reads that version's table of open files, `__pioinfo`, for itself (0x402949 and 0x405d29 in `msvcirt.dll`) |
| Direct3D 8 | the only drawing it does |
| Bones | characters' vertices have one to three weights, for up to four world matrices (`D3DRS_VERTEXBLEND`) |
| Textures that aren't there | the render style for eyes, `RENDERSTYLES/OCZY.LTB`, has a second stage with a reflection, `Texture\Chrome.dtx`, which is in none of the archives. Direct3D 8 leaves such a stage out, so the eye is what's seen |
| DirectInput 8 | the keyboard is first given a data format with no objects in it, and then its real one (0x436dbb to 0x436e10); if the first is refused the keyboard is given up |
| The font | a TrueType file, "Goodfish", added with `AddFontResourceA`, then asked for by its full name, "Goodfish Bold". Without it the game stops, saying "Could not initialize InterfaceResMgr!" |
| Sound | `SndDrv.dll`, on threads of its own, by DirectSound |
| Sockets | started, and the machine's address asked for; nothing is sent |

### The clock

The game moves by the milliseconds a frame took. Where each frame costs
more than the time it's for, the next has more to do. On a fixed clock
(below) of 12,000 to 50,000 instructions to a millisecond it never got
through a frame; at 100,000 and 200,000 it runs as it should.

### Playing

- **New Game** starts the world `INTRO`, the opening film, which the engine
  draws; it ends in `PROMENADE`, the cabin of a shuttle. **Space** leaves
  the film, and other scenes.
- **The first door** opens as the player walks up to it. Beyond it a scene
  begins by itself.
- **The keys** are those of `Profiles/Default.prf`: **W** and **S**, **A**
  and **D** to the sides, or the arrows; **Enter** to use what's in front;
  **Space** to jump; the mouse to look around, about half a degree to a
  count of its movement *(seen, not traced)*. **Escape** opens the game's
  menu.

### Saved games

Saving writes, under `Save\Player\`:

| File | What |
|---|---|
| `Kpalv.sav` | opened again as the game goes; not looked into |
| `Save1001.ini` | the list of saved games |
| `thumb.dtx` | the picture of the last one |
| `Reload\level0.sav` | the world's state as it was last entered or saved *(inferred)* |
| `Slot01\`, `Slot02\`... | a saved game each: `Slot01.sav`, its picture `thumb_1.dtx`, and `Reload\level0.sav`. The first is the game's own, made as a world is entered |

Loaded in another run, the player stands where the game was saved. What
the files hold hasn't been worked out.

## In Reluva

`lithtech::GameProcess` (`src/engines/lithtech/host/game_process.h`) makes
the process:

- **Drive C:** is the game's folder, with the program in its root. What
  the program writes goes to a save folder, which is looked in first; the
  game's folder isn't changed. Files a run left in the temporary folder by
  not ending properly are removed as the next begins, only those with the
  names above.
- **Libraries:** `msvcirt.dll`, `ogg.dll`, `vorbis.dll` and
  `vorbisfile.dll` are the game's own; `MSVCP60.dll`, `MSVCRT.dll` and
  Windows' are stood in for.
- **Memory:** 512 MB. `NEUTRALZONE_SUNSET`, the world with the largest
  file, starts in 96; what a long game needs hasn't been measured. A run
  is repeated exactly only with the same size: with another, about half
  the worlds took a few hundred instructions more or fewer, and `MUSEUM`
  62 million fewer *(seen, not traced)*.
- **The engine's variable `VSyncOnFlip`** is 0 on its command line, where the
  game's settings have 1. With 1, before each frame is shown the engine
  locks one pixel of the back buffer to read, and unlocks it without
  looking (0x53376f to 0x5337d6): all that does is wait for the drawing,
  and the drawing couldn't then go on while the program works out the next
  frame. The picture doesn't change. With 0 it also asks Direct3D not to
  wait for the screen (0x4d4c72), which Reluva doesn't do either way.

`reluva-tool lithtech run <game folder>` runs it with no window. Its
options:

| Option | What it does |
|---|---|
| `-world NAME` | starts in a world: `PROMENADE`, say |
| `-set name=value` | sets a variable of the engine's |
| `-save <folder>` | where what the program writes goes; without it, a temporary folder that goes with the run |
| `-play <file>` | plays a script, and stops at its end; `-` is the standard input |
| `-click`, `-key`, `-look` | input at a frame: `-key 200@w,60` holds W for 60 frames |
| `-shots <folder>`, `-every n` | keeps every *n*th frame as a TGA; 0, only the script's |
| `-until n`, `-seconds s`, `-limit n` | stops at a frame, a time or a number of instructions |
| `-fixed-clock n` | a millisecond is *n* instructions, so a run repeats exactly; the date is fixed too |
| `-gpu` | draws on the GPU |
| `-present-late` | shows each frame a frame later, its drawing going on meanwhile, as `speeds` and `profile` do |
| `-idle-gpu` | the same with one that does nothing, to time all but the GPU's work; the pictures are black |
| `-memory MB` | how much memory the program has |
| `-files`, `-log`, `-at address`, `-calls n`, `-speed n` | to see what it does: the files opened, the calls to Windows, the registers at an address, the last calls before a failure, the speed |

`reluva-tool lithtech speeds <game folder>` measures how fast the worlds
run ([TESTING.md](../TESTING.md#speed)). `reluva-tool lithtech
profile <game folder>` says where the time goes in three of them: the
functions the game's thread is in, on Windows, and how fast they'd be if
the GPU took no time.

A script has a step to a line: `key name,frames`, `look x,y,frames`, `click
x,y`, `wait frames` and `shot name`; a line that begins with `#` is a
comment. `tests/engines/lithtech/playthroughs/` has two.

**Speed**, drawing on the processor of a 2.3 GHz Xeon with four cores: the
worlds at 4 to 7 frames a second at 1024 by 768 and about 18 at 640 by
480; the menu at about 100.

**On the GPU** everything the worlds draw is drawn there
([directx.md](../../../../../common/x86/directx.md#drawing-on-the-gpu)):
also the two pixel shaders, one that averages four samples of a picture
drawn into a 256-pixel texture (`ps.1.1`, 13 worlds), and one that looks a
cube texture up by a bump map (`ps.1.0`, 10 worlds).

Measured on a Windows PC with an Intel i7-6700K and an NVIDIA GeForce
RTX 2080, built by clang-cl, 26 of the 27 worlds ran at 30 frames a second
or more, and nine at 60. The slowest were `NOMAD` at 23, and `NEUTRALZONE`,
`CRASHEDSPACESHIP`, `NEUTRALZONE_SUNSET` and `GALEASWRECKSUPPER` at 31 to
35; eight more were at 50 to 60. That's short of [the plan's
gate](../PLAN.md#phases) by `NOMAD`, and by five worlds at 60. The processor
holds them back: where a 2.1 GHz Xeon ran `NOMAD` at 40 that PC ran it at
23, as its caches are small for how much of the game's code each frame
goes through. Three things have been done about that since, and that PC
hasn't been measured with them yet:

- The game's code is translated into half as many bytes
  ([jit.md](../../../../../common/x86/jit.md)).
- The Direct3D calls made most, which set and get states, and each draw,
  take the game's thread less time
  ([directx.md](../../../../../common/x86/directx.md#drawing-on-the-gpu)).
- Each triangle's pixels are found with fewer steps.

On the Xeon the game's thread takes 31% less time for a frame of `NOMAD`
than before those, and the threads that set triangles up 18% less. With a
GPU that does nothing (`-idle-gpu`) its four cores now run the worlds, at
1024 by 768, where each starts, at:

| Frames a second | Worlds |
|---|---|
| 42 to 52 | `NEUTRALZONE`, `GALEASWRECKSUPPER`, `NEUTRALZONE_SUNSET`, `NOMAD`, `CRASHEDSPACESHIP`, `GALEASWRECKSLOWER` |
| 60 to 76 | `WINDYLABYRINTH`, `TRANSAIVILLAGE`, `TRANSAITOWER`, `UNDERWATERPORT`, `CRASHEDSPACESHIPEXTERIOR`, `EMPTYORACLEROOM` |
| over 76 | `WOODS`, `ORACLEDECOY`, `SHUTTLEBAY`, `ANSALAVILLAGE_NIGHT`, `AIRFIELD`, `PROMENADE`, `ANSALAVILLAGE`, `MUSEUM`, `OVERRIDECHAMBER`, `CHEMAYSCABIN`, `INTRO`, `WINDMILLS`, `OUTRO`, `PRISON`, `BEACH` |

A frame is up to 1000 draws. Where each of these worlds starts, in
thousands of triangles:

| World | Given | Drawn, the rest facing away, out of view or between pixels |
|---|---|---|
| `GALEASWRECKSUPPER` | 556 | 67 |
| `WINDYLABYRINTH` | 334 | 108 |
| `AIRFIELD` | 96 | 19 |

## Sources and checks

- **Where the facts come from:** the programs' imports, strings and code,
  at the addresses given; the files opened and the calls made as the
  program ran; its archives.
- **How it was checked:** a new game played from the menu, through the
  whole film, into the first world, where the player walked, opened the
  door, saved and quit; the save loaded in another run and walked on from;
  each of the 27 worlds started. The
  [game-files test](../TESTING.md#the-game-files-test) does the same again,
  but for the film, and compares every picture kept and file saved.
- That a stage without its texture is left out is from Microsoft's
  "Texture Blending" page for Direct3D 9; that it's so in Direct3D 8 is
  borne out by the eyes, white without the rule.
- The original hasn't been seen running on Windows.

## Open questions

- Whether the eyes had their reflection in the original: no file by the
  texture's name came with this release.
- What the saved games hold.
- How the sound is: it hasn't been listened to.
