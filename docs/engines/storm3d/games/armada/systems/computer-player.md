# Star Trek: Armada: the computer player

> **Status:** partial · **Code:** `src/engines/storm3d/play/computer_player.cpp`, `src/engines/storm3d/play/mission_view.cpp` · **Checked against:** the original running a skirmish in Reluva's x86 emulator, without the shroud, its frames every two seconds and draws every ten, watching its computer player's base · **Confidence:** published (the build lists, the README), where it builds inferred from one game, its stance and the AI's DLLs from the code

## Overview

A skirmish's computer player builds by its race's build list,
`AI\AIPs\<race>_build_list.aip` (`federation_build_list.aip` and the
Klingons', Romulans' and Borg's), in order; and, by the game's own
description of it (`AI\AIPs\Scheduler_README.txt`, shipped with the
game), sends its ships to goals on a strategic map of 400-unit cells
(`AI\strategic_AI_config.txt`) weighed by its personality's `.aip`
priorities. This page covers its building, its stance, its ships'
goals and the AI's DLLs.

## How it works

### The build list

The list is C, read as the game's other settings
([config.md](../formats/config.md)): `the_build_list`, an array of
`Better_Build_List_Element` (`aipdef.h`): a unit's definition, how many
of it, and for a station which base it's by (`m_base_num`, "only used
for stations"):

```text
"fbase",    1,0,    // first base
"fconst",   1,0,    // we only need one at first
"fmining",  1,1,    // two mining facilities
"ffreight", 2,0,    // and two freighters for each
"fturret",  1,1,    // defend the mining stations
"fmining",  1,2,
```

Its counts add up by type: the second `fmining` asks for two in all.

A research station's pod (`borpod1`, its `classLabel` `pod`) is ordered
from the station as a ship is from a yard, and counts as had once
researched. In To the Gates of Sto'Vo'Kor the Borg's list
(`k3borgo.aip`) asks for `borpod1`, `borpod2` and `borpod5` after the
battleship; the program's saves have them by 178.9, 397.3 and 451.9
seconds, and the first gives the cruisers' Auto-Assimilator
(`gborgbor`, by `kling3.tt`), which they turned on the Klingon mining
station *(confirmed)*. The Borg's dilithium, spent on them, kept
within 200 of the program's to 286 seconds after.

### Where it builds a station

A computer player keeps up to ten bases, each a middle where its
stations go (the program's `AI_Base_Building`: `m_base_x`, `m_base_z`,
`m_base_center_id`) *(from the code)*, 0x4180f0 to 0x4186b0:

- **Base 0** is its starbase's spot, taken when it first builds.
- **A base past those it has**, asked for by a mining station, is the
  moon nearest base 0 that isn't a base yet (0x418580), the moon's
  middle its middle. An entry's `m_base_num` is the base it goes by:
  `fmining 1,1` makes base 1 and stands by it; `fturret 1,1` then
  stands by the same moon.
- **The spot** (0x4182f0): tried on a grid 65 apart round the base's
  middle, in square rings out from it, each ring from its corner at
  (−r, −r) along that row of x, then the two ends of each row between,
  then the far row; the first of 300 where the station fits and that's
  more than 100 inside the map's edges. A spot taken is passed over for
  the next 20 tries; if none fits it tries round the next base, and
  the next, back to its own.

The station goes to an idle construction ship whose own `buildItem`s
list it *(inferred)*. Finale 6's Borg Assemblers (`f6bconst`, whose
one item is `bsuperbl`, the transwarp gate) are still idle at their
starting points in the original's save at 51 s, with the Borg's
freighters mining. `finale4_borga.aip`'s list starts with `bbase` and
never asks for the gate, so none of its entries is theirs to build.

Against what was seen: the moon at (5927, 960), the mining station's
first fit is ring 4's first corner, (−260, −260) from it, (5667, 700):
seen at about (5673, 709). The Pulse Cannon's is ring 2's, (5797, 830):
seen at (5803, 839).

### Its stance

A skirmish's computer player starts as every player does (0x4313ca):
`newdefault.aip` for its personality, then its race's build list. A
Medium or Hard one (the Game Setup's kinds 4 and 5; Easy, 3, and the
human, 1, not) then changes how it plays as it gains or loses against
the others *(from the code)*, 0x430600 and 0x4307f0. Every 200 of the
game's updates, 86 a second in the skirmish measured (its counter went
from 1,175 to 2,035 between 34 and 44 seconds), so every 2.3 seconds:

