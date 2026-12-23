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

- **An install without its movies:** Missing Content says so when
  `DATA/Movies/Intro.bik` isn't there, but whether any of the
  installer's choices leaves the movies on the CD hasn't been seen; an
  installer's run would settle it (`stawayteam.cpp`, `missingContent`).
- **The CD's readme and manual:** an import copies `readme.rtf` and
  `Extras/Help/Manuals/manual.pdf` where it finds them; the install has
  them ([research/file-survey.md](research/file-survey.md)), but the CD's
  `Setup` folder's weren't listed.
- **The original's saves:** the first officer chosen the one shown
  ([systems/menus.md](systems/menus.md#the-originals-saves)).
- **The original's saves as Reluva writes them:** not yet loaded by the
  program; the officers' parts, Banter Used's length and a queued action's
  `Item` key as the retail saves have them, the picture's 129x96
  ([systems/menus.md](systems/menus.md#writing-the-originals-saves)).
- **Skipping a camera script:** the info line cleared, as Reluva reads
  `0x5c9d80`'s empty message
  ([systems/maps.md](systems/maps.md#in-reluva)).
- **Maps:** a line without a voice-over's time; the
  triggers' and the enemies' rules, read from the maps' fields; fighting:
  sight's line starting where the enemy stands, a shot meeting those on its
  line at once ([systems/maps.md](systems/maps.md#open-questions)).
- **Choosing:** the box taking an officer by the figure their clicks
  take, not their frame's own bounds; and a shot's line to the muzzle
  stopped by one within 8 of it
  ([systems/maps.md](systems/maps.md#in-reluva)).
- **Relocations:** one with no place staying where they stood
  ([systems/maps.md](systems/maps.md#in-reluva)).

## Guessed

- **Writing the original's saves:** the name `Crouch` for the crouching
  move's speed, and a killed enemy's state, sequence and `Collideable`,
  which neither retail save has ([systems/menus.md](systems/menus.md#writing-the-originals-saves)).

## Settled

<!-- Items confirmed or corrected since: the date, and how. Once the page
it belongs to says so, an item can go. -->
- **December 2026, from Missions 10 to 18 of the recording, and traced
  after:** the End Game Menu holds the game, Pause Time shown, as every
  window over the map does (`0x5b9de1`), not going on under it as was
  read; the dialog's typed out, 90 characters a second (`0x568d68`); a
  relocation keeps who's chosen, the view going to the chooser's
  (`0x5cad71`), not choosing no one
  ([research/walkthrough-recording.md](research/walkthrough-recording.md)).
- **December 2026, from a recording of the original:** Pause Time's
  strip and words along the view's bottom at `Pause Pos`, not its top;
  the pause button the mission's clock, at the strip's right end
  (traced after, `0x5c4060`); the health bar cut from the top; the More
  Indicator drawn; the hover and hurt pictures over the heads (traced
  after, `0x5e2ac0`, `0x5e2be0`)
  ([research/walkthrough-recording.md](research/walkthrough-recording.md)).
- **December 2026, traced in the program:** the team bar's hover, 4 a
  second in and out, and hurt, a quarter second on and off for 2 seconds
  from the last hit (`0x481760`, `0x481690`); a picture drawn at a level
  blended with what's under it by it, as Reluva's debriefing and hover
  take it (`0x44dae0`, `0x44f8d0`)
  ([systems/maps.md](systems/maps.md#the-interface)).
- **December 2026, traced in the program:** the team bar's heads, grey
  and half as bright as their officer's not chosen, the colour going and
  coming back at 4 a second (`0x481820`, `0x4db610`, `0x4db030`)
  ([systems/maps.md](systems/maps.md#the-interface)).
- **December 2026, traced in the program:** the More Indicator is drawn
  on every bar place with an item, over its frame and under its icon, so
  seen only where the icon leaves its corner clear; the pop-up's places
  have none (`0x422e69`, `0x424a85`), as the recording shows
  ([systems/maps.md](systems/maps.md#the-interface)).
- **December 2026, traced in the program:** a roster's count of -1 for
  a gadget with Rounds gives its item -1 rounds, which can be chosen and
  is gone after one use, as Reluva's Rounds of 1
  ([systems/items.md](systems/items.md#what-an-officer-carries)).
- **December 2026, traced in the program:** an officer's muzzle before
  their first shot is their feet, and after a change of weapon the last
  fired's (`0x4a6ade`, `0x4a7d75`; saved as `LastDischargePosX` and
  `LastDischargePosY`); the beams' `+0x10` is the shooter's `Debug/Current
  Target`, an officer's gun clicked on a character having it, an enemy's
  `CShootWeaponBehavior` none, aiming 200 ahead (`0x4fcbf3`, `0x43d1ab`,
  `0x561c42`); the muzzle's across is shortened to 0.7128 (`0x4a7e2a`);
  a `CGotoTargetsAI`'s AI Done, its flag 0, ends an officer's process
  step as any does, the `CPlayerAI` taking it whatever its flag; the step of `0x415c20` for one
  officer points the first player-controlled character's
  `CPlayerControlAI`, which no map or model has (`0x415c68`); a joined
  character's `CBorgAI` goes on acting, only a pause holding it
  (`0x4347d0`, `0x4341d0`), though every map takes its joiner's off
  first; a particle meeting something tells it, so a collide trigger
  Triggered By Anything acts (`0x4effe8`, `0x4efac9`), and a Collidable
  one stops others by its model's Bounds Poly, as Reluva's now does.
- **December 2026, traced in the program:** in a save, the game's
  clock runs on from one mission to the next, so `Total Time` less
  `Mission Time` is the missions before (`0x5c3966`, `0x4f8540`,
  `0x4f790e`); a team member's move state is 0 crouching, 1 walking, 2
  running and 3 running as sent with Ctrl (`0x4aa000`); a trigger's
  `Next Repeat Time` is on that clock (`0x417797`); and an officer's
  order is a `CPlayerMoveToPos` whose `Final Pos` is the place clicked
  (`0x53b1d0`, `0x5b7e50`), which Reluva now sends them on to.
- **December 2026, traced in the program and the saves:** a save's
  `Total Time` is the game's clock, `Simulation Time`, the 0.017 a
  Mission 1 save has past its `Mission Time` (`0x5c7bc4`, `0x5b484d`);
  the program saves no noises (`0x5191a0`) and no voice-over playing
  (`0x5b3c96`).
- **November 2026, traced in the program:** a `CGotoTargetsAI` with none
  free gives up without its Done Action, and one that finds its target
  taken as it arrives gives up too (`0x437ae4`); a process's shot's line
  is tried to the muzzle, only characters stopping it (`0x5603fc`); the
  box takes those whose figure it touches (`0x56a2bd`); the officers are
  collideable and full height by their flags' defaults (`0x548860`); the
  part told of a stopped move is the nearest (`0x4ef720`); a
  relocation shows its map with the view on the last placed
  (`0x5cad46`; who's chosen corrected since, below), and a spawn point
  arrived at runs its Spawn Action (`0x415c20`); a thrown thing's Bounce Sound is the ground's,
  not a wall's (`0x51fe28`); letting go of the Psychic Rack chooses
  Slovaak (`0x43bb8c`); a skip doesn't begin again a last step already
  playing (`0x478280`); particles' Tries To Collide, Collidable,
  Rotate Velocity and Use Particle As Shot (`0x524e11`, `0x5209cc`,
  `0x524b52`); a process going on as its `CGotoTargetsAI` gives up
  (`0x53a680`); the Psychic Rack choosing no one as it takes over
  (`0x5b6c40`); a skip past a beam-in leaving the team hidden
  (`0x583984`); the paths' walk, and a patrol begun again as it's
  entered, a path at its nearest corner (`0x532e20`, `0x42942a`).
- **December 2026, traced in the program:** a team-selection figure's
  click by its frame's runs (`0x4b7960`); the briefing's scroll bar
  (`0x4e81c0`); the `.rds` reader's lines (`0x4ae9c0`); frm16's flags and
  bytes 10-11 (`0x4b3d20`); `BlackBias.pal` loaded and unused
  (`0x44bbca`); the class table's five unnamed properties (`0x4c2c20`).
- **December 2026, from two saves the original wrote** (a new game's and
  Mission 1's at three minutes): the `.sav` compressed (`0x5c7cf1`);
  the team in `Current Team Member`; `Discovered Items` by the
  definitions' names in order; a character's `Cur Damage` the hurt it's
  taken (`0x495220`); the saves' folder `Save Game`, and the save made
  as each mission begins, the first an installation makes having no
  `.DSC` (`0x5c3057`, `0x40d7b0`).
