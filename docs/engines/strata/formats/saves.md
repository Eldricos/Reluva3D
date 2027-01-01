# Strata: saved games and options (`.ssav`)

> **Status:** decoded · **Code:** `src/engines/strata/app/saves.cpp` · **Checked on:** saves made by the tests · **Confidence:** from the code unless marked

## Overview

Saved games are in the game's save folder (the launcher's
`GameTarget::savePath`), a file each: `slot1.ssav` to `slot8.ssav` for
the menu's eight slots, `quick.ssav` for the quicksave (F6) and
`auto.ssav` for the autosave made at the start of every map. Beside them,
`options.ini` keeps the game's Options menu. **Continue Game** in the
launcher lists the saves of the project being started, newest first.

The launcher's **Backup and Restore** takes these, and only these. What
the level editor writes is the project itself, in the project's own
folder: its maps, its prefabs and `strata.ini`
([project.md](project.md)). A backup doesn't keep them, so keep a copy
of the project's folder, or put it under version control.

## Layout

All numbers little-endian. A string is its length (4 bytes) and its
bytes, a float its 4 bytes as IEEE 754, a flag 1 byte.

| Offset | Size | Field |
|---|---|---|
| 0 | 8 | `STRATASV` |
| 8 | 4 | The format's version: 18; 6 to 17 are read too, as they differ only in lacking what each version after them adds (below): 17 no other players' start, 16 no walls' damage, 15 no marks on the walls, 14 no breath, 13 no pack or script, 12 no score or lives, 11 no push walls, places to come back to, powerups' times, cells or characters' counts, 10 no frags, 9 no character speaking (8, 7 and 6 also no floors kept, 7 and 6 no noises' places, 6 no picture; 1 kept wall textures by their numbers; 2 a wall's special by its number in a table; 3 actors' states by their numbers in the engine's list; 4 had no `to=`, `by=` or `monsters=`; 5 no endless lifts, elevators or stopped movers) |
| 12 | | The header (below) |
| | | The inventory the player started the map with: health, armour, ammunition, weapons, keys, the weapon in hand |
| | | From version 18: how many other players (1 byte, 0 to 3), then what each started the map with, as the first's: a split screen game's, to start the map again from; an older save has a new game's for them |
| | | The world |
| | | From version 9: the episode's floors kept (below) |

### The header

| Field | Size |
|---|---|
| The label the menus show: the name typed, or the map's title, the skill and the time played | string |
| The map's name (`map01`) | string |
| The map's title | string |
| The project's title | string |
| The skill, 0 to 5 | 1 |
| The episode, from 0 | 2 |
| The ticks played on the map | 4 |
| When it was written, seconds since 1970 | 8 |
| From version 7: the picture's width, 160, and height, at most 400, or 0 and 0 for none | 2, 2 |
| Its pixels, a byte each, row by row, as palette numbers: the view, each pixel the nearest one of it | width × height |

### The world

