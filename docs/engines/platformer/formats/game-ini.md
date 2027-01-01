# Platformer: the game's settings (`game.ini`)

> **Status:** decoded · **Code:** `src/engines/platformer/formats/project.cpp` · **Checked on:** the sample game, and the unit tests' · **Confidence:** Reluva's own

## Overview

`game.ini`, at the top of a game's folder, is what makes the folder a
game of this engine's: the launcher finds a game by it, in any case of
its name, and lists it by its title. The rest of the game is beside it:
`levels/`, and where it has them, `music/`, `sounds/`, `stamps/` (the
editor's, [stamp.md](stamp.md)), `tiles.png`,
`sprites.png`, `story.txt`, `ending.txt`, `readme.txt`, `title.png` and
`icon.png`, and `speaker.txt`, the game's own PC-speaker sounds
([sound.md](../systems/sound.md#a-games-own-speaker-sounds)).

## Layout

The same text as levels' ([lvl.md](lvl.md#layout)). A file whose `[game]`
has no `engine=platformer` isn't one of this engine's. Keys of `[game]`,
`[player]`, `[view]`, the difficulties', the enemy types' and the episodes' sections other than those below, and other sections, whatever
lines they hold, are kept, unused: the editor writes them back as they
were, the keys after those it knows and the sections at the end.
The editor keeps comments with the line or section they come before, and
lays out blank lines its own way ([editor.md](../systems/editor.md#comments));
a game.ini it writes new has no comment but its own first line.

### [game]

| Key | Value | If it isn't there |
|---|---|---|
| `engine` | `platformer` | Needed |
| `title` | The game's name | Untitled Game |
| `author` | Who made it, shown on the title screen | None |
| `start` | The level or map a new game begins in, in `levels/` (not empty) | `world.lvl` |
| `lives` | At the start of a game, 0 to 99 (0 plays as 1) | 3 |
| `extra_life` | A life each time the score passes a multiple of this, up to 100000000; 0 for none | 20000 |
| `drops_for_life` | A life for collecting this many drops, up to 10000; 0 for none | 100 |
| `ammo` | Shots at the start, 0 to 99 | 5 |
| `goal_count` | Goal items that win the game, up to 1000: a level left by its exit with all of them collected wins it; 0: the levels win it | 0 |
| `goal_name` | What the goal items are called in the status window | goal items |
| `title_music`, `map_music` | Files in `music/` for the title screen and the world map: MIDI, a tracker module or a recording ([sound.md](../systems/sound.md#music)) | None |
| `editor` | `0` keeps the Level Editor out of the game: out of the main menu, and the launcher offers no Start In, nor opens it for a Start In kept from before. A build without the editor (`RELUVA_PLATFORMER_EDITOR` off) treats every game as `0` | `1` |
| `cheats` | `0` turns the players' cheats off for the game: the letters typed are only what they're bound to ([front-end.md](../systems/front-end.md#cheats)). The maker's debug keys aren't cheats, and work either way. The editor's Game panel has it on its Title page, Cheats Allowed. Written only as `0` | `1` |
| `time_bonus` | Points at a level's exit for each second left of its `par` ([lvl.md](lvl.md#level)), up to 10000 | 10 |
| `secret_bonus` | Points at a level's exit for each secret area found in it, up to 1000000 | 1000 |
| `items_bonus` | Points at a level's exit for every item in it collected, up to 1000000; 0 for none | 0 |
| `sound_effects` | The sound effects a player hears at first, and whether Options' Sound Effects offers the other ([sound.md](../systems/sound.md#the-pc-speaker)): `card` the sound card's (the game's own files and the engine's), `speaker` the PC speaker's, `card-only` and `speaker-only` that one and no Sound Effects in Options. The editor's Game panel has it on its Title page. Written only when it isn't `card` | `card` |
| `demo_wait` | Seconds on the title screen before a demo plays ([front-end.md](../systems/front-end.md#demos)), up to 3600; 0 for never. Written only when it isn't 20 | 20 |
| `enemy_springs` | `0`: springs throw the player alone, and enemies walk over them; else they throw the enemies that fall too ([physics.md](../systems/physics.md#springs)). Written only as `0` | `1` |
| `enemy_water` | `0`: enemies move in water as in air; else water slows and buoys those that fall ([physics.md](../systems/physics.md#water)). Written only as `0` | `1` |
| `abilities` | What a new game starts able to do, of `swim`, `pogo` and `shoot`, between commas or spaces; the rest are found, each by a power-up in a level ([objects.md](../systems/objects.md#abilities)). Empty for none. Written only when it isn't all three | `swim,pogo,shoot` |
| `health` | Each player's health at each level's start, 0 to 99; 0 is a game without health, where every hit kills ([objects.md](../systems/objects.md#health)). Written only when it isn't 0 | 0 |
| `max_health` | The most Health Ups can raise full health to, 1 to 99 | 10 |
| `hazard_damage` | The health a hazard tile's or a zapper beam's hit takes, 1 to 99. In the moment out of reach after a hit or a lost life, a hazard tile takes none ([objects.md](../systems/objects.md#health)) | 1 |
| `boosts` | The boosts the game's levels can have, of `invincible`, `jump`, `speed` and `points` (points scored in play doubled, not the level's end bonus), between commas or spaces ([objects.md](../systems/objects.md#boosts)); empty, the default, for none | None |
| `objects` | The objects the game's levels can have beyond every game's, of `box` (Item Boxes), `device` (Devices) and `letter` (Bonus Words and their letters) ([objects.md](../systems/objects.md#boxes-devices-and-letters)), the scripted events `trigger` (Trigger Areas), `spawner` (Spawners), `shake` (Screen Shakes), `flood` (Rising Liquids), `crusher` (Crushers) and `scroll` (Auto-Scrolls) ([objects.md](../systems/objects.md#scripted-events)), and `crate` (Crates) and `rope` (Ropes) ([objects.md](../systems/objects.md#crates-and-ropes)), between commas or spaces; empty, the default, for none. A game with `shake` has Options' Screen Shake ([front-end.md](../systems/front-end.md#options)). The editor offers each only in a game that has it, and a level of a game without places none | None |

The two are in `[game]`, not `[player]`, as `editor` is: they say what
the game's tiles do, and `[player]`'s numbers are the player's; the
enemies use `[player]`'s `spring`, `water_walk`, `walk`, `water_gravity`
and `water_fall`, as the player does. They are on unless a game turns
them off, the engine's own enemies and a game's own types alike.

`abilities` is in `[game]` with `lives` and `ammo`, as what a new game
starts with; `[player]`'s are the player's numbers. A game whose
game.ini has no `abilities` starts with all three, so it plays as a game
made before there were abilities.

`health`, `max_health`, `hazard_damage`, `boosts` and `objects` are
there with them, as what the game has; each is written only when it
isn't its default, so a game without health, boosts or those objects
has none of them. Check
names `max_health` and `hazard_damage`, and a difficulty's
`extra_health` other than its default, set in a game without health
(`health=0`), and `max_health` less than `health`.

`start`, `title_music` and `map_music` are file names as the game takes
them ([lvl.md](lvl.md#overview)). A value out of its range, a file named
otherwise, or a line that isn't `key=value` refuses the file, with its
line.

### [player]

The player's numbers ([physics.md](../systems/physics.md#the-numbers)),
in units (a sixteenth of a pixel) and ticks (a sixtieth of a second):

| Key | What | Default | Range |
|---|---|---|---|
| `walk` | Speed walking, a tick | 24 | 1-256 |
| `air` | How quickly the speed changes in the air | 2 | 1-256 |
| `jump` | Speed up, jumping | 56 | 1-512 |
| `jump_hold` | The longest a held jump keeps that speed, in ticks | 10 | 0-120 |
| `coyote` | Ticks after walking off an edge in which jump still jumps; 0 for none | 6 | 0-60 |
| `jump_buffer` | Ticks before landing in which a jump pressed in the air jumps on landing; 0 for none | 6 | 0-60 |
| `gravity` | Added to the speed down each tick | 4 | 1-64 |
| `max_fall` | The fastest fall | 72 | 1-256 |
| `pogo` | A bounce on the pogo stick | 52 | 1-512 |
| `pogo_high` | A bounce with jump held | 62 | 1-512 |
| `pogo_hold` | The longest a high bounce keeps its speed, in ticks | 14 | 0-120 |
| `climb` | Up a pole | 16 | 1-256 |
| `slide` | Down a pole | 40 | 1-256 |
| `shot` | A shot's speed | 80 | 1-512 |
| `shot_ticks` | The longest a shot flies | 90 | 1-600 |
| `conveyor` | The speed a conveyor tile carries what stands on it | 12 | 0-256 |
| `spring` | The speed up off a spring tile, an enemy's too (`enemy_springs`) | 80 | 1-512 |
| `swim` | The speed up of a stroke, jump pressed in water | 20 | 1-256 |
| `water_walk` | Walking in water, and the most steered to in it; over `walk`, what an enemy's speed across is there (`enemy_water`) | 12 | 1-256 |
| `water_gravity` | Added to the speed down each tick in water (an enemy's at least 1) | 1 | 0-64 |
| `water_fall` | The fastest sinking in water, an enemy's too | 16 | 1-256 |
| `knock_back` | With health, the speed across a hit throws the player at, away from it ([physics.md](../systems/physics.md#knock-back)) | 24 | 0-256 |
| `knock_up` | And the speed up | 32 | 0-512 |
| `hurt_ticks` | With health, the ticks out of reach after a hit | 90 | 0-600 |
| `boost_jump` | A jump boost's jump, in percent of `jump` | 130 | 100-300 |
| `boost_walk` | A speed boost's walk, in percent of `walk` | 150 | 100-300 |
| `ladder` | Up, down and along a ladder or vine tile, and up and down a rope ([physics.md](../systems/physics.md#ladders-and-vines)) | 16 | 1-128 |
| `wall_cling` | 1: falling against a wall, held towards it, the player clings to it and can jump off it; 0: not ([physics.md](../systems/physics.md#clinging-to-walls)) | 0 | 0-1 |
| `cling_slide` | The speed sliding down a wall clung to; 0 holds still | 8 | 0-64 |
| `wall_kick` | The speed across a jump off a wall, away from it | 32 | 0-256 |
| `push` | The speed a crate is pushed at ([objects.md](../systems/objects.md#crates-and-ropes)) | 8 | 1-128 |
| `rope_pump` | How much left or right held speeds a rope's swing each tick, in 1048576ths of a turn a tick | 48 | 0-512 |

A value out of its range, or not a number, refuses the file, with its line.
The editor writes only those whose value isn't the default, and no
`[player]` when none is. Check names `knock_back`, `knock_up` and
`hurt_ticks` set in a game without health, and `boost_jump` and
`boost_walk` in one whose `boosts` hasn't the boost.

### [view]

How the view follows the player ([physics.md](../systems/physics.md#the-view)):
distances in pixels, unless the table says otherwise, times in ticks,
and places in the view in percent of its width or height (320 by 200
pixels):

| Key | What | Default | Range |
|---|---|---|---|
| `lead` | How far ahead of the player, the way they face, the view keeps in its middle, the player kept in the view | 48 | 0-160 |
| `lead_turn` | Ticks facing the other way before the view looks that way | 24 | 0-240 |
| `lead_speed` | The most a tick the lead, and the falling lead, move | 3 | 1-32 |
| `zone` | The width of the view's middle, where the point ahead is kept, in percent | 20 | 0-100 |
| `stand_at` | Where the feet settle, standing, from the view's top, in percent | 60 | 0-100 |
| `settle` | Standing, the view moves this share of the way there each tick: 6 is a sixth | 6 | 1-60 |
| `top` | The least between the head and the view's top, in percent | 20 | 0-50 |
| `bottom` | The least between the feet and the view's bottom, in percent | 15 | 0-50 |
| `fast_fall` | Falling at least this fast, in units a tick, the view leads down | 32 | 1-256 |
| `fall_shows` | Until this much shows below the feet, or the head reaches the top's margin | 64 | 0-200 |
| `look_after` | Ticks up or down is held before the view looks that way | 20 | 1-240 |
| `look_up`, `look_down` | How far the view looks up and down | 64, 72 | 0-200 |
| `look_speed` | Pixels a tick looking moves the view | 3 | 1-32 |

As for `[player]`, a value out of its range refuses the file; only those
that aren't the default are written, and no `[view]` when none is.

### [easy], [normal], [hard]

What each difficulty changes ([objects.md](../systems/objects.md#every-object)),
each section the same keys:

| Key | What | Easy | Normal | Hard | Range |
|---|---|---|---|---|---|
| `extra_lives` | Added to `lives` at a new game's start (at least 1 is left, at most 99) | 2 | 0 | 0 | -98 to 98 |
| `extra_ammo` | Added to `ammo` at a new game's start (at least 0, at most 99) | 5 | 0 | 0 | -99 to 99 |
| `enemy_speed` | The enemies' speeds across, in percent | 75 | 100 | 125 | 25-400 |
| `extra_shots` | Added to each enemy's shots to stun (at least 1 is left) | 0 | 0 | 0 | -49 to 49 |
| `dart_interval` | Each shooter's `interval`, in percent | 150 | 100 | 75 | 25-400 |
| `extra_health` | In a game with health, added to `health` (at least 1 is left, at most 99) | 1 | 0 | 0 | -98 to 98 |

The defaults are the table's. As for `[player]`, a value out of its
range refuses the file; only those that aren't the default are written,
and a section only when one is, or it holds a key the engine doesn't
know.

### Enemy types

A game makes enemies of its own, beyond the engine's seven
([objects.md](../systems/objects.md#a-games-own-enemies)), one to an
`[enemy <name>]` section: a name of 1 to 32 letters, digits, `-` and
`_`, which the levels' `enemy` objects give as their `kind`. Each takes
one of the engine's ways of getting about, `move`, and the parts that go
with it; whatever it leaves out is as the engine's enemy that moves so
has it, so `[enemy blob]` with nothing in it is the walker, and with
`move=hop` alone the hopper. Speeds are in units (a sixteenth of a pixel)
a tick, times in ticks, reaches in tiles across from its middle:

| Key | What | Default | Range |
|---|---|---|---|
| `label` | What the editor calls it | Its name | Any text |
| `move` | `walk`, as the walker; `hop`, at the player, moving across only in the air, as the hopper; `fly`, to and fro in waves, as the flyer; `charge`, walking, and charging at a player seen ahead, as the charger; `drop`, from its ceiling on a player below, as the dropper; `fixed`, staying put, as the shooter | `walk` | |
| `speed` | Across: walking, in a hop, flying; 0 stays put (not `drop`, `fixed`) | walk, charge 8; hop 16; fly 10 | 0-256 |
| `edges` | `turn` at an edge, or `fall` off it, walking (`walk`, `charge`, with gravity) | `turn` | |
| `gravity` | `off`: it keeps to its height, walking over gaps, turning only at walls (`walk`, `charge`, `fixed`) | `on`; `fixed` `off` | |
| `hop` | A hop's speed up; for a walker, 0 is none (`walk`, `hop`) | walk 0; hop 36 | 0-512 |
| `hop_random` | A number below this, picked each hop, added to `hop` | walk 0; hop 16 | 0-512 |
| `hop_every`, `hop_every_random` | Ticks on the ground before the next hop, and a number below the second picked and added; the first hop is `hop_every` after it's placed | 30, 40 | 1-6000, 0-6000 |
| `hop_near` | It hops only with the player within this many tiles across; 0: wherever they are (`hop` hops, and a walker with a `hop`) | 0 | 0-64 |
| `wave`, `wave_ticks` | A flyer's waves up and down, in pixels, and how long one takes | 12, 90 | 0-64, 2-6000 |
| `follow` | A flyer's middle height drifts towards a player this many tiles across or nearer, 2 units a tick; 0: never | 10 | 0-64 |
| `sight` | A charger charges at a player up to this many tiles ahead, at its height (within 2 tiles) | 8 | 1-64 |
| `charge_speed`, `charge_ticks` | The charge's speed, and the longest it lasts | 32, 120 | 1-256, 1-6000 |
| `drop_across`, `drop_down` | A dropper drops on a player under these many tiles across from it and below it | 2, 10 | 1-16, 1-64 |
| `drop_wait`, `climb` | Ticks where it lands, then its speed climbing back | 60, 16 | 0-6000, 1-256 |
| `shots` | Shots to stun it; 0: never, a shot only stops on it | 1; charge 2; fixed 0 | 0-50 |
| `pause` | Ticks each shot that doesn't stun it stops it, as the guard; 0: none | 0 | 0-6000 |
| `touch` | `harm`: touching it, not stunned, kills the player; `safe`: it doesn't | `harm`; fixed `safe` | |
| `damage` | In a game with health, the health its touch takes ([objects.md](../systems/objects.md#health)) | 1 | 1-99 |
| `stomp` | `on`: landed on from above on the pogo stick, it takes a shot ([objects.md](../systems/objects.md#enemies)) | `off` | |
| `points` | For stunning it | walk 100; hop, fly, drop 200; charge 500; fixed 0 | 0-100000 |
| `boss` | `on`: its shots left show as a bar while it's in view | `off` | |
| `shoot` | Ticks between its darts, as a shooter's interval, the difficulty's `dart_interval` applied; 0: none. The first is that long after it's placed | 0; fixed 120 | 0-6000 |
| `shoot_range` | It fires only with the player this many tiles across or nearer; 0: wherever they are | 0 | 0-64 |
| `aim` | Its darts' way: `ahead`, the way it faces; `player`, across to the player's side (one that's `fixed` turns to face it); `up`; `down` | `ahead` | |
| `dart_speed` | Its darts' speed | 48 | 1-256 |
| `dart_damage` | In a game with health, the health its darts take | 1 | 1-99 |
| `width`, `height` | Its body, in pixels: what's touched, shot and stood on; its feet on the bottom of its tile, in its middle (a dropper's top at its tile's top) | 12 x 14; fly, drop 12 high; charge 16; fixed 16 x 16 | 2-64 |
| `sprite` | Its frames in sprites.ini are this and `0`, `1` and `.stun` ([sprites-ini.md](sprites-ini.md)) | Its name | A file name as the game takes them |
| `looks` | The engine's enemy it's drawn as where sprites.ini hasn't its frames: `walker`, `hopper`, `flyer`, `charger`, `dropper`, `guard`, `shooter` | Its move's | |
| `scale` | Drawn this many times its frames' size, from its feet (its body stays `width` x `height`) | 1 | 1-4 |
| `pattern` | Its attack pattern, steps it goes round in place of its move ([below](#bosses)) | None | Steps, `,` between |
| `summons` | The most of each type its pattern summons alive at once | 3 | 1-16 |
| `phase2`, `phase2_as` | With this many shots left or fewer, it moves as the type `phase2_as` names ([below](#bosses)); 0: never | 0 | 0-50; a type's name |
| `phase3`, `phase3_as` | The same, later | 0 | 0-50; a type's name |
| `weak_x`, `weak_y`, `weak_w`, `weak_h` | Its weak spot, in pixels from its body's top left as it faces right: only shots there hurt it; `weak_w=0`, none, all of it is | 0 | 0-64 |
| `attached` | Other types it carries, each a type's name and where its middle is, in pixels from its body's top left as it faces right ([below](#bosses)) | None | Up to 8, `,` between |
| `guarded` | `on`: while what it carries that can be shot off is there, shots on it do nothing | `off` | |

```ini
[enemy puffer]
label=Cloud Puffer
move=fly
speed=0
wave=6
wave_ticks=150
follow=0
shots=2
points=500
shoot=150
shoot_range=9
aim=player
dart_speed=32
looks=dropper
```

The engine's own enemies are made of the same parts: the walker, the
hopper, the flyer, the charger, the dropper and the shooter are each
`move` alone; the guard is `move=walk`, `speed=10`, `shots=0`,
`pause=40`, `height=22`, `looks=guard`.

A value out of its range, a choice that isn't one of its own, a `sprite`
named otherwise, a name a type can't have, or a second section of one
name refuses the file, with its line. A key the engine doesn't know is
kept, written back after the rest; Check names it. Check also names a
part that does nothing as the type is (`wave` for a walker, `aim` for
one that doesn't shoot, `points` for one never stunned, a walker's
`hop` without gravity), and a type that neither harms the player, nor
shoots, nor can be stunned ([objects.md](../systems/objects.md#checking-a-game)). The
sections are written after the difficulties', in their order, each
`label` first, then `move`, then the parts that aren't the move's
default, in the table's order, then `sprite`.

### Weapons

A game's weapons beside the blaster ([objects.md](../systems/objects.md#weapons)),
up to 8, one to a `[weapon <name>]` section: a name as an enemy type's,
which the levels' `weapon` objects give. What it leaves out is the
blaster's, so `[weapon spare]` with nothing in it fires as the blaster
does, from its own shots. Speeds are in units a tick, times in ticks:

| Key | What | Default | Range |
|---|---|---|---|
| `label` | What the status window and the editor call it | Its name | Any text |
| `speed` | Its shots' speed | 80 | 1-512 |
| `ticks` | The longest a shot flies | 90 | 1-600 |
| `every` | The least ticks between one firing and the next | 14 | 1-600 |
| `hold` | `on`: it fires while shoot is held, each `every`; `off`: a press a time | `off` | |
| `spread` | Shots at once, fanned out across the way it's fired | 1 | 1-9 |
| `spread_step` | How far apart they fan, in units a tick | 12 | 0-256 |
| `damage` | How many of an enemy's shots a hit is | 1 | 1-50 |
| `pierce` | `on`: a shot goes on through what it hits, each enemy once | `off` | |
| `ammo` | The shots a pickup gives, unless it says | 10 | 0-99 |
| `unlimited` | `on`: it never runs out | `off` | |
| `looks` | The engine's frames it's drawn with, its pickup's and its shots': `blaster`, `pellet`, `bolt` | `blaster` | |

```ini
[weapon scatter]
label=Scatter Gun
spread=3
spread_step=16
ammo=6
looks=pellet
```

As for an enemy type, a value out of its range, a name a weapon can't
have, a second section of one name, or a ninth refuses the file, with
its line, and a key the engine doesn't know is kept and named by
Check. Check also names `spread_step` with one shot at once, `ammo` with
`unlimited`, and `ammo=0`, a pickup that gives nothing unless it says.
The sections are written after the enemy types', in their order, each
`label` first, then the keys that aren't the default, in the table's
order.

### Items

A game's items to carry and use ([objects.md](../systems/objects.md#items-to-carry)),
up to 8, one to an `[item <name>]` section: a name as an enemy type's,
which the levels' `item` objects give and doors and holders ask for.
A game without any has no inventory. Its `use` says what it does, and
only some keys do anything for each:

| Key | What | Uses | Default | Range |
|---|---|---|---|---|
| `label` | What the status window and the editor call it | All | Its name | Any text |
| `use` | `bomb`, `card`, `heal` or `boost` | All | `bomb` | |
| `max` | The most the players carry | All | 9 | 1-99 |
| `amount` | How many a pickup gives, unless it says | All | 1 | 1-99 |
| `fuse` | Ticks from put down to the blast | bomb | 90 | 1-600 |
| `radius` | The blast's reach, in tiles from its middle | bomb | 2 | 1-8 |
| `damage` | How many of an enemy's shots the blast is | bomb | 3 | 1-50 |
| `self_damage` | What the blast takes from a player; 0 none, and without health any kills | bomb | 0 | 0-99 |
| `throw` | 0: put down at the feet; else thrown ahead at this speed, in units a tick, and up at half | bomb | 0 | 0-128 |
| `kept` | `on`: it opens what asks for it and is kept | card | `off` | |
| `heal` | The health it gives back | heal | 1 | 1-99 |
| `boost` | `invincible`, `jump`, `speed` or `points` | boost | `invincible` | |
| `seconds` | How long the boost lasts | boost | 10 | 1-120 |

```ini
[item bomb]
label=Cherry Bomb
use=bomb
max=5
radius=3

[item pass]
label=Pass Card
use=card
```

A boost item works in a game whose `boosts` doesn't have its boost:
the item is the game's choice to have it. As for a weapon, a value out
of its range, a name an item can't have, a second section of one name,
or a ninth refuses the file, with its line, and a key the engine doesn't
know is kept and named by Check, with the nearest it knows. Check also
names a key set that does nothing for its use and an `amount` more than
`max`. The sections are written after the weapons', in their order,
each `label` first, then `use` always, then the keys that aren't the
default, in the table's order.

### Bosses

A type is a boss by the parts above that make a fight of it; any type
can have them, and `boss=on` shows its shots left as a bar.

**Its pattern** is steps it goes round, from the first again after the
last, in place of its move: `walk 120, shoot 3, rest 30, charge 60, hop
40, summon imp`. Each is one of:

| Step | What it does | Its number |
|---|---|---|
| `walk` | Moves as its `move` does, and shoots as its `shoot` says | Ticks, 1-6000 |
| `charge` | Turns to the player and rushes at `charge_speed`, till a wall, an edge it turns at, or the step's end | Ticks, 1-6000 |
| `hop` | Hops at the player, `hop` up (and a number below `hop_random`), `speed` across in the air; one off the ground waits | Ticks, 1-6000 |
| `shoot` | Fires so many darts at once, at `dart_speed` the way its `aim` says, fanned evenly up to half a right angle either side; then the next step, the tick after | Darts, 1-9 |
| `summon` | Brings in one of the type named at its middle, facing its way, unless `summons` of that type are about already (stunned ones not counted); then the next step. What it summons, and what they summon in turn, falls stunned as it's beaten | A type's name |
| `rest` | Stands still, shots stopping as ever | Ticks, 1-6000 |

A dropper with a pattern still drops from its ceiling and climbs back
as its move does, the pattern waiting meanwhile: while it hangs, drops
or climbs, no step begins or runs down, so it never shoots or summons
from the ceiling; landed, its pattern goes on from the step it was at. A step that can't be
read is left out, and Check says why.

**Its phases** change how it fights as its shots run down: from when it
has `phase2` shots left or fewer, it moves, shoots, rests a shot and goes
round its pattern as the type `phase2_as` names, from its first step,
and drawn with that type's frames; from `phase3`, as `phase3_as`. Its
health, its body, its points, its bar, its stomp, its touch, its weak
spot, what it carries and its scale stay its own. One placed with fewer
`shots` starts in the phase they give.

**Its weak spot** is a box on it: a shot that meets it elsewhere stops
with a bump, as at a wall, and does nothing. A stomp hurts only on it
too. It's measured as the boss faces right, and mirrored as it faces
left, so a face on its front stays on its front.

**What it carries** are other types, put on it as the level starts and
moved with it, turned as it turns: an armoured plate, a gun, a
shield. Each is a target of its own, in front of the boss: a shot that
meets it is its, not the boss's. One with `shots=0` can't be shot off;
one that can is gone once it's taken its shots, with its points, and
fires its darts while it's there as its `shoot` says, but neither walks
nor has a pattern or phases of its own: it's drawn, rests a shot and
stays on the boss as its own type whatever shots it has left. With `guarded=on` the boss
can't be hurt while one that can be shot off is still there. Once the
boss is beaten, shot down or fallen out of the level, what's left falls
with it, stunned, and so does what it summoned that's still about, and
what those summoned in turn ([sav.md](sav.md#level-state) says how
they're tied to it).

```ini
[enemy warden]
label=Stone Warden
speed=6
shots=12
boss=on
width=32
height=40
scale=2
charge_speed=40
hop=40
aim=player
pattern=walk 90, shoot 5, rest 30, charge 60, summon spark
summons=2
phase2=6
phase2_as=warden_angry
weak_x=8
weak_y=4
weak_w=16
weak_h=10
attached=shield 30 24
guarded=on

[enemy warden_angry]
speed=12
hop=40
aim=player
charge_speed=64
pattern=charge 40, hop 30, shoot 7, rest 10

[enemy shield]
move=fixed
shots=3
points=500
width=8
height=20

[enemy spark]
move=fly
touch=harm
```

Check names a pattern's step it can't read, a pattern of none, a hop
that never comes off the ground (one that never comes down, or with
`hop=0`), a phase at as many shots as the type takes or more (it starts
in it), `phase3` at `phase2` or more, a phase whose type isn't there
(and the nearest that is), one that drops when the boss doesn't, one
that has phases or carries of its own (they're left out), a summon or
a carried type that isn't there, or that carries, or a carried type
with a pattern or phases (left out), a weak spot with no height or
outside the body, a pattern of only `shoot` and `summon` steps (each a
tick long, so it fires every tick; a `rest` between spaces them), a
phase's type's pattern as any, and a summon, `summons`, `guarded` or
weak spot where it does nothing ([objects.md](../systems/objects.md#checking-a-game)).

What a boss can't do: steps that depend on where the player is (it
goes round them as written, turning to the player for a charge or a
hop); a step at random; more than three phases; parts that come back,
or that carry parts in turn; a summon of more than one at a time; a
weak spot that moves on it.

### Story and ending

`story.txt` (the main menu's Story) and `ending.txt` (shown when the
game is won) are plain text, beside game.ini, in UTF-8. A file of text
alone is shown as one page, its lines wrapped to the window. Two kinds of
line, each alone on its line, make it pages
([front-end.md](../systems/front-end.md#the-story-and-the-ending)):

| Line | What |
|---|---|
| `[page]` | The next lines are a new page |
| `[picture <file>]`, `[picture <file> <place>]` | A new page with a picture: a PNG in the game's folder, named as the game takes names ([lvl.md](lvl.md#overview)), drawn `above` the text (the default), to its `left` or `right`, or `full` behind it. It's the page's own, not a new page's, when nothing is on the page yet |

```text
[picture valley.png]
The valley was green once.

[picture seed.png left]
Then the sky seeds were lost, one by one,
and the flowers closed.

[page]
Only you can find them.
```

Blank lines at a page's start and end are left out. A page with neither
text, a picture nor motion isn't one. A `[picture]` line that isn't as above (no
file, one named otherwise, a place that isn't one of the four) is left
out; Check names its line, and a picture that isn't there or can't be
read ([objects.md](../systems/objects.md#checking-a-game)). Any other
line, one in brackets too, is text, but for the lines of a page's motion
([below](#moving-pages)). The level editor edits both, and
`readme.txt`, beside a preview drawn as the game draws them
([editor.md](../systems/editor.md#the-games-texts)).

#### Moving pages

More lines, each alone on its line and in the page it moves, make a page
move. Each happens at a tick of the page, counted from when it's shown,
60 a second: at 0, or after the `[wait]` lines before it, added up. A
line begins its motion at once and the next goes on from the same tick,
so that lines between two waits happen together.

| Line | What |
|---|---|
| `[sprite <name> <frames> <x> <y>]`, then `flip` | A sprite of the game's art ([art.md](../systems/art.md#the-sprites)) placed with its handle at (x, y) on a 320 x 200 screen, -4096 to 4096 each way, facing right, or left with `flip`. `<frames>` is a frame, or several between commas shown in turn, 8 ticks each. `<name>`, up to 32 small letters, digits, `_` and `-`, is the page's for it: placed again, it's put there with its new frames, its move ended |
| `[hide <name>]` | The sprite taken away |
| `[move <name> to <x> <y>]`, then `in <ticks>` | The sprite moved in a straight line from where it is to (x, y), over 1 to 36000 ticks, or there at once |
| `[pan to <x> <y>]`, then `in <ticks>` | The part of the page's picture shown, where it's larger than its place, moved to have its top left at (x, y) of the picture, from its middle, or from the last pan; kept inside the picture |
| `[slide from <side> in <ticks>]` | The picture brought in over so many ticks from just off the screen's `left`, `right`, `top` or `bottom`; not shown till then |
| `[type]`, `[type <ticks>]` | The text typed a letter at a time, one each 2 ticks, or each so many; none of it shown till then |
| `[wait <ticks>]` | The lines after it held back so many ticks, 1 to 36000; a page's waits come to 1073741823 at most, and its motion ends by then |
| `[sound <name>]` | A sound of the game's ([sound.md](../systems/sound.md)), by its name: `goal`, `jump`, `door` |
| `[music <file>]`, `[music]` | A file of `music/` played in place of the music, or none |
| `[turn]` | The page turned by itself at this tick, or the story or the ending left on the last; a key still turns it sooner |

```text
[picture mountains.png]
[slide from top in 40]
[wait 40]
[sprite hero player.walk0,player.walk1,player.walk2,player.walk3 -20 114]
[move hero to 150 114 in 90]
[wait 90]
[sprite hero player.lookup 150 114]
[sound goal]
[type]
The four sky seeds are home.
```

Every place on the way is a whole number, from the tick alone: a move's
`from + (to - from) * ticks done / its ticks`, toward 0. A move, a pan,
a slide or typing ends where the next line of the same kind (for a
sprite, the next placing, move or hiding of it) begins, if that's
sooner; a page's motion is over at the latest end of them, and of its
waits, and a key then turns it ([front-end.md](../systems/front-end.md#the-story-and-the-ending)).

A line of one of these words that isn't as the table says (no number, a
number out of range, a side that isn't one, a move of a sprite not yet
placed on the page) is shown as text, as it was before these lines were
markup, so that no older story loses a line; Check names it with its line,
and a frame, a sound or music the game hasn't. A line that is as the
table says is motion even in a story written before these lines were
markup: `[turn]`, `[type]` or `[wait 5]` alone on its line there is no
longer shown. A line in brackets of
another word, `[spritely]` or `[not markup]`, is text as always, and a
file without any markup is one page of its text whole, as before.

### Episodes

A game can be several episodes, each its own `[episode <id>]` section,
after the enemy types' sections: up to 8, in the order the New Game
menu lists them ([front-end.md](../systems/front-end.md#episodes)).
A game with no episode section is one game, as every game before there
were episodes; one with one section is a game of one episode, played as
one game but for the episode named in its saves. The id is up to 32
letters, digits, `-` and `_`, as an enemy type's, and two ids that are
the same but for case refuse the file, as the files kept for each are
named by it (below, and [sav.md](sav.md#episodes)).

| Key | Value | If it isn't there or is empty |
|---|---|---|
| `title` | Its name in the menu, the saves and the high scores | Its id |
| `blurb` | A line on it, shown under the menu | None |
| `picture` | A PNG in the game's folder, shown over the menu while it's chosen | None |
| `levels` | A folder in `levels/` holding its levels, named as an id is | `levels/` itself |
| `needs` | Another episode's id: it can't be begun till that one is finished, with cheats or not (below) | None: it's open |
| `start` | Its first level or map, in its folder | `[game]`'s `start` |
| `story`, `ending` | Text files in the game's folder, its own story and ending | `story.txt`, `ending.txt` |
| `map_music` | Its world map's music, in `music/` | `[game]`'s |
| `goal_name` | What its goal items are called | `[game]`'s |
| `lives`, `ammo`, `goal_count` | As `[game]`'s, in the same ranges | `[game]`'s |
| `abilities` | As `[game]`'s; empty is none | `[game]`'s |

```ini
[episode valley]
title=The Valley
blurb=Where the seeds were lost.

[episode peaks]
title=The Peaks
blurb=Up where the wind lives.
picture=peaks.png
levels=peaks
needs=valley
lives=5
```

Everything else is the game's: its tiles, sprites, sounds, the player,
the view, the difficulties, the enemy types, the title and its music,
the bonuses. Each episode's levels are in their own folder, so that a
level's `next`, a map's entrances and a teleporter's level name files
of its episode alone, as they always did, with nothing in a level to
say which episode it is; two episodes of one folder share its levels.
The same file name in two folders is two levels, and the best times
of each are kept apart (below).

An episode is finished when it's won: by its last level, or its goal
items, a game kept going by Lives Never Run Out too, and one played
with a cheat or a debug key too: it keeps no high score nor best time,
but what `needs` the episode is opened all the same, a choice made so
that a player stuck in one episode can cheat through it to the next, as
the genre's players did. The episodes
finished are kept in the save folder's `episodes.txt`
([sav.md](sav.md#episodes)), and what `needs` one is open from then
on. A saved game goes on in its episode whatever is finished, as the
player reached it. In a game of one episode New Game starts it without
the menu, so its `needs` does nothing.

Episodes are kept apart by id, but what a game had before it had
episodes is the first's by its place: its saved games without
`episode`, and the plain `scores.txt` and `times.txt` while the first
has none of its own. Reordering the sections by hand gives those to the
episode put first; saves made since, and each episode's own tables,
stay with their episode ([sav.md](sav.md#episodes)). The editor's
Delete of the first episode gives them its id first.

A key that isn't one of these is kept as the other sections' are. A
value out of range, a folder or a file named otherwise, an id that isn't
one, a ninth episode or a line that isn't `key=value` refuses the file,
with its line. Check names an episode whose `needs` is no episode, is
itself, or goes round to itself, a `needs` in a game of one episode,
where it does nothing, a `levels` folder that isn't there, and
a picture, story or ending that isn't
([objects.md](../systems/objects.md#checking-a-game)).

## In Reluva

`parseProject` and `writeProject` (`src/engines/platformer/formats/project.cpp`),
an enemy type an `EnemyType` there, its defaults `enemyDefaults`, a
weapon a `Weapon`, its parts `weaponParts` and Check's problems
`weaponProblems`, an item an `ItemType`, its parts `itemParts` and
Check's problems `itemTypeProblems`, the boosts `parseBoosts`, the objects `parseExtraObjects`, full health
`healthAt`, a
boss's pattern read by `parsePattern`, what it carries by
`parseAttached`, the type of its phase by `enemyPhase`, and Check's
problems by `enemyTypeProblems` and `enemyTypesProblems`;
`parseStory` (`src/engines/platformer/formats/story.cpp`) for the story
and the ending. An episode is an `Episode` there; `episodeProject` is the
game as an episode plays it, its settings over `[game]`'s,
`levelsFolder` its folder, `episodeOf` the episode a save or a demo
names, and `episodeProblems` what Check says of `needs`.
The launcher's detection and Verify Game Files read it
(`src/engines/platformer/platformer.cpp`); Verify Game Files also reads
`start`'s level, and each episode's in its folder. The editor's Game panel sets every key
([editor.md](../systems/editor.md#the-panels)).

## Sources and checks

- **Where the facts come from:** the engine's own design. A boss's
  patterns, phases, weak spot and parts shot off on their own are ideas
  of the genre; the steps, numbers and names here are this engine's,
  chosen so that a boss is made of the parts an enemy has already: a
  phase is another type, so a fight is laid out with the panel a
  game's enemies already have; a pattern's step does what a move does,
  for so long; and what's carried is an enemy of its own, so it's shot,
  drawn and checked as one. A type without them plays, saves and draws
  as it did.
- **Episodes:** a game sold as several parts, each begun from a menu,
  some only once another is finished, is an idea of the genre; the
  keys, names and rules here are this engine's own. Sections of
  game.ini were chosen over a game folder of games, one to an
  episode, so that an episode is only what differs, every other file
  shared, and a game without them reads exactly as before; a folder of
  levels to each, so that no level's links change meaning and none
  needs a word of its episode. Locking by one episode finished, not by
  a score or a count, keeps the rule one key and checkable. Any win
  finishes it, Lives Never Run Out's too, as that only keeps the score
  out of the high scores.
- **Health, weapons and boosts:** ideas of the genre's other games; the
  keys, names and numbers are this engine's own. Health's keys are in
  `[game]`, where the lives are, the throw's in `[player]` with the
  other numbers of the player's moves, and how much a hit takes is the
  enemy type's, so a game can have weak and strong ones. Weapons are
  sections as enemy types are, made of parts with the blaster's
  defaults, so the editor makes them the same way. Each key is written
  only when it isn't the default, so a game without them reads and
  writes as before.
- **Items:** an idea of the genre's other games too; the keys, names
  and numbers are this engine's own. Sections as weapons are, made of
  parts, with one `use` choosing which parts mean anything, so the
  editor shows only those and a new use can be added with its own.
  `use` is always written, as an item's use is what it is, so a file
  read by an engine whose default changed still means the same.
- **Objects:** item boxes, machines to destroy and letters that spell
  a word are ideas of the genre's other games; the key and its names
  are this engine's own. One key of names, as `boosts` is, so that a
  game that wants none of them, the default, keeps the editor's list of
  objects as it was, and its game.ini has no word of them.
- **How it was checked:** `platformer.unit.objectives` writes and reads
  `objects`, none for a game without, and refuses a name that isn't
  one; `platformer.unit.bosses` reads and writes
  every boss key, refuses them out of range, reads patterns and carried
  types and names what's wrong with them, and checks what Check says; `platformer.unit.formats` writes it and reads
  it back the same, the difficulties' sections, `[view]` and the bonuses
  among it, and refuses values out of range; its `story` case reads a plain story as
  one page, and one with every kind of line, the wrong ones named;
  its `story motion` case reads each line of motion with its tick and
  line, names the wrong ones and keeps them as text, a wait past the
  latest tick among them, ends typing there, and reads a plain
  story and one of the older markup as before; its `story scene` case
  works out each sprite's frame and place, a move begun from another's
  middle, a pan, a slide and typing at given ticks, and the page's end;
  the engine test's `story motion` plays a moving page, skips it, has a
  page turn itself and checks the editor's preview against the game;
  `platformer.unit.detection` finds games by it;
  `platformer.unit.abilities` writes and reads `abilities` (none, some,
  all by default and not written) and refuses a name that isn't one;
  `platformer.unit.health` writes and reads health, a weapon and the
  boosts, writes none of them for a game without, and refuses a weapon
  name with a space, a spread of 0 and a boost that isn't one;
  `platformer.unit.items` writes and reads every item key of each use,
  none for a game without, and refuses a name with a space, a second
  of one name, a use that isn't one, values out of range and a ninth;
  `platformer.unit.episodes` reads and writes every episode key, keeps
  others, refuses bad ids, a second id in another case, a ninth
  episode and bad values, works out an episode's game and folder, and
  names what's wrong with `needs`;
  `platformer.unit.enemies` reads and writes enemy types, every part's
  every choice and each number's ends, keys kept, and refuses bad values
  with their lines.
