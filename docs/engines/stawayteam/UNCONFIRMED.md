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
  beams them in is passed over, and the info line cleared, as Reluva
  reads `0x5c9d80`'s empty message
  ([systems/maps.md](systems/maps.md#in-reluva)).
- **The Psychic Rack:** the enemy taken over chosen as it's taken
  ([systems/items.md](systems/items.md#in-reluva)).
- **Maps:** a line without a voice-over's time; the
  triggers' and the enemies' rules, read from the maps' fields; who's in
  a box by where they stand; fighting:
  sight's line starting where the enemy stands, a shot meeting those on its
  line at once; noise: an enemy's patrol carrying on where it left off after looking
  about ([systems/maps.md](systems/maps.md#open-questions)).
- **Items:** a thrown thing's Bounce Sound as it meets a wall, and the
  counts for -1
  ([systems/items.md](systems/items.md#open-questions)).
- **The interface's buttons:** the officers cutting the sight drawn as
  collideable and full height
  ([systems/maps.md](systems/maps.md#open-questions)).
- **The triggers:** the part told of a stopped move the first found
  rather than the nearest
  ([systems/maps.md](systems/maps.md#open-questions)).
- **Numbered targets:** a `CGotoTargetsAI` with none free going to the
  first, and one there first keeping it as another arrives
  ([systems/maps.md](systems/maps.md#in-reluva)).
- **Relocations:** the map shown with those sent chosen and the view on
  the first, and one with no place staying where they stood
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
None yet.
