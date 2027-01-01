# Tile Puzzle: the rules

> **Status:** done · **Code:** `src/engines/tilepuzzle/game/world.h` · **Confidence:** Reluva's own

## Overview

The player walks a level from above, collects gems and moves boulders until the
exit opens, and gets to it. Boulders, doors, water and ice are in the way, and
creatures. Nothing is random: the same moves always end the same way.

## How it works

### Time

The game goes in ticks, 60 to a second. Everything moves from one cell to
the next, and is in the new cell from the moment it sets off.

| Step | Ticks |
|---|---|
| The player, and a boulder or keg pushed | 10 |
| Sliding on ice, or carried by rollers | 5 |
| Beetle | 10 |
| Spider, scorpion | 14 |
| Mummy, golem | 20 |
| Venom | 4 |
| A statue's dart | 1 |
| A snake, between one spit and the next | 90 |
| A statue, between one dart and the next | 30 |
| A burrow, between one creature and the next | 180 |
| A spear, for each cell out or back | 6 |
| A spear, from one thrust to the next | 120 |
| A keg, from lighting to its blast | 90 |
| A keg caught in another's blast | 6 |

The player moves first in a tick, then boulders and creatures from the level's
top left to its bottom right, then venom and darts, then light, then the gates,
jets and traps, then running water, then what water washes away and fire burns,
then spears, then what comes out of burrows and boulder makers. What comes out
moves in the place of something that's gone, or after all the others.

