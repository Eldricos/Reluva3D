# SimCoaster: how scripts run

> **Status:** partial · **Code:** `src/engines/tpw/script/machine.cpp` · **Checked against:** the five script sources the game ships, and all 288 scripts run · **Confidence:** inferred unless marked

## Overview

Each ride, shop and feature runs its compiled script ([rse.md](../formats/rse.md))
on the game's script machine, alongside the park. A script keeps its own
variables, flags, stack and place in its code; it asks the game to act
(an animation, a guest on, a ride's command) through instructions the
machine passes on; the game, in turn, writes some of its variables (a
guest waiting in `VAR_LETMEON`). The game's program can't be read, so
how the machine works is worked out from the five sources that ship
with the game (`Data/TestScript/`, with their comments), from the 288
scripts' own code, and from OpenTPW's written pages, and checked by
running every script.

## How it works

### Turns

A script runs on from where it was until it gives way, then the others
have their turn:

- `ENDSLICE` gives way: every script's main loop has one, or a wait.
- `WAIT n` gives way for n milliseconds: its values (200, 500, 1000,
  3000 in hundreds of places) and `test.rss`'s "Set the timeout" of
  `ADD VAR_STARTNOW 10000` on `GETTIME` read as milliseconds. `WAITABS
  n` waits so too: the bridge obstacle loops on `WAITABS 10000` and
  three animations, the burning vegetation spreads `WAITABS 300` apart;
  "absolute", perhaps, by the clock rather than the park's time when the
  game runs fast *(guessed)*.
- An instruction that waits for its animation (`WAITANIM`) gives way
  until it ends.
- A script that runs its time slice of instructions gives way: the
  header's 50 instructions *(inferred)*. A slice in time couldn't be
  it: 134 of the 288 scripts have loops that never give way, every
  ride's and shop's loading loop and the shops' `TEST VAR_LETMEOFF;
  BRANCH_NZ` spin among them, and the Intro World's cash machine ends
  in a bare `NOP; BRANCH` back to itself. Each would hold the game for
  its whole slice every turn if the slice were 50 milliseconds, a
  park's dozens of them stopping it; counted in instructions, a loop
  costs each turn only its 50.

How often the turns come, the front end's script shows
([front-end.md](front-end.md#the-sounds)), its sounds heard in the
first recording against its waits:

- While the sparkles flew, each of 22 `WAIT 200`s lasted about 377 ms
  *(confirmed)*. The game drew 41 to 49 different frames every second
  of it, as before and after, and the camera kept the clock on the
  wall. Were a turn a drawn frame and a wait counted by the wall's
  clock, a wait would run over by a frame at most. So the scripts'
  time is the park's own, run in ticks apart from the drawing, and the
  ticks fell behind under the particles while the frames didn't
  *(inferred)*. The settings agree that the park's time stands apart
  from the frame rate: `Config.sam` starts the game at a "Percentage
  game speed" of 50 to 90 by the computer's speed, and turns "hectic
  things" off when the frame rate falls under its `FPSClip`, 10.
- The park's time doesn't catch up: the first sound heard came 3.9 s
  late, while the sparkles flew; from their end on every sound came
  4.7 s late *(confirmed)*. A tick that falls behind is lost, not
  run twice.
- Once the sparkles were gone the waits ran over by 0 to 40 ms: the
  ticks come at least that often on a computer that keeps up
  *(confirmed)*.

Which order the scripts take their turns in within a tick can't be
seen: a tick's turns all happen between two frames, and the order
shows only where one script reads what another wrote in the same tick.
A child runs after its parent
([below](#calls-the-stack-and-children)).

`CRIT_LOCK` and `CRIT_UNLOCK` don't keep the turn: the shops spin
inside one (`.a27 TEST VAR_LETMEOFF; BRANCH_NZ a27`, waiting for the
game to take a guest off), which they could never leave if the section
kept the turn. The game, it seems, leaves the script's variables alone
inside one: "do not disturb", `test.rss` says of it.

### Variables, numbers and flags

Every variable starts at 0 ("All variables are initialised to zero by
default", the sources say). Arithmetic puts its result first:

- `SUB result a b` is a − b: the bus's `SUB VAR_TEMP VAR_TEMP 3000`
  has a number last, so it can't be the result's place; read so, the
  sources' `SUB VAR_TEMP VAR_CAPACITY VAR_TEMP` is the room left and
  `SUB VAR_TEMP VAR_STARTNOW VAR_TEMP` the time left, as their comments
  say. `DIV`, `MOD` and `MULT` the same (`DIV VAR_TEMP VAR_CAPACITY 9`).
- A result given a number for its place is dropped, its flags kept: the
  tour ride's `MOD 0 VAR_CAPACITY 9` before `BRANCH_Z`.
- `ADD v n` adds n to v (`ADD VAR_SPACELEFT -1`, then `BRANCH_Z go ;
  Full yet ?`).

Two flags, zero and negative, are set by `TEST`, `CMP`, `ADD`, `SUB`,
`MULT`, `DIV` and `MOD`, and by the
game's answer to the instructions that are straight followed by a
branch somewhere in the scripts: `TOUR`, `BUMP`, `COAST`, `WALKGET`,
`INLIMBO`, `UNLIMBO`, `FORCEUNLIMBO`, `LIMBOSPACE`, `BOUNCING`,
`GETANIM_CH`, `GETTIMER`. `BRANCH_Z` and `BRANCH_NZ` test zero,
`BRANCH_NV` negative, `BRANCH_PV` above zero: the vegetation waits out
its timer with `GETTIMER VAR_TIMER; TEST VAR_TIMER; BRANCH_PV`, which
would never end if 0 counted, and `test.rss` counts a ride's laps down
with `ADD VAR_COUNT -1; BRANCH_PV runlp`, `VAR_DURATION` laps so. A
slice leaves the flags as they were: `test.rss` tests, gives way
(`ENDSLICE`), then branches.

`CMP a b` sets the flags as `SUB` would, a − b: after `RAND VAR_TEMP
10; CMP VAR_TEMP 4` the scripts branch three ways (`BRANCH_PV`, then
`BRANCH_NZ`, then on), which an AND (as OpenTPW's page has it) couldn't;
the litter bin catches fire past its risk, `CMP VAR_CONTENTS
VAR_FIRERISK; BRANCH_PV`. `RAND v n` puts a number from 0 to n, both
ends, in v: the camel race picks among its four lanes with `RAND
VAR_TEMP 3`, then tests for 0, 1, 2 and 3; the three-lane games roll 2.
(The litter bins' `RAND 600 VAR_TIMER` has its operands the wrong way
round, so it rolls nothing: a slip in the game's own scripts.)

### Calls, the stack and children

`JSR` and `RETURN` call and return; `PUSH` and `POP` use a stack of the
header's size. `SPAWNCHILD` and `SPAWNSOUND` start a script from the
same folder, which runs after its parent each turn: the rides' sound
scripts (`EventMap.rse`) and the end feature's (`AnimCtrl.rse`).
`SETVARINCHILD`, `GETVARINCHILD`, `SETVARINPARENT` and `GETVARINPARENT`
reach across. `GETTIME` is the time since the script started. `END`
ends it.

### The game's part

Everything else acts on the park: animations, objects, guests (limbo,
bouncing, walking), screams, effects, the ride's own commands (`TOUR`,
`BUMP`, `COAST`), each in
[script-instructions.md](script-instructions.md). The sources show some
of it: a shop takes the
guest in `VAR_LETMEON` into limbo for `VAR_DURATION`
(`LIMBO VAR_LETMEON VAR_DURATION`), counts those inside (`INLIMBO`),
and lets the next out into `VAR_LETMEOFF` when their time is up
("get next person out (if any)", `UNLIMBO`); the game clears
`VAR_LETMEOFF` as the guest leaves.

## In Reluva

`ScriptMachine` (`src/engines/tpw/script/machine.cpp`) runs a script as
above; the game's instructions go to a `ScriptHost`. Until the park
runs, `SimulatedHost` stands in for it, as
[script-instructions.md](script-instructions.md#in-reluva) says: a
clock, guests coming into the queue and kept as the instructions say,
the ride's capacity and duration from its settings, animations as long
as the model's own of their number and variant, where known
([md2-animation.md](../formats/md2-animation.md#which-animation-is-which)),
or a second; and a trace of every instruction for the game.

`reluva-tool tpw rse-run <game folder> <script> [seconds] [-guests]`
runs one and prints the trace and its variables. `reluva-tool tpw
rse-check` runs every script for a simulated minute with guests: all
288 run it without stopping (173 still running, 115 waiting), the
game-files test checks it (`tpw.gamedata.scripts`). The viewer's
Scripts page runs one with R, its variables and trace shown; the
Models page runs a model by its script with R, posed by the animation
the script last started (`WAITANIM`, `TRIGANIM`, `TRIGWAITANIM`,
`LOOPANIM`; `FLUSHANIM` stops it, `WAIT4ANIM` waits for what is left
of it). The unit
tests (`tpw.unit.script`) run scripts built in the test. Reluva's
pages and tools give the scripts a turn every 20 ms of their clock.

## Sources and checks

- **Where the facts come from:** the five shipped sources and their
  comments; the 288 scripts' code (which operands are numbers, which
  instructions come before branches, which loops never give way);
  OpenTPW's written pages, for `CMP` and the ride commands' numbers;
  the front end's sounds and frames in the first recording, for the
  turns. Each rule above says which.
- **How it was checked:** every script run for a simulated minute. The
  first rules tried stopped 20 of them, each a wrong guess the scripts
  corrected: the shops' spin inside a critical section, the bus's and
  the tour ride's operand order. The shipped `Shop.rss` traced with
  guests does what its comments say: three guests inside at most, each
  for a second.

## Open questions

- What `WAITABS`'s "absolute" means, if anything but `WAIT`; `PUSH` and
  `POP`, which no script uses.
- The order the game runs scripts' turns in within a tick, and how
  long a tick is: no more than 40 ms, the recording says.
- The game's instructions still open
  ([script-instructions.md](script-instructions.md#open-questions)).
