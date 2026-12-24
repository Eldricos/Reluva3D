# Streets of SimCity: the controls (`input.cfg`)

> **Status:** partial · **Code:** `src/engines/sparkal/controls.cpp` · **Checked on:** the English 1.0 CD, the game's own writes · **Confidence:** confirmed unless marked

## Overview

The game keeps the keys and joystick inputs its Controls page sets in
`input.cfg`, in its folder. There's none until the page's OK is
pressed with something changed; until then the game uses its defaults.
The file is a MIFF file ([miff.md](miff.md)), of `SCUT` and `SCUT`,
whose chunks are each one input given to one command.

The game builds one list of what each input does (0x4a10e0): first
the keys fixed in the program (0x4a22a0), then the file's records
(0x485990), or the defaults (0x485d30) when the file can't be read
*(from the code)*.

## Layout

All numbers are little-endian, 4 bytes each.

| Offset | Field |
|---|---|
| 0 | `MIFF` |
| 4 | 2 |
| 8 | `TUCS`: `SCUT`, the other way round, as MIFF's tags are |
| 12 | `TUCS` again; the reader checks both (0x485a39, 0x485a4f) |
| 16 | 1 |
| 20 | The file's length |
| 24 | 1 |
| 28 | The chunks |

Each chunk is a tag of 0, its length (32), and one record:

| Offset | Field |
|---|---|
| 0 | The device: 0 the keyboard, 1 to 4 a joystick |
| 4 | The command, below |
| 8 | The keyboard's Windows virtual key; a joystick's input, 0 to 13 |
| 12 | The modifiers: Shift 1, Ctrl 2, Alt 4 |
| 16 | 1 for a command a press gives once, 0 for one held *(inferred)* |
| 20 | 3 for the four that drive (Accelerate, Brake, the turns), else 0 *(inferred)* |

The game writes all of the records its page holds, the joysticks' too:
39 as it comes, 15 the keyboard's and 6 for each of four joysticks. A
key added on the page is a record added at the end, with 0 in its last
two fields; the reader works them out again from the command
(0x486410).

### What the reader keeps

A record is dropped (0x4864a0) if:

- its device is past 4;
- a keyboard record's key is Num Lock, Print Screen, Esc, Ctrl, Shift or
  Alt (0x486520): the page's dark gray keys;
- a joystick record's input is 14 or more;
- it has a modifier;
- its command is none the page sets: 2 to 16, 21, 22, 37 and 38
  (0x486590).

### The commands

A command's name is the game's string 150 plus its number. The
page's, with their default keys, from 0x485d30 and the page as it
opens:

| Command | Name | Key | Joystick 1 to 4 |
|---|---|---|---|
| 2 | Fire Active Weapon | Space | input 6 |
| 3 | Cycle Through Weapons | W | input 7 |
| 4 | Link/Unlink Multiple Weapons | L | |
| 5 | Accelerate | Up | |
| 6 | Brake | Down | |
| 7 | Turn Right | Right | |
| 8 | Turn Left | Left | |
| 9 | Change Camera View | C | |
| 10 | Toggle Rearview Mirror | M | |
| 11 | Chat Box | Y | |
| 12 | Popper/Hopper | H | |
| 13 | Shields | S | |
| 14 | Airfoil | A | |
| 15 | Toggle Reverse/Forward | Tab | |
| 16 | Target Next Driver w/Radar | T | |
| 21 | Hard Turn | | input 9 |
| 22 | Strafe | | input 8 |
| 37 | Joystick Throttle | | input 1 |
| 38 | Joystick Turn | | input 0 |

The fixed ones (0x4a22a0), which the page doesn't change: Esc the
settings panel (63), 1 to 5 the weapons (32 to 36), F1 the help (28),
F3 the scenario's requirements (29), F4 the dashboard (30), F5 the
map's mode (31), F10 self destroy (25), = and - the map's zoom (26,
27); and with Shift, Ctrl or Alt held, the hard stop and hard
acceleration, the bootleg, straightening on the road, the fog, the
textures, the sky, day and night, the keyboard's list of commands, the
resolution, the program's priority and full screen. The Keyboard Command Chart
gives the same keys, printed in its keycap font *(published)*.

The defaults also give Target Nearest Driver (18) Shift with key 0xe1,
which the reader would drop; the page doesn't write it *(seen, not
traced)*.

## In Reluva

- **`sparkal::gameCommands`** (`controls.h`): the page's commands and
  the fixed ones, with their keys, as the launcher's *Game Controls*
  actions (`keyboardActions`).
- **`readInputConfig`** and **`writeInputConfig`**: the file, as the
  game reads and writes it; **`defaultRecords`**, what it writes with
  nothing changed; **`keptRecord`**, the reader's rules above;
  **`commandKeys`**, each command's keys.
- **`InputConfigBindingAdapter`**: the page's keyboard keys kept in step
  with the launcher's bindings, when the target opts in (*Native
  Controls*). The file in the save folder is read before the install's;
  with none, the game's defaults. A change is written as the page would
  write it: a command's lost keys taken out, its new ones added at the
  end, every other record kept. It's refused for a key the reader
  drops, a key another command has (red on the page), a command the
  page doesn't set, or an input that isn't a key.
- **`SparkalEngine`**: in a drive, a key the launcher moved sends the
  game's key for its command (`input::NativeKeyTranslation`), and a
  mouse button or controller input bound to a command presses its key
  (`input::NativeActionKeys`); that controller input doesn't reach the
  game's joystick. A drive is when the game has asked for a key's state
  in the last half second (`GetKeyState`), as its menus and settings
  panel don't: they get the keys as they are, so a career's name is
  typed as it's typed.

## Sources and checks

- **Where the facts come from:** the reader (0x485990), its checks
  (0x4864a0, 0x486520, 0x486590, 0x486410), the writer (0x485c00, from
  the page's OK at 0x54a0a0) and the two lists of defaults (0x485d30,
  0x4a22a0), read in the disassembly; the commands' names in the
  game's string table; the game's manual and Keyboard Command Chart.
- **How it was checked:** the game wrote the file when Q was added to
  Fire Active Weapon on its page: the 39 records above and Q's at the
  end. A file with Fire on F alone, written by `writeInputConfig`, opened
  the page with F green and Space not. `sparkal.unit.controls` checks
  the file, the rules and the adapter; the game-data test's `controls`
  step sets Fire to F through the adapter, adds Q on the game's page,
  and reads back F and Q.

## Open questions

- What the joysticks' inputs 0 to 13 are (axes and buttons), and so
  whether the page's joystick settings could be synced too.
- Whether the page lists Hard Turn and Strafe for the keyboard.
