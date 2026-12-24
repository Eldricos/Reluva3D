# SimCoaster: the park

> **Status:** partial · **Code:** `src/engines/tpw/park/park.cpp` · **Checked against:** a recording, and the four worlds' files · **Confidence:** inferred unless marked

## Overview

After a world is chosen on the globe ([globe.md](globe.md)) and its
loading screen ([loading-screen.md](loading-screen.md)), the game
flies the camera along the road to the park's gates, shows the
mission's briefing ("Current Objective") and the park runs: from 1:34
in the recording ([research/footage.md](../research/footage.md)). A new
park is the world's own land and buildings, with what its settings and
its mission give it. Reluva sets one up and shows it running, with its
money and its date, and a camera that moves over it; building, guests
and the rest are still to come ([PLAN.md](../PLAN.md#phases)).

## How it works

### The park's cells

The park is laid out in cells 10 units square: cell (x, y) of the
settings is the world's square from (10x, 10y) to (10x + 10, 10y + 10)
along its x and z, on the ground at height 0 *(inferred)*. The world's
attribute map ([attribute-map.md](../formats/attribute-map.md)) has a
tile for each cell, at row x and column y, and set so it matches what
the settings say is there: the entrance's two cells (47, 17) and (48,
17) are its path's tiles; the ticket booths' cells (45, 8) and (45, 11)
its booths'. Drawn over the world, the booths' cells fall on the booths
in the world's model, the bus stops' by its shelters, the entrance in
the gap of the park's wall; and the attribute map's river tiles fall
where the world's river emitters are ([omp.md](../formats/omp.md)),
x 610 to 950 and z 130 to 460 in Land of Invention. The ground's cells
([lnd.md](../formats/lnd.md)) are a quarter of a park cell, 2.5 units.

### What a new park has

- **The world's fixed items** (`levels/<world>/Standard.sam`,
  `FixedItemInfo`): two ticket booths (`TicketBooth[0]` and `[1]`, with
  an angle of 512, a half turn of 1,024 perhaps *(guessed)*), the
  entrance's two cells, three bus stops, the crossings' cells on the
  bus's side and the park's, and a strike area. The entrance's and the first booth's cells are the
  same in all three playable worlds. All but the gates are the world's own model's
  (`terrain/base.MD2`); the gates are the world's `features/Gates`
  object, `ParkName.GateObjectId` 1601 in its `global.sam`, one of the
  fixed items the prebuilt park lists unplaced, with the bunting and the
  booths' building, drawn from the world's corner
  ([fly-in.md](fly-in.md#the-fixed-items)).
- **The mission's** (`missions/missNN.sam`; Operation Expand!, the first,
  is `miss00`): its objective (`ExitStatistic[0]`: `Type` 8 with
  `TargetValue` 40, "Get 40 people in the park at once", as its briefing
  says), the obstacle it clears (`Obstacle.Type` 1700), and the park's
  fence once it's done, `BoundaryClicks`, 43 corners in the first
  mission, counted from by the entrance ([land.md](land.md)).
- **Its land**: the world's `hoardings.map`, grown by the missions done
  in this world ([land.md](land.md)).
- **The prebuilt park's path, queue and objects**, in Land of
  Invention, from the game's own saved park
  ([paths.md](paths.md#where-path-can-go), [tpws.md](../formats/tpws.md)):
  76 cells of path from the entrance; the Giant Robot Swing beside it
  with its queue of 5; the Electric Fountain, three rocks, the mission's
  fence and other obstacles, and four rides in the park's further areas,
  each its world's model, laid from its first cell and turned by its
  angle, and run by its script ([building.md](building.md#running)).
- **Its money**: `BankAccountInfo.InitialCash` 50000 of the general
  settings (`levels/Standard.sam`), and what each visitor pays to come
  in, `InitialAdmissionFee` 25. The recording's money is § 50025 as the
  briefing closes: the first visitor's fee, it seems *(inferred)*.

### Time

The park opens on 1 January 2000; the HUD's date reads "14.Jan.00" at
2:30 in the recording, 19 Jan at 2:50, 21 Jan at 3:00, 26 Jan at 3:20,
30 Jan at 3:35: a day every 4 seconds *(inferred)*, the first day back
at about 1:38, as the camera flies in. Over the whole recording the
days come slower, 4.6 seconds each (19 October at 24:00): the game
stops its clock, it seems, while some windows are open. Reluva stops
it while the briefing is open ([briefing.md](briefing.md)).

The day's length follows the game's speed (Options, Game, "Game speed"):
the second recording's player sets it to 100 percent, and its dates
turn 11 times in 50 seconds (17 to 28 February 2001), 4.55 seconds a day;
at 10 percent about 47 seconds a day *(confirmed)*: 455 seconds over the
speed in percent. The first recording's 4.6 seconds a day is so 100
percent. Reluva's clock keeps that, a day 4.55 seconds at 100 percent, 6.5
at the default 70.

### Visitors

The general settings say how visitors come (`Arrival`): `MinPeople` 1,
`TimeBetweenArrivals` 25, `FixedRate` 15, `NewParkBonus` 20,
`PointsPerVisitor` 25, and how rain, storms, snow and heat change it
(90, 80, 75 and 120 percent). How the game uses them isn't known.
Reluva reads them so *(guessed)*: a park draws as many visitors as its
points pay for, at `PointsPerVisitor` a visitor and never fewer than
`MinPeople`, its points `FixedRate` and `NewParkBonus` and each of its
attractions' `Info.AttractionValue` (rides 25 by their kind's settings,
the robot 15, features 10), scaled by the weather
([weather.md](weather.md)); while it has fewer, one comes every
`TimeBetweenArrivals` of the game's hours, a day's 24th: 25, 4.7
seconds at full speed. Land of Invention's new park, with the
prebuilt park's attractions, has 330 points and draws 13.

The setting can't be in seconds: the parks of both recordings take
visitors in faster than one every 25 *(confirmed)*. The first
recording's first visitor paid by 2:32, under a minute in; it had 6 at
5:40 and 10 at 7:20, but 34 at 9:56, 24 in 156 seconds, one every 6.5
or sooner. The second recording's new park (`ch013`) had taken in
120 by early October, its Park Statistics say (52:46), where one every
25 seconds over its nine months, about 1,250 seconds at full speed and
no more at the slower speeds of its first two, would make 50. Hours fit both; so
would other units, or visitors coming several at a time off the bus,
so the unit is *(guessed)*. How a park's points grow with its building
isn't known.

The recording's visitors in the park, from the Visitor Statistics
window: 6 at 5:40, 10 at 7:20, 34 at 9:56, 64 at 21:40, 67 at 22:25,
as the player built. They come by bus, it seems, to the stops on the
road; through the ticket booths, where they pay the admission
(`InitialAdmissionFee` 25); and in by the entrance. Reluva walks each
along that way *(guessed)*, cell to cell, a child at 12 units a second
*(guessed)* and the others slower, at their type's `SpeedMultiplier`
of the general settings: off the
bus at the first stop, over the crossing from the bus's side to the
park's, past the first booth, paying, through the entrance's first cell
and up the path four cells in, the attribute map's path tiles
([attribute-map.md](../formats/attribute-map.md)). Once in, they walk
the paths and ride the rides ([visitors.md](visitors.md)).

The settings have 24 types of visitor (`PeepTypes`), 8 of each
generation (children, parents, grandparents), each with the excitement
it likes, its money, how soon it's bored and its pace: the children's
1, the parents' 0.95 down to 0.81, the grandparents' 0.47 down to 0.33.
Reluva gives each visitor a type, and draws them by one of their
generation's sprites ([sprites.md](../formats/sprites.md)): four
children's, two parents', two grandparents'. They walk or stand, turned
by their way against the camera's, about 5 units tall, half a path's
cell, as the recording's.

### The HUD

The screen's furniture is the interface's models
([ui-models.md](../formats/ui-models.md#the-parks-models)), placed as
the recording has them at 2:38 and 5:00 at 640 × 480, each model's
picture matched against its frames:

| Piece | Model | Where |
|---|---|---|
| The thermometer of the park's mood | `happyguage` | (14, 5), 36 × 96 |
| Its face | `face`: six, unhappiest first, the last a red no-entry sign | (17, 69), 30 × 30 |
| The money | in `CASHMED`, white with a black shadow 2 pixels down and right; "$ 50025", the font's "$" drawn like a "§", no separators | its first digit at (108, 13) |
| The golden tickets held, once there's one (the second recording's `ch012` 6:18) | `gtick`, a ticket; "x 1" in white, as small as a placed attraction's price | (62, 59), 32 square; "x 1" from (98, 67) ([challenges.md](challenges.md#a-golden-ticket-won)) |
| The compass | `comp`, a clover-shaped plate; `comp_rotatel`, `comp_rotater` (above), `comp_zoomin`, `comp_zoomout` (below) in its corners; the dial `compgizn` over its middle | (553, 7), 80 square; the buttons 40 square; the dial (569, 23), 48 |
| The weather, when it isn't fine (the second recording's `ch013` 64:20) | `heatwave`: a heatwave, rain, snow or a storm ([weather.md](weather.md#how-it-looks)) | (487, 6), 64 square |
| The date | `datebox`; the date in `DATESMALL`, "30.Jan.00", the month's name from `MONTHS.str`; in its round end, a notepad, which Reluva doesn't draw: what model it is isn't found | (554, 89), 80 × 32 |
| The research, while a project's going (a player's screenshot, 11 May 2000) | `researchbulb`'s first mesh, a yellow light bulb; its percent, "15%", in black across it *(confirmed)* | its globe from (556, 133) to (583, 162): the model's place moved 7 right and 5 down |
| The tools down the left | `toolbox`, a bar; on it `tb_pointer`, `tb_path` (a hand), `tb_delete` (a bulldozer), `tb_camera`, `tb_postcard` (a newspaper) | the bar (7, 249), 48 × 218; the tools at x 12, y 253, 296, 339, 381 and 424, 38 square |
| The buttons along the bottom | `gizmo`, a bar; `giz_message` (an envelope, the messages' count in a black ball), then on the bar `giz_attract`, `giz_staff`, `giz_visitors`, `giz_finance`, `giz_park` (the gate), `giz_maps` | the bar (163, 436), 360 × 13; the buttons at y 425, x 107, 181, 237, 293, 349, 405 and 461, 48 square |
| Help | `b_help`, larger than its model | (570, 414), 36 square, its size by eye *(guessed)* |
| The objective met, waiting for Proceed (a player's screenshot, 1 April 2000) | the Park button ringed in a white glow, white, yellow and green rays out of it *(confirmed)*; where it's drawn from isn't found, so Reluva draws its own, its rays' number, lengths and flicker guessed | about the Park button, some 28 out from its middle |

A button shows its states as the models name them: the tool chosen as
`down` (the pointer, yellow, at first), a button under the mouse
`hilite`, the zoom-out button `disabled`, greyed, with the camera as far
out as it goes (2:38).

The money turns pale yellow, about (255, 255, 155), under § 4,000, and
orange, about (255, 198, 0), under § 3,000 *(confirmed)*: the second
recording's § 4,056 to 4,156 white and § 3,901 to 3,993 pale yellow;
§ 3,101 to 3,553 pale yellow and § 2,913 to 2,996 orange (`ch011` 4:16,
4:47, `ch012` 16:30 to 19:30). Below nothing it's red, about (255, 20,
0), a minus before the sign: "-§ 241", "-§ 2770"; § 49 above is orange
(`ch015` 35:30, `ch016` 15:16) *(confirmed)*. Whether the boundaries are those amounts
or follow something else, such as the starting money, isn't known; the
colours are the frames' brightest, the video's blur aside.

### Menus and tooltips

A click on one of the bottom buttons opens its menu over it: a panel
(`!f_plain`) 147 pixels wide, its left 49 pixels left of the button, its
foot at y 416, joined to the button by a tail (`gizmojoin`); 38 pixels
for its title, in `TITLEMED`, and 18 for each item, in `GAME7AA`, 10 in.
It rises from the bar over about 0.3 seconds, slowing as it comes, then
shows its items: grey-blue, white under the mouse, dark where they can't
be chosen (Research Lab, before a park can research). The menus, as the
recording opens them (Attractions 4:02, Visitors 9:49, Staff 11:05, Park 11:47) and their strings in
`UITEXT`:

| Button | Menu |
|---|---|
| Attractions | "Attractions": Build Attraction, List All Attractions, Research Lab, Attraction Finance Controls (832, 833, 835, 834, 836) |
| Staff | "Staff": Hire Staff, List All Staff, Train Staff, Locate Staff, Staff Finance Controls (826 to 831) |
| Visitors | "Visitors": Visitor Statistics, List All Visitors, Locate Visitors (837, 840, 838, 839) |
| Park | "Park": Park Gates, Park Awards, Park Statistics, Objectives, Challenges, Close park (845, 847, 850, 846, 848, 849, 600; "Open park" 599) |
| Finance | "Finance": Financial Statistics, Loans, Share Portfolio (841 to 844), in the table's order *(confirmed)*: the third recording opens it on 29 March 2003, Loans greyed, for a reason not seen |
| Maps | "Maps": Park Map, Overview Map, Visitor Opinion (851 to 854), in the table's order *(guessed)* |

The messages' button has none: it's the Message Center's (`UITEXT`
861). Park's Objectives shows the mission's briefing again
([briefing.md](briefing.md)), as at 11:47.

A button the mouse rests on shows a tooltip: a pale yellow box
(`!tooltip`, its textures `tooltip1` to `tooltip8` fading in) with the
button's help in `GAME8AA`, dark, from `UIHELPTEXT`: the tools' "Selection
mode", "Path mode", "Delete mode", "Camcorder", "Send email postcard"
(116 to 120); the bottom buttons' "Message center", "Attractions menu /
Right-click to Buy Attractions" and the like (167 to 173); the
compass's "Rotate left", "Rotate right", "Zoom in", "Zoom out" (112,
113, 102, 103). How long the mouse must rest, and where the box goes
against the pointer, aren't measured *(guessed)*.

`UIHELPTEXT` has tips for much else, which Reluva shows the same way
*(guessed)*:

- **In the park**, with the pointer: an attraction's "{0} / Click to
  view details / Right-click for options" (234), a closed one's "{0}:
  Closed" (355), a special ride's "Special Ride: {0} / Not yet
  activated" (335); a member of staff's "{0}: Click to view details /
  Right-click for options / Experience: " (155) and a visitor's
  "Visitor #{1}: ... Happiness: " (156), the measure after them as
  Reluva keeps it (experience out of 100, happiness in percent); the
    mission's obstacle's "Click to view details / Right-click for options"
  (161) and another's "This is not your current objective / Click to
  view objectives" (360); the gates' "Park Gates" (364); trash's,
  vomit's and a stink bomb's "...: Right-click for options" (160, 159,
  158), their menu, "Trash", "Vomit" or "Stink Bomb" (`UITEXT` 519 to
  521), with "Call janitor" (517), sending the nearest janitor free to
  sweep it up; the billboard's ([park-windows.md](park-windows.md#the-overview-map)).
- **While building**: placing's "Rotate using < and >, click to build /
  Hold CTRL when placing to build multiple" (146), path's "Click to
  build a length of path / Click onto existing path to finish" (148), a
  line's (150) and a track's (152).
- **In the windows**: their OK, Close, Cancel, Previous and Next
    buttons' "Ok", "Close", "Cancel", "Previous", "Next" (0, 1, 3, 5, 4),
  "Fire employee" (14), and the staff tabs' "Show engineers" to "Show
  scientists" (57 to 62); the Buy window's tabs' "Show rides" and the
  rest (63 to 67) and "Buy selected item" (13), the Hire Staff window's
  "Click to list available janitors" and the rest (209 to 214) and
  "Hire selected candidate" (79); "Help!" (279); a ride's sliders' "Ride
  runs at optimum in the green zone", "... in the red zone" (274, 275).

The thermometer's model is full, its liquid light blue; an empty one is
black above the face. In a bare park it's empty and its face the red
no-entry sign, until the first attraction is built (the recording's
first sideshow, at 2:45): then the face turns to the middle one and the
liquid rises, orange over blue, and the face turns happier as it does
(4:40) *(inferred)*.

Measured on the recording, the liquid's top stands at 48 percent of the
tube just after the first visitors come (2:50), 50 to 64 for most of the
game, 75 at 6:00; its colour runs from orange (about 232, 126, 16) at
its top to light blue (42, 140, 186) at its foot, however full. The
face is the middle one up to about 60, a smile past it (6:00, 22:30,
24:00). The visitors start at happiness 50 (`kStartingHappiness`), so
Reluva takes the mood to be their average happiness, which the
thermometer's tooltip names: "Overall visitor happiness: {2}%"
(`UIHELPTEXT` 336) *(inferred)*. Without visitors, it's empty with the
no-entry sign; with them, filled to the mood, the face a fifth of it each
(the unhappiest to 20, the happiest from 80) *(guessed)*.

## In Reluva

`Park` (`src/engines/tpw/park/park.cpp`) sets up a new park from the
general settings, the world's and the mission's, and keeps its clock;
`ParkScreen` (`src/engines/tpw/ui/park_screen.cpp`) draws its world, as the viewer draws it
([lnd.md](../formats/lnd.md#in-reluva)), through a camera that starts
on the road before the entrance, the money and date over it, and its
visitors; `ParkHud` (`src/engines/tpw/ui/park_hud.cpp`)
draws the HUD over it and follows the mouse over its buttons;
`Tooltip` (`src/engines/tpw/ui/tooltip.cpp`) draws the tooltips, the
HUD's and the rest. After the
loading screen the mission's briefing shows over it
([briefing.md](briefing.md)), then `playPark` runs it: the arrow keys
move the camera, Q and E or the compass's arrows (held) turn it, Page
Up and Page Down, the compass's magnifiers or the wheel zoom, Home goes
back, Esc opens the game's menu; the player can bind each to another
input ([controls.md](controls.md)). A tool is chosen by clicking it: the
path tool lays path ([paths.md](paths.md)); the bulldozer and the
camcorder are in [park-windows.md](park-windows.md#the-tools). The
bottom buttons open their menus; of their items Park's Objectives, Park
Gates (the entry price, and the gates opened and closed) and Close Park,
all the Attractions', Staff, Visitors', Finance and Maps menus' items,
and Challenges, do something ([staff.md](staff.md),
[research.md](research.md), [finance.md](finance.md),
[park-windows.md](park-windows.md)). The park's messages arrive in the
Message Center. Clicking the gates opens their window,
right-clicking them their menu: "View entry price details", "Edit park
name", "Open park" or "Close park" (`UITEXT` 597 to 600); closed, no
visitors come. A new park starts closed: the second recording's Land
of Invention ride windows say "PARK CLOSED" (`ch004` 0:50) and its Polar
Zone's do too, the thermometer's face the no-entry sign, until its gates
are opened from their window (`ch013` 17:30 to 34:48) *(confirmed)*.
While it's closed the Park menu's last item reads "Open park" (599)
where it read "Close park" *(guessed)*. The name is typed as a ride's is
([park-windows.md](park-windows.md)), then shown as the gates' window's
title ("CHRISTMAS Country", `ch013` 34:48) and lettered on the gates'
sign, split over its two lines at the first space ("CHRISTMAS COUNTRY",
34:35) *(confirmed)*; the sign's font is the world's, so not every
world's is in capitals *(inferred)*. With none given, Reluva gives it
its world's name *(guessed)*. The
park is set up as the player's missions done leave it, their objective
played if it's in this world ([missions.md](missions.md)).

`reluva-tool tpw park-shot <game folder> <world folder> <out.png>
[seconds] [yaw pitch distance]` draws a new park, its gates opened and
its clock run on, as the other tools' shots open theirs;
`reluva-tool tpw park-run <game folder> <world folder>` plays one
headless: its briefing turned to the details and back and closed, path
laid, the Park menu's Objectives chosen and the briefing closed, the park opened from the Park menu, the camera moved by its keys and turned by the compass, the
bulldozer chosen, the Attractions menu opened and closed, until a
visitor has come in and paid (with `-shots`, the screen saved at the
times given), with a
checksum of the screens, which the game-files test checks
(`tpw.gamedata.park`). The
unit tests (`tpw.unit.park`) set a park up from settings built in the
test, closed till it's opened, and check its calendar; `tpw.unit.ui`
clicks the HUD's tools, holds its compass's buttons, picks from its
menus and opens a new park's gates by their window's door.

## Sources and checks

- **Where the facts come from:** the general settings, the worlds' and
  the missions'; the worlds' attribute maps and placed objects; the
  recording from 1:25 on, its HUD's money and dates read off its frames,
  its pieces found by matching the interface's models against them.
- **How it was checked:** `park-shot` from above Land of Invention's
  entrance: the booths', bus stops' and entrance's cells on the world's
  booths, shelters and the wall's gap.

## Open questions

- How the park's fence is drawn ([land.md](land.md)).
- The fly-in's details ([fly-in.md](fly-in.md#open-questions)).
- The HUD: the windows its menus' items open, and what a right click
  on a bottom button opens ("Right-click to Buy Attractions"); the
  Finance and Maps menus' order; the round newspaper button at the date box's right end
  (no model of `ui.wad` matched it); whether the dial turns with the
  view, and the small green arrow (`compgizn2`) at its edge; how the
  game measures the park's mood, and whether a park is empty of it till
  its first visitors or its first attraction built; `compgiz`'s
  five meshes (the compass whole, in states), `gizmojoin`.
- When the clock stops, and how fast the game's speeds past 100 percent
  run it.
- How the game turns its `Arrival` settings into visitors, and the
  way they walk in; what they do once in ([visitors.md](visitors.md)).
