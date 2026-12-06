# SimCoaster: building attractions

> **Status:** partial · **Code:** `src/engines/tpw/park/attractions.cpp` · **Checked against:** a recording, and Land of Invention's settings · **Confidence:** inferred unless marked

## Overview

The player buys rides, sideshows, shops, facilities and features in the
Buy window, then places them in the park. In the recording: the
Attractions menu's "Build Attraction" (2:36), the "Buy Ride" window
(2:43), its sideshows' tab, "Grab-a-Prize" at § 500 chosen, and its
footprint, see-through blue, following the pointer until a click
places it (2:55), its price in yellow under the money. A ride's queue
is laid next, from its entrance ([paths.md](paths.md#queues)); a
go-kart's or water ride's track after it ([tracks.md](tracks.md)).

## How it works

### What a world has

Each attraction is a folder of its world's, by its kind: `rides/`,
`sideshow/`, `shops/`, `Facilities/`, `features/` (Land of Invention's
`levels/science/rides/robot/`); the missions' obstacles are in
`obstacles/`, never on sale ([missions.md](missions.md#obstacles)). In it, its settings (`robot.sam`), its
model (`robot.MD2`), its script and the rest. The kind's folder has the
kind's settings too (`rides/Rides.sam`), which an object's own override
([sam.md](../formats/sam.md)):

| Setting | What |
|---|---|
| `Info.Id` | Its number ([tpws.md](../formats/tpws.md#the-objects)) |
| `Info.Name` | A name of the makers': "Giant Robot Swing", "bellows" |
| `Info.Shape` | Its footprint, a grid ([sam.md](../formats/sam.md)): `*` its own, `.` free, `2` its entrance, `N` its exit, and others its own (`S`, `<`, `>`) |
| `Info.HasQueue` | Whether visitors queue for it: 1 for rides, 0 for the rest |
| `Upgrades[0].CostOfUpgrade` | Its price: the robot's 1,400 |
| `Research.Group` | When it's to be had: 0 at the start, 1 to 5 by research |
| `UsageInfo.ExcitementLevel`, `Upgrades[0].InitCapacity`, `Info.WorkingLife` | Its ratings, as the window shows them |

What's on sale at the start is what has `Research.Group` 0 and a price:
in Land of Invention, seven rides, two sideshows, three shops, six
facilities and six features. The rides at § 0 (the Log Mill, the
waterwheel, the tour ride, the changing hut) are the special rides the
park's areas hold, not for sale. These are the recording's lists, item
for item and price for price, its rides (Bellows Bouncer § 1,000,
Dizzy Droid § 1,400 and on), sideshows (Grab-a-Prize § 500, Test Of
Strength § 700) and shops (Balloon Shop § 700, Drinks Shop § 500,
Fries Shop § 500) *(confirmed)*.

### Their names

The names shown aren't the settings': they're `OBJECT_NAMES.str`'s
("Dizzy", "Droid", strings 22 and 23). Which strings are an object's
isn't in its settings. `OLD_OBJECT_NAMES.str` holds, at the same
places, older names, most of them the settings' own ("Giant Robot"
"Swing" at 22 and 23), so an object's name is the one at its old
name's place *(inferred)*:

- The strings come in runs, world by world: Land of Invention's 0 to
  157, Polar Zone's 158 to 306, the rides the worlds share (ids 4xxx)
  307 to 318, Arabian Nights' 319 to 533, then prefabricated coasters'
  old names alone. An object's world's run is looked in first, as the
  same old name comes in more than one; then the shared run, then all.
- Rides', sideshows' and shops' names are pairs, a theme and a kind,
  but the pairs don't keep step with even places, as some names are one
  string ("Info Kiosk", "Drinks Shop"). The settings' name can be the
  old pair whole ("Lobster" "Laps", Super Sailcarts), its first string
  when the second is a kind of ride or game or empty ("Log Mill"
  "Special Ride", The Thrill Mill; "TV Sim" "", Arctic Adventure), or
  its second when that names a kind of shop or game ("Rocket Man"
  "Costume Shop", Costume Shop; "North Pole" "Strength Test", Test Of
  Strength).
- Features' and facilities' names are one string each ("Small Bush",
  "Bush (small)"; "Medium rock", "Boulder").

Some settings' names aren't their old names, and Reluva looks for the
old name in their place. Land of Invention's "TV sim" is shown in the
recording as "InvenTiVe World" *(confirmed)*, whose old name is "Mad
Worlds Of Invention"; its log flume's settings, "Hammer Fluge Log Flume
Ride", add "Flume" to the old "Hammer Fluge" "Log Ride", Splashomatic
*(inferred)*. The recording's Fries Shop is Land of Invention's "Chips
Shop" *(confirmed)*, the old "Fries" "Shop", in every world. The second
recording's Buy Facility list shows the toilets as "Bathroom - Female"
and "Bathroom - Male" and the bin as "Trash Bin" *(confirmed)*, whose
settings name them "Small Toilet" (by `Info.GenderSpecific`, 2 a girls',
1 a boys') and "Time Tunnel Litter Bin": the pairs whose old names are
"Female" "Bathroom", "Male" "Bathroom" and "Trash Bin". And the gates
are lettered with the park's name, the pair before each world's "Bus":
"LAND OF" over "Invention", "POLAR" "Zone", "ARABIAN" "Nights", as both
recordings show Land of Invention's *(confirmed)*. The special rides'
old names are "<the ride> Special Ride" ("Waterwheel" "Special Ride"),
which their settings don't give ("Giant Waterwheel", and "Meka Bird"
for both the tour ride and the boating lake); Reluva matches them by
their numbers: Land of Invention's "Wheel Deal" (the second recording's
waterwheel *(confirmed)*), "The Great Lake", "High Flyer" and "The
Thrill Mill", and the other worlds' likewise *(inferred)*. Polar Zone's
"Jack Frost Swinger" and "Alpine Coaster" are the old "Jack Frost"
"Spinner" and "Alpine Chalet": the second recording's "Sub-Zero" and
"Alpine Ace" *(confirmed)*. A few others
match none and keep their settings' names. The four
loudspeakers of a world all have the settings' name "Loudspeaker",
and the tunes' names ("Loudspeaker:" "Desert Nights") can't be told
apart by it: they keep it *(guessed)*.

### Their descriptions

`OBJECT_DESC.str`'s 104 strings describe the attractions and the
staff, not by any number the settings have *(inferred)*:

| Strings | What | How Reluva picks one |
|---|---|---|
| 1 to 63 | Rides, world by world: Land of Invention's to about 22, Polar Zone's to 42, Arabian Nights' to 63 | By hand, where a string's words fit one ride ("This techno kart-track", Miniature Dreadnaughts'; "The bob-sled", Iceblast's): 17 rides; the rest have none *(guessed)* |
| 64 to 69 | Sideshows | By their game, `Info.RideTypeStringIndex`: 21 an arcade gambler (64), 22 a grab-a-prize (66), 23 a race (67), 19 a shooting gallery (68), 20 a strength test (69), others 65 |
| 70 to 81 | Shops | By what the settings' name sells: costumes, drinks, hot dogs, balloons, a restaurant, an info kiosk, photos, gifts, umbrellas, candy floss, chips, ice cream |
| 82 to 92 | Facilities and features | By their settings: watered plants (82), other features (83), security cameras (84), bins (85), loudspeakers (86), toilets, boys' (87) and girls' (88), the research lab (89), the staff room (90), the training room (91), signs (92) |
| 93 to 103 | Staff and research | The staff's kinds and abilities, and research's kinds, not used here |

The Buy window shows it under the ratings, as many lines as the frame
holds.

### The Buy window

At 640 × 480, as the recording shows it at 2:43; its strings `UITEXT`'s:

| Piece | Model | Where |
|---|---|---|
| The window | `!window_s` | (62, 52), 566 × 366; its title, "Buy Ride", "Buy Sideshow", "Buy Shop", "Buy Facility", "Buy Feature" (271 to 275), in `TITLEMED` at (100, 59) |
| The tabs | `tab_arides`, `tab_asshows`, `tab_ashops`, `tab_afacility`, `tab_afeatures`: the shown one `down` | from (102, 84), 42 × 48 each, side by side |
| The panel | `!f_plain` | (82, 132), 306 × 262 |
| "Item", "Price" (276, 277) | `!cbut` | (103, 150), 131 × 35; (237, 150), 65 × 35 |
| The list | `!frame`, its middle black | (98, 186), 251 × 197; a row 13 pixels from y 188, in `GAME7AA`, the price right at x 300; the chosen row grey-blue; a tick (`gtick`) by those the park has |
| Its picture | `!frame` | (442, 92), 126 square: its model turning, its name over it |
| Its ratings | `!frame` | (403, 232), 205 × 123: "Number Already Owned" ("None", 279, 284), "Excitement rating" (280) as a bar, "Safe capacity" (281), "Reliability" (282) and "Working life" (283) as bars, its description below |
| Buy, cancel | `b_okay`, `mb_cancel` | (542, 366); (580, 369) |

A bar is `ridestatbar`'s picture: its top half red through yellow to
green, filled to the rating, its bottom half grey beyond. The list is
by name; coasters have a "- Ready-made versions" line under them (16).
The rides' ratings Reluva has are their settings' excitement and
working life, out of 100, and their capacity; the recording's Bellows Bouncer's bars
are about as long *(guessed)*.

### Placing

"Rotate using < and >, click to build. Hold CTRL when placing to build
multiple" (`UIHELPTEXT` 146). The footprint is the shape's cells, laid
from its first cell, the first of its last row, the rows going y + 1 on
from it, the columns x + 1: the prebuilt park's robot is so
([tpws.md](../formats/tpws.md#the-objects)) *(confirmed)*. Turned, it
turns about that cell as its model does, east towards south. Its price,
under the money while it's placed, is half the money's size, in yellow:
the recording's "§ 500" is half as wide as "§ 500" in the money's font,
and no font of the game's is that size *(guessed)*.

Ctrl held as it's placed, another of it follows the pointer to be placed
in turn, its line and track laid later from its menu *(guessed)*. "You
can hold the Ctrl key and click on an item to quickly buy another one"
(`TOTD` 2): a Ctrl-click on an attraction, with the pointer, picks
another of it to place, as its menu's "Buy another" does, if it's on
sale.

### Running

Once placed, an attraction runs by its own script beside its model
(`robot.RSE`, [scripts.md](scripts.md)): it builds itself, its animation
0 (the Bellows Bouncer rising out of the ground over 3 seconds, the
robot over 5), then plays what it plays while it waits for riders, a
loop of its own (the robot's swing rocking, the fountain's top turning),
as its scripts run without guests *(inferred)*. With riders it runs
its rides' cycles, taking the park's visitors from its queue
([visitors.md](visitors.md#riding)), and shows them in its seats or
bouncing on it ([visitors.md](visitors.md#on-the-ride)). Its sign shows
its name, its pair of `OBJECT_NAMES` in two lines, lettered over its
`SIGN1`, `SIGN2` textures as the `.sgn` file beside it has it: a font of
the game's, sizes and colours ([sgn.md](../formats/sgn.md)).

### Its window and menu

Clicking an attraction opens its window, right-clicking it its menu, as
the recording does at 11:16 to 11:28.

The menu (at 640 × 480, the menus' see-through panel at the point
clicked, the attraction's name over its items): "Call engineer",
"Cancel called engineer", "Build/Edit line", "Buy upgrade", "Close",
"Delete (scrap value: $500)", "Ride", "View financial summary", "Edit
name", "Buy another (cost: $1000)", "View opinion summary" (`UITEXT` 524
to 535), in that order, as the second recording's Shark Tank Reef
(`ch011` 24:59) *(confirmed)*. Both of a pair are listed, the one that
doesn't apply greyed, darker than the panel (about (34, 78, 119) where
the others are pale): "Cancel called engineer" with no engineer called
*(confirmed)*. "Open" stands for "Close" while it's shut; a track ride
adds "Build/Edit track" and "Delete a section of track" (527, 528) after
the line, the last greyed with no track laid *(inferred)*: their
strings' order. Reluva greys "Buy upgrade" with nothing to buy and
calling a gardener as it does an engineer *(guessed)*.

Opened from a window's notes button, it's without "Close" and "Edit
name" (`ch013` 1:07, 1:10) *(confirmed)*, the window having its door;
and low on the screen it stands above the point, its foot there
*(confirmed)*. Reluva's stands above wherever it won't fit below
*(inferred)*. Reluva's has them all:

- **Buy upgrade**, or cancel it while it's being made (127)
  ([research.md](research.md#upgrades)).
- **Ride** looks from the ride's own camera, on its seat, as the
  camcorder does ([park-windows.md](park-windows.md#riding)); a ride
  without one in its own model has the camera close in over it
  *(guessed)*.
- **View financial summary**: "Financial Statistics - {4}" (45), the
  users, takings, running cost, cost of goods and profit last month,
  and the profit to date (170 to 178), in a window laid out by guess.
- **Edit name**: "Rename Item" (`UITEXT` 716), the name split over two
  fields at its last word, a number at its end kept with that word
  ("LAND OF" / "Invention"), as the park's gate sign splits it
  *(confirmed)* (`ch004` 2:23). The first field's text comes chosen, and
  typing replaces it; Tab or a click moves to the other field
  *(inferred)*. Return or the tick keeps the two, joined by a space;
  Escape, the cross or the close button leave it as it was. A member of
  staff's is "Rename Staff Member" (717), the park's "Edit Park Name"
  (718). Its window: `!window_s` at (184, 117), 325 × 187, the fields
  at (237, 170) and (237, 213), 230 × 26 *(confirmed)*.
- **Buy another** starts placing another at its price, turned as it is.
- **Delete** sells it for its scrap value: its cells bare, its queue
  gone, those in it or on it back to the path.
- **View opinion summary**: below.

A shop's and sideshow's menu has its own open, close, summary, name and
opinion summary (547 to 551, 552 to 556); a plant's, calling and
cancelling a gardener (583, 584); each, buy another and delete. Reluva
orders them as a ride's: opening, delete, the summary, the name, buy
another, the opinion summary *(guessed)*.

The window, as the second recording's (`ch013` 31:00, Kinetic Energy;
measured at 640 × 480) *(confirmed)*: `!window_s`, (90, 62), 515 × 296,
its name at the top left and a close button at the top right; its model
turning in a frame at (105, 103), 127 × 127, "Not Upgraded" (37) or
"Upgraded to level {3}" (38) inside its foot; its ratings and accounts
in a frame at (242, 104), a line every 16 pixels from y 112, values at
x 372: "Users last month", "Excitement rating", "Customer satisfaction",
"Reliability", "State of repair", "Remaining life" (bars), "Monthly
running cost", "Scrap value" (117 to 124); a shop's and sideshow's their
own (128 to 143). Under the model, a weather icon (`clim_sun`,
`clim_rain`, `clim_storm`, `clim_snow`) for each weather it's wanted
more in, with a +, or less, with a − (Steam Engine Splash's sun + and
snow −), 71 pixels apart *(confirmed)*: Reluva's are those whose
`WeatherPercent` isn't 100, above it a + *(inferred)*. Its price in a
`varibox` at (285, 250), − and + at its sides, "Entry Price" (428), a
shop's "Sale price", a sideshow's "Price of game"; along the foot the
door, open or shut, the notes button, arrows to the one before and
after, the tick and a cross. The notes button opens the attraction's
menu, as its right click does, by the button (`ch013` 1:07, An Ounce of
Bounce; 1:10, Timekeeper) *(confirmed)*; "Buy upgrade" chosen from it,
its Buy upgrade window takes the attraction window's place
*(confirmed)*. Reluva closes the window whatever's chosen *(guessed)*.

Reluva's bars *(guessed)*: excitement its rating over 100; customer
satisfaction its users' opinions this month ("Very Good" all, "Very
Poor" none: see Opinion Summary); reliability 1 less its `WearRate`
tenths; repair its state of repair; remaining life its `WorkingLife`
percent less its age over ten years. The arrows go round the park's
others of its kind that have a line *(guessed)*; the cross puts its
price and sliders back as they were when it opened *(guessed)*.

A ride's sliders down the right *(confirmed)*: speed and capacity in a
`slideboxh2` at (465, 101) and (465, 176), the red-line bar along its
top green to the level's red line and red past it ("Ride runs at
optimum in the green zone", "Ride wears out quicker in the red zone",
`UIHELPTEXT` 274, 275), "Speed : {32}" (932: no percent sign) and
"Capacity : {34}" (936) under the track; the third in a `slideboxh` at
(465, 250), without a bar, "Cycles : {35}" (940) on the recording's
rides. Their − and + step a twentieth of the range, and a click on the
track sets it there *(guessed)*. The third reads cycles where its range
is `Rides.sam`'s default 1 to 10, "Duration : {35} sec(s)" (937, 938)
otherwise *(inferred)*.

Speed runs from `UsageInfo.MinSpeed` to `MaxSpeed` (1 to 100), capacity
from `MinCapacity` to `MaxCapacity`, duration from `MinDuration` to
`MaxDuration`, each starting at its level's `InitSpeed`, `InitCapacity`,
`InitDuration`, its red line `RedLineSpeed`, `RedLineCapacity`,
`RedLineDuration` (`rides/Rides.sam`'s: 60, 75, 90 percent by level; 7,
8, 9). Its capacity and duration are its script's `VAR_CAPACITY` and
`VAR_DURATION`; its excitement rating is its `ExcitementLevel` by its
speed against its first level's; past any red line it wears twice as
fast *(guessed)*.

### Photo kiosks

"Make the most of popular rides by building Photo Kiosks for them"
(`TOTD` 24, 54). The world's `upgrades/` folder holds rides' add-ons,
the go-karts' jumps and tunnels and a mine drop for tracks
(`AddOn.UpgradeType` 1), and a photo booth (`fotobth`, 1500, 2500,
3500: "Bellow Photo", "Photo Booth" in the settings, "Photo Kiosk" in
`OBJECT_NAMES` and the window's title "Photo Kiosk - {4}", `UITEXT` 44):
`Info.IsPhotoBooth` 1, "A shop" (`WhichUIType` 1), `ShopType` 7, a
photo § 40 (its cost § 12, happiness + 15), § 400 to build in Land of
Invention, 600 in Polar Zone, 800 in Arabian Nights,
`AddOn.UpgradesAnyRide` 1, `UpgradeDistance` "4 - 10 cells distance
from main object". The recording's Buy window doesn't list it.

A ride's "Buy upgrade" (529) opens a window of that name, as the second
recording's (`ch009` 1:08, `ch013` 58:04) *(confirmed)*: "Name" and
"Price" (12, 277) over what the ride can have: the photo kiosk (§ 400),
its next level ("Upgrade to level 2", 126, § 250 for the Great Lake),
its track's add-ons (§ 800); a row chosen, the tick buys it. An upgrade
being made shows as "Cancel upgrade to level 2" (127), first, which
cancels it. The game counts a ride as bought as level 1: its window's
"Upgraded to level {3}" (38) counts the same way *(inferred)*. A photo
kiosk is bought for no ride in particular, and is just "Photo Kiosk"
*(guessed)*. It's placed as an attraction is, within 10 cells of a ride,
and serves the nearest; a third of the riders coming off buy a photo,
if they have the money *(guessed)*. Attraction Finance Controls' "Photo
Sale Price" sets the kiosks' price ([finance.md](finance.md)). The track
add-ons are in [tracks.md](tracks.md#add-ons).

A photo kiosk's window, as the second recording's (`ch013` 58:12, at
640 × 480) *(confirmed)*: smaller than a shop's, (100, 71), 495 × 278,
titled for its ride, "Photo Kiosk - {4}" (44); its model in a frame at
(139, 112); a shop's stats in a frame at (299, 112), "Customers last
month" "0 of 0" (968), customer satisfaction, running cost § 20, scrap
value § 400, cost of goods § 9, value for money; its price in a
`varibox` at (299, 235), "Sale price"; one slider beside it, "Quality of
goods", at (437, 235), with no portion; along the foot the door, the
notes button, the arrows, "Apply settings to all photo kiosks" (74) in
its bar at (299, 305), the tick and the cross. As quality goes from the
middle to three quarters to the most, the cost of goods goes § 9, 10,
12 of its `InitCostOfGoods` 12, and the value-for-money bar 31 to 61
percent at its § 40 price, which is its `ExpectedPrice`. Reluva's cost
of goods is half its `InitCostOfGoods` at no quality and all of it at
the most; its value for money 61 percent of the quality at the expected
price, less as the price goes over it *(inferred)*: the recording shows
the two points. Its customers are of its ride's riders last month, and
a buyer's opinion is by its quality *(guessed)*.

The kiosk isn't choosable (`Upgrades.sam`'s `Info.IsChoosable` 0), but
it sells all the same, so it has a price and its kiosk's line as a
shop does.

A shop's, sideshow's, toilet's or kiosk's window has a tick box under
its price, in a bar of its own, "Apply settings to all shops of this
type" and the like (`UITEXT` 70 to 74), as the second recording's shop
(`ch006` 5:55) *(confirmed)*: ticked, its price, opening and sliders go
to every one of the same attraction *(guessed)*.

#### Opinion Summary

"Opinion Summary - {0}" (429), as the second recording's (`ch013`
1:05:20) *(confirmed)*: "Survey results since {19} days ago" (430; "since
yesterday", "only just started", 431, 432); four panels, each a header
over a black list: "General opinion of actual users" (448), Very Good to
Very Poor (433 to 437); "Pricing opinions" (447), Too Expensive, About
Right, A Bargain! (438 to 440); "Reasons for dissatisfaction" (446),
the ride's Too Scary and Line Was Too Long (445, 444); "User Statistics"
(449), Actual Users and Number Who Walked Away (450, 451); each row's
percentage with a bar; a cross. Its Kinetic Energy shows 28 users, 3
walked away: 17, 35 and 48 percent, 9 and 91 percent, Too Scary 19
percent. The percentages are whole, the middle row what's left of 100
(5, 10 and 13 of 28 users give 17, 35 and 46, its "Okay" 48); the
pricing and the reasons out of the 31 who came, the 3 who walked away
too dear (3 of 31, 9 percent) *(inferred)*. A shop's reasons are
Portion Is Too Small and Poor Quality Goods (441, 442), a sideshow's
Prize Is Too Cheap (443) and the line *(guessed)*.

Reluva's survey runs for the month, begun again with the price opinions
at its end *(guessed)*: the recording's "30 days ago" on 21 March says
the game's runs longer, or rolls. A rider's opinion is the
`PerfectExcitementMatch`, `GoodExcitementMatch` or `OKExcitementMatch`
they got (Very Good, Good, Okay), else Poor within twice the last, Very
Poor further, and too scary if the ride's more exciting than they like;
a buyer's by the quality and portion's average, a fifth of the range a
step, let down by either below the middle, more so the further; a
sideshow's and the others' users Okay; those who find the line full or
the price too high walk away, the full line counted, the price noted
as too dear *(guessed)*. The
round button left of the cross is not worked out, and Reluva leaves it
out.

#### An info kiosk

"Use an Info Kiosk to attract more visitors to a particular ride" (its
Buy Facility description); § 800, researched first
(`UsageInfo.IsInfoDesk` 1). The second recording's (`ch009` 1:55,
`ch011` 24:47 to 24:57) *(confirmed)*:

- **Its window**, smaller than an attraction's: its model; "Attraction
  being promoted" (157), "None" (36) or the attraction's name, and
  "Scrap value" (156), in a black frame; `b_select` beside them opens the
  chooser; at the bottom the door, a notes button, the arrows, "Apply
  settings to all info kiosks" (73) in its bar, the tick and the cross.
- **"Select Attraction to Promote"** (46): tabs for rides, sideshows and
  shops (`tab_arides`, `tab_asshows`, `tab_ashops`), the park's
  attractions of the kind under "Name" (12), in order of their names; a
  row chosen, the tick promotes it.
- **Its menu**: "Select attraction to promote", "Open", "Close", "Edit
  name" (567 to 570) *(inferred)*: the strings' group.

Reluva has both windows; the kiosk's notes button opens its menu, as an
attraction's does, and its arrows go round the park's info kiosks
*(guessed)*; ticked, the promotion and the door go to every
kiosk, and the cross puts back what it promoted *(guessed)*. An open
kiosk's attraction is wanted half as much again by visitors choosing
where to go *(guessed)*.

#### A shop's window

The second recording's shops (`ch006` 5:55 to 6:15, `ch013` 31:30)
*(confirmed)*: the ratings and accounts "Customers last month" ("{1} of
{2}", 968), "Customer satisfaction" (a bar), "Monthly running cost",
"Scrap value", "Cost of goods", "Value for money" (a bar) (128, 132,
131, 133, 129, 17); down the right, three sliders, each a `slideboxh`
with − and + either side of its track, its knob `b_hscroller`, its
label in the box's black strip: "Quality of goods", "Portion size"
(134, 130) and the shop's ingredient, "Amount of fat", "salt", "ice" or
"sugar" (`INGREDIENT.str`, by `UsageInfo.SpecialIngredient` 1 to 4,
`Shops.sam`'s comment); a new shop's knobs at the middle; a cross by the
tick. No "Not Upgraded" under the model.

What the sliders do:

- **Cost of goods**: the Rocket Fuel Depot (`InitCostOfGoods` 8) shows
  § 4 with both knobs at the middle, § 5 with the quality at its most,
  then § 5 to § 8 as the portion goes from the middle to near its most
  and back *(confirmed)*. Half `InitCostOfGoods` at the middle, the
  portion moving it most *(inferred)*; Reluva's measure, a fifth by the
  quality and four fifths by the portion, fits the frames to a § 1
  *(guessed)*.
- **The ingredient**: at its most, fat adds `FatEffect` (50) to a buyer's
  need of the toilet, salt `SaltEffect` (50) to their thirst, ice
  `IceEffect` (30) back to their thirst, sugar `SugarEffect` (50) to
  their pace (`Shops.sam`'s comments) *(inferred)*; Reluva scales each
  by the knob *(guessed)*.
- **The portion and quality on the buyer**: Reluva takes the portion as
  a share of what the shop's hunger and thirst effects take away, none
  at the left, twice at the right, and adds the quality's distance from
  the middle, a tenth, to their happiness *(guessed)*.
- **Value for money**: its bar grows with the quality, and as the price
  is lowered *(confirmed)*; Reluva's is the quality and portion's
  average by `ExpectedPrice` over the price *(guessed)*.

"Customers last month" is its buyers of those who came, all of them in
Reluva, where no one turns away *(guessed)*; "Customer satisfaction" as
a ride's, from its users' opinions *(guessed)*. The cross puts its
price and sliders back as they were when it opened *(guessed)*.

At a month's end, an attraction whose users' opinions of its price,
ten or more, were mostly that it's too dear brings "Price Complaints"
(`TAG_SYSTEM` 248), "Visitors are grumbling about the price of this
ride" and the like (134 to 142); mostly that it's cheap, "Pricing
Opportunity" (249); several of a kind, "some of your rides" (143 to
151) *(guessed)*.

What it brings in, a month's users and takings; what it costs, its
`Upgrades[0].RunningCost` paid each month at whatever level
([finance.md](finance.md#the-months-charges)), its upgrades, and its
cost of goods paid for each sale *(guessed)*; its profit
to date; and its scrap value, its price by
`Upgrades[0].ScrapValueYear1` to `4` percent as it ages a year, are
kept. On the day it's placed its scrap value is the whole price: the
photo kiosk just built shows § 400 of 400 though its year 1 is 50
percent *(confirmed)*; how long the game keeps that up isn't known, and
Reluva's lasts the day *(guessed)*.

### Wear and breakdowns

Each rider wears a ride by a fifth of its `Upgrades[0].WearRate` ("out
of 10", its comment says) percent of repair *(guessed)*. At 0 it's
broken: none get on, and its script is told so in `VAR_BREAKSTAT`,
which the scripts test before each cycle, playing their breakdown (the
robot's branch at `a333`). Below `RideBreakDown.Imminent` (10), or
broken, an engineer is called ([staff.md](staff.md#their-work)), who
mends it whole. Closed, none get on either, and its script is told in
`VAR_RIDECLOSED`.

### The striped panel

While an engineer's job on a ride waits, the window covers its model
with `ui/chev`, the game's own yellow-and-black striped panel, 165 ×
58, at (86, 137) over the model's frame and the stats' box's edge, and
says how the job stands in two lines of blue (about (80, 96, 184))
centred on it *(confirmed)*:

- the second recording's Wheel Deal, "UPGRADE: Waiting for an available
  engineer" (`UITEXT` 880, `ch012` 13:54) and "UPGRADE: Engineer is on
  his way" (879, 14:17);
- its Pipworks Plunge, its state of repair near empty, "REPAIR: Engineer
  is on his way" (891, `ch013` 1:19).

With no job, while the park's closed, the panel says "PARK CLOSED"
(`UITEXT` 979) in one pale grey line about its middle (`ch004` 0:50)
*(confirmed)*.

The strings go on for each job, an upgrade from 879, a repair from 891:
the engineer on his way, waiting for one, the engineers on strike, "You
don't have any engineers!", and in progress (UITEXT 879 to 883, 891 to
895) *(confirmed)*. When each shows is guessed. Reluva shows an upgrade's
once it's bought, and in progress once its engineer is there. A repair's
shows while the ride is broken or an engineer is called to it, and is in
progress while they're at it. "You don't have any" means, for an
upgrade, none trained in Ride Upgrading. The strings' cleaning panel
(884 to 889), and those for a ride closed, broken down, condemned, its
track or line unfinished, or closed in the weather (875 to 878, 896 to
909), aren't shown: the recordings show none.

## In Reluva

`Attractions` (`src/engines/tpw/park/attractions.cpp`) reads a world's
attractions as above. `BuyWindow` (`src/engines/tpw/ui/buy_window.cpp`)
draws the window and takes its clicks; the Attractions menu's Build
Attraction, or a right click on its button, opens it, its list in each
tab in the names' order, as the game's *(confirmed)*. Its tick starts
placing: the footprint follows the pointer, see-through dark blue where
all its cells are bare land and the money's there, red where not, its
entrance marked by a green arrow pointing in and its exit by an orange
one pointing out, as the second recording shows them (`generic/dynamic/`
`garrow` and `rarrow`, models of a version Reluva can't read, drawn as
flat arrows), its price under the money; `<` and `>` (or
`,` and `.`) turn it; a click places it (`Park::place`), its price
paid, its cells taken, its model drawn; a ride's queue is then laid
from its entrance, as the path tool lays one. A right click or Esc
drops it. `ParkScreen` runs each placed object's script on the park's
clock (`RideRun`, [script-instructions.md](script-instructions.md#in-reluva),
without its guests), and draws its model posed by what it plays; those
standing as the park opens are run 20 seconds on at once, past their
building *(guessed)*.

`reluva-tool tpw buy-shot <game folder> <world folder> <out.png> [tab
[row]]` draws the window over a new park and lists what's on sale;
`names <game folder> <world folder>` lists every attraction of a world,
its settings' name, the name shown and its description;
`park-run` buys the Bellows Bouncer, places it and lays its queue to
the path. `window-shot ... summary` and `rename` draw the financial summary and
naming windows. The unit tests (`tpw.unit.park`, `tpw.unit.ui`) read a
world's attractions built in the test, place, rename and delete them,
and click the windows.

## Sources and checks

- **Where the facts come from:** the recording, 2:36 to 2:55; Land of
  Invention's settings; the string tables; the interface's models.
- **How it was checked:** `buy-shot` beside the recording at 2:43: its
  lists and prices the recording's, its pieces within a few pixels;
  the placed ride's footprint the prebuilt park's.

## Open questions

- Each object's name and description: where the game finds its strings
    of `OBJECT_NAMES` and `OBJECT_DESC`, where the settings' and old
  names differ; which rides' descriptions are whose.
- What "Reliability" is made from; the weather icons under the ratings
  (`clim_*`, the settings' `WeatherModifier`); the two small header
  buttons; the tick's green (Reluva's comes out yellow).
- Whether the game's footprint shows the model as well; what Ctrl does
  to lines and tracks when placing several; what placing does to the ground (the hoardings, the
  particle effect on building, `Info.CreateParticleEffect`).
- Exits: where visitors leave, and the path they need.
- How wear comes, by rider or by cycle; `RideBreakDown.WarnPlayer`;
  what the sliders do to a ride's excitement and wear, and how they look;
  how photo kiosks are bought and who buys a photo; how the opinion
  survey's opinions and reasons come, and its period; the game's view from a ride; the
  financial summary's look.
- The signs: how close Reluva's lettering is to the game's
  ([sgn.md](../formats/sgn.md#open-questions)).
