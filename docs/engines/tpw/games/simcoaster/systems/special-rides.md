# SimCoaster: special rides

> **Status:** partial · **Code:** `src/engines/tpw/park/special_rides.cpp`, `src/engines/tpw/ui/info_windows.cpp` · **Checked against:** the settings, the string tables, the second recording · **Confidence:** guessed unless marked

## Overview

Each world has a few special rides standing in its prebuilt park,
boarded up: Land of Invention's Giant Waterwheel (1160), Meka Bird
(1170), Steaming Log Mill (1180) and a boating lake also named "Meka Bird"
(1110: "Is this the lake/boat ride?", its settings' comment asks); Polar
Zone's and Arabian Nights' likewise. A special ride is activated with
golden tickets and staff trained in the abilities it needs, and then it
runs as any ride does. Its challenge, set once it's open, gives the
promotions to Senior Manager and above ([challenges.md](challenges.md)),
which missions 4, 10 and 14 need ([missions.md](missions.md)).

## How it works

### The settings

A special ride's own settings (`rides/vict_hs/vict_hs.sam`):

| Setting | What it is |
|---|---|
| `Info.IsSpecial` | 1 |
| `UsageInfo.GoldenTicketCost` | "Golden Tickets required to open" (1 each) |
| `SkillSet[n].Num` | "skill and number of staff required": so many staff with ability n + 1 (`ABILITIES.str`), the settings' numbers being "from the defines … minus 1" (`FIRST_AID 8`, `WATER_DRAINAGE 9`) *(confirmed)*: the second recording's waterwheel, `SkillSet[9]`, asks for a gardener with Water/Drainage (10); where it's given twice the last counts |
| `Info.Hoarding` | the hoarding round it till it's activated, a grid of its shape's size ([hoardings.md](../formats/hoardings.md#a-special-rides-hoarding)) |

Land of Invention's need Water/Drainage (10) and Landscaping (12) for
the boating lake, Water/Drainage for the waterwheel, Logging (14) and
Construction (2) for the Meka Bird, Logging and Tunnelling (5) for the
log mill. The tour rides of Polar Zone and Arabian Nights cost a ticket
and no staff, and aren't marked special; Reluva takes a golden-ticket
cost as making a ride special.

### Abilities

Each ability is learnt by one kind of staff in training: as the missions'
`ObstacleStaff` pair them (mechanics construction, rock blasting,
demolition, tunnelling and stonemasonry; handymen rubble removal;
gardeners water/drainage, landfill, landscaping, excavation and
logging), engineers ride upgrading, janitors firefighting ("train a
janitor so he can extinguish", `TAG_SYSTEM` 116) and guards first aid
("Call guard for first aid", `UITEXT` 659) *(inferred)*.

An ability must be discovered before staff can learn it ("Undiscovered
ability!", 114). The scientists discover them in their research for the
missions' obstacles ("Your scientists have discovered the Landscaping
ability", `TAG_SYSTEM` 157 to 160): Reluva takes an ability as discovered
once an obstacle needing it has been researched, and ride upgrading,
firefighting and first aid as known from the start *(guessed: no
obstacle needs them)*.

The game has the player choose what a member of staff learns ("Select
Ability To Learn", `UITEXT` 705 to 712); Reluva picks what the current
mission's obstacle needs of their kind, else what a special ride waiting
to be activated does, else ride upgrading for an engineer.

### Activating

Clicking a special ride that's boarded up opens its window ("Special
Ride: {0}", 116), as the second recording shows it (`ch012` 12:36)
*(confirmed)*: the ride's model turning in a frame on the left; on the
right a list headed "Name", "Training" and "Employee Assigned", a row for
each member of staff needed with their kind, the ability or
"Undiscovered ability!" (114), and the one assigned; under the rows "You
also need {50} Golden Ticket (you currently have {51})" (986, 987); below
the list an "Activate Ride" button (984) and a red cross. The text 985
("You will need staff trained in the following abilities...") isn't
shown, nor the header buttons 982, 697. "Training" is in no string table;
Reluva takes `STAFFSTATES.str`'s line 8, which reads the same
*(guessed)*. The note that some abilities aren't discovered yet (115) is
put under the tickets' line *(guessed)*: the recording's ride had them
all. The button activates it, if all's there: its golden ticket is given
up, no money, and the hoarding goes at once *(confirmed)*. Reluva assigns
the first trained of each kind, as it does an obstacle's staff
*(guessed)*. A special ride can't be opened from its menu
before it's activated.

The player's file keeps the special rides activated
([players.md](players.md)), so each new park of theirs has them open.

### Their challenges

Each world's last four challenges are its special rides' (`TargetObj`),
offered once the ride is activated. As their letters ask
(`CHALLENGE_SPECIFIC.str`):

| Type | Challenge | Asks |
|---|---|---|
| 17 | 8, 22, 30 | so many visitors use the ride |
| 48 | 20 (the boating lake; Senior Manager) | its customers' satisfaction above so much, no pranks |
| 50 | 24 | happiness among the three commonest thoughts |
| 52 | 23 | so many users, its repair above `TargetVal2` |
| 53 | 27 | its excitement, its repair above `TargetVal2` |
| 55 | 28 (Genie Spinner; Assistant Managing Director) | its excitement at its most, "Too messy" not among the commonest thoughts |
| 56 | 21 (the log mill; Managing Director) | its excitement, its satisfaction above `TargetVal2` |
| 58 | 25 | so many percent of the park's visitors use it |
| 51 | 29 | the coaster's loops: no coasters yet, so it's never offered |
| 57 | 26 | its users' photos, bought from its photo kiosks ([building.md](building.md#photo-kiosks)) |

A ride's excitement is its `ExcitementLevel` by its speed as its slider
sets it ([building.md](building.md#its-window-and-menu)); satisfaction is
the visitors' happiness *(guessed)*.

## In Reluva

`Park::activate`, `activationStaff`, `abilityDiscovered` and
`abilityToLearn` (`src/engines/tpw/park/special_rides.cpp`,
`missions.cpp`); `ActivateRideWindow`
(`src/engines/tpw/ui/info_windows.cpp`). `reluva-tool tpw window-shot
<game folder> <world folder> <out.png> activate [-mission <n>]` draws the
window for a world's last special ride. The unit tests (`tpw.unit.park`)
discover an ability with a mission's research, train a guard and a
gardener in a boating lake's abilities, activate it and win its
challenge's promotion.

A special ride's script runs from the start, but loops its hoarding's
animation till `VAR_SPECIAL` is set; the park sets it while the ride is
activated *(inferred: all 15 special rides' scripts begin so, and no
instruction sets it)*
([script-instructions.md](script-instructions.md#in-reluva)).

## Sources and checks

- **Where the facts come from:** the rides' and missions' settings;
  `ABILITIES.str`, `UITEXT.str`, `TAG_SYSTEM.str`,
  `CHALLENGE_SPECIFIC.str`.
- **How it was checked:** `window-shot activate -mission 2` read over:
  the boating lake's First Aid and two Landfill, the latter undiscovered
  till Polar Zone's swamp is researched. The window's layout set
  against the second recording's frame at `ch012` 12:36, scaled to 640
  by 480.

## Open questions

- How an ability is discovered, and which; how the player chooses one to
  learn.
- What activating shows, the hoarding taken down.
- What the special rides' challenges measure: satisfaction, excitement.
- Whether a ride costs anything else to activate.
