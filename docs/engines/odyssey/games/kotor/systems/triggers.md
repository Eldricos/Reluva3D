# Knights of the Old Republic: triggers

> **Status:** partial · **Code:** `src/engines/odyssey/world/world.h` (`World::moveTo`) · **Checked against:** the 1.0 release's `end_m01aa`: `m01aa.git`, its triggers' UTT files and scripts · **Confidence:** the files' facts confirmed; when a trigger is crossed guessed

## Overview

A trigger is an outline on the floor of an area. When a creature comes
into it, its `ScriptOnEnter` runs, and when it leaves, its
`ScriptOnExit`. The Endar Spire's triggers start Trask's conversation,
show tutorial windows, and set off explosions and reinforcements.

## How it works

A GIT's `TriggerList` gives each trigger's template (`TemplateResRef`, a
UTT), its place (`XPosition`, `YPosition`, `ZPosition`), and its
outline, `Geometry`, a list of points (`PointX`, `PointY`, `PointZ`)
measured from that place: the first is (0, 0) in those read. The UTT
gives its tag and scripts.

`end_m01aa` has 14. `end_trig02`, just outside the bunk room's door, has
four points, from (24.52, 23.69) to about 4 metres east and 6.9 south,
at heights within 0.75 of its place. Its `ScriptOnEnter`,
`k_pend_trig02`, checks the one entering is in the party, gives
experience by the player's level, sets the global `END_TRASK_DLG`, and
after 0.1 seconds sends Trask the user-defined event 50. Trask's
`k_pend_trask_d` then starts his conversation
(`ActionStartConversation`). `NullTrigger`, nearer the door, runs
`k_pend_pctut`, which shows a tutorial window. The two `end_sealbridge`
triggers have a `ScriptOnExit` as well.

## In Reluva

- `World::moveTo` moves a creature and, for each trigger with three
  points or more, tests whether its new place lies in the outline, seen
  from above, the points' heights not taken. Coming in runs
  `ScriptOnEnter`, going out `ScriptOnExit`, as the trigger, the creature
  the one `GetEnteringObject` and `GetExitingObject` give; what they
  leave to do is done at once. The trigger keeps the creatures inside
  it. The program's test isn't traced, so this is *(guessed)*.
- Only the player is moved so, each time the game updates
  (`AreaPlay::update`), as no other creature moves yet.
- Not yet: `OnHeartbeat`, `OnClick`, traps, and triggers that lead to
  another area or module (`LinkedTo`, `LinkedToModule`).

## Sources and checks

- **Sources:** the game's files above.
- **How it was checked:** `odyssey.unit.scripts` moves a creature into a
  square trigger and out; in the Endar Spire, the player run through the
  bunk room's door with `reluva-tool odyssey mainmenu ... key hold:d:400
  click:520,260 ms:2500 hold:w:1000 ms:3000`, the tool listing
  `k_pend_pctut` and `k_pend_trig02` run, then `k_pend_trig02`'s held
  code and Trask's `k_pend_trask_d`.

## Open questions

- Whether the program tests the outline with its heights, and how
  often.
- Whether a creature already inside a trigger as the area loads runs
  its `ScriptOnEnter`.
