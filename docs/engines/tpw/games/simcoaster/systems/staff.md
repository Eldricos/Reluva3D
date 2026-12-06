# SimCoaster: staff

> **Status:** partial · **Code:** `src/engines/tpw/park/staff.cpp`, `src/engines/tpw/ui/hire_window.cpp` · **Checked against:** the recording, the general settings · **Confidence:** guessed unless marked

## Overview

A park's staff are hired from agencies: engineers, janitors, gardeners,
guards, entertainers and scientists. The Staff menu's Hire Staff
(`UITEXT` 827) opens the Hire Staff window, which lists each kind's
candidates; hired, they walk the park's paths and do their kind's work,
paid each month. In the recording the player hires gardeners and
engineers at 11:06. The general settings (`levels/Standard.sam`) give
the numbers, many with their makers' comments.

## How it works

### The candidates

Each kind has its pool of candidates (`StaffPoolInfo`): at the start
`BeginningNumberOfHandymen` and the like (5, the scientists 4), topped
up to that every `TimeBetweenStaffUpdates` (90) days, never past the
kind's `Max` (6). Each has:

- a name, from their kind's names table (`HANDYMAN_NAMES.str`,
  `MECHANIC_NAMES.str`, `GARDENER_NAMES.str`, `GUARD_NAMES.str`,
  `ENTERTAINER_NAMES.str`, `RESEARCHER_NAMES.str`, 35 each), not another's
  of the kind;
- an agency (`StaffAgencies`, their names `UITEXT` 110 to 113: Cut Price
  Recruitment, Staff U Like, Reasonable Recruitment, Star Staff), of
  those the park's promotion level allows: the first two, as the
  second recording's window offers *(inferred)*; all four in the
  third's, later in the campaign, Star Staff among them (`ch014` 3:00
  to 3:22, `ch015` 29:27) *(confirmed)*;
