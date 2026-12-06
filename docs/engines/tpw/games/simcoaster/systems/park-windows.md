# SimCoaster: the park's tools, menus and windows of information

> **Status:** partial · **Code:** `src/engines/tpw/ui/info_windows.cpp`, `src/engines/tpw/ui/park_screen.cpp` · **Checked against:** the recording · **Confidence:** inferred where the recording shows it, guessed elsewhere

## Overview

Besides building and staff, the HUD's tools and menus give the player
the park's information: Visitor Statistics, each visitor's window, the
lists of visitors and attractions, the park's statistics and awards,
its map, and the Message Center, where the park's letters arrive. Esc
brings up the game's menu. The recording opens Visitor Statistics at
7:20, 10:00, 21:40 and 22:30, a visitor's window at 9:30 and 16:10, the
Message Center at 20:10 and 24:10, the game's menu at 4:20, and looks
from the ground at 11:50, 20:40 and 23:10.

## How it works

### The tools

Down the HUD's left (`UIHELPTEXT` 116 to 120):

- **Selection mode**, the pointer: clicks open windows and menus.
- **Path mode** lays path ([paths.md](paths.md)).
- **Delete mode**, the bulldozer: a click takes up an attraction, sold
  for its scrap value as its menu's Delete does, or a cell of path, for
  nothing back *(guessed)*; not an obstacle.
- **Camcorder**: a click on a ride rides it ([below](#riding)); on
  anything else it looks from the ground there, at a visitor's eye
  height, as the recording's camera does at 11:50 *(inferred)*; the
  view turns and moves as ever, and Home brings the usual one back.
- **Send email postcard** went through EA's servers, now gone
  ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)); it does nothing.

### Riding

The second recording rides a coaster (ch006 3:27 to 4:08): the
camcorder chosen, a click on the train, the camera swoops down into the
car and the view is from its seat, the car's dashboard across the foot
of the screen, the world going by *(confirmed)*. Of the HUD only the
pointer and the postcard are left, on a short bar at the foot of the
tool bar's place, the pointer where the camcorder was; no money, gauge,
compass or bottom buttons *(confirmed)*. Esc gets off: a third of a
second of static, black with about a fifth of its dots white and new
each frame, then the park as it was, here with the game's menu, which
Esc opens *(confirmed)*.

