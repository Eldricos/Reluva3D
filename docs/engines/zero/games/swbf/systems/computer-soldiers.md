# Star Wars Battlefront: the computer's soldiers

> **Status:** partial · **Code:** `src/engines/zero/battle/computer_soldiers.cpp`, `src/engines/zero/battle/navigator.cpp` · **Checked on:** English 1.0, `nab1` fought to its end · **Confidence:** the rules given with an address confirmed, the rest Reluva's own

## Overview

Where the computer's soldiers go, whom they see and how they fight. The
program's own is a large set of states and habits. Reluva has its main
rules, and simpler ones of its own between them.

## How it works

### Where they go

A soldier goes for one command post, chosen at random by its worth
(0x4c9000), of those that aren't their side's: for the first side's
`Value_ATK_` and its name, for the second's `Value_DEF_`. If all are
theirs already, it's any of them. When a post changes hands, all who were
going there choose again (0x4c9560).

The way there is by the map's plan ([routes.md](../formats/routes.md)):

1. They start from the narrowest hub they're in (0x4cb580), or from the
   nearest connection (0x4cb800).
2. At each hub the plan gives the connections that lead on. One is taken
   by its share of 31, but not the one they came by (0x4cbad0).
3. They walk to a random point in the next hub, 1 metre or more inside its
   edge (0x4cb2d0).
4. In the last hub they go straight to the post.

Reluva's own, between those points: they look 3 metres ahead for walls,
barriers, edges and deep water, and turn by the least that's open. They
jump on what's low. Stuck for 2 seconds, or no nearer for 6, they search
the ground around them for a way round (A*, 800 places 1.5 metres apart),
which goes up nothing steeper than their legs can (about 41°).
If there's none they go any open way for a moment, and after 10 seconds
they choose another post.

### Whom they see

Three times a second *(guessed)* they look for the nearest enemy that's:

- within their weapon's range, but at least 75 and at most 350 metres
  (0x4b4c90);
- within 155° in front of them (0x4aadf0);
- in sight, with nothing between (0x4aee80).

They know who hurts them. An enemy unseen for 2 seconds is forgotten; the
original looks for them first.

### How good they are

A number from 1 to 20 (0x6d8ba0), and what the mission's script adds:

| | Easy | Medium | Hard |
|---|---|---|---|
| The player's side | 6 | 4 | 4 |
| The other | 4 | 14 | 17 |

[Advanced training](single-player.md#bonuses) adds 4.

They aim as if on a spring (0x4ab960), with a most acceleration of 0.8 at
1, 1.9 at 14 and 20 at 20, and a damping of 0.8, 1.9 and 2.4 (0x4adc60).
What they aim at is a random place about the enemy (0x4aac80). When they
begin to slow down is Reluva's own.

### How they fight

- **The weapon** is the best for how far the enemy is, by its `MinRange`,
  `OptimalRange` and `MaxRange`, and for what the enemy is, by
  `TargetPerson` and the like (0x4ae5a0).
- **They move** (0x4c4ca0) by a new pattern every 3 seconds, one in five
  crouching and one in five with a roll. Nearer than `MinRange` they back
  off, and beyond `MaxRange` they go on. Half the patterns, by Reluva's own
  rule, go on towards the post while they shoot.
- **Grenades** are thought of every 10 to 19 seconds.

### Vehicles and guns

All of this is Reluva's own *(guessed)*, but for how far they go for one
(0x4ab7e0): 45 metres, or what the mission's `SetAIVehicleNotifyRadius` says.

- As they choose where to go, and every 4 seconds on the way, they take the
  nearest vehicle that has a seat nobody is on the way to, and every fourth time a fixed gun.
  They leave the last seat to a player where `ReserveOneForPlayer` says so.
- Who drives goes along the routes wide enough for the vehicle's
  `AISizeType`, and gets out at a post to take it. The others shoot.
- Pilots go at an enemy and break off 60 metres before them. Half of them
  land at the post they go to.
- They leave a gun after 20 seconds with nobody to shoot at, but not after
  `SetStayInTurrets(1)`.

## In Reluva

`ComputerSoldiers` sets the controls a player would, for each of them, so
that they can do nothing a player can't. Each has a `Navigator`. The same
seed always gives the same battle.

## Sources and checks

- The program, at the addresses given.
- The maps' plans, and the weapons' classes.
- `ctest` topics `zero.unit.computers`, and the gamedata step `battle`.

## Open questions

- The original's hints (cover, sniping, patrols), jet packs, repairs and
  mines aren't used yet.
- How the original goes round what's in the way (0x4cd350) isn't read.