What play has changed of the map, and everything moving on it: the
time, the random state, the skill and the totals; each sector's heights,
light and what's moving it, and when a noise of the player's was last
heard there, the time plus 1 or 0 for none, and from where (from version
8; a save older forgets the sectors' noises); the names of every texture, then each
wall's flags, special (its trigger, action and key, a byte each, as
`Trigger`, `Action` and `KeyColor` in
`src/engines/strata/world/specials.h` number them, then its speed and
wait, floats, 0 for its action's own, where it moves a floor or ceiling
to, a byte as `MoveTo` numbers it, its `by=` distance, a float, and
whether monsters set it off, a byte), tag and textures, as places in
that list; the movers, each with its kind, speed, and wait in ticks as
well as what's left of it, and whether it's stopped; the switches due to go back; every actor, by
its thing's type, with its state, place, speed, health, target and
timers, and, from version 8, whether it's going to a noise and where; and the player's armour, ammunition, weapons, keys, powerups,
view and counts, the message shown full-screen and, from version 10, the
character saying it (its place in the actors, or -1 for a terminal). From version 11, after the
totals, the rules: the game (0 alone, 1 co-op, 2 deathmatch, a byte),
the players (1 to 4), whether there are monsters, the frag limit and
the time limit in minutes; each sector's noise, after where it was
made, by which player (a byte); after the switches, the items to come
back, each by its thing's type with its place, angle, tag and the tick
it's due; and every player's state in turn, as the one player's was,
with their frags of each player after it. The players are the first
actors. A save older is of one player. From version 12: after the
movers, the count of vertices and every vertex's place, then the push
walls sliding, each with its block's corners, its step a tick and how
far it has left, the map rebuilt if any vertex has moved (an older save
has none sliding); after each actor's noise, where it was put and its
angle, for Merciless to bring it back there (an older save takes where
it is); after each item to come back, the body that goes when it does, or -1
for an item; and, after each player's frags, the light goggles' and
the cloak's ticks left, the cell's shots and ticks towards the next,
and how many characters the player has helped and killed. From version
13: the inventory the map started with, its score (4 bytes) and lives
(1 byte) after it; each player's score and lives, after those; and
after the rules' time limit, whether they're Classic Rules (a byte).
From version 14: after the start's inventory's lives, its pack, as a
recording keeps it ([recordings.md](recordings.md#the-header)); and
after each player's lives, their pack the same way, then the place in
the pack of the item chosen (1 byte); and before the cheats, the map's
script ([script.md](script.md)): an FNV-1a hash of its text (4 bytes),
which must be the script's now for the save to load, the number of its
variables (4 bytes) and of its runs going (4 bytes), each variable
(4 bytes), and each run's block (2 bytes), next step and ticks left to
wait (4 bytes each). From version 15: after each player's chosen item,
their breath left, in ticks (2 bytes, 0 to 1,200); an older save has
it full. Whether the player is crouched is kept with the actor's
flags; whether they're climbing or swimming isn't kept, as each tick
works it out again. From version 16: before the cheats, the marks on the
walls ([gameplay.md](../systems/gameplay.md#marks-on-the-walls)): how
many (4 bytes, at most 256), how many were ever left (4 bytes, to seed
the next), and each mark's wall (4 bytes), side (1 byte, 1 for the
back), part (1 byte: 0 upper, 1 middle, 2 lower), kind (1 byte: 0 a
hole, 1 a scorch), distance along the wall, height over its part's edge
and radius (floats), and seed (4 bytes); an older save has none. From
version 17, after them: every wall's damage still to take before it
breaks (2 bytes each, 0 for one broken or that doesn't break); an older
save has them as the map does. A broken wall's middles and flags are
kept with the rest of the wall's, as a switch's are.
Otherwise the map's shape isn't saved: it's read from its
`.smap`, and each part's count is saved to check it's the same map.
Textures are kept by name because their numbers depend on what the
project's `textures/` holds and on the order maps were read in; a
texture gone since leaves that wall as its map has it. An actor's
state is kept as a place in its thing's own run of states, from 0,
because the states' numbers in the engine's list depend on the new
things the project's `things.ini` makes before it
([things.md](things.md#new-things)). A wall set off when its tagged
monsters die needs nothing more: it goes off within the tick they die
in, so a save has the deaths and the used-up special, or neither.

### The floors kept

The floors of the episode left in play
([gameplay.md](../systems/gameplay.md#floors)), none if the map in play
isn't one: how many, at most 64 (4 bytes); each one's map name (a
string) and its world as it was left (its length, 4 bytes, at most
64 MiB, then the bytes), laid out as the world above with no header;
then the map in play's world as it was arrived on, to start it again
from after a death, the same way, or a length of 0 off a floor. A floor's
world kept this way is checked against its map, as the save's is, when
it's come back to.

### `options.ini`

An `[options]` section: `detail` (0 low, 1 high, 2 full), `fov` (60 to
120), `sensitivity` (1 to 10), `invert_mouse`, `always_run`, `autoaim`,
`mouse_look`, `crosshair`, `show_fps`, `effects_volume` and
`music_volume` (0 to 100), `brightness` (0 to 4), `view_bob` (0 to 100,
in steps of 25), `less_flashing`, `text_size` (100 to 150, in steps
of 25), `captions` and `classic_rules`. A number out of its range is taken as the nearest end of it, and
one between the steps as the step below. With them, `launcher_detail`,
`launcher_always_run`, `launcher_autoaim`, `launcher_mouse_look` and
`launcher_brightness`: the launcher's own setting of each when the file
was written (empty if it had none). The file's `detail`, `always_run`,
`autoaim`, `mouse_look` and `brightness` are used only while the
launcher's setting is still that; changed since in the launcher, the
launcher's is.

## Behaviour

A save is written to a new file first, then over the old one, so a
failed save leaves the last one as it was. A save of another project is
left out of the lists; one of more players than 4, of a game that isn't
one of the three, of more than one player alone, of a limit below 0, or
whose first actors aren't players, is refused; a save whose map has changed shape since, or a
damaged one, is refused when loaded, saying so, and the game goes on as
it was: so is one with any number naming a sector, wall, mover, actor,
state, weapon, trigger, action or key the game doesn't have (a state
past its thing's run among them, as when `things.ini` has since made the
thing from one with fewer), a speed or wait out of a map's range or a
mover's, any height, place, speed, angle or other such value that isn't
a number, an angle, place or speed so far out that a tick would never be
done with it (past a million radians, 10 billion units from 0 or 10,000
units a tick: play comes nowhere near), the view looked further up or
down than play lets it, health still to lose to a damaging floor that
isn't at least 0 and under 1, or a wall's texture past the
save's own list of names. A texture named there that the game no longer
has isn't refused: that wall keeps its map's. Loading starts the save's
map afresh from its file, then puts back the world; the player's starting inventory is kept so that dying
starts the map again as it was first entered. What only drawing uses
isn't saved: where the view, the actors and the sectors' floors and
ceilings stood as the last tick began, to draw between ticks
([rendering.md](../systems/rendering.md#between-ticks)). A loaded game
is drawn from where it was saved, not swept to.

## In Reluva

`writeSave`, `readSave`, `readSaveHeader` and `listSaves`
(`src/engines/strata/app/saves.cpp`); the world's part is `World::sync`
(`src/engines/strata/game/world.cpp`). The Save and Load menus show each
slot's label, map and time ([interface.md](../systems/interface.md#menus)).

## Sources and checks

- **Where the facts come from:** Strata's own code; the layout is its
  own.
- **How it was checked:** `strata.unit.world` saves a world in the middle
  of a fight, loads it into a new one and plays both on, checking they
  stay the same tick for tick, refuses a save of another map, loads one
  whose textures were numbered otherwise, loads one whose `things.ini`
  makes another thing first and refuses one whose thing has fewer states
  now, and refuses damaged ones and ones with an angle, place, speed,
  pitch or floor damage out of reach;
  `strata.engine` quicksaves and continues from it
  ([TESTING.md](../TESTING.md#automated-checks)).
