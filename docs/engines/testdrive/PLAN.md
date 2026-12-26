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

### 2. Reading every file (done)

The shared readers for DOS programs
([dos-exe.md](../../common/dos-exe.md)) and ARC's methods
([arc.md](../../common/arc.md)); the engine's for its pictures, cars,
animations, tunes, scores and the program's tables; Verify Game Files and
unknown releases by them; the commands and the data viewer
([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-tools)); and their
tests ([TESTING.md](TESTING.md#automated-checks)).

### 3. The driving, without a picture (done)

The step at `0x3b1f` written anew ([driving.md](systems/driving.md)), and
for each car and stage, over long scripts of keys, every value the same as
the original's at every step
([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-driving-compared)).
That check stays a developer's tool, run on their own copy: the emulator
isn't part of Reluva, and no output that would reproduce the game is
committed.

### 4. The road, drawn (done)

The view through the windscreen and in the mirror, wrecks and the
dealership ([road-drawing.md](systems/road-drawing.md)), and the dashboard
([dashboard.md](systems/dashboard.md)). The five stages can be driven in the
game's window, by keys. The whole screen is the original's after every step,
of every car over every stage
([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-pictures-compared)).

### 5. The game around it (done)

The intro, the cars' pages, the gas station and its remarks, the score
table, credits, the demonstration, and the ways between them
([screens.md](systems/screens.md)): a game can be played from the intro to
the score table. The scores are kept in Reluva's own folder for the game,
starting from the player's `SCORES` if there is one, which is never written.
Every picture comes at the same tick as the original's, over 60 runs by a
made-up player
([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-screens-compared)).

### 6. Sound (done)

The four tunes, the engine, the tyres and the radar detector
([sound.md](systems/sound.md)), 100 times a second as the original has them.
The speaker's square wave is in the shared code, for other DOS games
([pc-speaker.md](../../common/audio/pc-speaker.md)). At every tick the speaker
is given what the original gives it
([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-sound-compared)).

### 7. The launcher (done)

The checklist's items, as they stand for this game:

| Item | Plan |
|---|---|
| Details, title, Verify Game Files, tests | Done |
| Icon | Done: the program has none, so the generated one |
| Saves | Done: the scores, in Reluva's folder |
| Import | Not offered: the floppies' files are played from the folder they're in ([Decisions](#decisions)) |
| Discs Needed, Missing content | Don't apply: nothing is left on a disk |
| Patches and expansions, documents | None known |
| Game Controls | Done: every control, on any key, pad or wheel; the game has no key menu of its own, so *Launcher only* |
| Driving devices | Done: wheel, pedals and H-pattern shifter ([controls.md](systems/controls.md#in-reluva)) |
| Continue Game | Done: explained, as the game has no saves |
| Pause | Done: everything goes by one clock, which stops |
| Frame rate | Not offered, and explained: the driving has 12.5 pictures a second, fewer than any cap, so a cap would change nothing in it (with *Smooth Driving*, up to 100) |

Done when: each item is done or its reason written. Checking them by hand,
with real devices, is part of the next.

### 8. Checking (partial)

Done, by keys and clicks sent to the program in its window, on a virtual
screen ([TESTING.md](TESTING.md#last-checked)): all five stages from the
intro to the dealership, a drive in each car, a name in the score table,
Game Controls, and the launcher's pause when its window loses focus. The
docs and the row in the main README say what stands.

Left, for a person:

- A playthrough of all five stages, by the
  [list](TESTING.md#a-playthrough-by-hand), listening to the sound.
- A real pad, and a wheel, pedals and a shifter if there are any to try.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | No import | The owner's: the game came on floppies, whose files are played as they are |
| December 2026 | Rewritten, not hosted in the x86 emulator | The program is small and reads clearly. Hosting would need what the emulator doesn't have (real mode, DOS, the BIOS, EGA's planes, the timer chip), and would leave held keys, remapping, pause and frame rate to be worked around. Harbinger, the other DOS game here, is rewritten too. If several more DOS games are to come, hosting is worth another look |
| December 2026 | The engine is `testdrive`, laid out for one game | Test Drive is the only game asked for. The name still fits if Test Drive II joins it, and [the docs](../../DOCUMENTATION_STANDARD.md#engines-for-a-family-of-games-and-for-one) say how an engine moves to the layout for several |
| December 2026 | EGA only | It's the best-looking version, and the only one in the files. CGA and Hercules need `TDCGA.EXE` and its pictures |
| December 2026 | Keys count while they're held | The original had only the keyboard's repeat, with its wait after the first press. A known difference, by choice |
| December 2026 | The original's mistakes in drawing are kept, where a drive comes to them and they show something | The pictures can then be compared whole, pixel by pixel. Two that draw rubbish aren't ([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md)) |
| December 2026 | The driving stays at 12.5 steps a second | Changing it would change the game. *Smooth Driving* shows the movement between steps, and is off by default |
