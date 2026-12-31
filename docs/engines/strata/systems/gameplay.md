# Strata: the game's rules

> **Status:** done · **Code:** `src/engines/strata/game/` · **Checked against:** the unit tests, played on the demo's maps · **Confidence:** from the code unless marked

## Overview

The player starts each map at its `player1` start, finds keys, opens
doors, rides lifts, uses switches, fights what's there and reaches an
exit. Health, armour, weapons and ammunition go on to the next map; keys
and powerups don't. Dying starts the map again as it was entered.

## How it works

The world moves 60 ticks a second, whatever the frame rate, and the view
is drawn between ticks ([rendering.md](rendering.md#between-ticks)).
Every random draw comes from the world's own
seeded generator, which saved games keep, so a game played the same way
plays out the same.

### The player

The player is 32 units wide and 56 tall, the eye 41 above the floor.
Walking is 4.5 units a tick, running 8, with friction slowing them on
the floor and little control in the air; steps up to 24 units are walked
up. Jumping goes about 43 units up. Using reaches 64 units ahead: the
nearest wall with a use special there, or the nearest terminal,
character or station at the player's height before the first wall that
stops the use. A blocked use makes a grunt.

None of the three games the engine follows let the player crouch, climb
or swim; these are Strata's own, in the way the games after them did,
and they keep to the engine's way of looking up and down: the view only
looks so far, 45% of the picture's height either way
([rendering.md](rendering.md#looking-up-and-down)), so nothing here
needs the view to look straight up or down.

#### Crouching

Held, **Crouch** makes the player 32 tall, the eye 23 above the floor,
eased down and up as standing up is, and at half the speed. Crouched,
the player goes under what's too low to stand in, as low as 32, and is
lower to shoot at: a shot or blast over a crouched player misses, and
a monster aims lower. Let go, the player stands only where there's room
to; under something low they stay crouched until they come out from
under it. A crouched player doesn't jump. In water, Crouch swims down
instead.

#### Ladders

A wall with the `ladder` flag is climbed, from the side with the lower
floor up to the floor beyond it; a one-sided ladder from its front, up
to the ceiling. Facing it, give or take 60 degrees, and within 6 units
of it, pushing forward climbs, at 150 units a second, or, looking down
(more than a third of the way the view goes), climbs down; pushing back
climbs down; with neither, the player hangs on. At the top, the floor
beyond is a step forward. A jump lets go, pushed back off it. On a
ladder, gravity is off and the player is as steady as on a floor.
Climbing down is from the ladder: from the floor above, the player
drops off the edge.

#### Swimming

A sector can be filled with water up to a height, its surface
([smap.md](../formats/smap.md#sectors)). With water up to the waist
(over half the player's height), the player swims: at 0.6 of the
speed, forward along the view as far up or down as it looks, straight
up with **Jump** and straight down with **Crouch**, and sinking slowly,
a fifth of a unit a tick at most, doing nothing. Water slows a swimmer
up or down: of the speed that way, 85% is kept a tick. Treading water
with the eyes out, a jump climbs out, as high as one from a floor goes:
so a ledge up to about 40 above the surface is climbed onto. Falling in
splashes.

With the eye under the surface, the player holds their breath: 20
seconds of it, shown on the screen while it's short. Out of breath,
they lose 10 health a second until their eye is out of the water again,
when it comes back four times as fast as it went. The hazard suit
breathes for its wearer. The floor's `damage` still hurts at the bottom
of a pool.

### Characters and stations

Blake Stone has people to talk to and stations that refill the player;
Strata's are its own design, from what playing such games shows, not
from any game's code or data.

- **Characters:** a character used turns to face the player and says the
  map's message with its tag, in a box under its name low on the screen
  (*inferred* from how such games show speech). Using again or moving
  away puts it down, as a terminal's does. A character has 20 health,
  flinches at every hit and goes back to standing: it fights no one, and
  no monster goes after it. Shot dead, it isn't a kill and isn't counted
  in the map's kills, and its speech, if it was speaking, stops. Aim
  passes characters by, so a shot that hits one is aimed at it.
- **Helped and killed:** the first player to talk to a character has
  helped them, once each; a player who kills one is told it will be held
  against them. The tally counts both, in a *People* row, on a map that
  has characters. Blake Stone took points for shooting its people and
  gave them for some help, as seen when playing it. Strata's score
  gains 500 for the help and loses 1000 for the killing
  ([below](#score-and-classic-rules)). *(guessed)*
- **Stations:** a station gives what the player lacks, up to 100 health
  or as much ammunition as they can carry, out of its charge. The status
  line says how much it gave and has left, or that it's empty or the
  player needs nothing, and an empty one shows dark. A station's charge
  is its health, which nothing can shoot (it isn't shootable), so a save
  keeps it as it keeps any actor's. The charges, 100 health and 200
  bullets, are *guessed*: what suits the demo's maps.

### Specials

What a wall does: an action, set off by a trigger, perhaps wanting a
keycard, in any combination, named in its map by `special=`, `trigger=`
and `key=` ([smap.md](../formats/smap.md#specials)). *Use* triggers are
set off by using the wall, *walk* ones by the player crossing it,
*shoot* ones by a shot of the player's hitting it, or passing through it
if hit-scan, and *killed* ones by the death of the monsters with its tag
([below](#when-tagged-monsters-die)); a *once* trigger is used up the
first time its special does something, a *repeat* one stays. A special
that wants a keycard the player doesn't carry does nothing, and says
which it wants. A wall used or shot with a `SWITCH_OFF` texture turns it
to `SWITCH_ON`, and back a second later for a repeat trigger. A special
with no tag works the sector on the wall's far side from whoever set it
off; with one, every sector so tagged. A door special used from inside
an open door works that door, not the room beyond it: the door is told
from the room by its ceiling, below every neighbour's when it's open, so
a closet whose only way in is the door isn't taken for one. A door's
openings need not all have its special; one made before the room beyond
it was drawn has none on that side.

| Action | What it does |
|---|---|
| `door` | Opens the door, waits 4 seconds and closes. Used again by the player at its own wall with tag 0 while it's open, it shuts; set off while it closes, it opens again |
| `door_open` | Opens the doors for good |
| `door_close` | Closes them |
| `lift` | Lowers the floor to its lowest neighbour's, waits 3 seconds and comes back |
| `floor_raise` | Raises the floors to the next higher neighbour's, or where its `to=` or `by=` says ([below](#where-floors-and-ceilings-go)) |
| `floor_lower` | Lowers them to the lowest neighbour's, or where it says |
| `ceiling_raise` | Raises the ceilings to the highest neighbour's, or where it says |
| `ceiling_lower` | Lowers them to their own floors, or where it says; it waits while something is under it, crushing nothing |
| `stairs` | Raises the floor a step (16, or its `by=`), and goes on from it: the first sector beside the last step, in its wall list, with the first step's floor texture and not a step yet, goes a step higher, and so on to where there's none, or one already moving. Give the room around the stairs another floor texture |
| `lift_endless` | A lift going between the lowest and highest floor beside it, down first, waiting 3 seconds at each, until a `lift_stop`; set off when stopped, it goes on from where it is |
| `lift_stop` | Stops an endless lift where it is |
| `crusher_stop` | Stops a crusher where it is; a `crusher` set off then starts it again from there |
| `elevator` | Moves the floor and ceiling together, as one, to the floor of the sector it's set off from (with no tag, the room across from the caller is the car), or with `to=lowest` or `to=highest` to the lowest or highest floor beside it, for the switches in the car; it waits while it would crush something |
| `crusher` | Starts the ceilings crushing: down to the floor and up again, hurting what's under them |
| `lights_on`, `lights_off` | Sets the sectors' light to their brightest neighbour's, or darkest |
| `teleport` | Set off from its front, sends the player, or a monster walking over it, to the `teleport_dest` with the wall's tag, facing its way; whatever stands there dies |
| `exit` | Ends the map, to its `next` |
| `exit_secret` | Ends it to its `secretnext` |
| `travel` | Goes to the episode's floor numbered the wall's tag, or with tag 0 asks which, keeping the map as it's left ([below](#floors)) |
| `message` | Shows the map's message with the wall's tag: full-screen, as a terminal does, when used; as a line otherwise |
| `script` | Runs the map script's `on trigger` block with the wall's tag; the tag is the block's, not a sector's ([script.md](../formats/script.md)) |
| `scroll` | The wall's texture scrolls sideways, from the start: nothing sets it off, and it wants no key |
| `push` | Used from its front, slides the block the wall belongs to straight back: 128 units, or its `by=` ([below](#push-walls)) |

A wall's own speed and wait, where its map gives them, are used instead
of its action's:

| Action | Its own speed | Its own wait |
|---|---|---|
| `door`, `door_open`, `door_close` | 120 units a second | 4 seconds, for `door` |
| `lift`, `lift_endless` | 150 units a second | 3 seconds |
| `floor_raise`, `floor_lower`, `ceiling_raise`, `ceiling_lower`, `stairs`, `elevator`, `crusher` | 60 units a second | None |
| `scroll` | 36 texels a second | None |
| `push` | 60 units a second | None |

What's moving keeps the speed and wait it started with, however the
wall changes after; others take neither.

Monsters set off two kinds of special: a teleport with a walk trigger,
by crossing it, and a door with a use trigger that wants no key, by
coming up to it. A special marked `monsters=1` they set off too, if it
wants no key: a walk one by crossing it, a use one by coming up to it,
on a one-sided wall too (a switch). Never a shoot or killed one, an
exit or a message, which are the player's; the checks say so for one
marked. While the player lies dead no other special goes off,
as dying starts the map again: not a walk exit or teleport the body
slides over, a shoot wall hit by a shot of the player's still in
flight, or a killed wall ([below](#when-tagged-monsters-die)). An
exit the player sets off in the tick they die doesn't end the map
either.

A closing door that meets something opens again, and a rising lift goes
back down; a floor waits until it can move; a crusher holds, hurting
what it presses 10 points every four ticks until it's out of the way.

#### Push walls

A push wall, as in Wolfenstein 3D, is a free-standing block: a loop of
one-sided walls with the same sector in front, running clockwise, each
corner its own and joined to only those two walls (a pillar drawn and
its inside sector deleted). Used from its front, the whole block slides
directly away from that wall, at 60 units a second, 128 units or its
`by=`. It stops 1 unit short of any wall in its way. It waits while it
would run into a solid living thing, and goes on once that has moved.
Its corners really move: the map is rebuilt each tick it moves, saves
keep every corner, and the world's checksum takes them in. One whose
wall isn't on such a block, or that's blocked from the start, does
nothing. The editor's checks say so, and say when a wall stops it
short. A push wall moves in tick-sized steps. The view doesn't draw it
between ticks, as it does for floors and ceilings, so its slide is a
little less smooth. The speed and distance are Wolfenstein 3D's as they
look when played, not measured. *(guessed)*

#### Where floors and ceilings go

A floor or ceiling special's `to=` or `by=` says where it takes each
plane (for `stairs` only `by=`, each step's height; for `elevator`
only `to=lowest` and `to=highest`, of floors); beside it means the sectors through its openings, their floors
for a floor and their ceilings for a ceiling.

| Where | A floor or ceiling goes to |
|---|---|
| `lowest` | The lowest beside it |
| `highest` | The highest beside it |
| `next` | The nearest beside it above, raised, or below, lowered |
| `by=` | That many units up, raised, or down, lowered |
| `ceiling`, `floor` | A floor its own ceiling, a ceiling its own floor |

A raise whose place isn't above, or a lower whose place isn't below,
does nothing (and isn't used up); a floor goes no higher than its
ceiling, nor a ceiling lower than its floor. Without either, each goes
where its action says above. These, `monsters=`, and the stairs,
endless lift, stops and elevator, are our own design for the engine, in the manner of the editors of the time, not taken
from another program.

#### When tagged monsters die

A wall with the *killed* trigger goes off when the last living monster
with its tag dies, however it dies: shot, caught in an explosion,
crushed, telefragged or by the Kill Every Monster cheat. It works the
sectors with that tag, as any tagged special does: a teleport sends the
player to the `teleport_dest` so tagged, and a message shows as a line.
Only things of the monster kind count, Strata's and those `things.ini`
makes so ([things.md](../formats/things.md#new-things)), whatever
heading the editor lists them under: a barrel or a lamp with the tag
doesn't. It goes off at the end of the tick the monster died in, after
everything has moved; what it sets off can kill more, a teleport's
telefrag, and their walls go off in the same tick. It goes
off once, and is used up even if it did nothing then, such as a floor
already down, as its monsters can't die again. It asks for no key, as
the player needn't be the killer. A death while the player lies dead
sets nothing off, as dying starts the map again: a killed exit doesn't
end the map won, nor a teleport move the body.

A killed wall with tag 0, or with a tag no monster on the skill played
has, never goes off: the editor's checks say so. A saved game keeps
nothing more for it, as it goes off before the tick ends: its monsters'
deaths and the wall's used-up special are saved as anything else.

### Sectors

A sector's `lightfx` flickers it at random, strobes it fast or slow, or
glows it up and down (with *Less Flashing* on, a flicker or a strobe
holds at the sector's full light, the glow left as it is: it's slow; the
flicker's random draws are still made, so play is the same either way); `damage` hurts the player standing on it, that
many points a second, unless they wear the hazard suit; a `secret`
counts as found the first time the living player enters it, with a
sound and a message.

A floor with `carry` set carries what stands on it the way its texture
scrolls, as fast: a texel a second is a map unit a second, so what
stands on it keeps pace with the floor under it. It carries players,
monsters, items and corpses, after everything else has moved that tick,
so a player can walk against it. It doesn't carry things that fly, hang from the ceiling, or are
bolted down (`fixed`), nor anything off the floor, in a jump or a fall.
Walls and solid things stop what it carries, as they stop a walk, and
nothing it carries sets off the walls it's carried over, except a
player. A thing stops being carried once its middle is off the floor.
Like the conveyor floors of Doom's successors, in what they do.
*(inferred)*

Monsters don't crouch, climb or swim: they walk the bottom of water as
a floor, and don't drown, and a ladder is a wall to them.

### Weapons

| Weapon | Ammunition | What it does |
|---|---|---|
| Fists | None | A close blow; with adrenaline, eight times as hard |
| Pistol | Bullets, then its own cell | One accurate shot; with no bullets, five more from a cell that makes one a second |
| Scattergun | Shells | Seven pellets, spread |
| Autorifle | Bullets | Fast single shots, a little spread |
| Plasma gun | Cells | Fast bolts that fly |
| Rocket launcher | Rockets | A rocket that splashes where it hits, the player too |

Shots are hit-scan (they hit at once) but for bolts and rockets. Their
numbers, and what a project's `things.ini` changes of them, are in
[things.md](../formats/things.md#weapons). With
*Autoaim*, a shot goes up or down to the nearest monster in line,
whatever the view's pitch; without it, along the view. Weapons are taken
out of the way and the new one brought up when changed. A backpack
doubles what ammunition can be carried, and gives some of each.

A weapon may have a cell of its own (`charge` and `recharge` in
[things.md](../formats/things.md#weapons)), as Blake Stone's backup
gun does. It fires from its ammunition first. Once that's gone, it fires
from the cell, and it stays in hand while empty, waiting for its next
shot, rather than changing to another weapon. A player has one cell: as
big as the biggest of the weapons they hold, refilling at the quickest's
rate. It starts each map full, and saves keep it. On the status bar,
while firing from the cell, the ammunition shows as "N charged". The
pistol's five shots, one a second, are Strata's own. *(guessed)*

#### Marks on the walls

A bullet that hits a wall, the player's or a monster's, leaves a hole
there, 3 units across; a punch doesn't. A rocket or a barrel bursting
scorches every wall its blast can see within a quarter of its reach, as
wide as a slice of a ball of that size would be at the wall: up to 48
units across, smaller on a wall further off, and none less than 4. A
bolt that doesn't burst scorches only where it hits, as wide as it is.
A mark is on the part of the wall it's on, and moves with that part's
edge: one on a door's face goes up with it, one on a lift's side down
with it. Marks change nothing in
play: they're drawn, and saves keep them, but nothing else knows of
them, and they aren't in the [checksum](../formats/lockstep.md). The newest 256
are kept, the oldest going first. As in the games after the ones Strata
follows; theirs were pictures, these are made by code
([rendering.md](rendering.md#marks-on-the-walls)).

Nothing marks floors, ceilings, a see-through middle (a grate's), or a
thing; and a mark stays on a wall whose texture a switch changes.

#### What breaks

The floor lamp, the potted plant and the small crate break when shot:
after 10, 15 and 30 damage. Each is left as pieces on the floor, which
are walked over, with a sound; autoaim aims at them, as at a barrel, as
they're in the way. Things a project adds break the same way when given
`health`, the `shootable` flag and a `death` run (see
[things.md](../formats/things.md)).

An opening between two sectors breaks when its map gives it `break=`,
the damage it takes first ([smap.md](../formats/smap.md#walls)). Until
then it's a wall, whatever its middle shows: it stops players,
monsters, shots, bolts and rockets, and monsters' routes go round it.
What hits it hurts it: a bullet by its damage, a punch, a bolt or a
rocket by theirs, and a blast near it by what it would do to a thing
there, if it can see the wall. Once its damage is taken, it breaks,
with a sound: its middles become its `broken=` texture, or nothing, and
it's an opening, which sound passes now even if it blocked sound. A
see-through one (the `translucent` flag: glass) lets monsters see
through it before it breaks; one that isn't (a cracked wall) hides what's
beyond it until it does. Its strength is a wall's of the map, so a save
keeps what's left of it.

A solid wall can't break: there's no sector behind it to open onto.
Breaking sets off nothing, as Strata has no trigger for it; a wall's
shoot special is set off by the shot that hits it, as any. Monsters
don't shoot at a wall to break it, but break it by their shots at the
player. The pieces of scenery and of glass stay where they fell.
As in the games after the ones Strata follows; theirs could break
windows, scenery and the odd wall too. *(inferred)*

### Monsters

| Monster | Health | Attack |
|---|---|---|
| Grunt | 30 | A rifle shot; drops a clip |
| Enforcer | 60 | Three pellets; drops a scattergun |
| Crawler | 120 | Claws, close; fast |
| Stalker | 120 | A crawler cloaked: harder to see, and shots at it go wide |
| Drone | 80 | Plasma bolts; floats; drops a cell |
| Brute | 1000 | Rockets; no blast damage from another brute |
| Turret | 60 | A rifle shot; never moves |
| Ceiling turret | 40 | The same, hanging from the ceiling; falls when killed |

A turret stays where the map puts it, bolted down so that neither a
hit nor a blast moves it. It sees all round, not only ahead, and turns
to what it sees at 1.5 radians a second, firing once it faces it. So a
player can get past one that's turned away, and a wall hides them from
it. It's like Blake Stone's guns on walls and ceilings, in how it
works, not in how it looks. *(inferred)*

An acid dripper hangs from the ceiling. When a player stands under it,
within 24 units to the side, it drops a drop of acid that falls at 5
units a tick and does 5 to 15 damage to what it hits. Then it takes a
second and a half to fill again. It can't be shot, and the drop is no
one's, so what it hurts turns on no one. Like Blake Stone's ceiling
hazards, in what they do. *(inferred)* The numbers are Strata's own.
*(guessed)*

A hanging thing stays at its ceiling, moving with it, until it's dead:
then it falls, as a killed ceiling turret does.

A monster waits where it stands until it sees the player in front of it,
or hears them fire; an `ambush` monster waits to see them. A shot is
heard 2048 units away, a blow of the fists 384, by the way through
openings with room between floor and ceiling (walls flagged
`blocksound` stop it), each opening's middle to the next; a monster in
such a sector hears it for four seconds after, as it next looks about.
One woken by a noise goes to where it was made, by the openings, until
it sees the player or gets there, then goes after them. The distances
and time are this engine's own choice, so that a shot wakes the rooms
about it, not a whole map, and a monster that wakes late to an old shot
doesn't. It
attacks from afar no sooner than a third of a second after it wakes,
unless a hit woke it, and at once on Relentless. Then it chases, and
attacks when it can: close if it has a close attack, from afar at
times.

A monster after a target in another sector heads for the opening that
starts the way through the fewest openings to that sector, a little past
its nearest point, rather than straight at the target; in the same
sector, it heads straight at it. Each step it tries the eight compass
ways, the nearest to where it's heading first and shaken a little so
monsters don't march in step, and goes round what's in the way. A way
goes through a two-sided wall that isn't `impassable` or
`blockmonsters`, into a sector with room between floor and ceiling,
or through a plain door it can open by walking into it (one with no
key, set off by use), and, unless it flies, up no more than a step
(24). A flyer rises over a floor ahead higher than it is, if there's
room above it, waiting at the edge as it rises. The ways are worked out
from the map as it is, again when a mover changes what an opening
lets through, and aren't kept in saves: a loaded game goes on as the
saved one would. This is our own design for the engine; it doesn't come
from another program. A hit may make it flinch,
by its pain chance. A monster hurt by another turns on it for a while.
Barrels explode when shot, hurting what's near. Walls flagged
`blockmonsters` hold monsters, and their corpses, even when a blast
throws them. What a monster does when is its states', which a project
can change ([things.md](../formats/things.md#states)).

### Items

Stimpacks and medkits heal up to 100; vials go on to 200; adrenaline
heals to 100 at least, makes the fists strong for the rest of the map,
and puts them in hand. Light armour is 100 points, taking a third of
the damage; heavy armour 200, taking half; shards add a point each, to
200. Powerups last a time: the hazard suit a minute, the shield half a
minute, the light goggles two minutes and the cloak one. The map scanner
shows the whole automap.

- **Light goggles** show everything at full light, near or far: sector
  light and distance fading are both set aside. They flicker off in
  their last four seconds, unless *Less flashing* is on.
- **Cloak:** monsters aim at a cloaked player as they aim at a shadowy
  monster: they turn to it a little wrong, and their shots spread twice
  as wide. Other players see the wearer as a shadow, and the wearer's
  own view is dimmed a little. These are like Doom's light amplification
  and partial invisibility; how far the aim goes off is Strata's own.
  *(guessed)*

#### The pack

An item that's `carried` in `things.ini` goes into the player's pack,
not into effect: the field kit (25 health) and the shield charge (a
shield for 10 seconds) are, and a project can make any pickup one. Its
message says it's for later, and it counts as an item taken. The pack
holds 8 kinds, 9 of each; an item that won't fit stays where it is.
Use Item (R) uses the chosen one: it takes effect exactly as picking
it up would have, and is gone. One that would do nothing, such as a
field kit at full health, is kept, with "You don't need the field kit
now." Next Item and Previous Item (] and [) go through the pack, round
from the end. The chosen item and how many are on a strip above the
bar's right, with its place in the pack when it holds more than one
kind.

The pack goes on to the next map, and the next floor, with the rest of
what the player carries, and into saves and recordings; a death loses
it. A pack carried from a project that has since stopped carrying a
kind, or no longer has it, leaves that kind behind. This is like the
artifacts of Doom's fantasy successors, used from an inventory bar, in
what it does. *(inferred)* The sizes are Strata's own. *(guessed)*

### Skills

| Skill | What changes |
|---|---|
| Trainee | Things flagged `easy`; damage to the player halved; ammunition pickups doubled |
| Easy going | Things flagged `easy` |
| Standard issue | Things flagged `medium` |
| Hardened | Things flagged `hard` |
| Relentless | Things flagged `hard`; monsters faster, quicker to react and attacking again at once; ammunition doubled |
| Merciless | As Relentless; and a monster killed, except a boss, comes back where the map put it 12 seconds later, its body gone, waiting a second at a time while something solid stands there; monsters' bolts and rockets fly half as fast again |

Merciless is like Doom's skill where monsters come back. The 12 seconds
and the bolts' speed are Strata's own. *(guessed)* A monster that
wasn't on the map comes back where it was made.

How hard each is was set by playing, not measured
([UNCONFIRMED.md](../UNCONFIRMED.md#guessed)). *(guessed)*

### Floors

An episode may list maps as its floors (`floors=` in `strata.ini`,
[project.md](../formats/project.md#episodes)), from floor 1 up, for a
base or a tower whose floors the player goes up and down between, as in
the games where each floor of a mission was a map. A `travel` special on
a floor goes to the floor numbered its wall's tag, with no tally; with
tag 0 it shows **Floors**, the episode's floors by their titles, to
choose from: those reached so far and the one above the highest of
them, so floors are reached a floor at a time, and any reached is gone
back to. It opens on the floor above, or on the top floor on **Stay
Here**. A travel's way to the panel is the map's to make: behind a door
that wants a keycard, it waits for the keycard.

The floor left is kept as it was: its monsters where they were, dead or
alive, its doors and lifts as they were, its pickups taken. Come back
to, it goes on from there; the player arrives at its `teleport_dest`
tagged with the number of the floor come from, facing its way, or with
none where they left it. A floor reached the first time is started as a
map is, but at that destination if it has one. The press of Use that
travelled sets nothing off where the player arrives until it's let go.
What the player carries (health, armour, weapons, ammunition, backpack,
the weapon in hand) goes with them; keycards and powerups stay on their
floor, as each floor's are its own. A death starts the floor again as
it was arrived on; the other floors stay as they were left. Every
arrival is saved, as each map's start is. The kept floors end when the
player leaves them by an exit, to the tally and the next map, or starts
another game.

A travel that goes nowhere says so and leaves the player where they
are: from a map that isn't one of the episode's floors, to a floor the
episode doesn't have, or to the floor it's on. A demo is of one map:
recording one stops at a travel, and one played back ends there
([recordings.md](../formats/recordings.md)). Played from the editor, a
travel goes back to the editor, as an exit does.

The floors, the panel and what's kept are Strata's own design, made for
games like those whose missions went between floors, from what such
games are known to do, not from any game's code.

### Ending a map

The tally shows the kills, items and secrets found, out of the map's
totals, and the time against the map's par. The last map of an episode
ends in the episode's ending.

### Score and classic rules

Every game keeps a score, carried from map to map with what the player
holds:

| Points | For |
|---|---|
| 100, 200, 300, 400 | A grunt, an enforcer, a crawler or stalker, a drone the player kills (`points` in [things.md](../formats/things.md)) |
| 5000 | The brute |
| 100, 500, 1000, 5000 | Treasure: a `credit_chip`, `gold_bar`, `jewel`, `strongbox`, each an item in the map's count |
| 500 | Talking to one of the staff, the first time |
| −1000 | Killing one; the score never goes below 0 |

A life more comes with each 40,000 points and with an `extra_life`,
which also heals to 100. The player has 3 lives to start with and at
most 9. A monster that Merciless brings back is worth its points again.

*Classic Rules*, in the Options menu, is for a game of one player,
from the next new game; a save keeps whether its game has them. With
them, the score and lives show on a strip above the status bar. A
death costs a life, and the map starts again with the kit a new game
has (100 health, the fists and pistol, 50 bullets) and the score the
map was started with. Losing the last life ends the game: the title,
with the score. The tally adds a bonus, put into the score before it
goes on to the next map: 10,000 for each of all of the map's kills,
all its items and all its secrets, where it has some, and 500 a second
under its par. Without Classic Rules the score is kept but not shown,
and a death plays as it always has.

These rules are like Wolfenstein 3D's and Blake Stone's: a score from
kills and treasure, extra lives, a death starting the map again with
little, and a bonus at the end. *(inferred)* All the numbers are
Strata's own. *(guessed)* A game of several players has no classic
rules: there, a player comes back as before.

### Several players

Two to four can play in one world, on one screen split between them
([interface.md](interface.md#split-screen)), in co-op or a deathmatch.
Each player is an actor like the first, with their own inventory, keys,
messages, counts and powers; a tick takes each one's input in turn, by
player, then moves everything else.

- **Starts:** player *n* starts at `player`*n*; one whose start the map
  doesn't have, or whose start someone stands on, starts beside it: at
  the first place they fit of eight directions 40 units off, then 80,
  then 120, or on it if none has room. A deathmatch starts each player
  at a `dm_start`: from one picked at random, the first after it that no
  one stands on, or beside the one picked if they're all taken. A map
  with none starts a deathmatch's players at their own starts.
- **Dying:** alone, Use or Fire starts the map again; with others, it
  brings the player back a second after dying, as they first started:
  co-op at their own start, a deathmatch at a deathmatch start, with
  what a player starts with. Whatever stands there dies (a telefrag).
  The body stays where it fell, in the player's colour, and their kills,
  items, secrets and frags carry on.
- **Monsters** go after the nearest player they see, and a noise wakes
  them after the player who made it. In a deathmatch they can be left
  out (the menu's Monsters); co-op always has them.
- **Pickups:** a weapon or a key the map placed stays for the others; a
  player who has it already can't take it. A deathmatch's other items
  come back where they were 30 seconds after they're taken, with a
  flash and a sound. A weapon a monster dropped is taken as ever.
- **Frags:** in a deathmatch, killing another player is a frag, and a
  death no other player caused (a floor, a barrel, a monster, one's own
  rocket) takes one away. Each is told: "You fragged Player 2.", "Player
  1 fragged you." A frag limit or a time limit, if set, ends the map
  when a player reaches it, or when the time is up.
- **Autoaim** passes over the other players in co-op, so as not to aim
  at a friend; they can still be hit.
- **Exits:** any player's exit ends the map, for all; each carries their
  own inventory to the next, or, dead as it ends, starts it afresh.
- **Messages** from the map (a crossed message wall, a secret) are the
  player's who set them off; what's said to all (a map's title) goes to
  every player.

## In Reluva

`World` (`src/engines/strata/game/world.cpp`) moves everything a tick,
with movement in `src/engines/strata/game/world_move.cpp`, fighting in
`src/engines/strata/game/world_combat.cpp` and specials and movers in
`src/engines/strata/game/world_specials.cpp`; the numbers are in
`src/engines/strata/game/world_rules.h`, the things in
`src/engines/strata/game/things.cpp` ([things.md](../formats/things.md)),
and the names of the specials' actions, triggers and keys, with the old
names, in `src/engines/strata/world/specials.cpp`. The
cheats in the pause menu (invulnerable, through walls, every weapon and
key, every monster killed, the whole map) are for trying maps.

## Sources and checks

- **Where the facts come from:** Strata's own code: the rules are its
  own, in the manner of the games of the time.
- **Several players:** the rules are Strata's own, in the manner of the
  co-op and deathmatch play of the games of the time, from what such
  games were known to do, not from any game's code.
  `strata.unit.multiplayer` plays the starts, each player's own input,
  monsters choosing the nearer player, frags and the frag and time
  limits, coming back, pickups staying and coming back, a save of three
  players going on as the game saved, and each carrying their own.
- **Floors:** `strata.unit.frontend` goes between the demo's three maps
  as an episode's floors, and `strata.unit.specials` sets off a travel
  by every trigger and holds Use on arrival.
- **How it was checked:** `strata.unit.world` plays the demo's doors,
  keys, lifts, switches, teleporters, secrets, pickups, floors, weapons,
  monsters and skills; `strata.unit.specials` sets off every action by
  every trigger, with and without keys, times walls' own speeds and
  waits, and kills tagged monsters every way there is
  ([TESTING.md](../TESTING.md#unit-tests)).
