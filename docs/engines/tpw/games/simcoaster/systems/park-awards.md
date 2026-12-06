# SimCoaster: park awards

> **Status:** partial · **Code:** `src/engines/tpw/park/awards.cpp`, `src/engines/tpw/ui/info_windows.cpp`, `src/engines/tpw/ui/prize_show.cpp` · **Checked against:** the settings, the string tables, the second recording · **Confidence:** guessed unless marked

## Overview

A park wins awards for the highest and fastest coaster, the cleanest
park, the most decoration, the best security, the best staff training,
the fastest go-kart track and the longest water ride (`UITEXT` 453 to
460). The Park menu's Park Awards (850) lists them ("Park Awards - {20}",
452), each the park's or "None" (472). The last mission, Operation Boss!,
asks for six of them ("Win {0} park awards", `STAT_TITLES` 5; "Park
awards currently held: {0}", 6; [missions.md](missions.md)). The
first recording never opens the window; the second does, after its
park wins Cleanest Park (`ch012` 14:03 to 14:37).

## How it works

### The settings

The general settings (`levels/Standard.sam`) give each award its mark,
with the makers' comments:

| Setting | Value | What it is |
|---|---|---|
| `ParkAward.CoasterHeight`, `CoasterSpeed` | 110, 100 | a coaster's height and speed |
| `ParkAward.Hygiene` | 90 | "Percentage of unlittered cells in the park" |
| `ParkAward.HygieneMinParkSize` | 1000 | "Min num cells covered by objects to qualify for the hygiene award" |
| `ParkAward.Security` | 25 | "percentage of park covered by guard patrol areas + percentage covered by security cameras" |
| `ParkAward.Decoration` | 15 | "percentage of cells covered by objects, which are features" |
| `ParkAward.Training` | 50 | "percentage of staff that have been trained in a special ability" |
| `ParkAward.TrainingMinStaff` | 10 | the staff needed to qualify, as its name says |
| `ParkAward.GokartSpeed`, `WaterLength` | 5, 50 | a go-kart track's speed, a water ride's length |
| `ParkAward.MinCellsOwned`, `MinCellsCovered` | 3000, 3000 | not known; Reluva doesn't use them |

### Held

The awards are judged once a month, not as the park changes
*(inferred)*: the second recording's park won Fastest Go-kart Track on 4
July 2001, though its go-kart track was whole by about 9 June (`ch012`
4:58, 6:56), and Cleanest Park on 4 October (14:01); its water track,
whole by 1 October (13:42), hadn't won Longest Water Ride on 5 October
(14:34), but how long it was isn't counted. The third recording's park
won Best Security (its white ribbon), its rosette shown on 5 December
2000, a day after the advisor popped up on the 4th and once a Hire
window was shut, and Highest Coaster (red) on 4 January 2002, the
advisor up the day before (`ch014` 3:17 to 3:24, 39:12 to 39:19):
wins 13 months apart, so not every third month's *(inferred)*. Every
win came on a month's 4th day or just after, so Reluva judges the
awards then: each held till the next
month's judging, as the park then measures up to its mark or not; one
lost then is lost *(guessed)*. The window and the last mission count
those held. The park held Best Security too, won before the recording
picks it up. Reluva measures them so:

- **Cleanest Park:** the path and queue cells with no litter on them, a
  percentage of all of them, once `HygieneMinParkSize` cells are covered
  by objects. "Cells in the park" are taken as those people walk.
- **Most Decoration:** the cells covered by features (the `features`
  folder's objects, not obstacles), a percentage of the cells covered
  by objects.
- **Best Security:** the park's cells inside guards' patrol areas, a
  percentage of the park's cells, plus those within six cells of a
  security camera (`UsageInfo.ProvidesSecurity`), the reach Reluva gives
  a camera against pranks ([visitors.md](visitors.md)).
- **Best Staff Training:** the staff trained in an ability, a percentage
  of all the staff, with at least `TrainingMinStaff` of them.
- **Fastest Go-kart Track:** a whole go-kart track's longest straight, in
  blocks of two cells, round its end, as `GokartSpeed`'s comment says
  ("just the longest straight section of track") *(guessed)*
  ([tracks.md](tracks.md)).
- **Longest Water Ride:** a whole water track's length, in cells
  *(guessed)*.
- **The coasters':** Reluva builds no coasters yet, so they're never
  held, and Operation Boss! asks for six of eight: it can be done only
  with the rest.

### Won

Nothing in the string tables announces an award won, but the second
recording shows it *(confirmed)*: the advisor pops up holding its ribbon
(`ch012` 14:01), throws it up to the left, turning as it grows, to hang
large there, about 155 pixels tall at (205, 190) of the 640 × 480
screen, swaying (14:02.2 to 14:05); then it flies off the top, shrinking
(to 14:05.6). The ribbon is his model's, one for each award in the
awards' order (`Award_ribbon01` to `08`, textures `awardtexture1` and
`2` on, a gold "1" on a rosette of red, yellow, cyan, orange, white,
green, magenta, blue), Cleanest Park's the third, cyan, as the
recording's is. How long he holds it before it's thrown is *(inferred)*
from one sighting. Reluva flies the rosette of each award newly held
at a judging; those held as a park is put up or loaded aren't news. Whether one lost is announced isn't known; Reluva says
nothing.

### The window

As the second recording shows it at 640 × 480 (`ch012` 14:32 to 14:37)
*(confirmed)*: titled "Park Awards - " and the park's name ("SCIENTIFIC
Summit", which the player gave it), a help button and a cross in its
title bar, a red cross at the bottom right. In a frame, black from (135,
120) to (562, 328), the eight names four to a row, each centred in a
column 107 pixels wide, the rows 104 apart; under each held award its
rosette (`ui/award.MD2`, 48 × 72, one picture an award), and nothing
under the rest: no "None". The award last won glows (`ui/awardglow.MD2`,
its three pictures in turn, about a second and a third round) for the
first four seconds the window shows it; Reluva has it glow only the first
time the window's opened after it's won *(guessed)*.

## In Reluva

`Park::awards()` measures, `judgeAwards()` judges, on each month's 4th,
and `awardsWon()` and `awardsHeld()` say what's held
(`src/engines/tpw/park/awards.cpp`), kept in the park's saves; a
mission's statistic 6 is `awardsHeld()`. `ParkScreen` notes the awards
won each day; `PrizeShow` flies the rosettes, drawn by `Advisor::drawProp`;
`AwardsWindow` draws the window. `reluva-tool tpw window-shot <game
folder> <world folder> <out.png> awards` draws it over the park with the
recording's three held, and prints each award's measure; `window-shot
... rosette -at <ms>` draws Cleanest Park's rosette so far into its
flight. The unit
tests (`tpw.unit.park`) measure up to the decoration, security,
hygiene and training awards on a world built in the test, and fall short
of decoration as the park grows; and hold none till they're judged on
the 4th.

## Sources and checks

- **Where the facts come from:** the general settings and their
  comments; `UITEXT.str`, `STAT_TITLES.str`; the missions' settings;
  the advisor's model and the UI's pieces; the second recording's frames
  at `ch012` 14:01 to 14:07 (8 a second) and 14:30 to 14:38 (3 a
  second); its HUD's dates as the rosettes fly (6:52 to 7:00, 13:56 to
  14:04).
- **How it was checked:** `window-shot awards` over Land of Invention's
  prebuilt park: its paths all clean, but too few cells covered to
  qualify; ten percent of them features. `window-shot awards` beside the
  recording's frame at `ch012` 14:34: the window's edges, the names and
  the rosettes within 3 pixels; `window-shot rosette` beside 14:04, the
  rosette's place and size. The measures haven't been set against the
  game.

## Open questions

- How each award is measured: which cells count as the park's, and
  whether the measure is a record held against other parks.
- Whether the awards are judged on the 4th and the rosette shown late,
  or on the 5th sometimes; whether the advisor's popping up the day
  before is the award's; whether an award can be lost.
- What `MinCellsOwned` and `MinCellsCovered` limit.
- How the coasters' height and speed, the go-kart tracks' speed and the
  water rides' length are measured.
- Whether losing an award is announced, and whether one won, lost and
  won again flies its rosette again.
