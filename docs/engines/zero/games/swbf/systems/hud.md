# Star Wars Battlefront: a battle's screens

> **Status:** partial · **Code:** `src/engines/zero/swbf/battle_game.cpp`, `src/engines/zero/swbf/battle_hud.cpp`, `src/engines/zero/swbf/battle_map.cpp`, `src/engines/zero/swbf/spawn_screen.cpp`, `src/engines/zero/swbf/shell_battle.cpp` · **Checked on:** English 1.0, `nab1c` played to its end · **Confidence:** confirmed unless marked

## Overview

What the player sees over a battle, from choosing a soldier to the
statistics. The rules are in [battles.md](battles.md), and the objects the
screens are made of in [interface.md](interface.md).

## How it works

### From screen to screen

The program draws the health, weapons, reinforcements, map and messages
itself. The other screens are the game's scripts' (`ingame.lvl`), which it
opens and fills:

| Screen | When |
|---|---|
| `ifs_pc_SpawnSelect` | Before each life: side, class and post |
| `ifs_pausemenu` | Escape |
| `ifs_teamstats`, `ifs_personalstats` | After the battle |

The scripts' global `gFinalBuild` is 1 (0x55b8a5, 0x55db89), which hides
two entries for the game's makers in the pause menu.

### Places

A thing hangs from a point of the screen, by its share across and down,
and lies some units from there (0x608fb0). There are 600 units from top to
bottom.

| What | From | Units |
|---|---|---|
| Weapons (0x508a5b) | Top left | 40 right, 25 down, turned 30° away |
| Health (0x509877) | Top right | 40 left, 25 down, turned 30° away |
| Reinforcements (0x51822d) | The top's middle | 1.7 times their size |
| The map in the corner (0x6dc658) | Bottom left | 112 across, 56 in and up |
| The whole map | The middle | 360 across |
| The map to choose from | The right's middle | 328 across, 128 to the left |
| Messages (0x51285e) | Right edge, 0.9 down | |
| Hits taken (0x6dcb50) | Each edge's middle | |

The map to choose from goes past the edge a little, as the numbers say.

### Health and weapons

- **Health** is a bar in front of its frame, with an icon (0x6dc320). A
  second one shows a jetpack's fuel or a shield, for those with one.
- **Each of the two weapons** has an icon, and rounds: those in the clip
  and the rest, or all in one number where a clip is of one (0x509568).
- Its bar is green while a shot charges (0x509312). One that heats shows in
  blue how far it is from overheating, and in red once it has (0x509465).
- The name of the weapon in hand is beside them (0x508b10).
- **In a vehicle**, the second bar is its health, with a mark for each of up
  to five seats (0x6dc30c): a frame for a free one, white for the player's
  own, and light blue for anybody else's (0x50ac50). The weapons are the
  seat's.
- **A hit** shows at the edge it came from: ahead at the top, behind at the
  bottom.
- The weapon's `ReticuleTexture` is in the middle, and its `ScopeTexture`
  over all while zoomed in.

### Reinforcements

Each side's number is in the colour of what it is to the player, with a bar
of how many are left of those at first (0x518cc0). It flashes while the
side bleeds. The clock of a side without posts is under them.

### Colours

By what a side is to the player (0x4fd620):

| | Red, green, blue |
|---|---|
| Friend | 32, 223, 32 |
| Enemy | 223, 32, 32 |
| Nobody | 192, 192, 192 |
| Locals | 223, 223, 32 |

### The map

It's the picture `<world>_map`, half see-through. It covers a square round
all the posts with 100 metres to spare (0x512510).

- **In the corner** it's round, and shows 125 metres about the player,
  turned with them. From 10 metres a second on it shows more, up to twice
  as much at 100 (0x511f3c).
- **Soldiers** are their class's `MapTexture`, 8 units times `MapScale`.
- **Vehicles** are too, in the colour of their riders' side, or nobody's.
- **Posts** are too. One being taken or lost blinks each quarter of a
  second (0x511a3e). One past the edge is shown at the edge.