Every ride's model has a camera of its own, a node of the camera use
([md2.md](../formats/md2.md#the-nodes-uses)) on its car or
seat: `camera` on the robot's left seat, `camera 01` on the
simulator's, `cam` on a go-kart's body. Reluva's view is from there,
the node's z ahead and its y up, so the simulator's seat looks at its
screen *(inferred)*, moving as the ride's script moves the node. The
camcorder on a ride, or its menu's Ride, rides it; the pointer's button
or Esc gets off, through the static. Rides whose camera is on a car of
its own model (the go-karts', the bumper cars', the boats') aren't
ridden yet, nor coasters; their Ride brings the camera close in over
them *(guessed)*. The swoop down into the seat isn't drawn: the view
cuts to it.

### The menus

| Menu item | Window |
|---|---|
| Attractions: List All Attractions (835) | below |
| Visitors: Visitor Statistics (840) | below |
| Visitors: List All Visitors (838) | a tab a generation (`tab_vall`, `tab_vchild`, `tab_vadult`, `tab_vsenior`); each visitor's number, cash, days in the park, rides ridden, thought and happiness (366 to 371); a row and the tick open their window |
| Visitors: Locate Visitors (839) | the camera to each visitor in the park in turn |
| Park: Park Statistics (846) | below |
| Park: Park Awards (850) | "Park Awards - {20}", the world's name, and the eight awards (453 to 460), each held with its measure, else "None" ([park-awards.md](park-awards.md)) |
| Maps: Park Map (852) | below |
| Maps: Overview Map (853) | below |
| Maps: Visitor Opinion (854) | the Park Map, opened on the visitors' happiness and the rides' ratings *(guessed)* |
| The envelope | the Message Center (861), below |

The Visitors' list is laid out by guess in the staff list's style.
Challenges (849) opens the objectives' window on its Challenges tab
([challenges.md](challenges.md)).

### List All Attractions

At 640 × 480, as the second recording shows it (`ch011` 19:10, `ch013`
0:15) *(confirmed)*: the window (61, 2), 573 × 430, titled by its tab,
"All Rides" and so on (342 to 346), with help and close buttons. Its
tabs from (106, 42), 42 apart, in the order rides, sideshows, shops,
facilities, features (`tab_arides`, `tab_asshows`, `tab_ashops`,
`tab_afacility`, `tab_afeatures`). On a panel at (81, 87), the column
headers: "Name" at (102, 102), 88 wide, then the rest from x 193, 72
wide and 75 apart. The rides' are "Users Last Month", "Excitement",
"Customer Satisfaction", "State Of Repair" and "Profit Last Month" (348,
349, 355, 350, 177). Below them, a black list at (98, 142), a row every
10 pixels, 13 on show, with a scrollbar (`b_arup`, `b_vscroller`,
`b_ardown`) at its right. The users and profits are numbers ending a
little right of their column's middle, a loss in red; the ratings are
bars as wide as their column. A ride's track add-ons follow it as
rows of their own, indented: Watt-er Wheel Rapids with its three Wheel
Deal Drops, Mechanical Motordrome with Miniature Dreadnaughts. The row
chosen is lit blue, its name darker. Under the panel, a black frame at
(228, 306) shows the chosen one's "Monthly running cost" in red, "Total
Profit To Date" (123, 178), "Upgraded to level {3}" (38) and its
weather icons with their + and −, as its own window has them; the tick
and the cross at the bottom right.

The rows come in an order that isn't alphabetical and changed between
two looks a few seconds apart in `ch013`, so it may be a column's sort.
Reluva lists them in the park's order *(guessed)*. The other tabs'
columns aren't seen: Reluva takes their strings in order (sideshows 357
to 361, shops and facilities 352 to 355, features 363 and 364)
*(guessed)*. An add-on's row shows its ride's users and ratings and no
profits *(guessed)*. The frame's third line, "Arabian Nights" for rides
in parks of other worlds, is left out: what it names isn't known.

### Park Statistics

At 640 × 480, as the second recording shows it (`ch007` 5:50, `ch013`
52:46) *(confirmed)*: the window (99, 70), 494 × 295, "Park Statistics"
(422), with help and close buttons and no tick. A black frame at (253,
110) holds "Visitors Currently In Park" and "Total Visitors To Date"
(423, 426), their numbers from x 390. Below, a panel at (119, 162): the
tabs "1 Year", "3 Years", "12 Years" (872 to 874) from (313, 172), 84
apart; the graph's choices "Visitors Currently In Park", "Arrival
Rate", "Park Rating" (423 to 425) from (125, 229), 26 apart, each with a
`graphlight` lamp at its right, yellow for the one shown and grey for
the others; and the graph in a black frame at (303, 200). Its grid is
green, 12 columns numbered 1 to 12 under the axis, 10 rows from 213 to
309. The chosen tab and choice are lighter, their labels dark.

The graph has a point a month *(confirmed)*: the first, at the axis, is
the year's start (0 for a new park), then one at each month's end, each
marked with a small square, joined in yellow. The highest point touches
the top of the grid, and the last point's value is written just left of
it *(confirmed)* (`ch013` 52:46: nine months, the visitors rising from
none to a peak in months 6 and 7, "41" by the ninth). The window opens on
1 Year and the visitors in the park *(confirmed)*. What 3 and 12 Years
show isn't seen: Reluva spreads their 36 or 144 months over the same 12
columns, from the start of the block of years since the park opened
that holds today *(guessed)*. The arrival rate is the visitors who came
in that month, and the rating the park's points *(guessed)*. The park
keeps its figures at each month's end for this (`Park::history`), in
its saves.

### Visitor Statistics

At 640 × 480, as the recording shows it at 7:20: the window (175, 8),
345 × 392, "Visitor Statistics" (376); the tabs of `tab_vall` to
`tab_vsenior` from (228, 46), 44 apart; a panel at (207, 88) headed "All
Visitors", "Children", "Adults" or "Senior Citizens" (40 to 43). In a
frame at (228, 128): "Average Visitor Happiness" as a bar from x 360,
"Average Rides Ridden", "Average Sideshows Played", "Average Number Of
Purchases" (377 to 381); "Most Dominant Thoughts" (382) under a plate of
their three bubbles, which Reluva writes as words. In a frame at (228,
302): "Visitors Currently In Park", "Total Visitors To Date" (383, 384),
and the shares "Happy :", "Undecided :", "Unhappy :" (1 to 3) as yellow,
orange and blue bars, happy from 66 percent happiness and unhappy below
33 *(guessed)*. The red cross at (480, 362).

### A visitor's window

At 9:30: "Visitor #{28}" (658) at (145, 95), 405 × 232; their picture in
a frame at (165, 138), which Reluva leaves empty; in a frame at (268,
138), a line every 16 pixels, "Preferred excitement rating" and
"Happiness" as bars, "Rides ridden", "Purchases made", "Sideshows played",
"Sideshows won" and "Current status" (207, 205, 201, 204, 202, 203, 206),
the status in `KIDSTATES.str` ("Doing nothing", "Lining-up", "Using:
{0}"). Below: a button that takes the camera to them (Reluva's is
`b_goto`), the arrows to the visitors before and after them, their
thought by its bubble, and the red cross. Clicking a visitor opens it.
Sideshows won stay at 0: their prizes aren't played for.

### The Message Center

At 20:10: the window (65, 12), 560 × 388, "Message Center" (861);
"Inbox" and "Details" (860, 859); "Subject" and "Received" (209, 210)
over the list in a frame at (88, 128), newest first, each subject and
the date it came; in a frame at (325, 82), "From:", "To:" and "Subject:"
(856, 855, 857) in yellow, the sender, the player and the subject, then
the message. The annual report is to "All Managers" (`TAG_SYSTEM` 188)
instead of the player (`ch012` 21:32) *(confirmed)*. `b_delete` at the bottom left deletes the one chosen; the
tick closes it. The recording's "From" is "The Advisor" (`TAG_SYSTEM` 52) for the
park's own news; Reluva signs the challenges' letters from their
directors, the rest from the president.

Every message the park writes ([finance.md](finance.md),
[missions.md](missions.md)) goes there, unread, counted on the
envelope's button, as the recording's "1" at its foot; opening the
Message Center reads them all. The president's letters on an objective
done and the game's end show over the park as well *(guessed)*.

### The Park Map

As the second recording's (`ch007` 4:17, `ch013` 43:04) *(confirmed)*:
the whole screen black, the HUD gone, and on it the world's map picture
(`levels/science/2dmap.tga`, 512 × 512) shown 322 pixels across, upside
down from how it's stored: the entrance at the foot. Over its top a bar
(`ui/mapgizmo`, at (13, 7), 620 × 80) with three drop-downs
(`ui/b_combo`, at x 49, 222 and 396, y 46), each under its label:
"Visitor Info" (`UITEXT` 488): Visitor Happiness, Sick, Hungry, Thirsty
and Bored Visitors (473 to 477); "Staff To View" (489): Engineers,
Entertainers, Guards, Gardeners, Scientists, Janitors (478 to 483);
"Attraction Details" (490): Attraction State, Visitor Opinion, Upgrade
Level, Attraction Type (484 to 487); each list ends "None" (472). It
opens on Visitor Happiness, Engineers and Attraction State. A list drops
as a pale blue panel under its box, a row every 18 pixels, its choices
grey and the one under the mouse white. At the bar's end, the pad to
move the map (`ui/mappad`), zoom in and out (`ui/comp_zoomin`,
`comp_zoomout`), the zoom out greyed as it opens, and the cross.

On the map, from the same frames *(confirmed)*: the land beyond the
park's fence dimmed; the paths peach; each attraction its footprint
filled green and outlined; the visitors soft orange glows; a track as a
thin pale green line. Two maps, one per world, each lie with the
camera's place at the screen's middle, so Reluva opens it so
*(inferred)*; zoom out can go no further than at first *(inferred)*.

The rest is Reluva's guess *(guessed)*: an attraction closed is blue,
broken red; Visitor Happiness glows each visitor from blue to orange by
their happiness, the others glow only those sick, hungry, thirsty or
bored; "the mischievous people will be shown in red" (`TOTD` 0); a kind
of staff shows as rings (`2dmap/rsprite`), with the guards' patrol
areas and three cells round each entertainer glowing; Visitor Opinion
puts a ride's stars over it (`map_stars1` to `5`), a fifth of its
excitement each; Upgrade Level its upgrades (`map_upgradel1`, `2`);
Attraction Type its kind's mark (`map_ride` and the others). The pad
moves the map 40 pixels a click, each zoom a half again bigger, four of
them; a click on the map takes the camera there. Tracks aren't drawn.
The picture covers 96 cells across, the park's cell (0, 0) at its left
and 5.6 of its rows into it, as Land of Invention's entrance (47, 17),
fence (y 48) and river (x 60) lie on it *(inferred)*.

### The Overview Map

The way between the worlds: "use the Overview Map to move between Land
of Invention and Polar Zone" (`MISSION_DESC` 3). The game's strings for
it, by their places beside the worlds' names: each world's challenges
won, "{5}: {22} of {23} challenges completed" (`UITEXT` 491), and "This
area has been opened" or "This area has not yet been opened" (494, 495);
"Go to Land Of Invention zone" and the others (`UIHELPTEXT` 164 to 166),
"This area is not yet open" (145) *(inferred)*.

The second recording opens it (`ch013` 54:37 to 54:51) *(confirmed)*:
the front end's globe fills the screen, a little further off than the
front end's close view, the park gone. At the top left a blue panel
lists each world's line of 491 in the globe's order, the one facing the
camera in red, and under them "Current Objective : {24}, {5}" (492),
the mission's operation and world. At the top right the Park Map's bar
(`atmapgizmo`) holds a box with the facing world's name, two green
arrows (`comp_rotatel`, `comp_rotater`) turning the globe a world at a
time, and a cross that closes it. Reluva draws it so, the globe turning
at once rather than swinging round *(guessed)*, the box naming the world
under the mouse when there is one *(guessed)*; a click on another open
world closes the park and opens that world's, the player's file kept as
quitting keeps it, its briefing over it ([players.md](players.md))
*(guessed)*: the recording leaves by the cross. "Once a new themed zone
is open, you can get to it by clicking the billboard outside the
current park's gate, or by using the Overview Map" (`TOTD` 3): the
billboard is the `signpost` of the world's model, outside the gates by
the crossing in all three worlds. Its tooltips are "Go to Land Of
Invention zone", "Go to Arabian Nights zone", "Go to Polar Zone"
(`UIHELPTEXT` 164 to 166), and "This area is not yet open" (145): a click
on it goes to the next world open after this park's, in the globe's
order, as the Overview Map does *(guessed)*.

### The game's menu

Esc, at 4:20: the park darkened, and in `MENUBIG`, centred, 46 pixels
apart from y 66, cyan and white under the mouse: "Load Game", "Save
Game", "Select A New Player", "Go Online", "Options", "Go to Coaster
Design Kit", "Resume Game", "Quit Game" (768, 769, 774, 766, 770, 50, 771,
772). The park's clock stops meanwhile. "Load Game" and "Save Game"
open their windows ([saving.md](saving.md)), "Options" its
([options.md](options.md)), "Resume Game" (or Esc) does as it says.
"Select A New Player" and "Quit Game" ask first, in a box over the
menu, laid out by guess, with the game's questions ("QUIT GAME / Are
you sure you want to quit the game and return to Windows?", 773; 775),
the tick going ahead and the cross or Esc going back
([saving.md](saving.md)). "Go Online" and "Go to Coaster Design Kit"
are grey.

### Tip of the Day

The second recording's `ch013` 55:00 to 55:08, on arriving at a kept
park: a window at (143, 135), 411 × 152, titled "Tip of the Day"
(`TOTD` 93) in `TITLESMALL`, smaller than the other windows' titles
*(confirmed)*. On its left a portrait in a frame, `ui/mugshot` mesh 7
(the advisor) or mesh 0 (the president); beside it a black frame with
the tip, white and centred; below, "Disable Tip of the day" (92) ticked
off in a bar, then Next (`b_arright`) and the cross *(confirmed)*. Next
showed tips 76, 0 and 14 in turn, the portrait changing with them: in no
order, so Reluva picks at random, a different tip each time, and either
portrait *(guessed)*. `TOTD` 0 to 91 are the tips *(confirmed)*. The
date and money stood still, so the park pauses while it's up
*(confirmed)*.

It wasn't shown after a new park's briefing, with "Show Tip of the
Day" ticked in the options (`ch013` 6:15, 6:23) *(confirmed)*; Reluva
shows it on a kept park's opening, and on a saved game's *(guessed)*,
while that option is on. F1 opens it at any time, as tip 89 says
*(confirmed)*. Closing it with the tick on turns the option off
*(inferred)*.

## In Reluva

The windows are in `src/engines/tpw/ui/info_windows.cpp`, the tip of
the day's `TipWindow` in `park_windows.cpp`; they're drawn and
fed events by `ParkScreen` and `playPark`. `reluva-tool tpw window-shot
<game folder> <world folder> <out.png>
<visitors|visitor|visitorlist|attractions|parkstats|awards|messages|gamemenu|map|map-layers|opinion|overview|tip>`
draws them; `messages` runs the park to its first annual report.
`park-run` quits by the game's menu. The unit tests (`tpw.unit.ui`,
`tpw.unit.park`) click the game's menu, the Message Center, the map and
the visitors' windows, and take up path.

