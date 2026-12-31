# The first survey

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

From an install of the English 1.3 release and an image of its CD,
December 2026. Addresses are in `Rogue Squadron.EXE`
([its hash](../REVERSE_ENGINEERING.md#sources)). "Trial" is the run in
the emulator ([PLAN.md](../PLAN.md#the-gate)). What isn't marked as seen in
the trial was read from the code.

## The program

- Linked 1999-06-28. It uses DirectDraw 4 and Direct3D 3 (DirectX 6),
  DirectInput (`IDirectInputDevice2` for a joystick), DirectSound, WINMM
  timers, and `IFORCE2.DLL`. No CD audio, waveOut or DirectPlay.
- `glide2x.dll` is looked for with `SearchPathA` (`0x576850`), and used
  when it's found and Glide is chosen.
- The game's own log goes through `0x587a50`; the trial's host read it
  there.
- Its calls in the trial, for the drawing: textured triangles by
  `DrawPrimitive`, state by `SetRenderState` and `SetTextureStageState`,
  three `Clear2` calls or so a frame, and a page flip.

## The command line

Read at `0x46bd9f`.

| Option | What it does |
|---|---|
| `-d n` | The Direct3D device's number; below 0, Glide |
| `-f 1`, `2`, `4` | Sound at 11, 22 or 44 kHz |
| `-s 0` to `4` | The sound's quality; 0 is silent |
| `-l`, `-o` | Level of detail; a kind of drawing packet |
| `-a` | Every effect, without measuring the machine |
| `-c`, `-i` | Called "No Crap", and "IDF off". Not followed |

## The registry

`HKLM\Software\LucasArts Entertainment Company LLC\Rogue Squadron\v1.0`,
read at `0x4d9f40`. The launcher writes the choices, so without it Reluva
has to.

| Value | What it says |
|---|---|
| `CD Path`, `Source Dir`, `Source Path` | The CD's drive, and where the files came from |
| `VDEVICE`, `Driver` | The display device (looked up at `0x46bb80`) |
| `SoundCard` | `FALSE` for no sound |
| `JoystickGUID` | Which controller (`0x468f07`); the first if there's no match |
| `CurrentPlayer` | The pilot last chosen; the game writes it |

## The CD check

At `0x4ec466`. The drive in `CD Path` has to be a CD-ROM drive, its label
to begin `ROGUE_1_00`, and its `\Rogue\Data\bundle.000` not to open for
writing. `zScrnWipePageflip.TGA` in the CD's bundle has to have the size
it has on the CD. The trial's drive, the CD's files with its label, passed.

## Timing

- A frame's time is the time-stamp counter's difference over the
  processor's measured speed (`0x56a010`), in whole MHz at `0x79664e`.
- At 0 MHz the time is infinite, and the particles' loop (`0x473a87`)
  never ends: the trial's first hang.
- No limit on the frame rate was seen.

## Controls

- The mouse is read by its relative movement (set up at `0x585ac0`, read
  at `0x585b80`); controllers are listed at `0x585700`, four at most.
- Ctrl-M and Ctrl-J turn mouse and joystick control off and on. The mouse's
  starts on in the trial.
- F12 takes a screenshot.

## Saves

In `PlayerProfiles\` in the game's folder: `Player_NN.sav` (1,000 bytes),
a copy in `Backup\Player_NN.bak`, and `highscores.dat` (260 bytes). The
game doesn't make the folder: without it the trial's writes failed.