- experience, the kind's average (`AvgExperienceOfHandymen`, 20,000),
  give or take `AvgWageDifference` (15,000, "start exp. range can be
  from 5000 - 35000", its comment says), not below `MinExperience`,
  raised by the agency's `InitialExperienceModifier` percent; at most
  100,000;
- a monthly wage, short of what their experience expects (their kind's
  `MaxWage`, "Handymen with maximum experience would only expect to earn
  120", the comment says, at the most experience), by the agency's
  `InitialWageModifier` plus 50, percent: Cut Price Recruitment's 60,
  Staff U Like's 70. It fits all the recording's: the gardeners' § 11
  and § 24, their experience bars about a fifth and two-fifths full; the
  guards' § 48 and § 72, theirs longer; an entertainer's § 12, theirs
  short *(guessed)*.

### The Hire Staff window

At 640 × 480, as the recording shows it at 11:06, built of the Buy
window's pieces ([building.md](building.md#the-buy-window)):

| Piece | Model | Where |
|---|---|---|
| The window | `!window_s` | (70, 62), 555 × 350; its title, "Hire Engineers", "Hire Janitors", "Hire Gardeners", "Hire Guards", "Hire Entertainers", "Hire Scientists" (214, 212, 213, 216, 215, 217), at (100, 69) |
| The tabs | `tab_sengnr`, `tab_scleaner`, `tab_sgardenr`, `tab_sguard`, `tab_sentertnr`, `tab_sscientst` | from (108, 143), 42 × 48 each |
| The kind | `!frame` | (508, 98), 90 × 80: its sprite standing, turning round |
| The panel | `!f_plain` | (83, 188), 528 × 172 |
| The columns | `!cbut` | at y 205, 32 high: "Candidate Name" (105, 110 wide), "Experience Level" (219, 112), "Monthly Wage" (334, 112), "Supplying Agency" (450, 112) (218 to 221) |
| The list | `!frame` | (99, 241), 468 × 105; a row 13 pixels from y 243: the name at x 105, experience as a bar from x 220, 107 long, the wage right at x 399, the agency at x 450 |
| Hire, cancel | `b_okay`, `mb_cancel` | (544, 368); (582, 371) |

Its tick closes it, and the chosen candidate hangs from the pointer,
standing, their head at it, over a see-through dark blue cell, to be
dropped on the path by hand (`ch007` 0:46, a guard; `ch008` 2:12, a
scientist) *(confirmed)*. The game's pointer turns to a white glove
meanwhile, which Reluva, keeping the system's pointer, doesn't draw.
Nothing is charged *(confirmed)*. Reluva hires them as they're dropped:
a click off the path does nothing, a right click or Esc lets them go
unhired, back on the agency's list *(guessed)*. With
no candidates it says so (225); scientists want a research room
(`UsageInfo.ThinkingSpace`) first (222).

### Their work

Hired, they come in where the visitors' way in ends and walk the paths
as visitors do, faster with experience, up to `MaxSpeedDifference`
(150) percent. Each kind's settings give its work's range and how long
it takes, from the least experienced to the most, which Reluva scales
between by experience:

- **Janitors** (`Handyman.`): spot litter within `MinDetectionRange` to
  `MaxDetectionRange` cells (3 to 5), walk to it by the path, and sweep
  up what's on its cell over `MinWorkDuration` to `MaxWorkDuration` (40
  to 5, taken as tenths of a second *(guessed)*), stooping with pan and
  brush, their sprite's fifth animation.
- **Guards**: no prank is played within their `MinDetectionRange` to
  `MaxDetectionRange` (5 to 10) cells. One played within twice that,
  the nearest guard at work gives chase, a third faster than they walk,
  for their `MinWorkDuration` to `MaxWorkDuration` (10 to 75, taken as
  seconds *(guessed)*); caught, within 1.5 units, the troublemaker is
  made angry and sent home *(guessed)*.
- **Scientists** research in the lab ([research.md](research.md)).
- **Entertainers**: those within their `MinActiveRange` to
  `MaxActiveRange` (2 to 5) cells are cheered by a quarter of their
  grade's `EntertainerConstsPerGrade[n].HappinessEffectOnCell` (5 to 20)
  a day, their grade their experience by 20,000s *(guessed)*.
- **Engineers** are sent to a ride broken down, or worn below
  `RideBreakDown.Imminent` (10 percent, "call engineer automatically
  when repairstate falls below this", its comment says), the nearest
  free one, or when the player calls one from its menu; they mend it, by
  the path beside its entrance, to whole ([building.md](building.md#wear-and-breakdowns)).
- **Gardeners** water the plants (`UsageInfo.RequiresWatering`: flower
  beds, bushes, trees) gone below half within their range, or one the
  player calls them to. A plant dries from full over 60 days *(guessed)*;
  dry, it adds nothing to the park's points. Their models show nothing
  of it: their five main animations are the same plant swaying.

Each job takes some of their energy (*guessed*).

### Their lives

Each has energy, happiness and motivation, 0 to 100, starting full,
and at 80 and 80 *(guessed)*:

- **Energy** goes a quarter a day at work *(guessed)*. Below
  `AllStaffConstants.StaffSlackingEnergy` (50), "and there is a staff
  room closer than" `MinDistanceForSlacking` (10) cells, "then member of
  staff will go and rest for a bit", the settings say: in the staff room
  (number 1400: it has no setting of its own that says so) they recover
  by their `Min..MaxRecuperationRate` (0.2 to 0.75, tenths of a day's
  rest a day, *guessed*) and their happiness by
  `Min..MaxHappinessRecuperationRate` (1 to 3) a day, by experience and
  their agency's `RecuperationModifier` and
  `HappinessRecuperationModifier` (tenths), till full. Tired and with no
  room to rest in, they lose a point of happiness a day.
- **Experience** grows each month at work by their grade's
  `ExperiencePerMonth` (`MechanicConstsPerGrade`,
  `HandymanConstsPerGrade` and the like; the gardeners have none, and
  take the handymen's *(guessed)*), by their agency's
  `ExperienceGainModifier` (tenths: Cut Price Recruitment's 30), their
  grade their experience by 20,000s *(guessed: the settings' comments
  speak of other steps)*; none on strike.
- **The staff room** holds `AllStaffConstants.StaffRoomCapacity` (10);
  full, the tired go on working.
- **Wages**: on each month's first day, what they're paid is set
  against what their experience expects: their motivation and happiness
  rise by `HappyWageVal` (2) if it's enough, fall by `UnHappyWageVal`
  (5) if not. Below `LowestWageHappiness` (20) they demand a raise of the
  difference (`UITEXT` 253, "I want a raise of ${13} or I'm leaving").
  The player offers some: the whole, they stay content (255); within
  `PercentageForBadWageDecision` (10 percent, "they'll just about live
  with it"), they stay, for now (256); less, they insist (257), and the
  player accepts the demand (258) or lets them go (259). A raise given
  otherwise lifts their motivation by its share of what they had
  *(guessed)*.
- **Strikes**: after `Strike.MinMonthsForStrike` (12) months, a kind of
  at least `MinStaffOfTypeForStrike` (3) whose average energy, happiness
  or motivation is below `EnergyPercentToStrike` (20),
  `HappyPercentToStrike` (30) or `MotivationPercentToStrike` (30) goes on
  strike, checked monthly: they stop work, stand at the world's strike
  area (`FixedItemInfo.StrikeAreaStart`, `StrikeAreaSize`) with their
  signs, and none of the kind can be hired (224). The strike ends, checked
  daily, when their averages are back above.
- **Training**: sent to the training room (`UsageInfo.TrainingRoom`),
  for 14 days *(inferred)*, they come out `TrainingExtraExperience` (5,000)
  more experienced, by their agency's `TrainingExperienceGainModifier`
  (tenths). They need `MinExperienceForTraining` (30,000) first (232), and
    the park a training room (233). They learn the ability the player
  picks as they're sent, in "Select Ability To Learn" (`UITEXT` 705,
  "Ability" 706): the abilities of their kind that are discovered
  ([special-rides.md](special-rides.md#abilities)) *(inferred)*. One
  already holding an ability is asked first whether to lose it (715);
  one with nothing to learn is told so by kind (707 to 712), scientists
  and entertainers never having any. With none picked, they learn what
  the mission's obstacle still wants of their kind
  ([missions.md](missions.md#obstacles)), else what a special ride
  waiting to be activated needs, else, for an engineer, Ride Upgrading
  *(guessed)*.
- **Patrol areas**: kept to a rectangle of cells, two corners clicked,
  they wander and look for work only within it.
- **Firing**: gone at once.

Their sprites are `Handymen/Spr_ha`, `Mechanics/Spr_om`,
`Gardeners/Spr_gd`, `Guards/Spr_gu`, `Researchers/Spr_re`, and the
world's entertainers' (`Science/Entertainers/SPR_BU`); on strike, those
with one (the handyman's sixth animation) hold up a sign. On each
month's first day the park pays their wages.

### The windows

The first recording opens no staff window but the hiring one; the
second opens a member of staff's and their menu (`ch007` 3:17, `ch010`
2:10). The others are laid out in the hiring window's style, with the
interface's pieces, their strings `UITEXT`'s *(guessed)*:

- **A member of staff's**, clicking them, as the second recording's
  *(confirmed)*: titled with their name; their sprite turning in a frame;
  under it, on its own panel (`staffinlay`), the wage in a blue box
  between − and +, "Monthly wage" (191) below; then experience level
  (193, a bar), employed for (190, "{19} days", 945 and 946 *(guessed)*:
  the recording's "218 days"), supplying agency (197), special ability
  (198, or "None", 36 *(guessed)*), motivation, happiness and energy (196,
  195, 194, bars) and current status (192, the states of
  `STAFFSTATES.str`: idle, looking for work, working, resting, on strike,
  researching, training); a bar for their thought (`thoughbox1`), empty in
  the recording; at the foot the menu button (`b_options`), the arrows,
  the tick and the cross. The menu button opens their menu; the arrows
  step through the others of their kind *(guessed)*; the cross puts back
  the wage the window opened with *(guessed)*. The recording's happiness
  bar is blue to brown, not red to green.
- **Litter's menu**, right-clicking trash, vomit or a stink bomb: "Call
  janitor" (517) sends the nearest janitor free to sweep it up, stink
  bombs too ([park.md](park.md#menus-and-tooltips)).
- **Their menu**, right-clicking them or their window's menu button: in
  the recording *(confirmed)* View activity details, Set (or Edit) patrol
  area, Clear patrol area, Send for training, Move, Fire, Follow, Hire
  another <kind> (602 to 611 for a janitor; 613 to 657 the other kinds',
  without Edit). The recording's gardener shows the janitors' "Edit
  patrol area" (604), which the gardeners' strings haven't: the game
  takes the janitors' for every kind but the last *(inferred)*. Opened
  from the window's menu button, it's without "Edit name" (609)
  *(confirmed)*, as an attraction's is without its name; from a right
  click, with it, in the strings' order *(inferred)*. Without a patrol
  area there's no Clear patrol area at all, not greyed: the third
  recording's entertainer without one, its engineer with (`ch014` 3:25,
  2:52) *(confirmed)*. Reluva's has them so, the kind's own line for
  hiring another. What they do in Reluva *(guessed)*:
  - **View activity details** opens their window, which shows what
    they're about.
  - **Set** or **Edit patrol area** (603, 604), by whether they have
    one, and **Clear patrol area** (605).
  - **Send for training** (606) opens **Select Ability To Learn** (705):
    a list of abilities, a row picked, OK and cancel.
  - **Move** (607) picks them up: a click on a path puts them there, a
    right click or Esc leaves them be. They drop the ride or plant they
    were sent to, for another to be sent; only those about the paths at
    their work can be moved.
  - **Fire** (608); **Edit name** (609), typed as an attraction's, which
    their window, list, menu and tooltip then show, and saves keep.
  - **Follow** (610) keeps the camera over them till it's moved some
    other way.
  - **Hire another** opens the hiring window on their kind.
- **List All Staff** (829), as the second recording's (`ch008` 4:12)
  *(confirmed)*: titled with the kind ("All Engineers", 245 to 250); a
  tab a kind; name, experience, monthly wage, ability, happiness, energy
  (234, 698, 235, 697, 237, 163); below, the current status of the one
  chosen (206), the kind's happiness ("Engineers' Happiness", 239 to
  244) and all the staff's (238); the tick opens the chosen one's
  window, the cross closes it. `!tablist` is the tabs' page. Its
  happiness bars are blue to orange.
- **Train Staff** (828), the Training Room (226), as the second
  recording's (`ch008` 3:56, 4:04) *(confirmed)*: "Name", "Type", "Ability
  To Learn", "Progress" (227 to 230, in the titles' font) over a row for
  each in training or on the way, each part in a black box: the name,
  the kind, what they're to learn ("None" for nothing chosen) with a
  drop-down arrow (`b_combo`), "En route to training" or "4% complete"
  (933, 934); a grey cross a row; the menu button at the foot and the red
  cross. The arrow opens "Ability" (706) over the room, what the kind can
  learn; one clicked is what they learn. The recording's room has three rows,
  and no more *(inferred)*. The row's cross calls them back to work,
  unlearned, and the foot's button opens "Select An Employee" to send
  more, as many as are chosen, each to learn nothing till one's picked
  *(guessed)*. With no one in it, "There are currently no staff in the
  training room." (231). Training takes about two weeks: the second
  recording's engineer Mike Cooper, sent on 7 June, was "4% complete" on
  9 June (`ch008` 4:04) and his "Training Completed" message is of 22
  June (`ch009` 0:58) *(confirmed)*. Reluva's take 14 days in the room, the way there
  not counted *(inferred)*.
- **Select An Employee** (695), as the second recording's (`ch008` 4:00)
  *(confirmed)*: a tab a kind, those with no one offered greyed; "Name",
  "Ability", "Experience", "Happiness", "Current Status" (696 to 700) over
  those of the kind shown; a click chooses or unchooses one; the tick and
  the cross. It picks the obstacle's staff
  ([missions.md](missions.md#obstacles)) and those sent for training,
  the first kind with anyone shown first *(guessed)*.
- **Locate Staff** (830): the camera moves to each in turn.
- **Staff Finance Controls** (831, "Financial Controls For Staff", 260),
  as the second recording's (`ch012` 1:27 to 1:42; measured at 640 ×
  480) *(confirmed)*: "Adjustment Type" (261) over three buttons, "%
  Change", "§ Change" and "Set To Amount" (264 to 262), the one in use
  lit; below, a box for each kind's wage in two rows of three
  (Engineers', Janitors', Gardeners' / Guards', Entertainers',
  Scientists', 265 to 270), each with − and + and a tick box to its
  left; the tick and the cross. It opens on Set To Amount, nothing
  ticked, every box blank. In the recording each kind's box is ticked,
  then its amount typed a digit at a time ("§ 1", "§ 12", "§ 120"),
  five kinds in turn: Reluva ticks a box as its amount is typed or
  stepped, and a click on the tick box ticks or unticks it *(inferred)*.
  The tick changes each ticked kind's wages by its amount and closes
  the window *(guessed)*; the recording's next frame has the window gone.
- **A wage demand** (251, 254), as the second recording's (`ch009`
  0:42) *(confirmed)*: a frame for their portrait, black in the recording
  (Reluva turns their sprite in it, *guessed*), their name below; what
  they say, centred ("I'm fed up of working so hard...", 253); their
  monthly wage, experience level, days employed, agency, special ability,
  motivation and happiness; "Your Offer" (252) on the wage's panel with −
  and +; a button with a member of staff on it, the tick and the cross.
  The tick makes the offer, the window then titled "Wage Negotiation
  Results" (254) with the answer (255 to 257); refused, "Accept the
  demand" and "Let them leave" (258, 259) under it *(guessed)*. The cross
  lets them go *(guessed)*; what the staff button does isn't known, and
  Reluva leaves it out.
- **The demand's letter** *(confirmed)*: the demand comes first as a
  message, "Urgent Wage Demand" (`TAG_SYSTEM` 251) from Miss Moody,
  Human Resources Director (183, 184), signed with her name and title
  under it. Its text names the member of staff and the raise, with a
  strike threatened for a kind that can strike (252) or poor work
  otherwise (253) *(inferred)*. The go-to button at its bottom right
  (`b_goto`) opens the Wage Demand window (`ch009` 0:41). Reluva sends
  it as the demand is made and opens the window from its button only;
  a member of staff's other messages, by the same button, show them.
  The recordings' two demands were § 12 on a wage of § 48 (Dan McDonald,
  21 June 2000, `ch009` 0:41) and § 20 on § 40 (Drew Cattanach, 1177
  days employed, about 6 May 2003, `ch013` 68:40). Both came
  mid-month, with the staff's motivation and happiness bars high, and
  both make § 60. The third recording's: § 60 on § 30 (a janitor, 2
  January 2001) and § 75 on § 15 (an entertainer, 8 February 2001),
  both making § 90 (`ch015` 29:27 to 29:31); § 90 on § 120 (`ch016`
  48:06). None is a quarter of the wage, nor the difference Reluva
  asks, nor all on the first of a month, so the rule for when and how
  much is still not known; Reluva keeps the one above *(guessed)*. Paid
  in full, the answer is "Excellent - I'll get back to work right
  away!" (255) under "Wage Negotiation Results" *(confirmed)*.

## In Reluva

`Park` (`src/engines/tpw/park/staff.cpp`) keeps the pools, hires
(`Park::hire`), pays and works the staff; `HireWindow`
(`src/engines/tpw/ui/hire_window.cpp`) is the hiring window, which
`playPark` opens from the Staff menu, and the others are in
`src/engines/tpw/ui/park_windows.cpp`; `ParkScreen` draws the staff.
`reluva-tool tpw window-shot <game folder> <world folder> <out.png>
<attraction|gates|staff|list|training|finance|demand|menu|ability|employee|held>
[seconds]` draws a window over a new park with one of each kind of
staff (`ability` a guard's abilities to learn, `employee` the obstacles'
"Select An Employee" with them all, `held` a guard hired and not yet put
down).
`reluva-tool tpw hire-shot <game folder> <world folder> <out.png> [tab
[row]]` draws the window and lists every kind's candidates; `park-shot
... -hire janitor 2` hires before running the park. The unit tests
(`tpw.unit.park`) set the pools from settings built in the test, hire,
pay, and have a janitor sweep up a kiosk's litter; break a ride for an
engineer to mend, dry a plant for a gardener to water, train in a
chosen ability, set patrols and wages, answer a wage demand, and strike;
and see a scientist's experience grow by the month. `tpw.unit.ui` clicks
a member's window's wage, arrows and menu button, and sets the
janitors' wages in the finance controls, to an amount and by a
percentage.

## Sources and checks

- **Where the facts come from:** the general settings and their
  comments; the string tables; the interface's models; the recording's
  window at 11:06; the second recording's member of staff at `ch010`
  2:10, and its hires at `ch007` 0:46 and `ch008` 2:12.
- **How it was checked:** `hire-shot` beside the recording at 11:06: its
  pieces within a few pixels, the wages the same two sums; `park-shot`
  with two janitors over 25 minutes: 3 litter left against 21 without;
  `window-shot staff` beside the second recording's frame, scaled to 640
  by 480; `window-shot held` against the held guard, by eye;
  `window-shot finance` beside `ch012` 1:40, its five amounts typed as
  there: its pieces within a few pixels.

## Open questions

- How the game makes its candidates, their experience and wages, and
  when the pools change; the promotion levels.
- How fast staff tire, recover and learn, and how the game measures
  `MinWorkDuration` and the recuperation rates; the grades' steps (the
  settings' comments: "costs 1000 to get up to grade 1 from grade 0");
  what the windows the recording doesn't open look like.
- How guards chase and what a caught troublemaker does.
- What a right click or Esc does to a hire still held; whether the
  park's clock runs meanwhile.
- What the finance controls' boxes show under % Change and § Change, and
  whether the tick closes the window or a ticked box with no amount
  does anything.