- each player's strength is its units' `maxHealth` added up: 6,000 and
  700 and 700 for a starbase and two construction ships, in the
  original's memory at the start. It's the units' most, which damage
  doesn't lessen (the field beside it is what they have now), so only
  units gained and lost change it;
- the average is of the players in the game with any;
- a player at 1.1 times the average or more turns offensive, loading
  `default_offensive.aip` and `<race>_offensive_list.aip`; one at 0.7
  times it or less defensive, `default_defensive.aip` and
  `<race>_defensive_list.aip`; one between, back to `newdefault.aip` and
  `<race>_build_list.aip`. It loads them only when its stance changes.

The lists of a race differ little (the Federation's three are the same
but for a comment). The personalities differ more:
`default_defensive.aip` has `defend_priority` 10,000. Its
`MAX_EXEC_ATTACK` of 1, and `default_offensive.aip`'s 2 to defend and
none to escort, change nothing: `MAX_EXEC_*` is only read to raise
`MAX_EVAL_*` to it as a file's loaded (0x41b733) *(from the code)*.

### The AI's DLLs

The executable names three DLLs for a skirmish's computer players, by
their difficulty (`RTS_CFG.h`: `EASY_AI "AI_Easy_Script.dsl"`,
`MEDIUM_AI`, `HARD_AI`), but the install has none of them, and nothing
in the program reads the names it keeps for them after registering
them as settings *(from the code)*: a skirmish loads no DLL; the stance
above is the program's own.

The `AI` folder's DLLs are for the missions (`Romulan1S.dsl` imports
`Klingon_Medium_Script.dsl`), a pair a race:
`<race>_Medium_Script.dsl` and `<race>_Medium_Rules.drl`, Romulan's
`Rules` missing from the install *(from the code)*, each disassembled.

- **The script** exports a group named for it (`Federation_Medium`), a
  flag `INIT_AIP` and `init_aip(character &)`. Loaded, it loads its rules
  (`Load_Rules`) and sets `INIT_AIP`. `init_aip` gives the character a
  script, `Toral_army_init_aip` in all four, of one step: load a
  personality for it (`AI_Team_Load_AIP`) and clear `INIT_AIP`. The
  Federation's loads `defensive.aip`, the Klingons' `klingon.aip`, the
  Romulans' `romulan.aip`, the Borg's `Borg.aip`.
- **The rules** watch the group: a character added to it gets a rule,
  `initial_aips`, which fires while `ALWAYS_EVALUATE` and `INIT_AIP` are
  set and calls `init_aip`; taken out of it, the rule goes.

So a mission's computer player put in a race's group loads that race's
personality once. The Klingons' script is the same, built with the C
library's debugging checks (221 KB against 40).

### Watching the original

