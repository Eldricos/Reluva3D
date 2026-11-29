# Star Trek: Away Team: unconfirmed items

What Reluva does that hasn't been checked against the running original.

<!-- Each item: what Reluva does, what it rests on, and what would settle
it (a recording, a screenshot, a trace), with a link to its page. -->

## Read from the code, not seen running

- **No marks on the team bar** for an enhancement or a charged item: the
  program loads `Inventory Enhanced` and the items' `Active HUD
  Sequence` but nothing found reads them to draw, through any path
  looked at (the bar's own methods, its one maker, the game's pointer
  to it, the items' definitions); seeing the original with an enhanced
  officer would settle it
  ([systems/items.md](systems/items.md#enhancement-and-overload)).

## Seen running, not traced in the code

None now.

## Inferred

- **The original's saves:** read as the program writes them, none of
  its own having been looked at; the items found by their places in the
  definitions' order, and the missions' time as the total less the
  mission's ([systems/menus.md](systems/menus.md#the-originals-saves)).
- **Skipping a camera script:** the team shown though the step that
  beams them in is passed over: the program runs nothing of the steps
  passed over, and where it shows the team again isn't found; and the
  info line cleared, as Reluva reads `0x5c9d80`'s empty message
  ([systems/maps.md](systems/maps.md#in-reluva)).
- **The Psychic Rack:** the enemy taken over chosen as it's taken
  (letting go is traced)
  ([systems/items.md](systems/items.md#in-reluva)).
- **Maps:** a line without a voice-over's time; the
  triggers' and the enemies' rules, read from the maps' fields; who's in
  a box by where they stand; fighting:
  sight's line starting where the enemy stands, a shot meeting those on its
  line at once; noise: an enemy's patrol carrying on where it left off after looking
  about ([systems/maps.md](systems/maps.md#open-questions)).
- **Items:** the counts for -1
  ([systems/items.md](systems/items.md#open-questions)).
- **Numbered targets:** an officer's process going on to its next step
  as a `CGotoTargetsAI` gives up
  ([systems/maps.md](systems/maps.md#in-reluva)).
- **Choosing:** the box taking an officer by the figure their clicks
  take, not their frame's own bounds; and a shot's line to the muzzle
  stopped by one within 8 of it
  ([systems/maps.md](systems/maps.md#in-reluva)).
- **Particles:** what a particle that Tries To Collide meets not told,
  and one Collidable not stopping others
  ([systems/particles.md](systems/particles.md#in-reluva)).
- **Relocations:** one with no place staying where they stood
  ([systems/maps.md](systems/maps.md#in-reluva)).
- **Joining:** a character joining the team losing its other AIs, and
  on the mission's other maps as away
  ([systems/maps.md](systems/maps.md#open-questions)).
- **The beams:** their way, toward the one shot as high on them as the
  muzzle ([systems/maps.md](systems/maps.md#open-questions)).
- **The team selection:** a figure's picture answering where it isn't
  see-through
  ([systems/team-selection.md](systems/team-selection.md#open-questions)).

## Guessed

None now.

## Settled

<!-- Items confirmed or corrected since: the date, and how. Once the page
it belongs to says so, an item can go. -->
- **November 2026, traced in the program:** a `CGotoTargetsAI` with none
  free gives up without its Done Action, and one that finds its target
  taken as it arrives gives up too (`0x437ae4`); a process's shot's line
  is tried to the muzzle, only characters stopping it (`0x5603fc`); the
  box takes those whose figure it touches (`0x56a2bd`); the officers are
  collideable and full height by their flags' defaults (`0x548860`); the
  part told of a stopped move is the nearest (`0x4ef720`); a
  relocation shows its map with the view on the last placed and no one
  chosen (`0x5cad46`), and a spawn point arrived at runs its Spawn
  Action (`0x415c20`); a thrown thing's Bounce Sound is the ground's,
  not a wall's (`0x51fe28`); letting go of the Psychic Rack chooses
  Slovaak (`0x43bb8c`); a skip doesn't begin again a last step already
  playing (`0x478280`); particles' Tries To Collide, Collidable,
  Rotate Velocity and Use Particle As Shot (`0x524e11`, `0x5209cc`,
  `0x524b52`).
