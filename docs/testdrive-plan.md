# Test Drive (1987): plan

A plan for a new engine, `testdrive`. Nothing of it is built yet. Once the
engine is started from the template, this page becomes its `PLAN.md`, and
the facts below move to its own pages, each with its source.

## Goal

Test Drive (Distinctive Software, published by Accolade, 1987) for DOS,
played from the player's own files: the 16-colour EGA version, rewritten
from scratch, with none of the original's code in it. "Done" is:

- the intro, choosing among the five cars, the five stages, the gas
  stations between them, the dealership, the score table and the credits,
  as the original has them;
- driving that gives the same numbers as the original's own, step for step;
- its pictures, music and engine sound as the original's;
- every item of the
  [launcher checklist](launcher-integration.md#checklist) done or explained;
- a playthrough by a person, recorded.

### The files

33 files, 328 KB, as copied from the floppy disks. All are there for the
EGA version: every file `TDEGA.EXE` names is in the folder, but for
`ROADDATA.SHP`, a name nothing in the program uses.

| File | What it is |
|---|---|
| `TD.EXE` | A menu that asks for CGA, EGA or Hercules, and starts the program for it. Not needed |
| `TDEGA.EXE` | The EGA game: 66,517 bytes, packed with Microsoft's EXEPACK; 81,424 unpacked |
| `*.PES` (18) | Pictures: the intro, each car's page and dashboard, signs, traffic, the gas station, the dealership |
| `<car>.BIN` (5) | A car's figures: gears, red line, ratios, torque, where its needles and gear lever are drawn |
| `<car>.SS` (5) | The order of the pictures in a car's page animation, as text |
| `CARS.TXT` | The cars' names, one a line, up to ten |
| `TDSND.SND` | Four tunes for the PC speaker |
| `SCORES` | The score table, as text, a checksum to each line |

The CGA and Hercules version isn't there: `TD.EXE` starts `TDCGA.EXE` for
both, which is on the other disk.

### What was worked out for this plan

Addresses are in `TDEGA.EXE` unpacked: code from 0, data from `0xc9a0`.
MD5 of the packed file: `93e5a236278e61d4586401276d4cb347`.

| Fact | Confidence |
|---|---|
| A `.PES` file is `Pckd`, two sizes, a method, a CRC-16, then data packed as the ARC archiver packed it: method 4 squeezed, 8 crunched | Confirmed: all 18 unpack to their stated size and CRC |
| Unpacked, it's named shapes: a header of 16 bytes (size, hot spot, place on the screen, which colour planes each stored plane goes to), then the planes | Confirmed: the Countach's roof is the same as the original's screen in all 6,080 pixels, and its dashboard in 28,429 of 28,480, the rest being the needles and shift light drawn over it |
| The screen is EGA's mode 0Dh, 320x200 in 16 colours, with a palette of the game's own | Confirmed: as above |
| The score table's checksum: 8 bits, polynomial `0xb8`, started from the line's number (`0x8d8c`) | Confirmed: right on all 8 lines |
| The five stages' roads are in the program, not in files: a byte for each stretch of road, 2,097 to 3,347 a stage, each naming one of about 110 kinds (curve, slope, what stands or drives there) | From the code (`0x4200`, `0x4241`) |
| The driving runs on the timer, not with the drawing: 100 ticks a second, the car, traffic and police moved on every 8th, 12.5 times a second (`0x3b1f`); the screen is drawn as often as the computer can (`0x1e22`) | From the code |
| Sound is the PC speaker only: tunes, and an engine note that follows the revs (`0x6a1f`, `0x3b43`) | From the code |
| Keys are read as typed (`0x5c24`), so steering held down works by the keyboard's own repeat: arrows and the number pad, A and Z, P to pause, a joystick | From the code |
| Over-revving ends the car, at the red line in its `.BIN` file | Confirmed: seen in the running original |

The program's 51 KB of code is about 8 KB of screens and menus (from
`0x0010`), 11 KB of driving (`0x1dc0`), 24 KB of Distinctive's own library
(`0x493d`, much of it the same drawing routine in several forms), and 9 KB
of Microsoft's C library (`0xa4e3`), which needs no rewriting.

**This copy has been altered.** The original looked for its own floppy
disk before it ran; here jumps step over the disk reads (`0x8edb`,
`0x8f1e`, `0x8f42`). Reluva has no use for the check and won't have
one. But an unaltered `TDEGA.EXE` has another hash, and has to be
recognised too.

## Phases

Each phase ends with something that runs, its tests, its docs pages and
its commits. The riskiest part, the driving, comes as early as it can.

### 1. The engine's start

- Made with `cmake/NewEngine.cmake`, in a commit of its own.
- Detection: `TDEGA.EXE` and data files that tell releases apart. The same
  data files with another program is an unknown release, as long as its
  road tables can be read.
- The game's metadata, title and entry in the launcher's tests; its docs
  pages, with this plan and its facts moved to them.

Done when: Add Game finds the folder, and all tests and checks pass.

### 2. Reading every file

- In the shared code, as other DOS games will need them, each with its
  page in `docs/common/`: a reader for DOS programs with EXEPACK
  undone, and ARC's two methods.