With the shroud off (Game Setup's shroud list held open and let go on
"Shroud Off, Fog Off"), the computer player started at `Camera_4` (placed
there at random, as [play.md](play.md#in-reluva) has it), its units red on
the minimap; the camera was taken there by a click on it.

- **First,** before 44 seconds, one of its construction ships was
  building a Mining Station: the list's first entry it didn't meet (it
  starts with its starbase and two construction ships). The station
  stood at about (5673, 709), 357 from the nearest moon (5927, 960) and
  369 from its starbase, its builder waiting 99 from it, as the
  player's do.
- **Then,** freighters went to the moon, and by 105 seconds a Pulse
  Cannon (`fturret 1,1`, "defend the mining stations") stood at (5803,
  839): the middle of the mining station and its moon, to the unit.

The positions were placed back in the world from its models in the
draws, relative to its starbase (where its spiral of starting units
puts it), so a camera a little off didn't move them.

### In a campaign

*(from the code)*: a campaign's game makes its slots 2 to 8 medium
computers, whatever the map holds (0x43f725), and the AI manager sets
each computer-run but not thinking (0x430360, 0x418c20). Unlike a
skirmish's, none gets a race's personality or lists (0x4313ca): each
starts with every priority 0, no build list and a think period of 100
(0x41a920), its counters the map's records (0x446640). It thinks only
once a script turns it on: `AI_Team_Load_AIP`, `EnableTeam` or
`EnableAllAITeams`. `AI_Team_Load_AIP` lays the file over what the
player has, each key it holds and its build list if it has one
(0x41c580, 0x41a770): the missions' files (`kling5at.aip`, `rom2o.aip`,
`dominion.aip`) hold the priorities, the forces' least sizes and a
build list of their own, and a script swaps them to change a side's
posture *(inferred)*. A campaign's stances are never weighed
(0x43081c). Units a script has taken (`SetSpecialForcesFlag`) are left
out of the AI's hands (0x4109f0). One enabled without a file has the
personality's name "NO AIP YET!" and does nothing at all, not even its
map (0x418f2e): Federation 1, 2 and 4's enabled players never think.

### Pacing

*(from the code)*: the AI is updated once each of the game's ticks,
from the mission's own update (0x401c00, 0x430490). In a campaign a
tick is a pass of the game's loop, one a frame drawn, as long as the
real time since the last, at most 200 milliseconds (0x4c59a0); a
network game's, skirmishes too, is the session's, 100 at first
(0x4caa20), changed later in a way not followed. So every period below
counts updates, not seconds; 86 a second was measured in the
original's skirmish. Each update, for player t (0x418e60):

- each `recompute_strategy_period` updates (P: 100 without a file, 200
  in `newdefault.aip` and 21 others, 75 in `finale1_main.aip`; most
  missions' files leave it), when the count's remainder by P is t: its
  map, then its plan: its squads kept, its goals weighed, its ships
  matched to them afresh;
- the five updates from 5t on in each P: the orders handed out;
- every update: its build list;
- every 200: the stances, in a skirmish.

The danger map is never lessened: the one function that would, by
`danger_diminishment`, has no caller.

## In Reluva

- **The list** (`ComputerPlayer`): read through the configuration reader;
  the next entry is the first whose type the player has fewer of, built
  or on order, than it and those before it ask for together.
- **Each computer player** has its own counters, starting as the
  player's do, its crew growing by its starbases, its freighters
  unloading into them. Each frame it looks at its next entry: a ship
  it orders from a builder of its with nothing on order, if it can pay;
  a station it gives to an idle construction ship, which flies there and
  pays as it starts, as the player's.
- **A campaign's** other players are computer players as above, off
  till a script turns them on, with every priority 0 and no list till
  a file is laid over them; their stance isn't weighed. One without a
  file does nothing. Their special weapons are paced at 5 seconds times
  the campaign's difficulty's modifier, as in combat.md.
- **Its map** keeps, at each plan, the hottest threat cell it saw a
  unit in and the most enemy stations in a cell it has explored, for
  its special weapons' scores (combat.md).
- **Its updates** are counted at the measured 86 a second, Reluva's
  frames being of no set length: its plan as above, the orders at once.
- **Where a station goes:** by its bases, as the original's, above
  (`ComputerPlayer::siteNear`, `MissionView::siteFor`): a spot fits
  where the footprints' rule allows a station ([building.md](building.md)),
  a spot taken passed over for its next 20 looks.

### Its ships' goals

*(from the code)*: the strategic map is cut into cells 400 across
(`strategic_AI_config.txt`).

- **What a cell holds** (0x41d470, 0x420920): every unit of another
  player that isn't an ally, neutrals' too, seen or not, stations too,
  adds its `maxHealth` times its definition's `attackPower` (0.5
  without; damage doesn't lessen it) to its cell's threat, its
  `intrinsicValue` to the cell's value, and, if it isn't a station, one
  to the cell's ships; stations are counted, ours and theirs, and the
  dilithium moons with any left.
- **Which cell** (0x420920): the unit's place (+0x12c), its model's
  middle rather than where the map put it, cut to whole
  units, its column (x less the map's least x) over 400 and its row
  (the map's greatest z less z) over 400, each cut to a whole. Rows
  count from the far edge, so a unit within a unit past the line
  between two cells is still in the cell below it *(from the code)*. In
  The Alpha and the Omega, Part I, the Enterprise stops at z 1198.7 in
  the program and at 1200.07 in Reluva; the program's memory at 424
  seconds has it in the cell from 800 to 1200 with Sela and Martok,
  three battleships' threat, 4,500 *(confirmed)*. Call to Power's
  starbase, placed at (4808, 5932), is at (4799.3, 5926.7) in the
  program's memory, the middle of its model's box as Reluva works it
  out to 0.3; so it's in the cell west of the one its place is in, and
  the Cardassians' memory has its threat there with Sela's and a
  cannon's, 5,236 *(confirmed)*. The same place is the one a cell is
  seen from (0x420d90), an escorted ship's (0x419d10), and the one a
  ship is ordered from (0x4107e0) *(from the code)*.
- **The threat spreads** (0x41ff40), `strategic_AI_config.txt`'s two
  cycles of 0.8: each cycle each cell over 25 gives each of its eight
  neighbours the most of what it has and 0.8 of its own, over 1.41
  corner to corner; what's under 25 is then none. The personalities'
  own `relaxation_cycles` and `relaxation_coefficient` aren't read.
- **Distances** are steps, eight ways, from the nearest cell with our
  stations, and with theirs; without any, the map's longer side.
- **A cell is seen** once one of the player's units has stood in it
  (0x420d90), not by what its sensors reach.

Each cell has a goal of each kind, valid or not; a valid one's raw
priority is, in whole numbers (0x40e4a0 to 0x410390): the steps from
the enemy's stations times `distance_from_enemy_priority_modifier` and
from ours times `distance_from_home_priority_modifier`;
`perimeter_priority` on the ring of cells next to ours (not the map's
edge); and:

- **attack** (their ships there, none of their stations): their ships
  times `attack_troops_priority`, the value times
  `intrinsic_value_bonus`, and the moons times `resource_priority`;
- **defend** (our stations there): our stations times `defend_priority`
  (the program reads no `defend_buildings_priority`), their ships' and
  the moons';
- **attack base** (their stations there): their stations times
  `attack_enemy_base_priority`, less their ships', with the value and
  the moons;
- **explore** (a cell not seen, next to one seen): `exploration_priority`;
- **resource** (moons there): the moons' and their ships';
- **escort** (one for each of its freighters and construction ships,
  made as the ship comes and gone with it, 0x419d10): by the cell the
  ship's in now, `escort_priority` with the distances and perimeter, no
  more; it wants `min_escort_force` ships, and its point is where the
  ship was when it came (0x40f060).

The danger term (`avoid_danger_priority_modifier`) is in each but
exploring's, its map always empty. A goal wants the spread threat in its
cell times `max_matching_force_ratio` in strength, a ship's strength its
`maxHealth` times its `attackPower`, and at least `min_attack_force`
ships (to attack a base too), `min_defense_force`, `min_resource_force`
or `min_exploration_force` (0x411ac0). Each ship's match with each goal
is the goal's priority, and its distance to the goal's point, x and z
added, in units, times `distance_from_goal_match_modifier`, whole, and 1
(0x410640). Not read: `min_matching_force_ratio`, every `max_*_force`,
`attack_region_priority` and `scripted_priority` *(inferred)*.

`MAX_EVAL_<kind>` caps how many goals of a kind are bid on, taking
them in the order of their priority, lowest first, as the program
sorts them, which looks like a slip; 0 none, -99999 (before any file)
all (0x4142e0).

**Committing** *(from the code)*:

- **Squads:** each of its craft, armed or not, but freighters,
  construction ships, stations and those a script holds (special forces,
  or its own orders), starts as a squad of one, kept from plan to plan.
  Those of a goal a walk orders and finds done then go on as one new
  squad (0x4107e0 returning 2, 0x414ac0), paired at the next plan. Only
  an explore or escort goal can be found done there: the attacks' and
  the defences' tests read the map made at the plan (0x40eba0), by which
  they weren't, an attack on a base's is skipped before it's sent (below), while
  an escort's reads whether its ship lasts (0x40f2d0), and an explore
  goal's whether its cell is still 1 step from the cells seen (0x40f590,
  0x41ec50). That last is a grid the program keeps one of for all the
  computers, made again at each one's plan (0x617c5c, 0x41d470): a walk
  reads the last computer's to plan, its own or another's, and so finds
  its explore goals done wherever that one's seen cells aren't next to
  them. At each plan every goal is tested again on the map just made,
  and one done with squads its last walk sent (a list on the goal,
  counted at +0x68) gives their ships one new squad, paired with every
  goal (0x414090, 0x414ac0): in Assimilation the attack at (9000, 9400)
  is gone between 85 and 95 s after the program's save at 449.2 is
  loaded, and its battleship with the second wave's cruiser, let go at the
  wormhole's far mouth, make one squad paired with all 132 goals, which
  goes for the Borg fleet *(confirmed)*. An explore goal is tested by
  the steps the plan has just made again from the cells seen, which its
  ships mark as they go, so one whose cell a ship has stood in since the
  last plan is done there, while its ships are still sent. In Call to
  Power the battleship from the yard at (5208, 360), going for the
  explore goal (5400, 3000), was given (5000, 1800) as it passed 308
  from it at about 437 seconds, coasted into its cell, and at the next
  plan was a squad of its own paired with all 62 goals; with two idle
  destroyers it made the three ships the attack on the mining station's
  cell, (5800, 6200), needs, and they set out at about 440
  *(confirmed)*. Reluva does this for attacks, done with no enemy ship
  left in their cell, and for explore goals. In The Alpha and the
  Omega, Part I, the program's Cube3, ASS and ASS3, last sent
  exploring, are paired with explore goals only at 397 and 424 seconds,
  and never bid for the attack on the player *(confirmed)*. A ship lost
  or taken leaves its squad.
- **Pairings** *(confirmed)*: a squad bids only for the goals it was
  paired with, and a pairing is made only when its goal has none (a
  new goal, or one back under the caps or no longer done: every squad,
  0x414620) or its squad is new (every goal under the caps, 0x4146d0),
  and only if the squad has a ship it may send then (0x4144d0: no bid
  while its average utility is unset). A goal done or past the caps
  loses its pairings (0x4143e1). A ship just built is in its yard's
  build queue (`QueueManager`, which sets the unit's 0x67c that
  0x4109f0 refuses, 0x54b630) while the yard pushes it out: till it's
  past the yard's radius and its own, and a tenth more, from the yard's
  middle along its heading (0x54d6a3), then the yard orders it to its
  launch point, and taking that order clears 0x67c (0x4255a0)
  *(from the code)*. Joining a wormhole's queue sets 0x67c too
  (0x54cba0), and it holds till the ship is out: read in the hosted
  original's memory in Assimilation, the third Romulan wave's ships held
  it while their command was 8 and not once out *(confirmed)*. A squad
  new while it's held is paired with nothing, and gets only goals bare
  after. In Assimilation the
  program's first Romulan wave of four, waiting at the wormhole's far
  mouth from about 204 seconds, took no goal till the attack at
  (9000, 9000) came at 228.3: the Klingon freighter leaving its station
  for the moon, its cell's only enemy ship. The cruisers went for it
  then, the destroyers at 230.8, over the attack at (8200, 1800) on the
  Borg fleet worth 250600 *(confirmed)*. Its freighter had come back
  through that cell at about 204, as the wave came out of the
  wormhole *(confirmed)*. Reluva's wave, out by about 193 (see
  [wormholes](wormholes.md#going-through)), took the same attack at
  208.4, its freighter going out through the cell, the attack done at
  the next plan and the wave's ships then one squad going for the Borg
  fleet *(confirmed)*: Reluva's freighter came round about 20 seconds
  ahead of the original's, by its first round
  ([mining.md](mining.md#in-reluva)). In Call to Power the third
  destroyer from the yard at (6101, 2246), out at 400.9 seconds, was
  sent exploring a few seconds later, still on its way to its launch
  point *(confirmed)*. Read in the hosted original's memory in Gray Eminence at
  700 and 820 seconds: the three scouts built before the attack AIP
  was loaded, and the latest ship, had all 105 goals; the nine built
  between, 9 to 14 each, a defend goal and explore goals; only the
  first four bid for the attack on the Klingon start, 138 of the 1416
  it needed, so it wasn't sent. Why the latest had them all isn't
  known. After a load every squad is new *(inferred)*. In To the Gates
  of Sto'Vo'Kor, read in the program's memory as its first Cube is
  built and sent, it's paired with one attack at its yard, then that or
  another attack and five resource goals by the Klingon mining, which
  it goes for; never an escort *(confirmed)*. An escort goal is one
  goal from its ship's coming to its going, wherever the ship is, so
  its pairings last as the ship goes from cell to cell, and it's never
  bare to a later squad *(confirmed)*: taking it as a new goal at each
  new cell kept Reluva's Cube escorting at home, the attacks it was
  paired with wanting two ships, till about 380 seconds.
- **A plan** lets every commitment go and makes each squad's bid for
  each goal it is paired with: its utility the whole average of its
  ships' (0x413a30, 0x412150); the bids sorted best first.
- **The bids' order** *(confirmed)*: the bids are one
  list kept from plan to plan, a bid for each pairing, each new one put
  at its front (0x414546): first a new squad's, its goals as its kind's
  lists of goals hold them, attacks and bases, then escorts and
  defences, then resources (0x4146d0, the lists linked at 0x430ba0);
  then a bare goal's, its squads in their list's order (0x414620). Each
  plan sorts the list by utility with a stable merge sort (0x414da0),
  so bids tied keep the order they had. Read in the program's memory in
  Unholy Alliances at 107.5 seconds, the attack on the player's start
  at (1000, 200) had the special ship's bid first at 7297, the cruiser
  `kcruise10`'s at 7296, then `kcruise28`'s and the destroyer
  `kdestroy6`'s tied at 7294, `kcruise28`'s first: the three are sent,
  as their 108, 202.5 and 225 meet its 428. Sorted by squad, Reluva put
  the destroyer before the cruiser, and sent the cruiser elsewhere.
  Read in the program's memory in Assimilation at 555 seconds
  *(confirmed)*: the third Romulan wave's four ships, out of the
  wormhole, were each a squad paired with the attack at (9000, 9000)
  alone, all bidding 50014. The special and the two cruisers were
  sent, and at 560 were one squad paired with all 26 goals, going for
  the Borg fleet. The destroyer, out first at 523 and so last of the
  tied bids, was left a squad of its own, paired with (9000, 9400).
  The home battleship, `rbattle27`, was in a squad with the cruiser
  `rcruise129`, paired with 24 goals and bidding most for attacks on
  bases. In Reluva that battleship was a squad of its own paired with
  (9000, 9000) only, bidding 50055, and the wave's squads were
  numbered by unit, the destroyer's last and its bid the first of the
  tied. So the battleship and the
  destroyer were sent and made the new squad at 546.5, and the
  destroyer was lost at the Borg fleet by 580.
  The battleship's squad is the same in both to 510: one ship, paired
  with the attack on the Klingon freighter's cell each time it's bare.
  Read in the program's memory at 520.0 and 527.0 *(confirmed)*: at 520
  it's paired with (9000, 9400) and the wave is still in the
  wormhole's queue. The freighter comes into (9000, 9000)'s cell at
  about 525, after `rcruise129` is out, so the bare attack is paired
  with both. The walk sends both, and by 527 they are one squad paired
  with 25 goals, `rcruise129` going for the Borg fleet. The wave's
  next two out are paired with (9000, 9000) alone. Reluva's freighter
  is in that cell from about 516 to 525, 10 seconds earlier, by its
  shorter rounds ([mining](mining.md#in-reluva)). At 516.3 the wave is
  still held (its destroyer out at 517), so only the battleship is
  paired. When the freighter is back at 544, all five of the wave
  are, against the program's four at about 552.
- **A walk** (0x413a90), on each of the five updates after: down the
  bids while ships are free, a goal not yet met takes every free ship
  of the squad, not stopping at enough; one met is ordered, and one
  defending or escorting whatever it has. A goal met or done takes no
  ships (0x412300). An attack on a base is done where a grid kept for
  all the computers has no station: the enemy stations by cell of the
  last computer to make its map, its own or another's (0x617c54, filled
  at 0x41d53b, read by 0x41ea30 from 0x40e5d0) *(from the code)*. As
  the plans go by slot and each one's walks come five times its slot
  later, that is the highest slot's map, and only its computer attacks
  bases where its enemies' stations aren't another's too. In Unholy
  Alliances, read in the program's memory at 111.5 seconds, just after
  the opening: the Klingons (slot 2) have the same goals as Reluva's,
  the Borg base at 9000 and their other bases' cells, each with its
  bids, but every attack on a base is done and has no ships, the grid
  holding the Klingons' own stations, the Borg's enemies; so their
  special ship and two cruisers go for the attack on the player's start
  at 7350, and five more for the Borg guards at (5000, 1400)
  *(confirmed)*. Each plan takes the ships afresh in the bids' order,
  so a ship nearing a goal can push another out: read every second,
  at 56.1 seconds the destroyer `kdestroy7`, on its way south with the
  attack at (1400, 200), bid 7305 for the start's attack to the special
  ship's 7304 and took its place. The special ship was sent at the Borg
  guards, and the two cruisers flew on at their own speed, at the
  player's start by 127.3 *(confirmed)*. In Reluva the two destroyers
  leave that attack for the Borg guards by 47 seconds, while the
  program's keep to it; so the special ship keeps its place, holds the
  cruisers to its 45 ([movement](movement.md)), and they reach the
  start about 25 seconds later. The parting is a near tie in the
  formation's slots ([movement](movement.md)): sent at 37.1 seconds,
  the program's grid gives the slot beside the leader to `kcruise135`,
  407.5 from it, over `kdestroy7` at 408, so the destroyers fly
  beside the leader and keep ahead of `kcruise135` in the bids; in
  Reluva, sent at 37.0 with the leader 11 further south, `kdestroy7`
  takes that slot at 411.6 to 417, and falls behind it *(confirmed:
  the slots worked from the positions read in the program's memory
  give its offsets)*. Reluva tests the same grid, made at each plan. Then the least of the goals
  started and short is let go, its ships barred from it till the next
  plan (0x414780). Ships at goals left short get no new order. In A
  Line in the Sand, read each second in the program's memory, two
  attacks at 2900 each hold three of the Borg's second wave, short of
  the 4 that `min_attack_force` asks; the one on (3400, 5400), made
  first, is let go, and the other, on the player's freighter's cell,
  keeps its three till the freighter leaves, when they become one
  squad *(confirmed)*.
- **In memory**, read in A Line in the Sand *(confirmed)*: a computer
  player's scheduler is at its +0xdc (0x418fd4), its team at +0xa4.
  Its bids are a list headed at the scheduler's +0x8c, each bid in its
  node from +8: its utility at +4, its squad at +8, its goal at +0xc.
  A squad's ships are a list headed at its +0x10, each entry's unit
  handle at +0xc. A goal has its kind at +4 (1 an attack on a base, 2
  an attack, 3 a defence, 5 exploring, 6 resources), its priority at
  +0xc, the ships and strength it wants at +0x30 and +0x38, those
  committed at +0x44 and +0x4c, the squads its walk sent counted at
  +0x68, and its point at +0x74.
- **Orders** (0x4107e0): no goal names a target. Those further from
  the cell's middle than twice their `rangeScan`, or than once it and
  not already fighting, go there together in formation; nearer, each
  is given order 7 with no target (0x4108da), as AI_Attack without one
  gives, a hunt (below). The order sets only its own fields (0x46aae0),
  so a ship keeps the move it had. The hunt heads for its alert's
  target or, with none, its path's end (0x42e160), but for an order
  taken up with no point or target, as the walk's is, which sets the
  flag that has it give the ship's own place (0x42600f): further than
  its reach less 50 it moves there (0x42caa0); nearer, a ship with a weapon
  aimed at places (`targetLocation`, the weapon record's +0x34) only
  takes the target and keeps its move, and any other attacks it, the
  fight's movement taking over (0x428133) *(from the code)*. In
  Assimilation the program's Raptor of the second wave, artillery,
  ordered so about 450 from the cell's middle, flew on at the same
  speed into the Borg fleet; in A Line in the Sand a Borg battleship
  hunting by the player's turrets keeps no goal of its own, only the
  turret it's after *(confirmed)*. One still on
  order 7 within twice its `rangeScan` is left to it
  (0x4108ce). In Assimilation the Romulan raiders sent at the player's
  Borg fleet flew in among it and died *(confirmed)*. Escorts follow
  their ship (0x40f1b0). A ship sent where the planner finds no way is
  stopped, and sent again each time the goal's ships are walked: in
  Assimilation the Romulan home ships, ringed by asteroid fields, are
  committed to the Borg fleet's cell and others but never leave home,
  so the second raid is the script's wave alone *(confirmed)*
  ([movement](movement.md#the-path-planner)).
  Call to Power's first Cardassian raid comes of exploring so
  *(confirmed)*: a destroyer out of its yard at about 379 s, going
  round two at its point (see [movement](movement.md#steering-from-the-code)),
  runs on into the cell west of it, which seen makes (5400, 3000) a
  new goal; that destroyer is paired with it alone and sent there,
  stopping at (5897, 2909) behind the asteroid fields that wall the
  yards' corner. The battleships are then paired with the new explore
  goals by those fields, one going for (5400, 3000) from the west;
  between 420 and 440 s their goals are done, and the battleship and
  two destroyers, each a new squad paired with every goal, go for the
  Romulan mining station's cell (5800, 6200), three ships by 480. Some
  of those explore goals' middles lie in the fields, where every plan
  fails and the ship sent stands, as the program's destroyers did at
  420 s; and one within `rangeScan` of its goal's middle but outside
  its cell hunts there with nothing to find. Reluva follows the same
  steps, but which ship ends on which goal differs by a few seconds
  here and there, and in its runs every explorer was left so, standing
  or hunting, and no raid came by 637 s *(inferred)*.
- **Exploring scouts:** in a skirmish, a scout of its standing idle is
  given the explore order and is out of the scheduler's hands for good
  (0x428bd5): from 500 round where it began, the cell not seen nearest
  it, the radius 500 more when there's none, to the map's width times
  1.414; a cell it's stuck short of, not a unit further in 6 seconds,
  counted seen (0x42a2a0). Not in a campaign.
- Not read: `persistence_modifier`, `patrol_one_in_n` and the four
  `*_raw_bonus` and `*_bid_bonus` keys.

How its ships fight once sent: the scheduler only commits them to a
goal's cell; the fighting is each craft's own (`CraftProcess`). One
whose target is gone or dead takes another (0x429e60, 0x42a860):
the nearest unit of another player anywhere the player sees (a radius of
100,000), and, for a computer player's craft only (its player's
record's +0xa8), not one with three units or more within 125 of it, the
searcher aside, the target itself among them, which spreads its attacks
(0x433360) *(from the code)*. That the units counted are ships (their
flag 0x80) is *(inferred)*.

A hunt, order 7 with no commanded target, picks its target afresh
each update (0x427f10) *(from the code)*:

- **The survey** (0x424020): the units in the square of its sensors'
  reach about it that the map's grid holds (0x40e850), each of
  another player's that its player sees. The grid, made again each
  update from the units' list (0x465360), has cells 200 across, a
  unit's by its place over 200, rounded to nearest; each is put at
  the head of its cell's list, so the last listed comes first
  (0x46547a). The survey goes by rows of z, then x.
- **Its picks:** the enemy with the most `attackPower` to its shields
  (its `attackPower` alone under 1 shield), the first of those tied;
  the one with the most shields; and the nearest by hull, which the
  survey never gets past the first it meets, as it keeps 1 for the
  best distance after it (0x4243f3).
- **Which it goes for:** the most dangerous while it's within its
  longest weapon's range less 50, middle to middle (0x4281a9); else
  the first met (0x428244), flown at and attacked once it's within
  that; with none met, it stops where it is (0x428337) *(from the
  code)*. Call to Power's Cardassian battleship, given the walk's hunt
  461 from an explore goal's middle at 421.8, posted that stop at its
  own place 7 ms on, and again after each walk's order 7 *(confirmed)*.
  Its guns meanwhile are on what its alert holds in reach
  (0x42e160).
- In Unholy Alliances, read in the program's memory every half
  second, the Klingons' two cruisers held the player's `rcruise1257`
  from 400 out, their alerts on Sela only till it came in reach: its
  cell (5, 1) came before the scouts' (6, 1), `rcruise1258`'s (7, 1)
  and Sela's (6, 2) *(confirmed)*.
- In Reluva the units' list is its own order of units, which is taken
  to be the program's *(inferred)*. Taking the first by that order,
  and out of its reach the nearest in reach, Reluva's went for Sela.
  The square is kept exact, where the grid's cells may widen it.

In Reluva each computer player plans and commits so, as above
(`Strategy::plan`, `Strategy::walk`, `MissionView::walk`), with the
personality of its stance, or its mission's; a unit's `maxHealth` is
its shields' most, as Reluva keeps it. A ship already on its way to
the cell isn't sent again on each walk, a choice of Reluva's own; the
explorer's path map isn't asked whether a cell can be reached. And any
armed unit, the player's too, with nothing to attack,
takes the nearest enemy in its weapons' reach *(guessed)*, crowded or
not: the alert's search (0x42e660) counts no one near *(from the
code)*. The crowd rule is only the next-target search's, which Reluva
doesn't keep apart; with it in the alert's pick, the Twilight Hour's
Enterprise group sat idle among a pack of Borg interceptors.

In Reluva (`ComputerPlayer::stanceFor`, `MissionView::weighStances`),
each Medium or Hard computer weighs its stance every 200 / 86 seconds,
its strength its living units' `maxHealth`, and loads the stance's personality
and list when it changes; an Easy one stays as it starts.

## Sources and checks

- **Where the facts come from:** the build lists, `aipdef.h`, the
  scheduler's README and `strategic_AI_config.txt`; its code for where
  stations go (0x4180f0 to 0x4186b0, the fields' names from its
  saving them, 0x417f90); the original's
  frames and draws over three and a half minutes of its computer
  player; its code (the stance, 0x430600 to 0x430b97, and the start,
  0x4313ca) and two dumps of its memory, 10 seconds apart, for the
  players' strengths, the Game Setup's kinds (the human 1, the Medium
  computer 4) and the updates' rate; the AI folder's DLLs, disassembled.
- **How it was checked:** the unit tests (`storm3d.unit.play`) read a
  build list as the game's and pick its next entries from the starting
  units on, find the original's two spots by a moon and the rings'
  order, take each stance at its bounds, and give the scheduler a small
  map: the threat spread, the goals and their priorities as the code
  has them, and two ships committed together to a strength one alone
  couldn't give; `engine-shot` of a skirmish without the shroud: the computer
  player's construction ship off to build, and more of its units by two
  minutes.

## Open questions

- When a craft looks for a target as far as its player sees, rather
  than in its weapons' reach (its alert, its orders); none of its
  warships were seen in the minutes watched.
- How a network game's tick length is set, and so whether 86 updates a
  second holds on any machine; a campaign's run as fast as it draws.
- How a computer's ship sent off to explore picks its point while it
  fights (0x429050).
- Why an explore goal done by a plan leaves its ships in their squads
  (The Alpha and the Omega, Part I), when an attack done by one makes
  them a new squad (Assimilation): both go through 0x414090.
