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
and a WAV with `--frames`) or `quit`. `--set key=value` gives it a
game's setting, as the launcher would: `--set dos_sound_card=sbpro`.
`--resume` starts from the machine kept on quitting, as Continue Game
does.

### Continue Game

With Keep the Machine on Quit set, quitting keeps the game's PC as it
is, in `machine.state` in its saves folder, beside the drive's writes
(`C/`), and quits without asking, as nothing is lost. Continue Game
then offers it as "Where you left off", and the game goes on from
there: [saved machines](../../common/state.md). A kept machine is
replaced at each quit; the game's own saves are its files, never
written by the engine. It isn't listed with the setting off, nor when
the file is cut short, changed, or of an older build's layout; one
kept with other machine settings (the sound card, the memory, the
joystick) is refused at the start, with the reason. A machine that
can't be kept (a callback of the game's running) is said on quitting,
and the one kept before stays.

### The machine's settings

Each DOS game's page in the launcher has the machine's settings
(`machine_settings.cpp`), read as the game starts:

| Setting | Key | Values |
|---|---|---|
| Processor Speed | `dos_cpu_speed` | As Fast As Possible (`max`, the default), or held to a Pentium at 90 MHz (`pentium`, 150 million instructions a second), a 486DX2 at 66 MHz (`486`, 54 million) or a 386DX at 33 MHz (`386`, 11 million) |
| Sound Card | `dos_sound_card` | Sound Blaster 16 (`sb16`, the default), with its MPU-401 at 330h; Pro 2 (`sbpro2`), Pro (`sbpro`), 2.0 (`sb20`), or none (`none`); at 220h, IRQ 5, DMA 1 (and 5 on the 16) |
| Joystick | `dos_joystick` | None (`none`, the default: no game port), Two Buttons (`two-button`: the controller's left stick, and its south and east buttons) or Four Buttons (`four-button`: both sticks as joysticks A and B, and the four face buttons); [the game port](../../common/pc/game-port.md) |
| Memory (advanced) | `dos_memory` | 32 MB (the default), 8, 16 or 64 |
| Keep the Machine on Quit | `dos_keep_machine` | Off (`0`, the default) or on (`1`): the machine kept on quitting, for [Continue Game](#continue-game) |

A value not known is taken as the default. A game's own settings file
is written for the card chosen (Fable's `FABLE.CFG`,
[its README](games/fable/README.md#using-it)), so the game's driver
finds it. The MPU-401's MIDI plays on the player's *MIDI Synthesizer*
([general-midi.md](../../common/audio/general-midi.md)), Reluva's
General MIDI set unless they choose otherwise; Game Settings offers it for
games with MIDI music, which Fable isn't. Instruments that can't be read
are said, and the music plays on Reluva's own.

The processor's figures are Intel's as widely quoted, not from its own
sheets *(guessed)*; they cap the instructions a second, which on
Reluva's processor are not a real one's cycles, so a game's pace is
near its time's, not the same. The plan's other DOS settings (idle,
SVGA, mouse, CD, IPX, serial) come with the items that add
what they'd set.

## This folder

| Page | What's in it |
|---|---|
| This page | The engine, its games |
| [drafting.md](drafting.md) | `reluva-tool dos draft`: a developer's first draft of a game Reluva doesn't list |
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
| `machine_settings.cpp`, `machine_settings.h` | The machine's settings offered for every game, and read into its options |
| `host.cpp`, `host.h` | The machine in a window (`runGame`): its screen and palette shown (an RGBA screen in a direct-colour mode), its sound queued to the mixer, keys as the keyboard's scan codes, the host's pointer and buttons to the mouse driver, the clock resumed after the window stops a while, quitting asked; the machine kept on quitting and put back for Continue Game |
| `fable/` | Fable: its releases, its CD and its import, the machine's drives and settings for it |
| `metadata/fable.ini` | Fable's details in the launcher |
| `draft.cpp`, `draft.h` | A first draft of a record for a DOS game Reluva doesn't list, for a developer ([drafting](drafting.md)) |
| `tools/` | `reluva-tool dos` commands: `play`, `draft` ([drafting](drafting.md)), and `files` (a game folder's files with their sizes) |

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
