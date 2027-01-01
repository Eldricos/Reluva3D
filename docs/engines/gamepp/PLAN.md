# Game++: plan

What was found on the way is on its own pages ([README.md](README.md#this-folder)).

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
- Against: 792 commands and 860 operators to stand in for, and those with the game's
  feel in them (finding a path, moving units, collision, what can be seen)
  have to be matched from `focom.exe`.

**B. Hosted.** Run the retail `focom.exe` in the x86 emulator
([docs/common/x86/](../../common/x86/README.md)), as Jedi Knight and LEGO Island are.

- For: the game exactly, and sooner: nearly all it asks of Windows is
  there already ([systems/hosting.md](systems/hosting.md)).
- Against: nothing in it can be improved but what's at its edges (the
  picture's size, input, sound), and it costs far more of the processor.

**Recommendation: both, in that order, with A as the goal.** The hosted
trial is small, tells early whether the copy, its CD check and its
drawing hold any surprise, and gives the original to compare every later
step with, command by command. Then the script machine, up to a
[gate](#the-gate) at the front end, where A is either proven or put off
and B, well under way by then, finished.

The main [README](../../../README.md) says Reluva runs a game's own code where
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

It's passed, so A goes on:

| Condition | How it stands |
|---|---|
| The front end | Every screen that can be reached from it runs from the scripts and looks as the original's, compared without its music ([systems/scene.md](systems/scene.md#sources-and-checks)) |
| Every script read | All 162,970 lines, with nothing unexplained; what's left are numbers of the files' own that don't change what a line does ([formats/code-bin.md](formats/code-bin.md#open-questions)) |
| The scripts' commands | 783 commands and operators, 767 done; the other 16, the makers' own, listed with their addresses ([systems/mission-commands.md](systems/mission-commands.md)) |

## Phases

Each ends with something that runs, committed with its tests and pages.

1. **The engine's start** (done): made from the template, the release
   recognised by `focom.exe` and its two archives, an unknown one said to
   be so ([systems/game-files.md](systems/game-files.md)).
2. **Import and archives** (done): the `.rpk` reader
   ([formats/rpk.md](formats/rpk.md)) and a command that lists and
   extracts; *Import Game...* from both CDs, their images or an install;
   the cut scenes taken from disc 2, and asked for when they're missing.
3. **The hosted trial** (done): `focom.exe` in the emulator, with its own
   `mss32.dll` and `Smush.dll` in it too, as far as the first tutorial
   mission, and its commands' calls logged by name, to compare with
   ([systems/hosting.md](systems/hosting.md)).
4. **What the files hold** (done): scripts listed as readable text, models
   and animations, landscapes and their maps, fonts, text and sounds, each
   read on every file of the release and shown in the data viewer
   ([systems/data-viewer.md](systems/data-viewer.md)).
5. **Cut scenes and music** (done), as shared code for any LucasArts game of the
   time: [`SANM` movies](../../common/video/sanm.md) beside the SMUSH there
   was, and [iMUSE music](../../common/audio/imuse.md), played round its
   loops; both in the data viewer.
6. **The script machine** (done): types, expressions, inheritance, threads,
   events and messages ([systems/scripts.md](systems/scripts.md)); then
   the commands the front end calls, drawn through `src/graphics/gfx3d.h`
   ([systems/scene.md](systems/scene.md)). The main menu, players and
   every screen of the front end run natively, compared with the hosted
   game's. The options screen is opened only from within a mission, and
   comes with the first. [The gate](#the-gate) is passed.
7. **A first mission** (done): the first tutorial (`T01M01`) from its briefing to
   its score: landscape, units, orders, finding a path, turrets, combat,
   what can be seen, radar, the camera, speech and music. What isn't
   checked against the hosted game is in [UNCONFIRMED.md](UNCONFIRMED.md).
8. **The game** (done): the other tutorials, played to their ends, both
   campaigns' missions, the computer player, saves, weather and effects,
   and the [launcher checklist](../../launcher-integration.md#checklist).
   The campaigns' missions run and lead on to each other; playing them
   through is phase 10's.
9. **Skirmish and multiplayer** (done): the 23 of the 31 maps that the game
   offers, up to 4 players over UDP between copies of Reluva
   ([systems/multiplayer.md](systems/multiplayer.md)). Each copy plays the same game in step, with
   the program's own check that they agree, so
   [maths](../../common/maths.md) and
   [random numbers](../../common/random.md) have to come out the same
   everywhere from phase 6 on.
10. **Checked through** (under way): the cut scenes and the scripts' last
    commands are done, and 18 of the campaigns' 21 missions have been won by
    a program giving orders, with help. What's left: both campaigns played
    to the end by a person beside the original. The 1.1 update is imported
    and played ([systems/game-files.md](systems/game-files.md#the-11-update)).

### What could go wrong

| Risk | What's done about it |
|---|---|
| Expressions or the order of events don't come clear from the files | The program's own reader is there to trace, and the hosted game shows the calls it makes |
| Units move differently from the original's | Movement and path finding are traced, not invented, and checked on the hosted game's recorded positions |
| 792 commands and 860 operators is a lot | In the order the scripts need them; those only the developers' tools used are never made |
| There's nothing to compare the picture and the play with | The hosted game gives frames; a recording of the original on a real PC is better still |

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | Native as the goal, after a hosted trial, with a gate at the front end | The rules are script data; the hosted game is the reference, and the way out |
| December 2026 | Engine id `gamepp`, shown as Game++, game id `forcecommander`, laid out for one game | The program's own name for its engine; no other game on it is known |
| December 2026 | 1.0 first, 1.1 later | 1.0 is the copy there is; the maintainer has the patch, for when it's wanted |
| December 2026 | A folder is an install only with the speech, `Voice Lines.rpk`, in it | It's on the second CD alone, so the first CD isn't taken for one |
| December 2026 | The import has the cut scenes in `Resource/Movies/`, and is complete without them only from an install | An install plays without them; someone with the CDs has them to hand |
| December 2026 | The script commands' names are taken from the player's `focom.exe` as it runs, not kept in Reluva | They're the game's, and running it gives them in 2 seconds |
| December 2026 | No other program's source is read or copied; the scripts' text stays in the player's files | [CONTRIBUTING.md](../../../CONTRIBUTING.md); the scripts and their comments are the game's |
| December 2026 | The gate is passed: on with native | All three conditions are met ([the gate](#the-gate)) |
| December 2026 | Each step and picture is worked out without the clock, and chance comes from Reluva's own numbers with a seed | Copies of Reluva have to play the same game in step |
