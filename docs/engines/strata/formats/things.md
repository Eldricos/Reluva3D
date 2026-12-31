# Strata: the things and `things.ini` (`.ini`)

> **Status:** decoded · **Code:** `src/engines/strata/game/things.cpp` · **Checked on:** the built-in things, and the demo's maps · **Confidence:** from the code unless marked

## Overview

Everything on a map that isn't a wall or a sector is a *thing*: the
player's start, monsters, items, weapons, keys, decorations, terminals
and teleport destinations. Their kinds are the engine's own; a map names
them by type ([smap.md](smap.md#things)), and a project changes their
numbers and words in its `things.ini`, and makes new things from them.
The editor's **Things** list shows each by its label, in its category.

## Layout

### The built-in things

| Category | Types |
|---|---|
| Places | `player1` (where the player starts; its states are how the other players see one), `player2` to `player4` (where the others start), `dm_start` (where a deathmatch's players start and come back), `teleport_dest` (where teleporters go, by its tag) |
| Monsters | `grunt` (rifle), `enforcer` (scattergun), `crawler` (claws), `stalker`, `drone` (plasma bolts, floats), `brute` (rockets; the demo's boss), `turret`, `ceiling_turret` (rifles that never move) |
| Items | `health_bonus`, `stimpack`, `medkit`, `armor_bonus`, `armor_light`, `armor_heavy`, `clip`, `bullet_box`, `shells`, `shell_box`, `cell`, `cell_pack`, `rocket_ammo`, `rocket_box`, `backpack`, `scattergun`, `autorifle`, `plasma_gun`, `launcher`, `key_red`, `key_blue`, `key_yellow`, `suit` (the floors can't hurt), `scanner` (the whole automap), `shield` (invulnerable for a time), `adrenaline` (health, and strong fists), `goggles` (all seen in full light), `cloak` (monsters' aim goes wide), `credit_chip`, `gold_bar`, `jewel`, `strongbox` (treasure: points), `extra_life` (a life more), `field_kit` (25 health), `shield_charge` (a shield for 10 seconds): both carried, to use later |
| Decorations | `barrel` (explodes when shot), `lamp`, `column`, `plant`, `crate` (the lamp, plant and crate break when shot: [gameplay.md](../systems/gameplay.md#what-breaks)), `hanging_light`, `pipes` (both hanging from the ceiling), `dripper` (hanging: drops acid on a player under it), `blood_pool`, `bones`, `torch`, `dead_grunt`, `dead_enforcer`, `dead_crawler`, `dead_drone`, `terminal` (shows its tag's message when used) |
| Characters | `technician`, `worker`: each says its tag's message when used |
| Stations | `health_station` (100 health to give), `ammo_station` (200 bullets) |

`reluva-tool strata sprites` draws them all on one sheet, and
`reluva-tool strata things` lists their settings ([Listing
them](#listing-them)).

### `things.ini`

A section a thing, by its type, with any of these keys; what isn't given
stays as it is:

| Key | What | Range |
|---|---|---|
| `label` | The name in the editor | |
| `message` | What picking it up says | |
| `drop` | The thing a monster leaves when it dies, or `-` for none | A thing's type |
| `projectile` | What a monster fires, or a dripper drops, by type (`bolt`, `rocket`, `acid_drop`) | A projectile's type |
| `health` | A monster's or barrel's health | 1 to 1000000 |
| `speed` | Map units a tick | 0 to 64 |
| `radius`, `height` | Its size, in map units | 1 to 256, 1 to 512 |
| `pain_chance` | Out of 256: how often a hit makes a monster flinch | 0 to 256 |
| `points` | To the score of the player who kills it ([gameplay.md](../systems/gameplay.md#score-and-classic-rules)) | 0 to 1,000,000 |
| `carried` | `1`: a pickup goes into the pack, to take effect when used ([gameplay.md](../systems/gameplay.md#the-pack)); `0` taken at once | Only a pickup's is used: any other thing's is ignored |
| `pellets` | Shots a hit-scan attack fires at once | 0 to 64 |
| `spread` | Radians each of those shots may stray, either way; twice that at a `shadow` target | 0 to 1 |
| `damage_min`, `damage_max` | A hit-scan or projectile attack's damage | 0 to 10000, the least no more than the most |
| `melee_min`, `melee_max` | A close attack's damage | 0 to 10000, the least no more than the most |
| `splash` | A projectile's or barrel's splash radius | 0 to 1024 |
| `amount` | What an item gives: health, armour, ammunition, or a powerup's ticks | 0 to 1000000 |
| `sight_sound`, `pain_sound`, `death_sound` | A monster's sound as it wakes, as it flinches, and as it dies (a projectile's as it bursts, a barrel's as it explodes); `-` for none | A sound's name ([content.md](../systems/content.md#sounds)), in any case |
| `flags` | What it is: `solid` (blocks movement), `shootable` (takes damage), `flying` (no gravity), `hanging` (placed at the ceiling), `countkill`, `countitem` (counted on the tally), `noblood` (sparks when hit), `shadow` (nearly invisible, and shots at it go wide), `boss` (no blast damage from its own kind), `translucent` (drawn half see-through; none of the built-in things is), `fixed` (bolted down: no hit or blast moves it). Names between commas set its flags to those; names each after `+` or `-` add to or take from its own; `none` for none | Not for `player1` or `teleport_dest` |
| `category` | Its heading in the editor's **Things** list; empty, it isn't in the list | |
| `editor_frame` | The frame the editor shows it by | A frame's name, of letters, digits and `_` |
| `active_sound`, `attack_sound` | A monster's sound now and then as it hunts, and as it strikes or shoots (one firing projectiles is heard by its projectile's, which is heard as it's fired); `-` for none | A sound's name |

```ini
[grunt]
label=Guard
health=40
drop=-

[medkit]
amount=30
message=Picked up a field kit.
```

### Listing them

`reluva-tool strata things` prints every thing's section and every
weapon's, with the settings a `things.ini` could give it, as they stand:
Strata's own, or a project's with its `things.ini` read, when a project
folder or pack is given. A section can be copied into a project's
`things.ini` and changed there. Read back as a `things.ini`, the whole
listing changes nothing, to the last bit of a number: what a project
took away of Strata's own (a sound, a drop) is listed as `-`. What it
leaves out: a thing's states, and a new thing's `base=`, so a new
thing's section copied to another project needs its `base=` again.

### New things

A section naming no thing there is makes one, from the thing its `base`
names: one of Strata's own, or one another section makes, before or
after it in the file. It starts as its base is in the project (the
base's own section applied), with its name as its label and copies of
its base's states, and then the rest of its section changes it as any
thing's would. Its name, the type a map gives it, is of lower-case
letters, digits and `_`.

| Key | What | Range |
|---|---|---|
| `base` | The thing it's made from | A thing's type |
| `frames` | Renames the copies' frames: `frames=GUARD` changes the start of every frame that starts as its base's first frame does up to its first `_` or digit (`GRUNT` of `GRUNT_STAND`), so `GRUNT_WALK1` is `GUARD_WALK1`; `frames=KEY_RED:GEM` changes `KEY_RED` instead, so `KEY_RED2` is `GEM2`. Only a frame that starts with the part as a whole word, followed by `_`, a digit or nothing, is changed: the explosion a rocket shares with the barrel (`BOOM1`) isn't | A frame's name, or two with `:` between |
| `kind` | What it is in play and in the editor: `monster`, `item`, `decoration`, `terminal`, `character` or `station` | A new thing made from one of those |

A station's `health` is its charge, and `gives` says what it gives:
`health`, `bullets`, `shells`, `cells` or `rockets`. `gives` on
anything but a station is warned of and left out; the section is read
whole first, so a `kind=station` after it counts.

```ini
[shell_station]
base=ammo_station
frames=AMMO_STATION:SHELL_STATION
gives=shells
health=40
```

The new frames' pictures are the project's, in `sprites/` by their names
([content.md](../systems/content.md#sprites)); until there's one, a frame
is drawn as the engine's missing-picture sign. The editor lists the new
things with Strata's, maps place them by type, and the editor's checks
and `reluva-tool strata check` know them. One made from a place does
nothing: play starts the player at the first `player1` and teleports to
the first `teleport_dest` with the teleporter's tag, by those types, and
the checks warn of one on a map.

```ini
[guard]
base=grunt
frames=GUARD
label=Guard (pistol)
health=40
sight_sound=guard_halt

[dead_guard]
base=dead_grunt
frames=GUARD
```

### States

A thing's *states* are its animation: runs of steps, each a picture
shown for a time, perhaps doing something as it begins. A thing has up
to six runs: `spawn` (as it's placed; a monster waits in it), `see`
(a monster chasing), `melee` (its close attack), `missile` (its attack
from afar), `pain` (flinching) and `death`. A key named as a run gives
the thing that run, Strata's own things as well as new ones: steps
between commas, each a frame's name, the ticks it shows (1 to 3600, or
-1 for ever), then perhaps what it does as it begins and `bright` (drawn
at full brightness, as a muzzle flash). After the last step, perhaps
where the run goes on to: `loop` (its first step), `stop` (the thing
goes; or, after a step of -1 ticks, stays as it is), or another of its
runs by name; with none, `stop`. `-` takes a run away: without `melee`,
`missile` or `pain` a monster doesn't attack close, attack from afar or
flinch; without `death` a thing vanishes as it dies.

| Does | What |
|---|---|
| `look` | Waits for the player, and wakes into `see` on seeing or hearing them |
| `chase` | Goes after its target, attacking when it can |
| `face` | Turns to its target |
| `melee` | Hits its target, if near, for `melee_min` to `melee_max` |
| `shoot` | Its hit-scan attack at its target: `pellets` shots of `damage_min` to `damage_max`, spread by `spread` |
| `missile` | Fires its `projectile` at its target |
| `scream` | Its `death_sound` |
| `fall` | No longer solid or shootable: a corpse |
| `explode` | Damage round it, `splash` its reach and the most it does |
| `pain` | Its `pain_sound` |
| `guard` | Stays put: with no target, or one it no longer sees, looks all round for a player; turns towards its target 0.2 radians a step at most, and once facing it, begins `missile` as a `chase` would |
| `drip` | Drops its `projectile` straight down on a living player within 24 units to its side and below it, in sight, then begins `missile`: the run it waits out while it fills again |

```ini
[guard]
base=grunt
frames=GUARD
see=GUARD_RUN1 4 chase, GUARD_RUN2 4 chase, GUARD_RUN3 4 chase, loop
missile=GUARD_AIM 10 face, GUARD_FIRE 6 shoot bright, GUARD_AIM 6, see
```

A run given replaces the one there was wherever the thing went to it:
at the end of its other runs (the grunt's `missile` and `pain` go on to
its `see`), and as another run that was the same one (the brute's
`melee` is its `missile`, so a new `missile` is its `melee` too; one
taken away leaves `melee` as it was). A thing of Strata's own given a
run first gets copies of its states, so another that shared them keeps
those it had: the stalker has the crawler's, a corpse its monster's
last. A run's frames are as it names them, not renamed by `frames`.
Given a `spawn` and no `editor_frame`, the editor shows the thing by the
new `spawn`'s first frame.

What a step does happens as the step begins, and can begin another run
at once: a `look` that sees the player begins `see`, a `chase` with no
one to chase begins `spawn`. So a step can lead back to itself as it
begins; Strata's own do once at most, a `chase` that lost its target
waking again into the same `chase`. A step begins inside itself only
once: the second time, a `chase` in a `spawn` run with no one in sight,
or a `look` in a `see` run, waits out its ticks instead of beginning
itself without end.

### Weapons

A `[weapon:<name>]` section changes one of the player's weapons:
`fist`, `pistol`, `scattergun`, `autorifle`, `plasma_gun` or
`launcher`. Any of these keys; what isn't given stays as it is:

| Key | What | Range |
|---|---|---|
| `label` | The name on the status bar | |
| `ammo` | What it uses: `bullets`, `shells`, `cells`, `rockets`, or `none` | |
| `per_shot` | Ammunition a shot uses | 0 to 1000 |
| `cooldown` | Ticks between shots | 1 to 3600 |
| `frames` | Its pictures over the view: when idle, firing (for the fists, a blow's first 10 ticks, or all of a shorter `cooldown`), and after firing (while the cooldown is above 6 ticks). Two names: the first is shown after firing too; one: all three | Frames' names, of letters, digits and `_` |
| `damage_min`, `damage_max` | Each pellet's damage, or the blow's | 0 to 10000, the least no more than the most |
| `pellets` | Shots fired at once | 1 to 64 |
| `spread` | Radians each pellet may stray, either way | 0 to 1 |
| `refire_spread`, `refire_shots` | Radians more for each shot fired with the trigger held down, counting up to that many shots | 0 to 1, 0 to 64 |
| `steady_first` | 1: the first shot of a burst goes where it's aimed, whatever the spread | 0 or 1 |
| `projectile` | A projectile fired for each pellet, rather than a hit-scan shot; `-` for none | A projectile's type |
| `sound` | Its sound as it fires (the fists': as a blow lands); `-` for none | A sound's name ([content.md](../systems/content.md#sounds)) |
| `flash` | Ticks of muzzle flash | 0 to 60 |
| `flash_light` | Light the flash adds to the whole view while it lasts ([rendering.md](../systems/rendering.md#light)) | 0 to 255 |
| `berserk` | How many times as hard the fists hit with adrenaline | 1 to 100 |
| `charge` | Shots in a cell of the weapon's own, fired once its ammunition is out; 0 for none ([gameplay.md](../systems/gameplay.md#weapons)) | 0 to 100 |
| `recharge` | Ticks the cell takes to make a shot again | 1 to 3600 |

Strata's own:

| Weapon | `ammo`, `per_shot` | `cooldown` | Damage | `pellets` | `spread` | `refire_spread`, `refire_shots` | `steady_first` | `projectile` | `sound` | `flash`, `flash_light` |
|---|---|---|---|---|---|---|---|---|---|---|
| `fist` | `none`, 0 | 24 | 2 to 18, `berserk` 8 | | | | | | `punch` | 0, 0 |
| `pistol` | `bullets`, 1 | 22 | 5 to 15 | 1 | 0 | 0.04, 1 | 1 | | `pistol` | 6, 32 |
| `scattergun` | `shells`, 1 | 52 | 5 to 15 | 7 | 0.09 | 0, 0 | 0 | | `shotgun` | 8, 48 |
| `autorifle` | `bullets`, 1 | 7 | 5 to 15 | 1 | 0 | 0.015, 4 | 0 | | `rifle` | 4, 32 |
| `plasma_gun` | `cells`, 1 | 6 | `plasma`'s | 1 | 0 | 0, 0 | 0 | `plasma` | | 4, 24 |
| `launcher` | `rockets`, 1 | 36 | `rocket`'s | 1 | 0 | 0, 0 | 0 | `rocket` | | 8, 48 |

The pistol has `charge` 5 and `recharge` 60, a shot a second; the
others have no cell.

```ini
[weapon:scattergun]
pellets=9
spread=0.12
cooldown=60

[weapon:pistol]
label=Revolver
frames=REVOLVER REVOLVER_FIRE
```

## Behaviour

The file is read line by line, in its order: `[name]` begins a
section, `key=value` sets something in it, and lines starting `#` or `;`
are comments. A section named twice is read as one. A section naming no
thing and giving no `base`, a key that isn't one, a value that isn't a
number where one is wanted or is out of its range, a `drop` or
`projectile` naming no such thing, a sound no file or built-in sound
has, a setting before any section, and a line that is neither, is left
out with a warning naming the file and the line (`things.ini line 4:
[grunt] damage_min: 1e20 is outside 0 to 10000`); so are both ends of a
damage range whose least is more than its most. The warnings are counted
on the title screen and listed in the editor's map info. Saved games
keep things by type, and each one's state as a place in its own run of
states ([saves.md](saves.md#the-world)), so a project that changes its
`things.ini`, or makes new things before one, still loads its saves; a
save whose thing has fewer states now than its place is refused.

A section that would make a new thing but has no `base`, a new thing's
name of other characters, a `base` naming no thing, and things made from
each other in a ring (`[a] base=b`, `[b] base=a`), make nothing, with a
warning; so does a thing made from one of those. In a section of
Strata's own things, `base`, `frames` and `kind` are left out with a
warning, as are `flags` for `player1` and `teleport_dest`, and a `kind`
for a new thing made from a projectile, an effect or a place: those
keep theirs. Anything else wrong in a new thing's section is left out as
in any other, the thing still made.

A run that can't be read is left out with a warning: a step that isn't
a frame's name and its ticks, then perhaps one of the table's and
`bright`; ticks out of their range; an ending that isn't `loop`, `stop`
or a run's name; more than 64 steps. So is one that would leave the
thing stuck: `spawn` taken away, or `see` from a thing that has one, a
run going on to one the thing won't have, and a `look` in a thing that
won't have a `see` (it would vanish as it woke); leaving one out may
leave out another that went on to it. The player start's and the
teleport destination's states stay as they are.

Not supported: runs of other names, and going on into the middle of a
run; changing one step of a run without giving the whole run; things a
step does beyond the table's (playing a sound of its
choosing, making a thing, changing a number); a new item giving
something no built-in item gives (it gives what its base does,
`amount` changing how much); a new player start or teleport
destination; and renaming the frames of Strata's own things, whose
pictures are replaced by putting ones of the same names in `sprites/`.

A weapon fires its pellets one after another: for each, if it has any
spread (`spread` or `refire_spread`), a random number for its angle,
even when the spread comes to 0 on that shot (the autorifle's first),
but not on the first shot of a burst when it's `steady_first`; then,
for a hit-scan shot, one for its damage. A blow takes one for its
damage. A weapon that fires a projectile does the projectile's damage,
which its own section sets (`[plasma]`, `[rocket]`): its
`damage_min` and `damage_max` are kept but unused until its
`projectile` is `-`. The fists have no `pellets`, `spread`,
`refire_spread`, `refire_shots`, `steady_first` or `projectile`, and
only they have `berserk`: each is left out with a warning, as is a
section naming no weapon. The status bar's count of ammunition turns
red below five shots' worth; a weapon with `ammo=none` is named there
instead, by its `label`, as the fists are.

Not supported: weapons of a project's own, or more slots; which slot is
the fists and which key chooses each (1 to 6); the order a weapon is
chosen when the one in hand runs dry (the plasma gun, the autorifle,
the scattergun, the pistol, the fists, never the launcher); and a
weapon's reach, which is the map's for a shot and a short arm's for a
blow.

## In Reluva

`ThingCatalog` (`src/engines/strata/game/things.cpp`) holds the built-in
things, their frames and their states, and the weapons
(`WeaponDef`); `ThingCatalog::applyOverrides` reads `things.ini`, and
`World::fireWeapon` (`src/engines/strata/game/world.cpp`) fires a
weapon by its numbers, and `World::setState` begins a step, once at most
inside itself. Each thing's frames are drawn by the engine
([content.md](../systems/content.md#sprites)) until the project's
`sprites/` has one of the same name.

## Sources and checks

- **Where the facts come from:** Strata's own code; the things, their
  names and their numbers are its own.
- **How it was checked:** the `strata.unit.world` tests play the demo's
  maps with them ([TESTING.md](../TESTING.md#unit-tests)).
