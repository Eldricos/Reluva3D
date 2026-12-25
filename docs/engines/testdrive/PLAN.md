# Test Drive: plan

## Goal

Test Drive for DOS, played from the player's own files: the 16-colour EGA
version, rewritten from scratch, with none of the original's code in it.
"Done" is:

- the intro, choosing among the five cars, the five stages, the gas
  stations between them, the dealership, the score table and the credits,
  as the original has them;
- driving that gives the same numbers as the original's own, step for step;
- its pictures, music and engine sound as the original's;
- every item of the
  [launcher checklist](../../launcher-integration.md#checklist) done or
  explained;
- a playthrough by a person, recorded.

## Phases

Each phase ends with something that runs, its tests, its docs pages and
its commits. The riskiest part, the driving, comes as early as it can.

### 1. The engine's start (done)

The template, detection with an unknown release too, Verify Game Files by
the files' headers, the game's details, and its entry in the launcher's
tests. What was found out for the plan is on its own pages
([README.md](README.md#this-folder)).

### 2. Reading every file (next)

- In the shared code, as other DOS games will need them, each with its
  page in `docs/common/`: a reader for DOS programs with EXEPACK
  undone, and ARC's two methods.
- In the engine: shapes, cars, animations, tunes, scores, and the tables
  in the program (roads, road kinds, palette, letters), read from the
  player's copy at run time and never put in Reluva.
- An unknown release is taken as playable by its road tables being found
  and whole, not by names alone; Verify Game Files checks each picture
  file's CRC.
- Commands to list, check and export the files, and data viewer pages for
  pictures, cars, roads and tunes.
- Unit tests on files made in the tests, damaged ones included.

Done when: every file reads, every picture shows in the viewer, and the
game-files test records them.

### 3. The driving, without a picture

- The step at `0x3b1f` written anew: throttle, gears, clutch, revs, grip,
  the road, traffic, police, potholes and crashes, with the original's
  whole-number sums and its own random numbers
  ([driving.md](systems/driving.md)).
- Checked against the original's own, run alone in an emulator
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#methods)). That check
  stays a developer's tool, run on their own copy: the emulator isn't part
  of Reluva, and no output that would reproduce the game is committed.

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
  the engine, skids and the rest ([sound.md](systems/sound.md)). In the
  shared code, so another DOS game can use it.

Done when: the notes and lengths match those the original sends the
speaker.

### 7. The launcher

The checklist's items, as they stand for this game:

| Item | Plan |
|---|---|
| Details, title, Verify Game Files, tests | Done |
| Icon | Done: the program has none, so the generated one |
| Saves | Phase 5: the scores, in Reluva's folder |
| Import | Not offered: the floppies' files are played from the folder they're in ([Decisions](#decisions)) |
| Discs Needed, Missing content | Don't apply: nothing is left on a disk |
| Patches and expansions, documents | None known |
| Game Controls | Every control, on any key, pad or wheel; the game has no key menu of its own, so *Launcher only* once it's played |
| Driving devices | Wheel, pedals and H-pattern shifter: the game's joystick can move the gear lever itself ([controls.md](systems/controls.md)) |
| Continue Game | Done: explained, as the game has no saves |
| Pause | To be offered: the driving has one clock to stop |
| Frame rate | A cap can be offered: drawing doesn't change the driving |

Done when: each item is done or its reason written, and checked by hand.

### 8. Checking

- A playthrough by a person of all five stages, and a drive in each car.
- [TESTING.md](TESTING.md), [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md)
  and [UNCONFIRMED.md](UNCONFIRMED.md) brought up to date, and the row in
  the main README.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | No import | The owner's: the game came on floppies, whose files are played as they are |
| December 2026 | Rewritten, not hosted in the x86 emulator | The program is small and reads clearly. Hosting would need what the emulator doesn't have (real mode, DOS, the BIOS, EGA's planes, the timer chip), and would leave held keys, remapping, pause and frame rate to be worked around. Harbinger, the other DOS game here, is rewritten too. If several more DOS games are to come, hosting is worth another look |
| December 2026 | The engine is `testdrive`, laid out for one game | Test Drive is the only game asked for. The name still fits if Test Drive II joins it, and [the docs](../../DOCUMENTATION_STANDARD.md#engines-for-a-family-of-games-and-for-one) say how an engine moves to the layout for several |
| December 2026 | EGA only | It's the best-looking version, and the only one in the files. CGA and Hercules need `TDCGA.EXE` and its pictures |
| December 2026 | Keys count while they're held | The original had only the keyboard's repeat, with its wait after the first press. A known difference, by choice |
| December 2026 | The driving stays at 12.5 steps a second | Changing it would change the game. Showing smooth movement between steps can be an option later, off by default |