A slower [game speed](play.md#the-speed) makes the ticks longer, and changes
nothing else.

### Ground

| Ground | The player | A boulder, a keg, a mirror | Creatures | Venom, darts |
|---|---|---|---|---|
| Floor, flagstones, stepping stone, goal square | Yes | Yes | Yes | Yes |
| Walls: stone, brick, idol, torch, cracked | No | No | No | No |
| Dirt | Digs it away, leaving floor | No | No | No |
| Fake wall | Yes | No | No | No |
| Secret door | Opens it for good, leaving floor | No | No | No |
| Invisible wall | No | No | No | No |
| Water | Drowns, without flippers | A boulder makes a stepping stone of it; the others sink | No | Yes |
| Fire, lit jets | Burns, without fireproof boots | A boulder puts a fire out, leaving floor, but not jets; a keg is lit | No | Yes |
| Running water | Drowns, without flippers | Stops it | No, and it washes them away, but for statues and golems | Yes |
| Jets, off | Yes | Yes | Yes | Yes |
| Mine | Dies | Blows up, and is gone; a keg goes off at once | Blow up, and are gone | Yes |
| Trap | Held while it's set | Held while it's set | Held while it's set | Yes |
| Pit | Falls in | A boulder fills it, leaving floor; the others fall in | No | Yes |
| Crumbling floor | Yes, once | Yes | No | Yes |
| Sand | Yes | Yes | No | Yes |
| Ice | Slides on until stopped | Slides on until stopped | No | Yes |
| Ice corner | From its two open sides, and slides on out of the other | The same | No | From its open sides |
| Rollers | Carried along | Carried along | No | Yes |
| One-way door | Only the way it points | Only the way it points | Only the way it points | Only the way it points |
| Door | With a key of its colour, which is used up | No | No | No |
| Gate | While open | While open | While open | While open |
| Gem gate | Once it's open | Once it's open | Once it's open | Once it's open |
| Switch, plate | Yes | Yes | Yes | Yes |
| Burrow | No | No | While open: it goes in, and is gone | No |
| Teleporter | Taken to another | Taken to another | No | Yes |
| Lever | Pulls it | No | No | No |
| Pipe | Breaks it, which leaves a broken pipe | No | No | No |
| Broken pipe, lamp, crystal, boulder maker, a spear's hole | No | No | No | No |
| Sign | Yes, and reads it | No | No | No |
| Thief | Yes, and loses all they wear | No | No | No |
| Level door | Yes | No | No | No |
| Exit | Once it's open | No | No | No |

- **On ice** the player can't turn, without spiked boots. Stopped by something, they can set off
  any way that's free.
- **Fire** burns what rests in it, not what's still on its way there. A boulder
  that puts it out can be pushed on. A keg's blast puts out the fires around
  it.
- **An ice corner** has a wall on two sides that meet. What slides in by one
  of the others is turned, and slides out by the last. If something is in the
  way there, the player can walk back, and a boulder stays for good. With
  spiked boots the player isn't turned, but the walls are as solid.
- **Goal squares** keep the exit shut, however many gems the player has, until
  each has a boulder resting on it. A keg won't do. A boulder can be pushed off
  again, which shuts the exit.
- **The thief** takes boots, flippers and the lantern, all at once, and leaves
  gems, treasures and keys. He takes from everyone who comes by, as often as
  they do.
- **A pipe** has water running from it in a straight line, until something solid
  stops it: a wall, a shut gate, a boulder, a keg, a mirror, a statue or a
  golem. A pit or standing water takes it in. It puts out fires for good, and
  jets for as long as it runs over them. Walking into the pipe from any side
  breaks it for good, as a keg's blast does, and the floor is dry at once. That
  isn't a move.
- **A brazier** is plain floor, but the player's step on it lights a
  [dark level](#the-dark).
- **Rollers** carry the player even against what's held. If their end is
  blocked, the player can walk off to a side.
- **Crumbling floor** falls away as the player steps off it, and leaves a pit.
  Boulders don't break it.
- **Fake walls and secret doors** look like the stone or brick wall nearest to
  them, up, right, down or left. A push is enough to open a secret door, and
  isn't counted as a move; only the player's opens it.
- **An invisible wall** looks like the floor or flagstones nearest to it, until
  the player walks into it: then it's a wall that anyone can see. That isn't a
  move either.
- **A one-way door** can be left any way that's free.
- **A sign** shows its own message, or the level's hint if it has none.
- **A level door** does something only in a game's [hub](play.md#the-hub).
- **Jets** that light burn what stands on them: the player, creatures for good,
  and a keg's fuse. Nothing puts them out but a switch or plate.
- **A mine** goes off as something steps on it, and is floor from then on. It
  harms only what's on it. A keg's blast sets off those around it.
- **A trap** lets anything in. While it's set, nothing gets out: the player
  can't walk off or push from it, creatures wait, and boulders and kegs can't be
  pushed on. A creature that's held still harms whoever touches it.
- **A gate** that shuts on something in it does it no harm: it can leave.
- **A gem gate** opens for good once the player has found as many gems as it
  takes. They aren't used up: they count for the exit, and for other gem gates.
  The number on it is how many are still to be found. One without a number of
  its own takes as many as the exit.

### The dark

In a dark level the player sees only what's within two and a half cells, or
four and a half with a lantern. Torches, fires, lit jets and fuses, blasts,
lamps, their beams, lit crystals and an open exit are seen from anywhere with
what's close around them, and so are the embers of a brazier. Of creatures
further off there are only the eyes; a golem at rest has none to be seen, nor
do boulders.

A brazier lights the whole level for good once the player steps on it. The dark
changes nothing but what's seen: creatures go about as they do in the light.

### Thin walls

A thin wall is on the edge between two cells, and takes no room in either.
Nothing goes from one to the other across it: not the player, nor what they
push or what slides, nor creatures, venom, darts, running water or light. Nor
can the player reach across it, to pull a lever, break a pipe or light a keg.
A keg's blast takes in what's behind it all the same, as it does behind any
wall.

### Light

A lamp sends a beam of light the way it points. The beam goes on through
whatever lets venom through, and through the bars of gates, shut or open. It
stops at anything that stands in its way, the player too, and harms nobody.

- **A mirror** is pushed like a boulder, and turns a beam once it's at rest. One
  like `/` sends a beam from the left up, one like `\` down, and each turns
  beams from the other three sides to match. It doesn't fill water or a pit, and
  doesn't count on a goal square.
- **A crystal** works its [link colour](#link-colours) for as long as a beam gets
  to it, from any side.

Gates let light through so that a crystal can't shut off its own beam, and open
and shut for ever.

### Link colours

Gates, burrows, boulder makers, spears, jets, traps, golems, switches, plates, levers,
crystals and teleporters each have one of six colours: red, blue, green, yellow, purple or
cyan. They work only with what has the same colour.

- **A switch** swaps the gates and burrows of its colour, open ones shut and
  shut ones open, lights its jets that are off and turns off the lit, opens its
  traps that are set and sets the open, and wakes its golems or puts them to
  sleep, each time the player, a boulder or a creature steps on it.
- **A plate** does the same for as long as something rests on it. Two held plates
  of a colour are the same as one.
- **A lit crystal** does the same as a held plate, and counts as one.
- **Levers** do it for good, once all of their colour are pulled. Each has a
  turn from 1 to 9, and those with the same turn go in any order. Walking into
  a lever pulls it, which isn't a move. Pulled before its turn, it springs back,
  and so do all of its colour. The game doesn't show the turns: a level has to
  tell them some way of its own.
- **A burrow** is a hole in the wall. While it's open, the creature the level
  has in it comes out the way it faces, at once and then every 180 ticks, or
  as soon as its way is clear. Creatures that walk into an open burrow are
  gone. One with nothing in it only takes them in.
- **A boulder maker** is built into the wall, and puts boulders into the cell it
  points to, where they roll in as if pushed from there. Nothing comes while
  something is in the way. In a level with no switch, plate, lever or crystal
  of its colour, the next boulder comes as soon as the last is out of that
  cell. With one, a boulder comes each time it's worked: a step on a switch,
  a plate that goes down, a crystal that's lit, or the last of the levers.
- **A spear** comes out of a hole in the wall, up to three cells the way it
  points, a cell in 6 ticks, and goes back in: it's on its way out, or out, for
  50 ticks of every 120. It kills the player and creatures in the cells it's in.
  Creatures don't walk into it, and nothing can be pushed there. Whatever would
  stop venom stops it short, and so do boulders, kegs, mirrors, statues and
  golems, not other creatures: a boulder in front of the hole keeps it in. Once
  that's gone, the spear goes on. A keg that stops one is lit. Spears of a colour
  come out together, the red first after 70 ticks, and each colour 20 after the
  one before it: blue, green, yellow, purple, cyan. While their colour is
  worked, they stay in.
- **A teleporter** takes the player or a boulder to the next of its colour,
  counted line by line from the top left, and the last to the first: so two
  lead to each other. Whatever comes out stands there until it steps off or is
  pushed. With something on the other end, nothing happens.

Keys and doors have colours of their own, which link nothing.

### Symbols

For those who can't tell the colours apart, each has a symbol as well, in the
top right corner of whatever goes by its colour, in the game and the editor.
*Colour Symbols* in the launcher turns them off.

| Colour | Symbol | On |
|---|---|---|
| Red | A block | Links, keys and doors |
| Blue | A ring | Links, keys and doors |
| Green | A triangle | Links, keys and doors |
| Yellow | A T | Links, keys and doors |
| Purple | A cross | Links |
| Cyan | Two bars | Links |

### Things

- **Gems** open the exit once the player has as many as the level asks for, and
  every goal square has its boulder.
- **Keys** each open one door.
- **Boulders** are pushed one at a time, and never pulled. A gem, a key or a
  creature stops one.
- **Things to wear** stay on for the rest of the level, or until a thief takes
  them. With spiked boots the player walks on ice as on floor, with flippers
  they swim, and with heavy boots rollers don't carry them. Fireproof boots
  keep fire and jets from burning them. None helps against a pit.
- **Powder kegs** are pushed like boulders. Pushed against something that stops
  it, a keg is lit; so it is by venom, by a dart, by a spear and by fire. Its blast takes
  in the eight cells around it: cracked walls, dirt, fires and mines become
  floor, creatures are gone, other kegs go off, and the player dies. A lit keg
  can still be pushed, and water or a pit puts it out.
- Whatever can be picked up stops creatures and boulders, not venom or darts.

### Creatures

| Creature | How it moves |
|---|---|
| Spider | Keeps the wall on its left: tries left, ahead, right, then back |
| Scorpion | Keeps the wall on its right: tries right, ahead, left, then back |
| Beetle | Goes ahead, and turns back when stopped |
| Mummy | Comes towards the player, first along the longer way across or down, else along the other; it doesn't look for a way round |
| Golem | While its colour is worked, goes ahead and turns back when stopped; else it stands still, once it has finished its step |
| Snake | Stays, and spits when the player is straight ahead of it, with nothing solid between |
| Statue | Stays, and shoots a dart, as a snake spits |

Venom is slow: from four cells off, the player can walk across a snake's line
ahead of it, and from further off get out of its way. A dart gets whoever walks
across a statue's line up to ten cells off, but who slides across is only in a
cell for half as long, and gets by from six. Both fly on until something solid
stops them.

Touching a creature, venom or a dart ends the level, from the moment either
sets off into the other's cell. A statue, and a golem at rest, harm nobody who
touches them: they're walls, and hold down a plate they stand on. Boulders and
kegs stop creatures, so one can be used to shut a creature in or to hide from a
snake or a statue.

### The end

The player wins on reaching the open exit, and loses by drowning, burning,
falling into a pit, being caught, being hit by venom, a dart, a spear or a blast,
stepping on a mine, or running out of time. A lost level starts afresh.

## In Reluva

`World` holds a level being played, one `tick` at a time. `Solver` searches
for a way to beat a small level: in the
[editor](editor.md#looking-for-a-solution), and as
`reluva-tool tilepuzzle solve <level file>`.

## Sources and checks

- **Where the facts come from:** the rules are this engine's own.
- **How it was checked:** `tilepuzzle.unit.rules` has a small level for each.