- In the engine: shapes, cars, animations, tunes, scores, and the tables
  in the program (roads, road kinds, palette, letters), read from the
  player's copy at run time and never put in Reluva.
- Commands to list, check and export the files, and data viewer pages for
  pictures, cars, roads and tunes.
- Unit tests on files made in the tests, damaged ones included.

Done when: every file reads, every picture shows in the viewer, and the
game-files test records them.

### 3. The driving, without a picture

- The step at `0x3b1f` written anew: throttle, gears, clutch, revs, grip,
  the road, traffic, police, potholes and crashes, with the original's
  whole-number sums and its own random numbers (`0x8baf`).
- Checked against the original's own code. This was tried for this plan:
  the unpacked program's step was run alone in an emulator, with a script
  of keys, and gave gears, revs, speed and place on the road for each
  step, the same every time.
- That check stays a developer's tool, run on their own copy: the
  emulator isn't part of Reluva, and no output that would reproduce the
  game is committed.

Done when: for each car and stage, over long scripts of keys, every
value matches the original's at every step.

### 4. The road, drawn

- The road's curves and slopes, cliffs, signs, oncoming and slower
  traffic, the police car, the mirror, the dashboard with its needles or
  digits, the wheel, the gear lever, the cracked windscreen.
- Compared with pictures taken from the original at the same step.

Done when: a stage can be driven from start to end, and chosen moments
match the original's screen.

### 5. The game around it

- The intro, the cars' pages, the gas station and its remarks, tickets,
  the dealership, the score table, credits, the demonstration, and the
  ways between them.
- Scores kept in Reluva's own folder for the game, starting from the
  player's `SCORES` if there is one; the file in the install is never
  written.

Done when: a game can be played from the intro to the score table.

### 6. Sound

- The speaker's square wave, stepped 100 times a second: the four tunes,
  the engine, skids and the rest. In the shared code, so another DOS game
  can use it.

Done when: the notes and lengths match those the original sends the
speaker.

### 7. The launcher

The checklist's items, as they stand for this game:

| Item | Plan |
|---|---|
| Details, title, Verify Game Files, saves, tests | Done, in phases 1 to 5 |
| Icon | The program has none, so the generated one |
| Import | Not offered: the floppies' files are played from the folder they're in ([Decisions](#decisions)) |
| Discs Needed, Missing content | Don't apply: nothing is left on a disk |
| Patches and expansions, documents | None known |
| Game Controls | Every control, on any key, pad or wheel; the game has no key menu of its own (`kLauncherOnly`) |
| Driving devices | Wheel, pedals and H-pattern shifter, as the game seems to have a joystick mode for its gear lever *(from the code)* |
| Continue Game | Explained: the game has no saves |
| Pause | Offered: the driving has one clock to stop |
| Frame rate | A cap can be offered: drawing doesn't change the driving |

Done when: each item is done or its reason written, and checked by hand.

### 8. Checking

- A playthrough by a person of all five stages, and a drive in each car.
- `TESTING.md`, `KNOWN_DIFFERENCES.md` and `UNCONFIRMED.md` brought up to
  date, and the row in the main README.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | No import | The owner's: the game came on floppies, whose files are played as they are |
| December 2026, proposed | Rewritten, not hosted in the x86 emulator | The program is small and reads clearly. Hosting would need what the emulator doesn't have (real mode, DOS, the BIOS, EGA's planes, the timer chip), and would leave held keys, remapping, pause and frame rate to be worked around. Harbinger, the other DOS game here, is rewritten too. If several more DOS games are to come, hosting is worth another look |
| December 2026, proposed | The engine is `testdrive`, laid out for one game | Test Drive is the only game asked for. The name still fits if Test Drive II joins it, and the docs say how an engine moves to the layout for several |
| December 2026, proposed | EGA only | It's the best-looking version, and the only one in the files. CGA and Hercules need `TDCGA.EXE` and its pictures |
| December 2026, proposed | Keys count while they're held | The original had only the keyboard's repeat, with its wait after the first press. A known difference, by choice |
| December 2026, proposed | The driving stays at 12.5 steps a second | Changing it would change the game. Showing smooth movement between steps can be an option later, off by default |

### Sources to use

What [CONTRIBUTING.md](../CONTRIBUTING.md) allows, for facts and never for
code:

- the files themselves, the program disassembled, and the original running
  in DOSBox: where nearly everything will come from;
- the [Stunts Wiki](https://wiki.stunts.hu/wiki/Resource_file_format), on
  the formats of a later game from Distinctive, for its shapes; Stunts
  packs its files another way;
- published descriptions of ARC's methods and of EXEPACK;
- the game's manual and reviews, for what its screens and controls mean.

No published description of this game's own files was found. Rewrites and
disassemblies of other Distinctive games on GitHub aren't to be read for
their code.

### Still open

- Whether another release exists with the same data and an unaltered
  program: a hash of one is needed to recognise it by name.
- What a few keys do (D; the O key's joystick mode), and what all of a
  car's figures mean.
- How a shape with fewer planes stored than it draws, as the mirror, is
  laid on the screen.
