# The DOS engine

Engine id `dos`, in `src/engines/dos/`. It runs 32-bit DOS games, their
own programs, on [Reluva's DOS machine](../../common/dos/machine.md): the
program's LE image on the 32-bit processor, with Reluva's DOS, DPMI host,
BIOS, PC devices and VGA in place of DOS/4GW and the PC. It's meant for
a family of games, each with a folder of its own here and in the code,
the window, keyboard and mouse shared. Its first game is Fable.

## Games

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| [Fable](games/fable/README.md) | `fable` | Telstar Electronic Studios, 1996 | DOS (DOS/4GW) | English CD, 1.00E | Experimental: the title menu, a new game and its first scene, with an SB16's music and speech; saving unchecked |

## Where it stands

Fable's own program runs from its title menu into its first scene, in
VESA's 640 by 480 mode, with the mouse and the keyboard, and its music
and speech on the machine's Sound Blaster 16
([the Sound Blaster](../../common/pc/sound-blaster.md)). See its
[README](games/fable/README.md).

## Using it

Each game's [README](games/fable/README.md#using-it) says what to add
in the launcher (Fable: its CD, or its install with the CD added). The
game's window shows the machine's screen, scaled to the window; the
keyboard and the mouse go to the game as a PC's would, and the game
draws its own pointer. The machine's sound plays at the launcher's
master volume, a quarter of a second at most queued ahead; when the
machine runs ahead of the output, its newest sound is dropped rather
than heard late. What the game writes (its settings, its saved
games) goes to its saves folder, the game's own files unchanged.

`reluva-tool dos play <game folder> <save folder> <script>` plays a game
from a script, headless, for its tests: lines of a time in ms of the
machine's, then `move x y`, `click x y [right]`, `press [right]`,
`let [right]`, `key`, `down` or `up` with a key's name, `shot name` (its
picture's checksum, and a PNG with `--frames`), `listen name` (the sound
since the last listen: its checksum and how many frames aren't silent,
and a WAV with `--frames`) or `quit`.

## This folder

| Page | What's in it |
|---|---|
| This page | The engine, its games |
| [games/fable/](games/fable/README.md) | Fable: its releases, how it runs, its differences, tests and how it was worked out |

What holds for every DOS game, the machine and its parts, is in
[docs/common/dos/](../../common/dos/machine.md) and
[docs/common/pc/](../../common/pc/devices.md). A page worked out from one
game stays in its folder until another is found to share it, then comes
here (docs/DOCUMENTATION_STANDARD.md).

## Code

| Path | What |
|---|---|
| `dos.cpp` | The `MetaEngine` (detection, import, Verify Game Files, the title) and the `Engine`, which runs the game's machine |
| `host.cpp`, `host.h` | The machine in a window (`runGame`): its screen and palette shown, its sound queued to the mixer, keys as the keyboard's scan codes, the host's pointer and buttons to the mouse driver, the clock resumed after the window stops a while, quitting asked |
| `fable/` | Fable: its releases, its CD and its import, the machine's drives and settings for it |
| `metadata/fable.ini` | Fable's details in the launcher |
| `tools/` | `reluva-tool dos` commands: `play`, and `files` (a game folder's files with their sizes) |

The machine itself is in `src/emulation/dos/` and `src/emulation/pc/`.

## Tests

- `reluva-tests dos` runs its unit tests and its engine test
  (`tests/engines/dos/`).
- Fable's game-files test: `RELUVA_FABLE=<the game's folder> ctest -R
  dos.fable`, see [DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests).
- What they cover, and what to check by hand: Fable's
  [TESTING.md](games/fable/TESTING.md).

## Terms

- **DOS/4GW:** Tenberry's DOS extender, bound to a game's program, which
  runs it in protected mode; the machine does its part
  ([the DOS machine](../../common/dos/machine.md)).
- **LE:** the format of DOS/4GW's 32-bit programs
  ([LE and LX programs](../../common/le.md)).
