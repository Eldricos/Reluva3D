# Commander Keen: Keen in a level, episodes 1 to 3

> **Status:** done · **Code:** `src/engines/keen/vorticons/world_keen.cpp`, `movement.cpp` · **Checked against:** the original running, step by step · **Confidence:** confirmed unless marked

## Overview

Keen walks, jumps, rides his pogo stick and shoots. This page has his rules,
in the terms of [how the games run](vorticons-steps.md): places and speeds
are in 4,096ths of a tile, so 256 to a pixel, and a speed is for one tick.

Addresses are episode 1's. The other two programs have the same functions at
other places, and what they do differently is told where it comes up.

## How it works

He has one think function at a time. All but his death use the same falling
and the same [walls](vorticons-steps.md#moving-and-falling).

| What he does | Address | His pictures |
|---|---|---|
| Stands, walks, slides | `0x3867` | 0 to 3 right, 4 to 7 left |
| Crouches before a jump | `0x3b8b` | 8 to 12 right, 14 to 18 left |
| Is in the air | `0x3c99` | 13 right, 19 left |
| Holds the raygun out | `0x3e12` | 20 right, 21 left |
| Rides the pogo, in the air | `0x3ec8` | 24 right, 26 left |
| Rides the pogo, on the ground | `0x4054` | the next one |
| Is frozen | `0x26fe` | 28 and 29, then 31 |
| Leaves through the exit | `0x40ef` | as he walks right |
| Dies | `0x41f8` | 22 and 23 |

### Walking

- What he stands on is the row under his box: a tile that stops him from the
  top with 1 is ordinary ground, with 2 it's slippery and with 3 it's ice.
  Of several, the last that's over 1 counts.
- **A direction held** adds 2 to his speed each tick, up to 120, but not on
  ice. Until he goes that way, the rest of the step has nothing held.
- **Nothing held** takes 3 off each tick, on ordinary ground alone.
- **On ice** his speed is 180, the way he last went.
- Going into a wall stops him, with a bump.
- With nothing under him he's in the air from the next step.

### Jumping

- The jump button has him crouch for 36 ticks. Every tick it's held adds 6 to
  the jump. Let go before 12 ticks have passed, what's left is shortened: a
  crouch of `t` ticks goes on from 24 − `t`.
- Meanwhile left and right change the speed he'll go on with, by 2 a tick, up
  to 120.
- In the air he's steered by 2 a tick, and slows by 1 with nothing held.
- Falling is by 3 a tick, as everything falls.

### The pogo stick

Once he has it, the pogo button gets him on and off, on the ground or in the
air. In episodes 2 and 3 he starts with it.

- On the ground it waits for more than 22 ticks, then goes up at 200, with the
  speed along the ground that he had.
- In the air he's steered by 1 a tick, and never slows by himself.
- Rising with the jump button held, 1 more a tick is added upwards, which
  makes 2 a tick that he slows by instead of 3.
- With the cheat that keeps him alive on, the jump button holds him at 200
  upwards.

On the ground he's drawn as the picture after the last one that a crouch or a
hop started from. In his first hop of a level that's from the level before, as
[a level's start](vorticons-steps.md#a-levels-start) leaves it: a walking
picture in a game's first level, else most often one of the pogo stick's.

### Shooting

Both buttons at once. After more than 1 tick a shot goes, or a click with
none left; he stays so for over 30 ticks, and until both buttons are up. A game
starts with no shots in episode 1, 3 in episode 2 and 5 in episode 3.

A shot flies at 400 from 9 pixels under his picture's top, until it meets a
wall or something else. One that starts against a wall bursts there.

### Being hurt

What the others' creatures do to him is on their own pages
([episode 2's](../games/keen2/systems/creatures.md),
[3's](../games/keen3/systems/creatures.md)). In episode 1:

| By | What happens |
|---|---|
| A Garg, a Vorticon, a tank robot's shot, a tile that kills | he dies |
| A Yorp, a butler or a tank robot | he's pushed, at 240 the way it goes |
| Landing on a Yorp, half a tile or more over it | it's stunned, and he stands |
| A piece of ice | he's frozen for 800 ticks, going on as the ice did, then thaws for 50 |
| The bottom of the level | he dies, even with the cheat on |

A tank's shot does nothing to him while he's frozen but thaw him.

**A Vorticon youth** in episodes 2 and 3 stuns him, which is the same as being
frozen, for 400 ticks and then 40, but that he slows down by 3 a tick.

**An ankh** in episode 3 keeps him alive for 1,400 ticks, as the cheat does:
only the bottom of the level kills him. Several add up. It's drawn round
him, and flickers once there are no more than 250 ticks left (`0x84ea` in
episode 3). A level starts with none.

Dying, he lies for 200 ticks, then flies up at 400 and a random speed to
either side, through walls, until he's over the top of the screen.

### The view

It starts with Keen 10 tiles from its left and 5 from its top. It moves with
him, by as much as he does, while he goes right more than 11 tiles from its
left, left less than 9, down more than 7 from its top, or up less than 3
(`0x3418`). It stays two tiles inside the level's left and top, 22 tiles from
its right and 14½ from its bottom. It stands still as he leaves or dies.

Keen himself is kept two tiles and 8 units from the level's left, two from its
top and three from its right (`0x42ac`).

## In Reluva

As above. His border doesn't flash
([differences](../games/keen1/KNOWN_DIFFERENCES.md)).

## Sources and checks

- **Where the facts come from:** episode 1's program, at the addresses given,
  and the same functions in 2's and 3's.
- **How it was checked in episode 1:** 65 lists of keys, most of them made at
  random, were played in the original and in Reluva, and each step's record
  compared: Keen's place, speed, picture and time, everything else in the
  level, the view and the random numbers. In 36 every step was the same. In 28
  every step was, until the level ended: there the two records stop at
  different places. In the last, a list with no key for a statue's message, the
  two read it differently from there on. The lists cover every level.
- **In episodes 2 and 3** likewise, with 49 lists and 64: every step was the
  same in each, or was until the level ended.
- **A whole game** of each episode, all sixteen levels from the start to the
  ending without cheats, 23,602 steps in episode 1, 19,062 in 2 and 26,916 in
  3, was the same at every step in both, on the map and in the levels. The keys
  were found by a program that tried them at random in Reluva and kept what got
  further; they're in the game-files tests ([episode
  1's](../games/keen1/TESTING.md#the-game-files-test-with-your-own-copy-of-the-game)).
  What episode 1's lacks, a prize of 500 points, is in a last short list.
