# SimCoaster: research and upgrades

> **Status:** partial · **Code:** `src/engines/tpw/park/research.cpp`, `src/engines/tpw/ui/park_windows.cpp` · **Checked against:** the recording, the general settings · **Confidence:** guessed unless marked

## Overview

A park's scientists research what isn't on sale yet: attractions, and
the upgrades of those that are. The work goes on in a Research Lab
(`UsageInfo.ThinkingSpace`), which the Attractions menu's Research Lab (834)
opens once there is one. A project costs its research points, paid for in
dollars as it goes, and when it's done its attraction is on sale, or its
upgrade can be bought from the attraction's menu. In the recording the
player builds a lab, hires scientists and starts a project from 14:40 to
14:52.

## How it works

### Projects

The projects to choose from, as the recording's list at 14:42, in
Operation Plughole!, has them *(inferred)*:

- the mission's obstacle, first: "'Operation Plughole'", a Park
  expansion, with no consultant, at its `Obstacle.ResearchEffort` (§ 100)
  ([missions.md](missions.md#obstacles));
- each attraction of the world not on sale whose `Research.Group` is past
  0, no more than the missions here so far allow (`TechLevel.NewMaxGroup`
  in `TechLevel.Theme`: Plughole's 1, and the recording's list is group
  1's alone), and which has a price; its cost, its
  `Upgrades[0].CostOfResearch`; listed by kind, rides, sideshows, shops,
  facilities, then features, as the recording's are;
- each upgrade of an attraction on sale, `Upgrades[1]` and `[2]` with a
  `CostOfUpgrade`, whose `CostOfResearch` is past 0; its cost, that.
    Listed last, "Ride upgrade", with no consultant, as the second
  recording's are (Dizzy Droid, Rocking Rocket, InvenTiVe World, § 100
  each) *(confirmed)*.

The costs are scaled by `Research.CostScaleUp` (1). The list's columns are
the project, its type (`UITEXT` 313 to 320: Ride, Sideshow, Shop,
Feature, Facility, Park expansion, Ride upgrade), its consultant, its
estimated time as a bar, and its cost. Most of the recording's costs are
the settings' (the Goldmine's § 600, the Hot Dog Stand's § 100, the Info
Kiosk's § 150, the Security Camera's § 75, the Trimmed Hedge's § 50),
but the Hypno Clock's and Freefaller's are § 600 where their kind's
default is 300, and the Shooting Gallery's § 300 where its own is 150;
why isn't known. A park with no mission's limit offers every group, as
the unit tests' do.

No project can be started in a mission with `Info.NoResearch` (Operation
Expand!), whose lab isn't on sale ("The research lab will be available
once you've completed the 'Operation Expand!' objective").

The lab has two projects at a time *(inferred: its window's two
slots)*.

### Consultants

An attraction's `RStaff[0].SType` names the kind of staff who must
consult on its research: 1 a gardener, 3 an engineer and 5 a guard, by
the recording's list of projects and their consultants. The others are
guessed in the order of the staff types' strings: 2 a janitor, 4 an
entertainer, 6 a scientist. The project can't be started without one
of the kind employed (`UITEXT` 330, 331); Reluva takes the first of the
kind *(guessed)*. A project is held up (300 to 304) while its scientists
are on strike, none are assigned or in the park, or its consultant's
kind is on strike or none is employed.

### The work

Each day, each scientist assigned and in the lab adds their research
ability, `Researcher.MinResearchAbility` to `MaxResearchAbility` (2 to
6) by experience, times the work rate (`Research.StartingWorkLoad`, 85
percent, which the lab's slider changes) and `Research.SpeedScaleDown`
(0.005). Reluva scales that so one scientist of ability 2 does the
recording's § 100 project in about 30 days, as its window says ("Days
to go: about 30") *(guessed)*. The points are paid for at a dollar each, as "Expenditure remaining:
${14}" (297) suggests, and as the second recording's lab counts it down
(§ 100 at 0 percent, § 46 at 53, § 44 at 55) *(confirmed)*. There two
scientists did the § 100 project about 7 points a day, and a third
halved its "Days to go" at once. Assigned, a scientist
walks to the lab and stays there till the project is done or they're
taken off it.

### Upgrades

An attraction's levels are its `Upgrades[0]` to `[2]`, each with its own
`InitCapacity`, `InitDuration`, `WearRate` and `RunningCost`, though
the running cost an upgraded attraction shows is its first level's
([finance.md](finance.md#the-months-charges)). The menu's
"Buy upgrade" (529) buys the next level's `CostOfUpgrade`, once:

- its research is done, if it has any;
- the park has an engineer trained in Ride Upgrading (`UITEXT` 11);
  Reluva's engineers learn it from any training *(guessed)*.

Bought, it waits "for an available engineer" (`UITEXT` 880), then one
"is on his way" (879): the second recording's Wheel Deal, its upgrade
bought at `ch012` 13:54, its engineer on his way at 14:17
*(confirmed)*. Reluva sends the nearest engineer free who's trained in
Ride Upgrading, the next day if none is free *(guessed)*, and the
upgrade is made over its `DurationOfUpgrade` (2 to 4) by 10 days from
when they get there *(guessed)*; the attraction is closed from when it's
bought, as before. It may be cancelled ("Cancel upgrade to level {3}", 127, in the Buy
upgrade window) for the money back. Then the attraction is
at the level: its window says "Upgraded to level {3}" (38) where it said
"Not Upgraded" (37), and its script gets the level's capacity and
duration in `VAR_CAPACITY` and `VAR_DURATION` *(inferred)*. Fully
upgraded, the game says so (125).

A track ride's add-ons ([tracks.md](tracks.md#add-ons)) are researched
first, as projects of the type "Ride upgrade", by their own names: the
second recording lists "Miniature Dreadnoughts Jump", § 50, and
"Miniature Dreadnoughts Tunnel", § 100, with the go-karts on sale
(`ch012` 12:53 to 13:00), and Buy upgrade offers them only once they're
done (7:40) *(confirmed)*. Reluva offers them while their ride is on
sale or in the park, at their `CostOfResearch`; the tunnel's is 50,
not the 100 the recording lists.

### The windows

At 640 × 480, as the recording shows them:

| Window | Where |
|---|---|
| The Research Lab (14:52; the second recording's `ch008` 3:00, `ch009` 0:58) | `!window_s` at (65, 20), 563 × 378, "Research Lab" (285), help (`b_help`) at (560, 22) by the cross. Two slots, (83, 66) and 145 lower, each with the project's name in quotes while it's researched, "Facility : Info Kiosk", its type first, once it's done, or "*** No Project ***" (291); a frame at (90, 103), 275 × 88, of its progress, days to go, expenditure and scientists assigned (295 to 298), its consultant (299) or none needed (293), what holds it up, or "This project is finished!" (305) in yellow; Edit Project (286) at (374, 118) and Cancel Project (288) at (374, 152), 135 × 22, grey but for a project being researched. Start New Project (290) at (228, 355), 145 × 30. The work rate a slider (`effortslid`) at (558, 61), 32 × 194, + and − at its ends, a knob (`b_vscroller`) on its track from y 85 to 235; under it a scientist's face (`effort`, nine from calm green to frantic red) at (542, 256), the recording's orange at its starting rate; "Work rate" (294) at (532, 321). The tick at (586, 357) *(confirmed)*. A face a ninth of the rate, and a click on the track putting the knob there *(guessed)* |
| Choose a project (14:42) | `!window_s` at (65, 62), 563 wide, "Choose a project to research" (307). Its column buttons at y 118, 30 high: Project (95, 130 wide), Type (231, 78), Consultant (315, 105), Est. Time (426, 73), Cost (505, 67) (308 to 312). The list in a frame at (88, 153), 488 × 145, a row 13 pixels; a message frame at (85, 312), 452 × 42, with why it can't start or else the chosen one's description, an upgrade's its ride's, as the second recording's (`ch009` 1:02); the tick at (546, 322), cancel at (580, 322); help and the cross at (560, 61) and (590, 61) *(confirmed)* |
| Assign staff | the second recording's (`ch009` 1:00): "Assign staff: {16}" (321), the project's name unquoted; "Scientists available to this project" and "Scientists assigned to this project" (322, 323) over panels each with "Name" and "Experience level" headers and a list, a bar for experience; arrows between; below, the consultant (324) or "This project does not need a consultant" (293), and "Note: You have {14} scientists assigned to your other research project!" (326) if any are; the tick and the cross *(confirmed)*. Reluva leaves out 327 when there are none, as the recording does *(inferred)* |

## In Reluva

`Park` (`src/engines/tpw/park/research.cpp`) keeps the projects
(`Park::projects`, `projectChoices`, `startProject`, `assign`), does the
day's research and upgrades (`Park::researchDay`), and buys, cancels,
deletes and renames attractions. `ResearchLabWindow`, `ProjectWindow`
and `AssignWindow` (`src/engines/tpw/ui/park_windows.cpp`) are the
windows; `playPark` opens the lab from the Staff menu, the chooser from
its Start New Project, and the assigning from the chooser's tick or Edit
Project. `reluva-tool tpw window-shot <game folder> <world folder>
<out.png> <lab|projects|assign>` draws them over a new park with a lab
and two scientists. The unit tests (`tpw.unit.park`) research a ride
and an upgrade, buy the upgrade with an engineer trained, and see it
made.

## Sources and checks

- **Where the facts come from:** the general settings (`Research.`,
  `Researcher.`); the attractions' settings (`Research.Group`,
  `Upgrades[n]`, `RStaff[0].SType`); the string tables; the recording at
  14:40 to 14:52.
- **How it was checked:** the lab's and chooser's pieces placed where
  the recording shows them, and `window-shot`'s pictures looked over;
  the chooser's projects, types, consultants and order set against the
  recording's list at 14:42 (`window-shot ... projects -mission 1`): the
  same rows, but for three costs and the Flower Bed, which the recording
  offers to research though its settings put it on sale from the start
  (`Research.Group` 0). The pictures
  haven't been laid over the recording's frames.

## Open questions

- How fast research goes and what it costs; how the estimated time's bar
  is scaled; what the work rate does beyond speed.
- `RStaff`'s kinds past 1, 3 and 5; which staff member consults; what
  `{17}` in 324 is.
- What training gives Ride Upgrading; how long an upgrade takes.
- Why some costs are twice the settings'; why the Flower Bed is to be
  researched; where upgrades come in the list; "Something else" (320).
