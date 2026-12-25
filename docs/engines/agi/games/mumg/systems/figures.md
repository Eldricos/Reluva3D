# Mixed-Up Mother Goose: figures

> **Status:** done · **Code:** `src/engines/agi/game/stage.cpp`, `src/engines/agi/game/motion.cpp` · **Checked on:** the English DOS release · **Confidence:** confirmed unless marked

## Overview

Whatever moves on the picture is a figure: the child, who is figure 0, the
people and animals, the smoke of a chimney. `object` says how many there can
be ([objects.md](../formats/objects.md)). A script gives a figure a view and
a place, then draws it; from there on it's animated and moved each cycle
until it's told otherwise.

This page has how figures are animated, moved and stopped by things. How a
cel is drawn behind and in front of the picture is in
[drawing.md](drawing.md#cels).

## How it works

A figure's place is its left edge and its lowest row, in the canvas's
pixels.

A figure must be animated (`animate.obj`) and drawn (`draw`). Then it's
*updated* or, after `stop.update`, *still*. A still figure doesn't move,
isn't animated, and is under those that are updated.

### Animating

Each cycle, for every figure that is updated (`0x563`):

1. **The loop is chosen by the direction**, if the figure is about to step
   and `fix.loop` isn't on: of four loops, 0 right, 1 left, 2 down and 3 up,
   and slantwise as right or left. Of two or three, only right and left are
   chosen. With any other number the loop stays.
2. **The cel changes** once in as many cycles as `cycle.time` says
   (`0x48b1`): round and round, or by `end.of.loop` to the last and by
   `reverse.loop` to the first. Those two keep the cel they start with for
   one change more. At the end they set their flag, and the figure stops
   changing and stands still.

### Where a figure goes

A direction is 0 for standing still, 1 for up, and on clockwise to 8, up and
left. Before the scripts run, every updated figure that steps in this cycle
is given one, by how it moves (`0x644`):

| Motion | Its direction |
|---|---|
| Normal | Stays as it is |
| `wander` | A random one, for 6 to 50 steps, or until it can't go on (`0x3f58`) |
| `move.obj` | The way to a place (`0x1672`). Once it's nearer than a step both ways, it has its old step size back, sets its flag and stops (`0x16b9`) |
| `follow.ego` | The way to the child, by the middles of their feet, until it's as near as asked. Then it sets its flag and stops. If something is in the way it goes a random way for a while (`0xb36`) *(from the code)* |

`move.obj` on the child takes it from the player until it's there.
`stop.motion` takes it too, and `start.motion` gives it back.

`block` sets a part of the picture whose edges no figure walks over, either
way, unless it has `ignore.blocks` (`0x6d9`) *(from the code)*.

### A step

A figure steps once in as many cycles as `step.time` says, by its step size
each way (`0x150a`). It then is held in the picture:

- Its feet and its whole cel stay on it, and its feet under the horizon,
  unless `ignore.horizon` is on.
- If that held it, it's at an edge: variable 2 has which for the child, and
  4 and 5 for another figure. A figure on its way by `move.obj` has then
  arrived.

It goes back to where it was, at no edge, if it bumps into another figure or
the ground doesn't let it be there. It's then *stuck*, which is what `wander`
and `follow.ego` look at.

#### Bumping into figures

Two figures bump if they touch or overlap from left to right, and are on the
same row or have just passed each other's row (`0x4717`). A figure with
`ignore.objs` bumps into none, and none into it.

#### The ground

The canvas's priorities under a figure's feet, from its left edge to its
right, say whether it can be there (`0x55dc`):

| Priority | What it does |
|---|---|
| 0 | Stops every figure |
| 1 | Stops those without `ignore.blocks` |
| 2 | Sets flag 3, for the child |
| 3 | Sets flag 0, for the child, if all of its feet are on it |

A figure of priority 15 is stopped by none of these.

#### Finding a place

When a figure is drawn, is put somewhere by `reposition.to`, or can't stay
where a step took it, it's put in the nearest place where it can be: the
place itself, or the first found going round it in a widening spiral, left,
down, right and up (`0x585e`).

### Drawing

Figures are drawn from the back to the front: by the row of their feet, or
for a figure with `set.priority` by that priority's first row. On the same
row, the lower number is first. The still ones are drawn before all the
updated ones.

The canvas is kept without the updated figures, and they are drawn on it
again each cycle. The still ones are only drawn again when something draws
them all: a figure that becomes still or updated, `erase` of a still one,
`add.to.pic`, `force.update`, or anything loaded or let go.

What changed is shown: for each updated figure, the part that holds both its
cel and the one last shown, where each was (`0x488`).

## In Reluva

`Stage` has the picture and the figures: `steer` chooses their directions,
and `step` animates, moves and shows them. A `Figure` has the fields of the
original's that mean something, with the same flags
([save.md](../formats/save.md#a-figures-flags)).

- The original looks for a place for ever if there's none on the whole
  picture. Reluva stops the game with a message.
- What the commands were given is kept in four bytes that they share, as in
  the original, so that `wander` after `move.obj` finds the same in them.

## Sources and checks

- **Where the facts come from:** `agi`, at the addresses given, and the code
  of the commands named ([commands.md](../formats/commands.md#actions)).
- **How it was checked:** against recordings of the original, with the same
  seed and the same keys ([TESTING.md](../TESTING.md#against-the-original)).
  The dream, the goose that wanders before the cottage, and the child
  walking are in them.
- `agi.unit.stage`, on made-up pictures and views.

## Open questions

- None known.
