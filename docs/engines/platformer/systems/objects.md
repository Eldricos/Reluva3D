# Platformer: what's in a level

> **Status:** done · **Code:** `src/engines/platformer/game/objects.cpp`, `src/engines/platformer/game/actors.cpp`, `src/engines/platformer/game/boxes.cpp` · **Checked against:** the code only · **Confidence:** Reluva's own

## Overview

Everything in a level or a world map that isn't a tile is an object: a
line of the level's `[objects]` ([lvl.md](../formats/lvl.md#objects)),
placed and set in the editor's Objects layer. Each type below says where
it can go (a level, a map or both), and its properties, with their
defaults.

## How it works

### Every object

An item, an enemy or a light with `skill=normal` is only there at Normal and Hard,
`skill=hard` at Hard only; the default, `easy`, is there at every
difficulty. A difficulty changes more, as game.ini's `[easy]`, `[normal]`
and `[hard]` say ([game-ini.md](../formats/game-ini.md#easy-normal-hard)):
the lives and shots a new game starts with, the enemies' speeds across
(not a hopper's hop up, a flyer's waves or a dropper's drop and climb),
their shots to stun, and the shooters' intervals. By default Easy has 2
more lives and 5 more shots, enemies at three quarters of their speed
and darts at half as long again between; Hard has enemies at a quarter
more speed and darts at three quarters of the time; Normal is as the
level says. An object stands on the bottom of its tile, in its middle.
Objects with an `id` can be the `target` of a switch, a floor plate, a
holder, an enemy or a teleporter. A property not set takes its default, as does a choice that
isn't one of its own; a number outside its range is taken as the nearest
it can be, and one that isn't a number as its default. So a level file
changed by hand can't give a platform's Lamp more than 256 pixels, nor a
platform or a wanderer a speed past 64 units a tick, a quarter of a tile:
much faster, a wanderer could step past the middle of the tile before a
wall, and a platform past an arrow's tile. Check names each such value.

### The player

| Type | Where | What | Properties |
|---|---|---|---|
| `start` | Both | Where the player starts; one in each level and map | |
| `checkpoint` | Level | Touched, it lights up, unless the player dies that tick; losing a life after, the player comes back at it, with the level as it was when it was touched, and a moment out of reach ([physics.md](physics.md#hazards)) | |
| `exit` | Level | Up at it leaves the level, finished; where to after is the map, or the level's `next`, unless it says ([front-end.md](front-end.md#finishing)). A hidden one isn't drawn, and Up there does nothing, till a switch, plate, holder, collection or enemy works it: then it's shown, with a sound, for good ([below](#secrets-made-of-parts)) | `id`, `to` (Leads To: a level or map in place of the map or `next`; unset), `arrive` (Arrive At: the `id` of an object on the map it goes back to, where the player is put), `mark` (Marks Done: a name kept with the levels finished, for gates), `hidden` (Hidden: no or yes; no) |
| `sign` | Both | Up at it (on a map, jump) shows its message, a page at a time ([front-end.md](front-end.md#playing)) | `text` (Message: Hello!; up to 4096 characters, line breaks kept, typed in the editor's box) |

### Items

Collected by touching. Points show their value rising from where they were.

| Type | What | Properties |
|---|---|---|
| `points` | Points | `value`: 100, 200, 500, 1000, 2000 or 5000 (100) |
| `drop` | Game.ini's `drops_for_life` of them make an extra life | |
| `life` | An extra life | |
| `ammo` | Shots, up to 99 | `amount` (5) |
| `key` | A key gem, for a door or a holder of its colour | `color`: red, blue, green, yellow (red) |
| `goal` | One of game.ini's `goal_count`; each is taken once in a game, and known by its tile | |
| `ability` | A power-up: the player can do what it gives from then on, for the rest of the game ([below](#abilities)); one the player has already isn't in the level | `ability` (Gives): swim, pogo or shoot (swim); `text` (Message: shown as a sign's is when it's taken; none unless set, up to 4096 characters, typed in the editor's box) |
| `health` | Health back, never past full; only in a game with health ([below](#health-weapons-and-boosts)) | `amount` (Health: 1 to 99; 1) |
| `health_up` | More health for the rest of the game, up to game.ini's `max_health`; the one who takes it is made whole; only in a game with health | `amount` (More Health: 1 to 10; 1) |
| `weapon` | One of the game's weapons and shots for it; one new to the player is put in hand ([below](#weapons)) | `weapon` (Weapon: the name of one of game.ini's `[weapon]`s; unset), `amount` (Shots: 0 to 99; unset, the weapon's `ammo`) |
| `boost` | A boost for its seconds ([below](#boosts)); only one game.ini's `boosts` has | `boost` (Gives): invincible, jump, speed or points (invincible); `seconds` (Seconds: 1 to 120; 10) |
| `item` | Item to Carry: some of one of the game's items, to use later ([below](#items-to-carry)); only in a game with items. With as many as its item's most, it's left where it is | `item` (Item: the name of one of game.ini's `[item]`s; unset), `amount` (How Many: 1 to 99; unset, the item's `amount`) |

The score passing each multiple of game.ini's `extra_life` is an extra
life as well; lives go up to 99. Each item may name a `set` (Collection):
the `id` of a collection, which counts it
([below](#secrets-made-of-parts)); so may an enemy, a box and a device
([below](#boxes-devices-and-letters)).

#### Abilities

Three things the player does can be made something found: swimming
(`swim`), the pogo stick (`pogo`) and shooting (`shoot`). game.ini's
`abilities` says which a new game starts with
([game-ini.md](../formats/game-ini.md#game)); by default all three, so a
game that doesn't say plays as it would without abilities at all. A
power-up (`ability`) gives one, the moment it's touched, to both players
in a game of two, and it's kept for the rest of the game as goal items
are: once the level is finished, or from a checkpoint touched after it
was taken. A life lost before either puts the level back as it began,
the power-up in it again. A saved game keeps those found
([sav.md](../formats/sav.md)), and the status window lists those had
([front-end.md](front-end.md#playing)).

Without one:

- **Swim:** water up to the middle of the player's body, where swimming
  starts, drowns them: the life is lost, as in a hazard, and as hazard
  tiles do, it does so in the moment out of reach after a lost life too.
  Water lower than that, at the feet, does nothing, and going in at the
  exit nothing stops, though the door's middle is in water. Enemies swim
  as ever.
- **Pogo:** its button does nothing in a level, on the ground or in the
  air; on a map it still enters a level, as jump does.
- **Shoot:** its button does nothing in a level: no shot, none spent,
  and no click of an empty blaster. Ammo is still collected and counted.

On a map, water is a wall as any solid tile is, so a river is crossed by
swimming with a gate that needs `swim` over it ([below](#the-world-map)):
its water in the front plane, and in the back plane too, so that it's
still water once the front tiles go and the player walks across.

In a level, the abilities are themselves what's in the way: deep water,
a wall only a pogo bounce gets over, a switch only a shot reaches. A
door that opens for an ability isn't made: an ability is never lost, so
such a door would only be a wall that goes once the power-up is had, as
a gate on the map is; and a level is played after the power-up is found
or not at all, which the map's gates already decide.

### Health, weapons and boosts

Each is a game's choice, and a game that sets none of them plays as the
genre's games of one hit and one gun do, as every game did before they
were made: nothing in its levels, its saved games or its demos changes.
The editor offers their objects only in a game that has what they're
for, and the Game panel has a page for each
([editor.md](editor.md#the-games-own-weapons)). A note on choosing is in
[making-a-game.md](making-a-game.md#keen-style-or-not).

#### Health

game.ini's `health` ([game-ini.md](../formats/game-ini.md#game)) is the
health each player has at each level's start and after a lost life; 0,
the default, is a game without health, where every hit kills. Each
difficulty adds its `extra_health` (Easy 1, the others 0;
[game-ini.md](../formats/game-ini.md#easy-normal-hard)), never to less
than 1. With health:

- **A hit takes health:** an enemy's touch its type's `damage` (the
  engine's own enemies 1), a dart its shooter's `dart_damage` (1), and a
  hazard tile or a zapper's beam game.ini's `hazard_damage` (1). A dart
  is spent on the player it hits.
- **One that leaves some throws the player back**, away from what hit
  them, as [physics.md](physics.md#knock-back) says, with a sound, and
  gives them a moment out of reach, `[player]`'s `hurt_ticks` (90, a
  second and a half), blinking as after a lost life. In it nothing hurts
  them, hazard tiles included, so that a spike can't take it all at
  once. The moment after a lost life is out of the hazard tiles' reach
  too, for the same reason; in a game without health they still kill
  in it, as they always did.
- **The last one kills**, as a hit always did. Falling out of the level
  and deep water without swimming still kill at once, whatever health
  is left, as they're no hit to be thrown back from.

A `health` item gives health back, never past full. A `health_up` adds
its amount to full health for the rest of the game, up to game.ini's
`max_health` (10): both players' full rises, and the one who takes it is
made whole. The Health Ups had are kept as goal items are, and in a
saved game (`health_ups`, [sav.md](../formats/sav.md)); health itself is
a level's, saved in a level's state but whole again at the next level.
In a game of two each has their own health, and the status bar a row of
hearts for each ([front-end.md](front-end.md#the-status-bar)).

#### Weapons

A game's `[weapon <name>]` sections ([game-ini.md](../formats/game-ini.md#weapons))
make up to 8 weapons beside the blaster, which is always had and is
what's fired without them, its shots the ammo, as ever. Each says how
fast its shots go and how long for, how often it fires, whether it fires
held (rapid fire) or a press at a time, how many shots at once and how
far they fan out, how many of an enemy's `shots` a hit is, whether a
shot goes on through what it hits, how many shots a pickup gives, or
that it never runs out, and which of the engine's looks it has (blaster,
pellet or bolt).

A `weapon` item gives its weapon and shots for it (up to 99); one new to
the player is put in their hand. The weapon control ([front-end.md](front-end.md#controls))
goes to the next weapon had that has shots, round to the blaster.
A weapon's last shot spent puts the blaster back in hand. In a game of two the weapons
and their shots are shared, as the ammo is, but each player has their
own in hand. A saved game keeps them by name (`weapons`, `weapon`,
[sav.md](../formats/sav.md)), so a weapon taken out of game.ini is lost
from it, and one added is there to find.

A shot of many at once fans out across the way it's fired, `spread_step`
units a tick apart. A piercing one hits each enemy once on its way, a
new one too that's summoned, as it flies, in the place of one it went
through (`World::actors()`), gone since. A hit worth more than an
enemy's shots left is as many as it has.

#### Boosts

A `boost` item gives a player, for its seconds, one of four, of those
game.ini's `boosts` lets the game have (by default none):

| Boost | What |
|---|---|
| `invincible` | Nothing hurts them but falling out of the level and drowning; an enemy they touch is stunned, as a shot stuns it, but a boss with a health bar isn't |
| `jump` | Their jump is `[player]`'s `boost_jump` percent of its speed up (130) |
| `speed` | Their walk is `boost_walk` percent (150) |
| `points` | Points scored in play count twice while either has it: what's picked up and what's beaten, its popup showing the sum doubled. The tally's bonus at the level's end is as ever |

A player has one boost at a time: a new one takes the place of the one
they have. It's lost with a life, and it ends with a sound; the status
bar counts its seconds down, blinking in the last two. A saved level
keeps the time left. In a game of two each has their own.

### Items to carry

A game's `[item <name>]` sections ([game-ini.md](../formats/game-ini.md#items))
make up to 8 items the players pick up, carry and use when they choose,
an inventory; a game without any has none, and plays, saves and replays
its demos as it did. Each item has one of four uses:

| Use | What Use Item does |
|---|---|
| `bomb` | Puts one down at the player's feet, or throws it ahead and up at its `throw` speed. Its fuse burns for `fuse` ticks (90, a second and a half), blinking faster in its last second; then it blows up |
| `card` | Nothing: a card is used by touching a door or a holder whose `item` is its name, which opens or works it. It's spent unless the item is `kept` |
| `heal` | Gives `heal` health back (1), never past full; only does anything in a game with health |
| `boost` | Gives its `boost` (invincible, jump, speed or points) for its `seconds`, as a [boost](#boosts) item does, but when the player chooses |

The players carry up to `max` of each (9). An Item to Carry object gives
its `amount`, or the item's own (1), up to that; with that many
already, the pickup stays in the level for later. The first item
picked up is the one chosen; Next Item ([front-end.md](front-end.md#controls))
goes to the next one carried, round, and Use Item uses one of the one
chosen. With none carried, or with a card chosen, or health whole, Use
Item does nothing but bump. In a game of two, the items are shared, as
the weapons are, but each player chooses their own; one used by either
is gone for both. A saved game keeps them by name (`items`, `item`,
[sav.md](../formats/sav.md)), and a level saved part way keeps a bomb
with its fuse.

A bomb's blast reaches `radius` tiles (2) from its middle, through walls,
for one tick, and in it:

- **tiles break:** a front tile of `kind=breakable` or of `kind=blast`
  ([tiles-ini.md](../formats/tiles-ini.md)) whose middle is in reach
  goes; a shot breaks only the first, so a blast tile is a wall for
  bombs alone. The engine's own cracked tiles are breakable;
- **enemies are hit** as by a shot worth `damage` (3) of their
  `shots`, the shooter and the guard as a shot leaves them; a boss's
  weak spot is reached from any side the blast's square covers, and one
  guarded by what it carries turns it away;
- **switches worked by a shot** are worked, as a shot works them;
- **the players are hurt** only by `self_damage` (0, never): with
  health, that much, as a hit is, thrown and out of reach after; without
  health, any `self_damage` kills.

Then a ring of fire shows where it reached for 24 ticks, harming
nothing. Each sound is made once, however much one blast breaks.

A door or holder asks for a card by its `item`; one asking for an item
that isn't a card, or that game.ini doesn't make (in a game without
items too), never opens by touch, and Check says so. Its `color` is then
only its look: a key gem doesn't open it.

A grappling hook, a tool used by aiming, isn't made: it's a move of its
own, rope and swing, rather than an item used and spent, and would need
a part of the player's physics to itself. The uses are a list the
engine can add to (`ItemUse`), each with its own parts, so one can
follow without changing the files of the games made before.

### Boxes, devices and letters

A game whose game.ini's `objects` names them
([game-ini.md](../formats/game-ini.md#game)) has three more kinds of
thing: item boxes, devices and bonus words. Each is off unless named,
so a game without them has none: the editor doesn't offer them, a level
of such a game that has one is played without it, and Check says so.
The games made before play, save and replay their demos as they did.

| Type | Area | What | Properties |
|---|---|---|---|
| `box` | | Item Box: a crate, solid as a wall till it's opened. Opened, it works its target, counts for its Collection and its pickup hops out | `holds` (Holds: none, or one of the pickups: `points`, `drop`, `life`, `ammo`, `key`, `goal`, `ability`, `health`, `health_up`, `weapon`, `boost` or `item`; none), then that pickup's own properties; `open` (Opened By: any, shot, head, pogo or bomb; any), `hits` (Hits to Open: 1 to 20; 1), `after` (Once Opened: breaks or stays; breaks), `target`, `set`, `skill` |
| `device` | 2 x 2 | A machine to destroy: shot or bombed its `hits`' worth, as `by` says, it goes dark and smokes, gives its points, works its target and counts for its Collection | `hits` (1 to 99; 5), `by` (Harmed By: shot, bomb or either; either), `touch` (safe or harms: hurts the player touching it while it works, as a hazard tile does; safe), `points` (0 to 100000; 500), `boss` (Health Bar: off or on), `target`, `set`, `skill` |
| `word` | | Bonus Word, unseen in play: its letters, all taken in its order, give its bonus and work its target | `id`, `word` (Word: up to 16 letters, accented ones too, shown in capitals; BONUS), `bonus` (0 to 1000000; 10000), `each` (Points Each: 0 to 100000; 100), `life` (Extra Life: off or on; off), `target` |
| `letter` | | Bonus Letter: one letter of a word, by its place in it, worth the word's `each` | `word` (Word: a Bonus Word's `id`), `index` (Letter: 1 to 16, its place in the word; 1), `skill` |

**A box** opens by what its `open` says: a shot that reaches it, the
player's head bumping it from below, the player landing on it on the
pogo stick, or a bomb's blast with it in reach; `any` takes all four.
Hit another way, it only knocks, with the bump sound, and stops a shot
as a wall does. With `hits` more than 1, each hit but the last shakes it
with a sound of its own; a bomb's blast is worth its `damage` of them.
The last opens it: with `after=breaks` it flies apart in four pieces and
the tile is empty, so the player landing on it on the pogo stick falls
on through; a head that bumps it stops all the same, and the way up is
open from the next jump; with
`after=stays`, an empty crate is left, solid for good, and the pickup
hops from its top.

What it holds is a pickup with every property of its own, by the
pickup's own names, so a box holding points has a `value`, one holding a
key gem a `color`, one holding a weapon its `weapon` and `amount`. It
waits in the box, unseen and not to be taken, and once the box opens it
hops up two thirds of a tile from where the box was and falls, the
same way every time: onto the floor, onto a platform or a conveyor,
which carries it, or onto the empty crate. It can be taken from the
moment it's out, so one that falls on the player who opened the box
from below is theirs at once. A goal item in a box counts among the
level's goal items, and a key gem among its keys. A box holding nothing
is still a wall to open: for the way through, for its target or for its
Collection.

**A device** takes shots as an enemy does, and a shot that hits it
stops there; one harmed by a bomb alone stops shots unharmed, with the
bump sound. Each hit but the last flashes it with a sound; the last
makes a spark, a sound of its own and its points rising. Once destroyed
it harms nothing and stops nothing, and stays as a dark, smoking wreck.
With `boss=on` its hits left show as the health bar across the top, as a
boss enemy's do, while it's in view; with `touch=harms` it's a danger to
walk into while it works, so it can guard the way it opens.

**A word** is spelt by its letters, each drawn as a gold plate with its
letter on it. Taken in its order, first to last, the last gives the
word's `bonus` at once, with an extra life if `life=on`, a sound and the
word rising, and works its target; each letter gives `each` points
whatever its order. One taken while a letter before it is still there
breaks the word: the letters left give their points, but the word gives
nothing more. While a level with a word is played, a strip along the
bottom of the screen spells it, each letter dim till it's taken, bright
once taken, red once the word is broken and green once it's spelt; the
status window has a Letters line for each, `_` for those not taken
([front-end.md](front-end.md#playing)). A letter the difficulty leaves
out isn't needed, so a word is spelt by the letters there are; one with
none there isn't in the level, nor in the strip or the status window. Letters
of one place in the word, two of them, are both needed, in either
order. A level saved part way keeps the letters taken, and whether the
word is broken.

**Collections** count more than items: an enemy that names a `set` is
counted once beaten (stunned, or fallen out of the level before it is),
a box once opened, and a device once destroyed, all with the items of
that set; Shows Count shows each, as it does an item taken. That needs
no `objects`: any game's enemies can be in one. A guard, a shooter and
a game's enemy whose type is never stunned are never beaten, so they
aren't counted: one that names a `set` is left out of it, and Check
says so.

In a game of two, the boxes, devices and words are the level's, so one
player's head opens a box for both, and either takes a letter.

### Scripted events

A game whose game.ini's `objects` names them
([game-ini.md](../formats/game-ini.md#game)) has six more kinds of
thing, for a level to do something as it's played: a trigger area,
which works its target as a player comes in, and five events a target
can be, a spawner, a screen shake, a rising liquid, a crusher and an
auto-scroll. As with [boxes](#boxes-devices-and-letters), each is off
unless named: the editor doesn't offer it, a level of a game without it
is played without it, and Check says so, so a game made before plays,
saves and replays its demos as it did.

Each event is worked as a [mechanism](#mechanisms)'s target is: a
switch, a plate, a holder, a collection, a box, a device, a word, an
enemy or boss beaten (a boss's target, worked as it's beaten, can
shake the screen), a spawner's last enemy beaten, or a trigger area. A
timed switch or a plate holds it while it's on, and lets it go after.

| Type | Area | What | Properties |
|---|---|---|---|
| `trigger` | 2 x 3 | Trigger Area, unseen in play: a player coming into it works its target, the first time only, or each time one comes in again | `target`, `repeat` (Works: once or each time; once), `skill` |
| `spawner` | | Spawner, unseen in play: while it's on, brings in enemies of its type on its tile, `every` ticks one after another, no more than `most` of them on their feet at once; once all `count` it has brought are beaten, it works its target, once | `id`, `on` (At First: off or on; off), `kind` (Type: `walker`, `hopper`, `flyer`, `charger`, `dropper`, `guard`, or one of game.ini's enemy types; walker), `dir` (Facing; left), `count` (How Many: 0 to 100, 0 no end; 5), `every` (Ticks Between: 10 to 6000; 90), `most` (Most at Once: 1 to 20; 3), `near` (Player Within: 0 to 100 tiles, across and up and down, 0 anywhere; 0), `target`, `skill` |
| `shake` | | Screen Shake, unseen in play: worked, the view shakes for `ticks`, `strength` pixels each way, easing off over its last 10 ticks | `id`, `ticks` (1 to 600; 40), `strength` (1 to 8; 3) |
| `flood` | 4 x 4 | Rising Liquid: water or lava filling its area up to a top that moves, at `speed` units a tick, between the area's bottom and its top, and stops at either; worked while still, it moves the other way from the end it's at; worked while moving, it turns back | `id`, `liquid` (water or lava; water), `start` (Starts: empty or full; empty), `on` (At First: off or on, moving from the start; off), `speed` (1 to 64; 4), `skill` |
| `crusher` | 2 x 2 | Crusher: a solid block that waits, drops at its Drop Speed till it meets the floor or its Reach, waits, and rises at its Rise Speed back to where it was; over and over while it's on, or with `cycle=once`, once each time it's worked | `id`, `on` (At First; on), `cycle` (Drops: repeat or once; repeat), `down` (Drop Speed: 1 to 128 units a tick; 48), `up` (Rise Speed: 1 to 64; 8), `wait_top` (Ticks Up: 0 to 6000; 60), `wait_bottom` (Ticks Down: 0 to 6000; 30), `reach` (Reach: 0 to 100 tiles, 0 to the floor; 0), `skill` |
| `scroll` | 40 x 13 | Auto-Scroll: worked, or on from the start, the view moves its way at its speed across its area, the players kept in it, till it reaches the area's end; then the view follows them again | `id`, `on` (At First; off), `dir` (Way: left, right, up or down; right), `speed` (1 to 64 units a tick; 8), `skill` |

**A trigger area** counts a player coming in: in it this tick and not
the last. Standing in it works nothing more; with `repeat=each time`,
leaving and coming back works it again, and in a game of two either
player coming in does, the second too while the first is in it. One
the player starts in works as the level begins.

**A spawner** brings its first enemy as soon as it's on, then one
each `every` ticks, each made as one placed on its tile would be, at the
difficulty's extra shots, facing its way; a game's enemy type without
what it carries, as a boss's summons are. With `near` set, it waits
while no player is that close. An enemy stunned or crushed counts as
beaten, and one that falls out of the level too, so the next comes in
its place. With `count` 0 it has no end and its target is never worked;
Check says so, as it does of a spawner of guards, which are never
beaten, or of a game's type with `shots=0`, never stunned. What it brings has no target or collection of its own, and
gives its points as any enemy does. Turned off, it stops bringing, and
turned on again, it goes on from where it was.

**A screen shake** moves only what's drawn: the world, its tiles, its
things and the players are drawn a few pixels off in a round of six
places, a step each 2 ticks, while the score box and the menus stay
still. The play, the view's place and what's saved of it are as
without it, so a level plays the same tick by tick whether it shakes
or not, and a player who finds it hard to watch can turn it off with
Options' Screen Shake ([front-end.md](front-end.md#options)). Several at
once shake as hard as the strongest; worked again while shaking, it
starts its ticks again.

**A rising liquid** is drawn over what's in it: water a clear blue,
lava an opaque red, each with a bright top waving a pixel up and down.
Its tiles aren't changed: the water and lava are a top the play reads
as it reads the tiles' kinds ([physics.md](physics.md#water)). Under a
water's top, the player swims as in water tiles, and one who can't swim
drowns once it reaches the middle of the body; an enemy that swims in
water tiles (game.ini's `enemy_water`) swims in it too. Lava under its
top hurts as a hazard tile does, with health a hit of `hazard_damage`
and a moment out of reach, so a player in it is hurt again after; it
doesn't harm enemies. A level saved part way keeps where its top is.

**A crusher** is a wall on every side, as a crate is ([below](#crates-and-ropes)): the player and enemies walk
into its sides, bump their heads on its bottom and stand on its top,
which carries them down and up as a platform does; a shot stops at it
and breaks nothing behind it. It drops through platforms and stops on
tiles solid on top, a shut box too; meeting the floor, it sounds.
Dropping, it pushes down what's under it, and crushes the player, or an
enemy, with no room below: on the floor, a platform or another
crusher's top, which it isn't pushed through; rising, it lifts what's
on it, and crushes what it meets a ceiling with. A player pushed while
hanging from a ledge, climbing onto it or on a pole lets go of it; a
crusher on a ledge leaves no room on it, so it isn't caught, and one
climbing onto it lets go. A player crushed loses a life, with
health too, since there's nowhere to be thrown back to; an enemy
crushed is gone and counts as beaten, for its target and Collection.
Switched off, it finishes its round and waits up; with `cycle=once`, it
waits up till it's worked, a work while it's dropping or rising doing
nothing.

**An auto-scroll** begins with its view on the player the view
follows, inside its area and the level, and moves it each tick till its
leading edge is at the area's end, or the level's. Its view is the
narrowest screen's, 320 x 200 pixels, wherever it's played, so that a
wider screen plays the same and shows more at the sides; on its way the
camera keeps it in the middle, easing there as it begins
([physics.md](physics.md#the-view)). Going left or right, the trailing
edge pushes the players on, and one pushed into a wall is crushed, as
under a crusher; the leading edge stops one who runs ahead. Going up or
down, a player whose body is wholly below the view is lost as one fallen
out of the level, and going down, the top pushes them down, crushing one
on a floor or a platform. Worked while it's going, it stops, and goes on when worked
again; once at its end it's done for good. Back at a checkpoint, or
tried from a place in the editor, one that's going begins again from
where the player is put, so the view isn't left ahead of them, and one
stopped stays stopped there; its area
is best laid over where the players are when it begins.

**God Mode and No-Clip** ([front-end.md](front-end.md#debug-keys)):
with God Mode nothing crushes: a crusher stops at the player's head (or,
rising, at their feet against the ceiling) till they move, an
auto-scroll's edges don't hold them and the view goes on without them,
and lava doesn't hurt. No-Clip flies through a crusher, and a crusher
through them, and the view's edges don't hold them either.

In a game of two, both players are kept in an auto-scroll's view, each
crushed alone, and a spawner's `near` counts either.

### Crates and ropes

A game whose game.ini's `objects` has `crate` or `rope`
([game-ini.md](../formats/game-ini.md#game)) can put them in its
levels; in another the editor doesn't offer them and a level places
none, so a game of the genre's plainer kind, with none, plays as it
did.

| Type | Size | What | Properties |
|---|---|---|---|
| `crate` | 1 x 1 | Crate: a block a player pushes by walking into it, which falls, is stood on and presses floor plates | `skill` |
| `rope` | 1 x 1 | Rope: hangs from the top of its tile's middle, Length tiles long; Up takes hold of it, left and right swing it, jump lets go with the swing's speed | `length` (Length: 1 to 32 tiles; 5), `skill` |

**A crate** is solid on every side, as a crusher is, and is seen by
all that sees one: the players and enemies walk into its sides, bump
their heads on its bottom and stand on its top, which isn't dropped
through; a shot stops at it; a ledge with one on it has no room, and
isn't caught; a crusher's push, or a scroll's, finds no room below on
it; a player in one has No-Clip kept on, as in a wall. A player walking
into its side on the ground pushes it, at game.ini's `push` (8 units a
tick, half a pixel), and goes on after it as far as it went; walls stop
it, a step as much as a wall, and so do another crate, a crusher, and a
player or enemy in its way, which it doesn't push: one crate at a time
is pushed, never a row of them. Of a stack, the lowest is pushed and
the rest ride on it. Both players pushing it together push it at both
their speeds. It falls as a stunned enemy does, at the engine's gravity,
and lands on floors, a ladder's top, platforms, crushers, other crates,
and on a player's or an enemy's head, resting there till they're from
under it. Water doesn't buoy it, nor does a spring throw it: it's heavy.
A conveyor and a platform carry it, with what stands on it. Resting on
a floor plate, it holds the plate down as a stunned enemy does. A
crusher coming down on it pushes it down while there's room and breaks
it where there's none, a player's or an enemy's head under it being no
room, so that it's never pushed into them. Rising, a crusher lifts it,
and it lifts what stands on it, another crate, an enemy, a player, a
bomb or an item; against a ceiling a crate or an enemy breaks, a player
is crushed, and a bomb or an item is left under it. Broken, it's gone,
with a flash and a sound, and what stood on it falls. A bridge switched back on waits for a crate to be clear, as
for a player. Bombs and shots don't harm it. A level saved while one is
pushed or falling keeps where it is and how fast it falls.

**A rope** hangs still till someone takes hold: Up with the hands
within 6 pixels of it, from the ground or in the air, as a pole is
taken hold of ([physics.md](physics.md#ropes)). It swings as a
pendulum, in whole numbers, pulled back towards straight down by the
sine of its angle over how far down it the first player on it holds,
and slowing a 512th each tick; left and right held speed it by
game.ini's `rope_pump` each tick, so held the way it swings, it swings
higher, at most 70 degrees either way. Up and down climb it at `ladder`;
down past its end lets go. Jump lets go with the speed its swing had
where they held it, across and up or down, and a small jump: for 20
ticks, or till they land, that speed, not the player's steering, takes
them. Let go of, it
slows by a 64th each tick and comes to rest. It passes through walls
itself, but those on it don't: swung into a wall, crusher or crate, it
stops and goes back a quarter as fast. Two can hold one rope, each
where they took it. Its angle and speed are saved with the level.

**God Mode and No-Clip**: a crate is solid to God Mode's player as to
any; No-Clip flies through crates, holds none up falling onto them nor
stops one a conveyor or platform carries, and lets go of a rope or wall.

### Enemies

All but the shooter are fatal to touch while they aren't stunned, and
the dropper while it hangs isn't either. A shot stuns an enemy
once it has taken its `shots` (1; a charger's 2; up to 50): it hops up, falls to
the ground and stays there, harmless, with stars over it, and its
`points` are added to the score, rising from it as an item's do (a
walker's 100, a hopper's, flyer's and dropper's 200, a charger's 500; 0
for none). A stunned enemy lying on a conveyor is carried, so it can be
brought to a floor plate.

An enemy with a `target` works it once stunned: opens a door, switches a
bridge, starts or stops a platform or a zapper, as a switch does. Enemies
with the same target are fought together, as an arena: it's worked once,
as the last of them is beaten, and one that falls out of the level
before it's stunned counts as beaten. Those left out of the level at the
difficulty played don't count. With `boss=on` (Health Bar in the
editor), the enemy's shots left show as a bar across the top of the
screen while it's in view and not yet stunned: for a tough one, many
shots to stun and worth many points, guarding the way on.

With `stomp=on` (Pogo Stuns in the editor; off unless set), the walker,
hopper, flyer, charger and dropper can be fought on the pogo stick as
well: coming down on one, the feet above its middle as the tick began,
counts as one of its shots (a fall that reaches the floor and bounces in
that tick too), and the player bounces off its top as off
the ground, higher with jump held. That works while the player is out of
reach after a lost life too. From the side or below, or not on the pogo
stick, it kills as ever. The guard and the shooter never take it.

| Type | What | Properties |
|---|---|---|
| `walker` | Walks to and fro at 8 units a tick, turning at walls and at edges | `dir`, `shots`, `points` (100), `stomp`, `target`, `boss`, `set`, `skill` |
| `hopper` | Every half to over a second hops towards the player, a random height | `dir`, `shots`, `points` (200), `stomp`, `target`, `boss`, `set`, `skill` |
| `flyer` | Flies to and fro at 10 units a tick, turning at walls, in waves 12 pixels up and down each second and a half; its middle height drifts towards a player within 10 tiles across | `dir`, `shots`, `points` (200), `stomp`, `target`, `boss`, `set`, `skill` |
| `charger` | Walks; a player ahead of it within 8 tiles, at its height, it charges at 4 times the speed for 2 seconds or to a wall | `dir`, `shots` (2), `points` (500), `stomp`, `target`, `boss`, `set`, `skill` |
| `dropper` | Hangs from the top of its tile, harmless; a player below it, within 2 tiles across and 10 down, it drops, waits a second where it lands (on a platform, riding it or falling off it) and climbs back a pixel a tick | `shots`, `points` (200), `stomp`, `target`, `boss`, `set`, `skill` |
| `guard` | Walks to and fro; a shot only stops it for 40 ticks | `dir`, `skill` |
| `shooter` | Fixed, and can't be harmed; fires a dart each `interval` ticks (120) | `dir`: left, right, up or down; `interval`; `skill` |

A dart flies straight at 3 pixels a tick until it meets a wall, for 10
seconds at most.

The speeds here are Normal's; a difficulty can change them, as above.
Walking enemies standing on a conveyor are carried by it as well. A
spring throws the enemies that fall (all but the flyer and the
shooter) as it does the player, and in water they walk and charge at
half their speed, hop a quarter as high and sink slowly; the flyer and
the shooter go on as in air. game.ini's `enemy_springs` and
`enemy_water` turn each off ([physics.md](physics.md#springs),
[physics.md](physics.md#water)).

#### A game's own enemies

A game makes enemy types of its own in game.ini, each from the parts the
engine's seven are made of: a way of moving (walking, hopping at the
player, flying in waves, charging, dropping from a ceiling, or staying
put), its numbers, and whether it shoots, harms on touch, takes a stomp
or shows a health bar
([game-ini.md](../formats/game-ini.md#enemy-types)). The parts go
together: a walker that hops when the player comes near, a flyer that
fires at the player, a charger that can't be stunned and pauses at each
shot, a walker without gravity that floats along at its height. Each is
placed as an `enemy` object, the Game's Enemy in the editor, its type
named by `kind`:

| Type | What | Properties |
|---|---|---|
| `enemy` | One of game.ini's types, which `kind` names; an object whose type game.ini hasn't isn't in the level | `kind`; `dir`; `shots`, `points`, `stomp` and `boss`, each its type's unless set; `target`; `skill` |

It is what its type's parts make it, as the engine's enemy that moves so
does, its numbers the type's: a walker whose `hop` isn't 0 hops, as a
hopper does (every `hop_every` ticks and a number below
`hop_every_random`) but straight up, still walking, and with `hop_near`
only with the player that near across; a hopper with `hop_near` sits
still until the player comes so near. A stunned one falls and lies
there, with stars, as the engine's do, whether it had gravity or not;
one with `shots=0` is never stunned, a shot only stopping it its `pause`
ticks if it has one, and is worth no points, nor takes a stomp or shows
a bar. One that falls (hopping, dropping, or with gravity, but not
flying) takes springs and water as the engine's do; one without gravity
or that flies moves over and through them as in air. One that shoots fires a dart, as a shooter does, from its middle
the way its `aim` says (towards the player, across, takes the player's
side as the dart is fired), each `shoot` ticks, a difficulty's
`dart_interval` applied, and only with the player within `shoot_range`
tiles across, if it has one; a shot that pauses it pauses its darts as
well as its moving, though it still falls. The difficulty's `enemy_speed` applies to its speed across,
and `extra_shots` to its shots, as to the engine's. With `touch=safe` it
doesn't harm the player.

Drawn, it has its own frames where the game's sprites.ini has them, its
`sprite` and `0` and `1`, turned in turn every 8 ticks, and `.stun`
stunned ([sprites-ini.md](../formats/sprites-ini.md)); without them it's
drawn as the engine's enemy its `looks` names, so a type the game hasn't
drawn still shows where it is.

A type can be a boss: an attack pattern of steps it goes round, phases
in which it moves as another type as its shots run down, a weak spot
only there hurt, and other types it carries, each shot off on its own
([game-ini.md](../formats/game-ini.md#bosses)). Beaten, it works its
`target` as any enemy does.

What a game's own type can't do: anything the seven's parts don't
(climbing walls, swimming, splitting in two, carrying the player, a
path of its own, a dart that falls or turns); more than one way of
moving at a time, but for a pattern's and its phases'; a sound of
its own. A dropper's hang and a charger's charge come with their moves,
not as parts of another.

### Platforms

| Type | What | Properties |
|---|---|---|
| `platform` | Two tiles wide; moves `speed` units a tick (12) in `dir` (right), or with `on=off` waits for a switch to start it; reverses rather than leave the level, on any side, or carry the head of the player standing on it out of the level's top | `id`, `on`: off or on at first (on), `dir`: any of eight directions or stop, `speed`, `light` (Lamp: a light it carries in a dark level, at its middle, reaching so many pixels, 0 to 256; 0, none) |
| `arrow` | Unseen in play: a platform reaching it moves its way after; `stop` stops it. In a level or a map: on a map it turns wanderers ([below](#wanderers-and-blockers)) | `dir` (up) |
| `fallplat` | Two tiles wide; sinks a pixel a tick while the player stands on it, to two tiles below the level at most, and rises back half a pixel a tick after. It sinks through tiles, but not those under the player's feet: it stops level with them, to rest there while the player stays | |

A platform is stood on from above only, by the player and by enemies,
and carries them with it, but not into a ceiling: lifted to one, they're
left under it, and fall once it has gone on through.
An arrow turns a platform when the middle of the platform's left tile
reaches its own.

### Mechanisms

| Type | Area | What | Properties |
|---|---|---|---|
| `switch` | | Up at it, or a shot, as `by` says, switches its target; with `ticks` set, its target switches back that many ticks after | `target`, `by`: up, shot or either (up), `ticks` (0: it stays) |
| `plate` | | A floor plate: while the player stands on it, or a stunned enemy lies on it, its target is switched; once they leave, it switches back, `ticks` later | `target`, `ticks` (0: at once) |
| `bridge` | 4 x 1 | The front tiles in its area come and go with a switch | `id`, `on`: off or on at first (off) |
| `secret` | 3 x 2 | A secret area: once the player's body first touches it, the tiles drawn in front of the player (`front`, [tiles-ini.md](../formats/tiles-ini.md)) in its area that do nothing else (of no `kind`: not water) go, from both planes, fading out over half a second, with a sound, and it counts as found | |
| `holder` | | Takes a key gem of its colour, touched, and works its target, once; with `item` set, that card in place of a gem ([below](#items-to-carry)) | `color`, `target`, `item` (Needs Card: one of game.ini's card items; unset, a key gem) |
| `door` | 1 x 3 | Its front tiles go when the player touches it with a key gem of its colour, or a switch, plate or holder opens it; `color=none` takes no key; with `item` set, it takes that card and no gem | `id`, `color` (none), `item` (Needs Card; unset) |
| `zapper` | 1 x 4 | A beam along its area (down a tall one, across a wide one), fatal while lit: on for `on_ticks`, off for `off_ticks`, starting `delay` ticks late; a switch turns it off and on, and with `on=off` it starts off | `id`, `on` (on), `on_ticks` (90), `off_ticks` (90), `delay` (0) |
| `teleport` | | Takes the player to its target teleporter in the same level: Up at it, or touched, as `by` says ([below](#teleporters-in-a-level)); on a map, jumped on ([below](#the-world-map)) | `id`, `target`, `by`: up or touch (up; a level's only: the editor offers it only in a level, and Check names one set on a map) |
| `counter` | | A collection, unseen in play: once the last of the items whose `set` is its `id` is taken (and the enemies, boxes and devices of it beaten, opened and destroyed, [above](#boxes-devices-and-letters)), it works its target, once, shows its message and sounds as a secret area found does ([below](#secrets-made-of-parts)) | `id`, `target`, `text` (Message: none unless set, up to 4096 characters), `count` (Shows Count: off or on; each item taken shows how many are, as "2/5", rising above its points), `secret` (A Secret: off or on; counted with the level's secret areas) |

A switch's, plate's, holder's, collection's, enemy's, box's, device's, word's, spawner's or trigger area's target can be a
bridge, a door, a platform (stopped and started), a zapper, a light or
the level's darkness (each turned off and on, [below](#effects)), a
hidden exit (shown), or, in a game that has them, a scripted event
([above](#scripted-events)). A door or a holder takes one
key gem, and each key gem is one.

A switch a shot works stops the shot, as a wall does, so one can be put
out of reach; one only Up works lets shots by. Each time a switch is
worked it switches its target over, and back the next time. With `ticks`,
it stays on only that long: it blinks meanwhile, quicker in the last
second, and a tick sounds each half second, then each sixth; worked again
while on, its time starts again. A plate counts only the player standing
on the ground and stunned enemies lying there, not the pogo stick's
bounces or enemies walking by; with `ticks`, it blinks and ticks the same
while its time runs, and pressed again meanwhile, its target stays as it
is.

Switching back undoes what the switch did: a bridge's tiles go or come
back, a platform or zapper stops or starts again, a light or the darkness
goes off or on again. A timed switch while
on, and a plate from its press till its time runs out, hold their
target: only the first of them to hold it switches it, so two on one
target don't undo each other, and once the last lets go it goes back as
it was then, whatever a switch without `ticks` did to it meanwhile. A
bridge doesn't bring
its tiles back over the player: it waits till they're out of its area,
so a bridge that starts on, its tiles a wall, makes a timed door. An
opened door can't shut again, so a timed switch, or a plate, opens one
for good; Check says so.

#### Teleporters in a level

A teleporter with `by=up` (the default) works as a door does: Up at it,
standing, takes the player to the teleporter its `target` names; one
with `by=touch` does as the player comes onto it, in the air or not.
The way takes `kWarpTicks`, 40 ticks: the view fades to black over the
first 20, the player standing still with their back to it, is moved to
the target's tile (standing on the bottom of it, as an object stands) at
the 20th, when the view goes straight there, and fades in again over the
last 20; then the player stands, or falls where there's no floor. On the
way nothing harms them, as going in at the exit doesn't, and nothing
they'd touch is touched; enemies, darts and platforms go on meanwhile.

Arriving on one worked by touch, or put on one at the level's start or at
a checkpoint, doesn't send the player on: they step off it first, and
coming back onto it sends them. So two worked by touch, each the other's
target, are a two-way door, and so are two worked by Up. One without a
target is a place to arrive, which goes nowhere; one whose target is
itself, or isn't a teleporter, goes nowhere either, and Check says so.
Enemies and shots pass over teleporters as over nothing.

With two players, either taking one takes both, together and in step,
to the target, so that the view keeps them in it; one out of the level,
dying or going in at the exit stays where they are. A level's teleporter
goes only within its own level: to another level, an exit's Leads To
does that, finishing this one ([the player](#the-player)).

A secret area hides a room behind tiles that look like a wall but are
drawn in front and aren't solid: the engine's hidden dirt and stone
([art.md](art.md)). Its other tiles stay, so its walls and floor can be
in it too, and so can water, which is drawn in front as well. The status window counts the level's secrets found, and the
level's end gives game.ini's `secret_bonus` for each
([front-end.md](front-end.md#finishing)). A breakable wall
([tiles-ini.md](../formats/tiles-ini.md)) can close one off as well.

#### Secrets made of parts

A secret is made of the level's parts: what's hidden, and what shows it.
What's hidden can be a door's room, a bridge's way, a platform that
starts once worked, a light, or a hidden exit, a secret way out; what
shows it can be a switch where it can hardly be seen or reached, one a
shot works from afar, a floor plate a stunned enemy is pushed onto, a key
gem's holder, a boss beaten (its `target`), or a collection.

A collection counts the items whose `set` names it, of any kind (points,
drops, lives, shots, key gems, goal items, power-ups), those the
difficulty played leaves out not counted: once the last is taken it
works its target. So a row of points high in the air can open a door,
five drops spread over the level can show a secret exit, and three key
gems can light a dark room. With Shows Count each item taken shows how
many of the set are; with a message, the last shows it as a sign's is;
with A Secret, it's one of the level's secrets, in the status window and
at the level's end, where it gives game.ini's `secret_bonus` as a secret
area does. One with none of its items in the level, at the difficulty
played, is done as the level starts, without a sound or its message.

A hidden exit is in the level from the start, unseen, and goes where an
exit does: its Leads To can name a level of its own, a secret level, and
its Marks Done a mark a gate on the map needs. Once shown it stays, so a
timed switch or a plate shows it for good, as it opens a door; Check says
so. The editor draws it dimmed, with a "?".

What can't be made of these: a secret that a collection shows only taken
in an order, or within a time; an exit that hides again; a collection
counting enemies beaten (a beaten enemy's `target` works on its own, and
an arena's on the last of its enemies).

### Effects

| Type | Area | What | Properties |
|---|---|---|---|
| `light` | | Lights a dark level round its tile's middle ([lvl.md](../formats/lvl.md#effects)), in a level or a map. The editor shows it as a lantern | `radius` (Reach: pixels, 8 to 256; 48), `id`, `on`: off or on at first (on), `skill` |
| `darkness` | | In a level: while it's on, the level is as dark as its `dark` says; switched off, the whole level is lit, as one that isn't dark. Play doesn't draw it; the editor shows it as a night sky | `id`, `on` (on) |

A light without an `id` is never switched, so it isn't in the world: it's
drawn from the level alone, does nothing to the play, and placing one
changes no level's ticks or saved state; the editor names one as it's
placed, as it does what a switch can work, and a light whose Name is
cleared is one of these. One with an `id` is a thing in
the level, which a switch, plate, holder or enemy turns off and on, as it
does a zapper, timed or not; one with `on=off` lights only once it's
switched on. A darkness works the same way, on the whole level's dark: a
switch by the door of a dark cellar lights it, a timed one lights it only
a while, and one that starts off has a lit level turn dark, its lights
all that's left. With more than one darkness, the level is dark only
while all of them are on. A moving platform with a Lamp carries a light
with it, wherever it goes, lit always, so that the player rides a lamp
through a dark cave; its light, as a light's without a name, is drawn
alone and changes nothing of the platform. A light whose `skill` is above
the difficulty played, named or not, is neither drawn nor switched.

The player's own light is the level's `light=`, beside `dark`
([lvl.md](../formats/lvl.md#effects)); the darkness switched off, every
light goes with the dark, and switched on again, they're back as they were.

### The world map

| Type | Area | What | Properties |
|---|---|---|---|
| `entrance` | | Jump (or shoot, or pogo) on it to play its level; once done, it is marked, and can't be played again unless `replay=yes`; standing on it shows its level's name ([front-end.md](front-end.md#playing)) | `level`, `replay` (no), `id` |
| `gate` | 1 x 1 | Its front tiles go as the map starts, once it has all it needs | `level` (Opened By; unset), `needs` (Also Needs: levels' files and exits' marks, between spaces or commas), `levels_done` (Levels Done: how many levels finished, 0 to 1000; 0), `goals` (Goal Items: how many collected, 0 to 10000; 0), `ability` (Ability: none, swim, pogo or shoot; none) |
| `teleport` | | Jump on it to go to its target teleporter, at once; on a map with wanderers, the player lands a moment out of their reach, blinking, as wherever else the map puts them | `id`, `target` |
| `wanderer` | | Walks the map to and fro along a path; met, it sends the player back, or with a level plays it ([below](#wanderers-and-blockers)) | `dir` (Moving: any of eight directions or stop; right), `speed` (units a tick, 0 to 64: 0 stands; 8), `level` (Plays Level; unset) |
| `blocker` | | Stands on its tile in the way, a wall to the player, until it has all it needs, as a gate's are ([below](#wanderers-and-blockers)) | `level` (Leaves After; unset), `needs`, `levels_done`, `goals`, `ability`, as a gate's; `text` (Message: shown at a jump touching it, on any side; none unless set, up to 4096 characters) |

A gate needs each of the names in its Opened By and Also Needs finished,
at least its Levels Done of levels finished, at least its Goal Items
collected, and its Ability had ([abilities](#abilities)), all together;
one that needs nothing stays shut. One that needs an ability alone opens
on it: a river crossed once the player can swim, a cliff climbed once
they have the pogo stick. The levels
finished count only levels, not exits' marks. A mark is a name the game
can keep: up to 64 letters, digits, `-`, `_` and `.`, not ending `.lvl`
(in any case), so it's never taken for a level. So a level with two
exits can open two ways on the map: its plain exit marks only the level
done, and a hidden one with `mark=secret-way` opens a gate that needs
`secret-way` too. An exit with Leads To set can go straight to a secret
level, or on to another map; with Arrive At, the player comes back
beside the way the exit opened rather than where they went in. Marks are
kept in a saved game with the levels finished
([sav.md](../formats/sav.md)).

#### Wanderers and blockers

A wanderer walks the map at its `speed`, a sixteenth of a pixel a unit
(the player walks it at 20), from tile middle to tile middle along its
`dir`. At each tile's middle it takes the way of an arrow there, as a
platform does; then, with a solid tile ahead (any of its sides solid, a
gate still shut among them, or the map's edge), it turns back, and walled
in both ways it stands. So it keeps to a path: to and fro between two
walls, or round a loop of arrows. A `stop` arrow, or a speed of 0, stands
it on its tile for good. It walks over entrances, signs and teleporters
as over nothing.

Met, the feet of the walker on the map touching it:

- **One without a level** sends the player back to the last entrance they
  stood on, done or not, or the teleporter they last came out of, or,
  with neither yet, where they came onto the map: its start, where a game
  saved there was standing, the entrance of the level they came back
  from, or an exit's Arrive At. A teleporter's sound plays.
- **One with a level** plays it, as an entrance does; once the level is
  done, the wanderer isn't there. A life lost there, the player is back on
  the map where they met it.

Each time the player is put on a map with wanderers (as it starts, sent
back, or back from a level) they're out of the wanderers' reach for
`kRespawnSafeTicks`, 90 ticks, blinking as after a lost life, so that
one walking by isn't met again at once. Nothing else harms them: the
map has no lives to lose. A wanderer starts at its own tile each time
the map is shown, as gates are worked out afresh; only a game saved on
the map keeps where they are ([sav.md](../formats/sav.md#a-saved-game)).

A blocker stands in the way as a wall does, to the player's feet alone:
it opens, as the map starts, on what a gate opens on, and is then not
there, so that what's in the way is someone rather than a wall of tiles,
and needs no tiles of its own. A jump touching it, on any side, shows its
Message, as a sign's, or bumps without one: "Come back once you can
swim." A player put where one stands walks out of it. One that needs
nothing never goes, as a gate that needs nothing never opens.

The guarded way that a level opens is a gate's or a blocker's; a
wanderer with a level is a level in the way that moves, and once it's
beaten it's gone, where an entrance stays.

### Two players

In a two-player game ([front-end.md](front-end.md#two-players)) every
object works for either player, as for one:

- **Enemies** go for the nearer of the two: nearer by how far across
  and up and down together, in the world's units, the first player on a
  tie, and never one who's out or falling. So a charger charges, a
  hopper turns, a flyer drifts, a dropper drops and a game's enemy aims
  and shoots at whichever is nearer; either can be hurt by one, and
  either can bounce on one with the pogo stick.
- **Items, key gems and goal items** are the two's: one picked up by
  either counts for both, and a key gem either holds opens a door or
  fills a holder the other is at.
- **Switches** work for either pressing up, **plates** stay down while
  either stands on them (or a stunned enemy lies on them), and a bridge
  coming back waits till neither is in its way.
- **Platforms** carry both, each as one player alone; a falling
  platform sinks while either stands on it, and stops at the higher
  ground under either.
- **Power-ups** give their ability to both; a **teleporter** in a level
  taken by either takes both ([above](#teleporters-in-a-level)).
- **On a world map** the two walk as one, either steering, so a wanderer
  meets and a blocker stops them both together.
- **Checkpoints** are lit by either, and bring back one who's out
  ([front-end.md](front-end.md#two-players)); **secret areas** are found
  by either; the **exit** gone in at by either finishes the level.
- **Bosses' arenas**, enemies with one target, work on the last of them
  stunned, by whichever player's shot.

### Checking a game

The editor's Check, and `reluva-tool platformer check`, read the whole
game: game.ini, and each level in `levels/` named so the game can use it,
with `.lvl` in any case (the editor checks the level open, and game.ini,
as they are in it, saved or not). A level is known by its file's name in
any case, as the game finds it, in game.ini's `start`, a `next`, an
entrance's `level` and an exit's `to`. They say what the game would play
around, and what would keep it from being finished. In a level:

- no Player Start or more than one, two objects with one name, a type
  the engine hasn't, an object of a map in a level or of a level in a map;
- a Game's Enemy with no `kind`, or one whose `kind` game.ini doesn't
  make (and the nearest it does, one or two letters off), which isn't in
  the level; and one whose type is never stunned that sets `shots`,
  `points`, `stomp`, `boss`, `target` or `set`, which do nothing (a target it
  shares with others is never worked, as it's never beaten);
- a target that isn't there or isn't set (an enemy's may be unset), a switch, plate, holder,
  collection or enemy whose target isn't something it can switch, and a
  timed switch or a plate whose target is a door, which opens for good,
  or a hidden exit, which is shown for good;
- an item whose Collection isn't a collection, so taking it counts for
  nothing; a collection none of whose items are in the level, done as it
  starts; one with no target, no message and not a secret, which does
  nothing; and a hidden exit nothing shows;
- a level that isn't in the game (the level's `next` among them), and a
  level with no exit;
- a value a property can't have (and what the game uses instead), a
  property set where it does nothing (a teleporter's Worked By on a
  map, where it's taken by a jump; the editor offers it only in a
  level), and two goal items on one tile;
- a door that nothing in its level opens: no switch, plate, holder,
  collection or enemy works it, and it takes no key (`color=none`) or the level has no key
  gem of its colour; and a holder of a colour the level has no gem of.
  A door or holder that asks for a card isn't one of these, as its card
  may be carried in from another level;
- an Item to Carry with no item, or one game.ini doesn't make (and the
  nearest it does), which isn't in the level; a door or holder whose
  card game.ini doesn't make, or whose item isn't a card, so it never
  opens;
  Key gems aren't carried from level to level, so only the door's own
  level counts; a gem counts whatever its difficulty;
- a door, bridge or gate with no front tiles in its area, which opening
  or switching leaves as it was;
- a gate or a blocker that needs nothing, so never opens or leaves, and
  one that needs a name that is neither a level of the game nor a mark;
  an exit whose Marks Done can't be a mark;
- a light, a darkness or a moving platform's Lamp in a level that isn't
  dark, which does nothing; a light off at first that nothing switches
  on, which never lights; and a darkness nothing switches, so that the
  level stays as it starts;
- a teleporter whose target is itself, or isn't a teleporter (one whose
  target isn't there, as any link); in a level or a map;
- by the game's tile settings, a Player Start, a Checkpoint, or a
  teleporter another takes the player to, with solid tiles where the
  player standing there would be (5 pixels either side of the tile's
  middle and 22 up from its foot, a checkpoint's foot that of its lower
  tile): a ceiling or a wall the player would start, come back or arrive
  in. A tile solid only on top, a ledge, is no problem, nor a slope; on
  a map the walker is 8 pixels high, and any solid tile counts. An Item
  Box there is a wall too, at whatever Skill it's placed;
- an Item Box over a tile solid at its sides or below, a wall, which is
  still there once the box is opened, with what it held inside it;
- music or a backdrop that isn't in `music/` or the game's folder;
- a gate or a blocker that needs a world map: a map has no exit, so it's
  never done, and the gate stays shut. An entrance to a map is no
  problem: it goes from map to map, and is never marked done;
- a gate or a blocker that needs a mark no exit makes, more levels done
  than the game has, or more goal items than its levels have; a
  wanderer's level that isn't in the game;
- abilities ([above](#abilities)): a gate or a blocker that needs one the game
  doesn't start with and no level's power-up gives, so it never opens; a
  switch worked by a shot alone in a game that doesn't start with
  shooting and where no power-up gives it; and a power-up of one the game
  starts with, which the player always has, so it's never in its level;
- boxes, devices and words ([above](#boxes-devices-and-letters)): one
  in a game whose `objects` hasn't it, which isn't in the level; a box's
  pickup property a value it can't have, said as that pickup's ("The
  Item Box at 7,11's Points can't have Points \"300\""); a box holding
  nothing that works no target, is in no Collection and stays once
  opened (one that breaks opens the way); a box or a
  device opened or harmed only by a shot or the pogo stick in a game
  that neither starts with it nor gives it, or only by a bomb in one
  with no bomb item; a box holding a power-up of an ability the game
  starts with; a word with no letters, or longer than 16, or no Name; a
  letter of the word that no Bonus Letter is, or that two are, which
  are then both needed; letters of one word at different Skills; a
  letter with no Word, one whose Word isn't a Bonus Word, and one past
  its word's end, which aren't in the level; an enemy, box or device
  whose Collection isn't one, and a guard or shooter in one, which is
  never beaten and so isn't counted;
- scripted events ([above](#scripted-events)): one in a game whose
  `objects` hasn't it, which isn't in the level; a trigger area with no
  target; a spawner off that nothing works, one with no end (`count` 0)
  or of guards that has a target, which is never worked, and one whose
  type is neither the engine's enemy nor one of game.ini's (and the
  nearest name); a screen shake nothing works; a rising liquid that
  starts empty and still and that nothing works; a crusher that waits to
  be worked and that nothing works, one with front tiles in its area, and
  one with tiles right under it, which may leave it no room to drop; an
  auto-scroll whose area is no longer than the view along its way, so
  it goes nowhere, and one off that nothing works;
- crates and ropes ([above](#crates-and-ropes)): one in a game whose
  `objects` hasn't it, which isn't in the level; a crate in a solid
  tile, and one with walls or Item Boxes at both sides where it comes
  to rest, falling from where it's placed onto a tile's top, a ladder's,
  a box or a crate, which can't be pushed; a rope hanging into a wall, where nobody can hold it; a start,
  checkpoint or teleporter arrived at with a crate where the player
  stands;
- an exit whose Arrive At names nothing on the map it goes to (its Leads
  To when that's a map; else any map the level is played from: one with
  an entrance or a wanderer that plays it, or that plays a level whose
  exit's Leads To leads on to it),
  or that leads to a level, where there's nowhere to arrive.

In the game as a whole:

- the start level, or game.ini's title or map music, isn't there;
- an enemy type's part that does nothing as the type is, a key it
  doesn't know (and the part it's nearest), and a type that neither
  harms the player, nor shoots, nor can be stunned
  ([game-ini.md](../formats/game-ini.md#enemy-types)); and a boss's
  parts that can't be as they are: a pattern's step it doesn't know, a
  hop that never leaves the ground, a phase at more shots than it takes
  or naming a type game.ini doesn't make, a summon or a carried type
  that isn't there or that carries or drops, a weak spot outside its
  body, a pattern of only shoot and summon steps, which fires every tick
  ([game-ini.md](../formats/game-ini.md#bosses));
- an item's part that does nothing for its use, a key it doesn't know
  (and the nearest), and a pickup that gives more than its most; a
  `heal` item, or a bomb's `self_damage`, in a game without health,
  where healing does nothing and the blast kills; a door or holder
  asking for a card that no Item to Carry in any of the game's levels
  gives;
- `goal_count` is more than the goal items of all the levels together;
- in a game with a world map (one reached from the start level, by
  `next`, a map's entrances or exits' `to`), a level finished goes back
  to the map, so
  only a level with `final=1` (the editor's Wins Game) or `goal_count`'s
  goal items win it: with neither, nothing does;
- in a game without one, each level reached from the start that has no
  `next`, no `final=1` and an exit with no `to` (or no exit): finished
  by it, it ends the game with "Well done", not `ending.txt`
  ([front-end.md](front-end.md#finishing));
- the files in `levels/`, `music/` and the game's folder named so the
  game can't use them ([lvl.md](../formats/lvl.md#overview)), and a level
  that can't be read;
- the editor's stamps ([stamp.md](../formats/stamp.md)): one that can't
  be read, one with tiles past the game's `tiles.png`, which can't be
  pasted, one with an object of a type the engine doesn't know, and a
  `.txt` in `stamps/` named so that it isn't listed;
- the art and sounds the engine passes over: a frame in sprites.ini the
  engine never draws ([sprites-ini.md](../formats/sprites-ini.md)); a
  game's own enemy type that names its `sprite` but whose `0` frame
  sprites.ini hasn't, so it's drawn as its look, and one with its own
  frames but no `.stun` that can be stunned, so it's shown stunned as
  its `0`; a file
  in `sounds/` that isn't a kind the engine plays, isn't named as one of
  the engine's sounds, is passed over for another of its name, or can't
  be played ([sound.md](sound.md)), and a file in `music/` that isn't a
  kind the engine plays or can't be read as its kind; a line of
  `speaker.txt` that isn't `<sound>=<steps>`, names no sound, gives one
  given already, or has steps that can't be played
  ([sound.md](sound.md#a-games-own-speaker-sounds)). A name one or two
  letters from one the engine knows, and nearer it than any other, is
  given: "(jump.wav?)";
- a tile group's rule that uses a letter the group doesn't say what it
  asks, a letter it never uses, a letter for a group that isn't there,
  and a rule never used because one before
  it fits wherever it does ([tiles-ini.md](../formats/tiles-ini.md#groups));
- a line of `story.txt` or `ending.txt` the game can't follow (a line
  of motion so shown as text), a picture either names that isn't in the
  game's folder or can't be read, and a sprite frame, a sound or music a
  page's motion names that the game hasn't, each by its line: "ending.txt: line 1: the picture gone.png isn't in
  the game's folder"
  ([game-ini.md](../formats/game-ini.md#story-and-ending)). In the
  editor, Check looks at the texts as they're being edited, not as
  saved;
- the translations of the engine's words in `lang/`
  ([lang.md](../formats/lang.md#behaviour)): a file that can't be read, a
  line left out (a key the engine hasn't, and the nearest it has; the
  wrong placeholders), a file named so that it isn't used, words with
  characters the font hasn't, and words too long for their place.

In a game of episodes ([game-ini.md](../formats/game-ini.md#episodes))
each episode's folder is checked as a game of its own, with game.ini as
that episode has it: its start, its goal count, its abilities and its
levels' links in its folder. A problem of one episode's is said after
its id, "episode peaks, cliffs.lvl: It has no Exit Door"; one that
every episode says alike, of the game's own files, is said once, as
the game's; a folder two episodes share has its levels' problems said
once, of the first. Then, for the episodes themselves: a `needs` that
is no episode, the episode itself, or a round of episodes that need
each other, so that it can never be played; a `needs` in a game of
one episode, which does nothing, as New Game starts it without the
menu; a `levels` folder that
isn't there; and a picture, a story or an ending that isn't in the
game's folder, said once each, its story and ending also checked as
`story.txt` is.

`reluva-tool platformer check` says after them how many sprite frames and
sounds are the game's own, of how many the engine has.

## In Reluva

The types and their properties are `objectSpecs()` (`src/engines/platformer/game/objects.cpp`),
which the editor's panels are made from; `World::spawn` turns each into
what moves in play, and `World::tickActor` moves it
(`src/engines/platformer/game/actors.cpp`): a game's own enemy by
`tickGameEnemy`, from the same part functions as the engine's seven
(`hopPart`, `flyPart`, `chargePart`, `dropPart`, `fireDart`), each
built-in enemy calling them with its own numbers, so that it moves as
it did before there were parts. Check is `checkLevel` for a
level, `checkGame` for a game's levels and game.ini, and
`checkGameFolder` for a game's folder, which the editor and
`reluva-tool platformer check` both use, adding each level's
`roomProblems`, which need the game's tiles (`src/engines/platformer/game/objects.cpp`);
a property's `PropSpec::where` says where it does anything, `propHere` asking it,
with `mediaProblems` for the art and sounds
(`src/engines/platformer/render/view.cpp`, `src/engines/platformer/audio/sound.cpp`).
The abilities are `Ability` bits (`src/engines/platformer/formats/project.h`),
carried in `Carried::abilities` and asked by `World::can`; a level's
teleporter is `World::startWarp` and `tickWarp`
(`src/engines/platformer/game/player.cpp`), the player in
`PlayerState::kWarp`, with its fade drawn by `drawWorld` and the view's
jump made by `Camera::follow` on `World::warpedNow`. A map's wanderers
are `World::tickWanderer` (`actors.cpp`), met by `World::meetWanderers`
and blockers walked into by `World::stopAtBlockers` (`player.cpp`); a
named light and a darkness are `ActorType::kLight` and `kDarkness`, whose
`on` the switches' `work` turns, asked by `World::dark` and drawn by
`worldLights` (`src/engines/platformer/render/view.cpp`), the editor's
from `objectLights` (`src/engines/platformer/render/effects.cpp`). A
collection is `ActorType::kCounter`, its items' `Actor::target` its
`id`, counted by `World::countSet` and done by `World::finishSet`; a
hidden exit is a `kExit` whose `on` says so, shown by `work`. A boss's
pattern is `World::tickPattern` and `beginStep`, its phases
`enemyPhase` (`src/engines/platformer/formats/project.cpp`) and
`World::enterPhase`, what it carries `World::attach` and `tickCarried`,
and its weak spot `World::onWeakSpot`, asked by `hitEnemy`.
Health is `Player::health`, `World::fullHealth` and `healthAt`
(`src/engines/platformer/formats/project.cpp`), a hit `World::harm`
(`player.cpp`); the weapons are `Weapon`, the ones had and their shots
in `Carried::weapons` and `weaponAmmo`, fired by `World::shoot` and
switched by `World::nextWeapon`; a boost is `Player::boost` and
`boostTicks`, asked by `World::walkSpeed`, `jumpSpeed` and
`pointsBoosted`. The items are `ItemType` (`project.h`), carried in
`Carried::items` and chosen in `Carried::item`, used by `World::useItem`
and chosen by `World::nextItem` (`player.cpp`); a bomb is
`ActorType::kBomb`, its fuse `World::tickBomb` and its blast
`World::blowUp`, which leaves a `kBlast` to be drawn (`actors.cpp`); a
card is spent by `World::spendCard`, from `touch`. `objectOffered` says which objects a game's editor offers.
A box is `ActorType::kBox`, its pickup the actor after it, waiting as
`ItemState::kItemInBox`; a shut box is a wall by `World::placeBlocks`,
asked by `tileAt`, hit by `World::hitBox` (a shot, a blast) and
`bumpBox` (the head, the pogo stick), opened by `openBox`
(`src/engines/platformer/game/boxes.cpp`); `boxContents`
(`objects.cpp`) is the pickup it holds, as an object. A device is
`kDevice`, hit by `World::hitDevice`. A word is `kWord`, its letters
items of `ItemKind::kLetter`, taken by `World::takeLetter`, and what's
taken `World::lettersTaken`, which `drawWordStrip`
(`src/engines/platformer/render/view.cpp`) shows. An enemy's
Collection is its `Actor::text`, a box's and a device's too; `inSet`
asks whether one still counts, and `countSet` counts it. The scripted
events are `ActorType::kTrigger` to `kScroll`, ticked and worked in
`src/engines/platformer/game/events.cpp`: `World::workEvent` and
`releaseEvent` are what `work` and `release` do to them; a crusher's
sides are walls in `World::moveAcross` and `moveUp`, its top a floor as
a platform's in `floorBetween`; a liquid's top is read by
`World::liquidAt` and `lavaIn`; an auto-scroll's view is
`World::scrollView`, which `Camera::follow` keeps to and `holdInView`
keeps the players in; crates and ropes are `ActorType::kCrate` and
`kRope`, in `src/engines/platformer/game/climbing.cpp`: a crate is in
`World`'s `_solids` with the crushers, so `moveAcross`, `moveUp`, the
shots and `crusherIn` see it, and in `_platforms`, so `floorBetween`
does; `World::pushCrate` and `moveCrate` push it, `tickCrate` drops it;
`tickRopeActor` swings a rope, `ropeClear` keeps those on it out of
walls, and `ropePoint` is where along it is; a shake's strength is `World::shake`, drawn by
`shakeOffset` (`view.cpp`).
Each keeps what changes in play in the actor's own fields, as the
other objects do, so a level saved part way has it with nothing new in
the state ([sav.md](../formats/sav.md#level-state)), and a game without
them saves as it did.

## Sources and checks

- **Where the facts come from:** the engine's own design. Abilities and
  teleporters in a level are ideas of the genre, things found that let
  the player go where they couldn't and doors between two places, made
  here from the engine's own parts; how each works was decided for this
  engine: what's lost without an ability (drowning, as the genre's water
  often is to one who can't swim, rather than water as a wall, which a
  side view can't show and would leave the player standing on it); the
  power-up kept as goal items are, so that a life lost undoes it as it
  undoes the rest of the level; a teleporter's way as long as the
  screens' own fades and dark in its middle, so that the view's jump to
  the target doesn't show; and both of two players taken, as the exit
  finishes the level for both. Things on the map that move and stand in
  the way, and lights that are switched, are ideas of the genre too, its
  maps' roaming creatures and guards and its dark rooms with a switch by
  the door; how each works was decided here, to fit the engine's map and
  its parts: a wanderer on the map's tiles and arrows, as a platform is
  in a level, so it needs nothing new to be laid out; sent back rather
  than harmed, as the map has no lives and nothing else on it harms, and
  to the last entrance as the place the player last chose; a wanderer
  with a level gone once it's beaten, as an entrance is marked; a
  blocker with a gate's needs, rather than needs of its own, so one rule
  opens both; a wanderer's place kept only in a saved game, and the
  moment out of reach, so that the map is never a trap. A light is in
  the world only once it can be switched, and a platform's lamp not at
  all, so that every level made before plays, and saves, as it did.
  Collect-all secrets, secret exits and bosses with patterns, phases and
  parts shot off on their own are ideas of the genre as well; none is
  any game's, and how each works was decided here: a collection as an
  object of its own that items name, rather than a property of the
  thing it opens, so one collection can work any target and Check can
  find one with no items; its target worked once and kept so, as a
  holder's is; one done before play quietly, so a difficulty that leaves
  its items out leaves its way open; a hidden exit shown for good, as a
  door opens, since an exit that comes and goes could leave the player
  pressing Up at nothing. Each new part is in a level's or a game's
  state only once a level or game.ini has it, so the levels and saved
  games made before play, and save, as they did.
  Health, more weapons and timed boosts are ideas of the genre's other
  games of the time, not of the one-hit games the engine began from; none
  is any game's, and how each works was decided here. Every one is
  off unless game.ini turns it on, and each field they add to a level's
  state or a saved game is written only when it isn't its default, so a
  game that has none plays, saves and replays its demos as before.
  Health: a level's, whole at each level's start, as a life is the
  game's; the hit's throw and its moment out of reach together, so that
  a player isn't hit again before they can move off, using the moment
  after a lost life rather than a second one; hazard tiles out of reach
  in it too, and so in the moment after a lost life, as a player standing
  in spikes would otherwise lose it all in a few ticks (a one-hit game's
  hazard tiles still kill after a lost life, as before); falling out and drowning
  still fatal, since there's nothing to be thrown back from. Damage by
  what hits, the enemy's type its own, so a game can have weak and
  strong enemies. Weapons: the blaster kept as the weapon of every game,
  so the engine's ammo and pickups still mean what they did; a new
  weapon put in hand, as a player picking one up wants to try it; the
  blaster back when one runs dry, so a press of shoot always does
  something; shared between two as ammo is, each with their own in
  hand. Weapon looks are the engine's frames, which a game can repaint
  in its own `sprites.png`; weapons have no frames by name of their
  own, a choice that keeps a game's sprites.ini to the names the engine
  knows. Boosts: one at a time, so that two never need sorting out;
  lost with a life, as a checkpoint brings the level back as it was;
  invincibility stunning what's touched, rather than going through it,
  as a hit is how the engine's enemies are beaten; double points while
  either player has it, as the score is shared, and only for what's
  scored in play: the level's end bonus is for how it was played, which
  a boost picked up near the exit shouldn't double.
  Items carried and used when the player chooses are an idea of the
  genre's other games too; none is any game's, and how each works was
  decided here, off unless game.ini makes one. Two controls, use and
  next, rather than a menu, so play never stops for it, as the weapon
  control goes round. A card used by touch, as a key gem is, rather
  than by Use, so the door a player walks into opens as a locked door
  does; only an item whose use is `card` opens one, so a bomb is never
  spent by walking into a door. A pickup at the most left in the level,
  as a player coming back for it later wants it there. A bomb harmless
  to the players by default, so a game chooses to make it a danger; its
  blast through walls, so it breaks the wall it's put by; a tile kind
  only bombs break, so a level can have walls a shot can't open; its
  sounds once a blast, as ten bricks breaking at once is one sound to
  hear. Shared between two, each with their own chosen, as weapons are.
  Looks by use, the engine's frames, as weapons have, so the items need
  no names in sprites.ini.
  Item boxes, machines to destroy and letters that spell a word are
  ideas of the genre's other games too; none is any game's, and the
  names, numbers and rules here were decided for this engine. Each is
  off unless game.ini's `objects` names it, so the editor's list and
  every game made before stay as they were. A box's pickup is the
  pickup objects the engine has, with their own properties, rather
  than a list of its own, so anything a level can lie about a box can
  hold, and Check says the same of it; made at the level's start, so a
  level's state and the goal and key counts have it from the first
  tick. A box is a tile of wall while shut rather than a platform, so
  the player's physics needs nothing new; the ways to open it are the
  player's ways to hit what's above, below and ahead, with a bomb's
  blast, each chosen by the box, so a level can ask for a pogo stick or
  a bomb. The pickup hops by a fixed speed and falls as a pickup does,
  so it's the same in a demo every time. A device is a thing to shoot
  as an enemy is, and counts as one; harmless to touch by default, as
  a machine a level asks the player to destroy needn't be another
  danger. A word's letters must be taken in order, the first to the
  last, so a level can be laid out to read; taken out of order they
  still score, as an item does, so no letter is a trap. The bonus is
  given at once, not in the level's tally, as a word is spelt in play.
  Collections counting enemies, boxes and devices let one object stand
  for "beat them all", rather than a property of each; an enemy's
  Collection is any game's, as an enemy's target is.
  The scripted events (trigger areas, enemies brought in waves, the
  screen shaking, water or lava rising, crushing blocks and a view that
  moves on its own) are the genre's too; none is any game's, and the
  names, numbers and rules were decided for this engine. Each is worked
  as a switch's target is, so the mechanisms a level has already can set
  them off, and the trigger area adds the one way that was missing, a
  place reached. A rising liquid is a top the play reads, not tiles
  rewritten, so that it moves a unit at a time, is drawn smoothly, keeps
  the level's tiles as they were for a saved level's state, and can go
  back down; a crusher is a solid of its own rather than a platform, as
  it must stop the player from every side, and drops onto tiles alone,
  so that what's under it is found the same way the player's floor is.
  Being crushed takes a life whatever health is left: a knock-back
  needs somewhere to go. Crates and swinging ropes are ideas of the
  genre; how they work was decided here. A crate joins the crushers'
  solids, not a system of its own, so that every check that sees a
  crusher sees it. It's pushed one at a time, so that a row of crates
  is a wall a puzzle can use; it isn't pushed into a player or enemy,
  as pushing them would need every mover to be pushable; it sinks,
  since floating would need buoyancy for one thing alone; and it's
  broken by a crusher rather than jamming it, as a jammed crusher would
  need its round to stop part way. A rope is a pendulum in whole
  numbers, its sine from a table worked out once with `maths::sin`, so
  that it swings the same on every system; its angle in 1048576ths of
  a turn, fine enough that a slow swing still slows. An auto-scroll's view is the narrowest
  screen's, as two players' distances are, so that its play doesn't
  depend on the screen's shape; its edges kill only by crushing, as in
  the genre, and its start follows the player, so a checkpoint inside it
  works. A shake is the picture's alone, never the camera's place or the
  play, so it can be turned off as a comfort setting and demos stay the
  same; it eases off rather than stopping dead.
  God Mode lets a maker watch an event through: what would crush them
  stops or passes instead, rather than putting them back, so the event
  can be seen to its end.
- **How it was checked:** `platformer.unit.objectives` checks game.ini's
  `objects` read and written; a box a wall, opened by the head, a shot,
  the pogo stick and a bomb's blast, knocking at another way, of three
  hits, breaking and staying; its pickup hopping out, landing on the
  floor or the crate the same each time, taken, with its own `value`,
  `amount` and `color`; a level saved mid-hop and mid-hits played on the
  same, the box gone once loaded; a device's hits, points, sounds and
  target, one only a bomb harms, and one that harms; a collection of an
  enemy, a box and a device, and of an enemy fallen out; a word spelt in
  order (its bonus, life, target and sound), out of order (points
  alone), saved part way, and letters past its end or of no word; a word
  of small and accented letters, spelt by its characters in capitals;
  boxes and letters the difficulty leaves out, and a word with none of
  its letters there; two boxes on one tile; a game's enemy never
  stunned and a guard left out of a collection; two players; a game without
  them placing none, and a game with them playing a level without them
  as one without; the art, the word strip and the world drawn; Check's
  problems, an empty box that breaks not one of them, a box at the
  player's start and one over a solid tile; and the editor's
  Objects page and a box's pickup changed.
  `platformer.unit.events` checks the events' names in game.ini; a
  trigger once and each time, with two players and left out at a
  difficulty; a spawner's ticks between, most at once, enemies shot
  down and its target, off till worked, waiting for a player near, a
  game's type and an unknown one; a shake's strength tick by tick and
  the play the same with it; water rising tick by tick and stopping,
  swum, drowned in, and in God Mode not; lava worked up, lowered and
  hurting with and without health; a crusher's round tick by tick, its
  side a wall, the player crushed, God Mode stopping it and No-Clip
  through it, a rider carried and enemies crushed and beaten, and one
  dropping once each time; an auto-scroll pushing the player on, its
  view and the camera's on a narrow and a wide screen, its end, a player
  crushed against a wall, God Mode left behind, two players, its leading
  edge, a checkpoint and a trigger beginning it; a plate holding a liquid
  and letting it go back; each saved part way and played on the same;
  the art; a game without them as one without; Check's problems; and the
  editor's Objects page. The engine test's `screen shake` checks Options'
  item, only in a game with shakes, kept in settings.ini, and the picture
  moved and the play not.
  `platformer.unit.climbing` checks crates and ropes: `crate` and `rope`
  in game.ini; a crate pushed at `push` tick by tick, the player after
  it, stopped by a wall and by a crate beyond it, a stack pushed by its
  lowest, carried by a conveyor, falling into a pit and saved as it
  falls, stood on and not dropped through, holding a floor plate down,
  broken by a crusher, and by one coming down on it on a player's head
  without ever being in the player, lifted by a rising crusher with a
  crate stacked on it and with a player on it crushed against a ceiling,
  neither held up nor stopped by No-Clip's player, turning a walker,
  stopping a shot; both players
  pushing it at twice the speed; a rope taken hold of in a jump, swung
  higher held its way, let go of with its speed, coming to rest alone,
  stopped by a wall with the player never in it, saved mid-swing, and
  let go of just over the floor with the next jump steered at once;
  Check's problems, a crate walled in only where it's placed, in the
  air, not one; the art; a game without them as one without; and
  the editor's Objects page.
  `platformer.unit.abilities` checks the names
  read and written, game.ini's and a saved game's `abilities`, drowning
  without swim and swimming with it, the pogo stick and shooting with
  and without, a power-up taken (its message, the tally's items) and one
  had already not there, a level saved with one, gates that need one on
  a map, and Check's problems; `platformer.unit.teleport` checks Up and
  touch, arriving and stepping off, a teleporter going nowhere, nothing
  harming the player on the way, two players taken together in step
  whichever takes it, enemies passing over, a level saved on the way,
  a map's teleporters as before, the view dark at the half and following
  at once, and Check's problems, a Worked By on a map among them, and
  its `room` case a start, checkpoint and teleporter arrived at with a
  ceiling or wall where the player would be, at the player's own size,
  in a level and on a map; the engine test's `abilities` plays a
  game that starts without swimming through a power-up, its message, the
  status window, the next level and a saved game.
  `platformer.unit.wanderers` checks a wanderer's walk between walls,
  standing walled in and at speed 0, a speed past 64 held to it, a loop
  of arrows and a stop arrow,
  sending back to where the player came on and to an entrance stood on,
  the moment out of reach, given too by a map's teleporter only on a map
  with wanderers, a level played and gone once done, a blocker
  stopping the player across and from above, its message and bump, gone
  on its needs, one needing nothing staying, the two players walking as
  one, the map's state saved and played on the same, and Check's
  problems; `platformer.unit.lights` checks a darkness switched, timed
  and starting off, a dark level drawn with it off as the same level lit,
  a named light switched and off at first, a light without a name not in
  the world, a platform's lamp moving with it, a Lamp, a Reach and a
  platform's speed past their ranges held to them, lights the difficulty
  leaves out not drawn nor switched, named or not, both saved in a level's
  state, and Check's problems; the engine test's `map wanderers` plays
  a wanderer's level from the map, finds it gone after, and saves on the
  map and goes on with the wanderers where they were.
  `platformer.unit.episodes` (check) checks a game of three episodes,
  one problem each of a level, the start, the goal count, the folder and
  the picture and story after their episodes, the game's music once,
  the open level in its own episode's folder alone, a folder two share
  said once, a game of one episode as before, and a new game of three
  with nothing to say; its episode project case names a `needs` of none,
  of itself and of a round.
  `platformer.unit.twoplayers` checks a charger
  going for the nearer of two, the first on a tie and never one who's
  out, an exit gone in at by the second finishing the level, a key gem
  picked up by one opening a door at the other, and the lives as
  [front-end.md](front-end.md#two-players) says.
  `platformer.unit.gameplay` checks each type in
  a level built for it, enemies' points, targets and arenas, the health
  bar, secret areas and each difficulty's settings among them; `platformer.unit.formats` checks that the
  sample passes Check, and each of Check's problems in a level or a game
  built to have it; `platformer.unit.worldmap` checks gates' needs, exits'
  marks and arrivals, and what Check says of them;
  `platformer.unit.enemies` checks the game's own enemy types: each
  move and part in a level built for it, parts together, each
  built-in's numbers as a type of its own moving tick for tick as the
  built-in does, overrides by the object, a level saved mid-play and
  played on the same, Check's problems, and drawing with and without
  the game's frames; and enemies on springs and in water, each kind as
  [physics.md](physics.md#sources-and-checks) says.
  `platformer.unit.secrets` checks a collection opening a door once its
  last item is taken, not before, with its message and sound; items of
  no set or another not counted; the count shown; items the difficulty
  leaves out not counted, and one with none done quietly; a secret
  collection in the tally and its bonus; a hidden exit not drawn nor
  gone in at, shown by a timed switch for good, and by a collection;
  a level saved part way played on the same; and Check's problems.
  `platformer.unit.bosses` checks a boss's keys read and written, out of
  range refused, patterns and carried types read; a pattern played tick
  by tick, saved part way and played on the same; summoning up to its
  most, and what it summoned falling stunned as it's beaten; phases by the shots left and placed in one; a weak spot hit
  and missed, and mirrored; what it carries placed, turned, shot off
  for its points, guarding the boss and left stunned, and one with
  phases kept on it as it's shot; drawn at its scale and as its phase,
  one carried as its own type; Check's problems and a boss with none; and the
  editor's Boss page. The engine test's `secret way` plays a level whose
  collection shows a hidden exit, gone in at, counted at the level's
  end, and saved part way; `boss fight` saves a fight with what the
  boss summoned and goes on with it as it was.
  `platformer.unit.health` checks game.ini's health, weapons and boosts
  read and written, none written for a game without them, and each
  difficulty's health; an enemy's hit taking one, the throw away from it
  steering nothing, the moment out of reach, and the last hit killing,
  where without health the first does; an enemy type's damage and the
  hazards', a spike's hit and a fall out of the level that kills
  whatever's left; health back and Health Ups to max_health; two
  players' health and a level saved mid-hit played on the same; a game
  without any of it saving none of their fields, its blaster as ever;
  a weapon picked up, in hand, three shots fanned out, switched to the
  blaster and back, and the blaster back when it's empty; one fired held,
  tick by tick, that never runs out; each boost, the speed's saved and
  ending, the jump's higher, invincibility stunning a walker and double
  points; a saved game's weapons and Health Ups; Check's problems and the
  objects a game offers; the art, the status bar's hearts and boost, a
  demo's weapon presses, and the editor's three pages.
  `platformer.unit.items` checks game.ini's items read and written,
  none for a game without them, and the values refused; a bomb put down
  tick by tick, its fuse to the last tick and its blast breaking the
  breakable and blast tiles in reach and not those past it, stunning the
  enemy in reach and not one far off, working a shot's switch and not
  an Up one, opening its door, each sound once, harmless to the player
  on it; a blast tile a shot doesn't break; a bomb thrown, landing and
  turned by a wall; the blast's harm with health, killing without, and
  a player who ran from it safe; a card opening a door and a holder and
  spent, a kept card opening two, a gem not opening a card's door, and
  a door asking for a bomb staying shut; pickups and their most, the
  pickup left, Use and Next Item, a bump for none, heal and boost used;
  a level saved mid-fuse played on the same, a bomb of no item refused,
  and a saved game's items by name; two players sharing and choosing
  their own; a game without items, Use and Next pressed changing
  nothing in its world; Check's problems; a demo's I and N; the art;
  the status bar's box; and the editor's Items page. The engine test's
  `items` plays a game with a bomb picked up, the status window, Use
  Item and a saved game, and the Controls page with and without
  items.