## Sources and checks

- **Where the facts come from:** the recording's frames named above;
  `UITEXT.str`, `UIHELPTEXT.str`, `KIDSTATES.str`, `THOUGHTS.str`; the
  interface's models; the worlds' map pictures.
- **How it was checked:** `window-shot` set beside the recording's frames
  at 7:22 (Visitor Statistics), 9:30 (a visitor), 20:10 (the Message
  Center) and 4:20 (the game's menu), and the second recording's
  `ch013` 55:00 (the tip of the day), `window-shot parkstats 1200`
  beside `ch013` 52:46 and `window-shot attractions` beside `ch013`
  0:15: their pieces within a few pixels.
  The map's fit to the park's cells was judged by eye.

## Open questions

- The other windows' looks; the visitors' and the thoughts' pictures in
  them; who signs which message.
- When a message shows over the park, rather than only arriving.
- How the arrival rate and the park's rating are reckoned; what Park
  Statistics' 3 and 12 Years show.
- How the attractions' list orders its rows; its other tabs' columns;
  what the world's name in its frame says ("Arabian Nights").
- What the bulldozer refunds for path, and what it may take up.
- The camcorder's view, beyond being near the ground.
- The ride's view's field of view, and how the swoop into the seat
  runs; whether the postcard can be used while riding.
- What Visitor Opinion shows; what a click on a world does on the
  Overview Map.