- **Enemies** always show on the easy difficulty, and once no more of their
  side are left than are on the map (0x5114a1). Otherwise see
  [Open questions](#open-questions).

### Messages

Who killed whom, and which posts were taken or lost (0x534e00), by the texts
`game.infomsg.*`. There are up to five, the oldest at the top, for 10
seconds each (0x5129e3). As one goes, the rest move up two lines a second.
They begin at the same height whatever the resolution, so on 800 by 600 the
last would be below the screen *(inferred)*; Reluva puts them higher.
None show while the player chooses a soldier (0x51b81a).

A player outside [the map's bounds](battles.md#the-maps-bounds) sees
`game.tooltips.leaving_battlefield` in the middle of the screen, red, and
fading in and out 3.6 times a second (0x5175f0).

### Names

| What | Text's key |
|---|---|
| A class | `entity.<side>.<rest>` (0x451110) |
| A weapon | `weapons.<side>.<kind>.<rest>` (0x4e3560) |
| A post | `level.<world>.<Label>` (0x4f39b9) |
| A side | `common.sides.<side>.name`; locals `level.<world>.locals` (0x4fd70f) |

A soldier of the computer's (0x4fdbe0) has a first name from their side's
list, `common.sides.<side>.firstnames.01` on, and a last name from
`lastnames`. Without a list the first is two letters by chance, and the last
three digits: a clone is *Alpha 110*. A list has at most 64 (0x4fd43c).

### Choosing a soldier

The screen shows up to five classes with their weapons, the objective, the
map, and the vehicles at the chosen post (0x51aaf0 to 0x51b370). What's
chosen is opaque and the rest half so. The nearest post is chosen at first
(0x4fd0c0). A click on a side's symbol changes sides, if the menus left that
open. Then *Spawn* counts down to the next wave.

### After the battle

- 2 seconds after it's decided, *Victory* or *Defeat* shows (0x507630).
- The statistics list each side's soldiers, under its name and how many
  reinforcements it has left (0x41d5f0). A kill counts one, and one of
  one's own side takes two away (0x41d050). Then come one soldier's own list
  and the awards ([single-player.md](single-player.md#whats-counted)).

### The posts' symbols

A side's symbol turns over each of its posts: the model of `HoloImageGeometry`,
by the class of `HoloOdf` (0x470c78).

| Setting | |
|---|---|
| `HoloHeight`, `HoloSize` | Metres over the post, and how large; 3.5 and 2.5 |
| `HoloRotateRate` | Turns a second; 0.2 *(inferred)* |
| `HoloImageIntensity` | How solid; 0.5 |
| `HoloVisibleDistance` | Metres; 200, fainter towards the end |
| `HoloTurnOnTime`, `HoloFadeInTime` | Seconds after the post is taken; 2.2 and 2 |

### The controls

A profile has keys for soldiers, vehicles and flyers apart (0x424d60): the
key that crouches does nothing in the last two, and jump takes off and
lands. The key of the next weapon goes to the next seat
(`ifs.controls.General.NextPosition` is in its place in the scripts' list)
*(inferred)*.

## In Reluva

- `BattleGame` plays a battle: `HeldControls` has the keys held, by the
  player's own profile, and `Conquest` the rules.
- `BattleHud` and `BattleMap` make what's drawn. `SpawnScreen` fills the
  screen to choose on, and `PostHolograms` draws the posts' symbols.
- `addBattleFunctions` is what the scripts call for the pause menu and the
  statistics.
- `reluva-tool zero play` plays a mission through these screens without a
  window.
- What isn't as the original is in
  [KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md).

## Sources and checks

- **Where the facts come from:** the program, at the addresses given, the
  screens' scripts, and the classes' settings.
- **How it was checked:** the unit tests `zero.unit.hud`, the gamedata
  steps `won` and `lost`, and by eye on a virtual display. Nothing has been
  compared with the original's picture.

## Open questions

- When else an enemy shows on the map. Reluva shows them for a second after they
  shoot *(guessed)*.
- How long the original waits after a death before the player can choose
  again. Reluva takes 4 seconds *(guessed)*.
- How far the mouse turns a soldier for each step of its speed setting.
  Reluva's is *(guessed)*.
- The last of five messages is below the screen by these numbers. Whether
  it is in the original too isn't known.
