# SimCoaster: unconfirmed items

What Reluva does that hasn't been checked against the running original.
The game's program can't be read (it's encrypted,
[executable.md](formats/executable.md)), so nothing here is "from the
code": the files give the numbers, and recordings what can be seen.

## Read from the code, not seen running

None: the game's code isn't read.

## Seen running, not traced in the code

None yet.

## Inferred

- **An attraction's shown name is the one of `OBJECT_NAMES` whose old
  name is its settings'**, a pair whole, by its first string or by its
  second, looked for in its world's run first; its description is
  `OBJECT_DESC`'s by its game, what it sells or its settings, and the
  rides' by a guessed table
  ([building.md](systems/building.md#their-names)). Where the game finds
  them would settle it.

- **A new park of Land of Invention starts as the prebuilt park**: its
  path, queue and objects, the shape of the recording's at 2:34
  ([paths.md](systems/paths.md#where-path-can-go)); the other worlds
  with their attribute maps' path. A new park in another world, seen
  running, would settle it.

- **A sprite's pixel is a tenth of a unit**: the recording's visitors
  half a path's cell high, and the settings' umbrellas over each kind
  of visitor ([sprites.md](formats/sprites.md#how-large)). The game's
  own scale, if a file gives it, would settle it.

- **`.FPC` sheets are the first-person view's**: the same frames as the
  `.TPC`'s, seen from lower down, beside only those walking about
  ([sprites.md](formats/sprites.md)). The first-person view, once it
  runs, would settle it.

- **The music banks' entries without headers are never played**: the
  last 40 and 15 of two worlds' `MusicHD.sdt` point at no header, and
  Reluva lists them as not readable ([sdt.md](formats/sdt.md#what-doesnt-decode)).
  Playing those worlds' music in the original would settle it.
- **The logo movie is shown twice as wide as its frames**, 320 × 480 at
  640 × 480, as its ring is round in the recording
  ([tgq.md](formats/tgq.md#the-logo-tgq)).

- **How visitors arrive**: as many as the park's points pay for, one
  every `TimeBetweenArrivals` of the game's hours (seconds are too slow
  for the recordings), walking from the bus stop through
  a booth ([park.md](systems/park.md#visitors)). Counts of visitors
  set beside a park's building, over a recording, would settle it.

- **The park's land**: the missions' fences counted from four cells
  past the entrance, each adding to the land rather than replacing it
  ([land.md](systems/land.md)).
  The game's park grown by a mission, beside Reluva's, would settle it.

- **The Overview Map and Visitor Opinion**: what a world clicked on the
  Overview Map does, and whether its globe swings round; Visitor Opinion
  the Park Map opened on the rides' ratings, by guess; and what most of
  the Park Map's choices draw ([park-windows.md](systems/park-windows.md)).

- **`scape.omp`'s numbers are particle and ambient sound effects**:
  the Polar Zone's waterfall has the "WaterFall" particles and the
  `watfall` sound side by side, the stream has running water, and the
  rest fit where they stand ([omp.md](formats/omp.md)). Hearing a
  world's river by its bank in the running game would settle it.
- **Animations run 25 frames a second**: so the front end's camera path
  keeps time with the recording, its doors opening and its globe rising
  when the recording's do
  ([md2-animation.md](formats/md2-animation.md#how-fast)).
- **Ten challenges a world**: `Challenges.sam` says so of its first ten
  only; the Personnel File counts ten for each world
  ([personnel-file.md](systems/personnel-file.md#a-new-players-numbers)).
  Winning a challenge in another world would settle it.
- **The interface's templates are stretched with their edges kept**:
  drawn so, the Personnel File matches the recording
  ([ui-models.md](formats/ui-models.md#stretching)).
- **How many frames an animated texture has**: its names are read in
  runs of a stem and its numbers; read so, every model's names add up
  ([md2.md](formats/md2.md#the-textures)).
- **A player's first objective is set when they enter their first
  game**: a new player shows "None", one who had played "Operation
  Expand!" ([players.md](systems/players.md)).
- **A group's flag 1 draws it unlit, a texture's flag 2 blends it**:
  so the front end's beam and glow look as in the recording
  ([md2.md](formats/md2.md#a-mesh)).
- **A particle effect's word 29 is its particles' lifetime**, and the
  front end's script is set going 3.4 s into the path
  ([front-end.md](systems/front-end.md#the-effects)).
- **The globe's close view and timings**, measured on the recordings,
  and that "Enter Game" chooses the one world open
  ([globe.md](systems/globe.md#turning)).
- **Which level folder is which world**: `science` Land of Invention,
  `water` Polar Zone, `wIntro` Intro World, `arabian` Arabian Nights, from
  the string table's order and `Objects.txt`'s themes
  ([research/footage.md](research/footage.md#the-worlds-names-and-folders)).
  Entering each world, seen with its files, would settle it.
- **Each archive stands for the folder of its name**, which is how
  Reluva mounts them (`ui.wad`'s files as `ui/...`): no archived file has
  a loose namesake, and `ui.wad` sits beside a loose `ui/` folder
  ([wad.md](formats/wad.md#overview)). The names the game asks for would
  settle it.
- **Settings' names are matched ignoring case**, as two field names are
  spelt two ways ([sam.md](formats/sam.md#a-setting)).

## Guessed

- **The prebuilt park's objects are past their building as it
  opens**: their scripts run 20 seconds on at once
  ([building.md](systems/building.md#running)). The recording's robot
  and fountain, already standing at 2:35, fit it.

- **How visitors choose, walk and ride**: what they make for, scored
  from the settings' weights and needs; how fast their needs grow; how
  long they stay; three to a queue's cell; off at the exit and straight
  to the nearest path; a park's points with its attractions' values
  ([visitors.md](systems/visitors.md), [park.md](systems/park.md#visitors)).
  The game's own visitors, watched, would settle it.

- **A shop's sliders**: the cost of goods by quality and portion, a
  fifth and four fifths; what the portion, quality and ingredient do to
  a buyer; value for money; customer satisfaction; and the cross putting
  the sliders back ([building.md](systems/building.md#a-shops-window)).
  The game's cost of goods read at the sliders' ends would settle the
  first.

- **An info kiosk's promotion**: what it does to visitors, how far it
  reaches, and what its notes button and arrows do
  ([building.md](systems/building.md#an-info-kiosk)).

- **The opinion survey**: how a user's opinion and their reasons come,
  who walks away, and how long the survey runs
  ([building.md](systems/building.md#opinion-summary)).

- **The staff**: the candidates' experience and wages, the pools'
  refilling, the work's ranges and times by experience, an
  entertainer's cheer ([staff.md](systems/staff.md)). The game's hiring
  watched over time would settle it.

- **Staff's lives, wear and plants**: how fast staff tire, rest, learn
  and grow restless; wages short of what's expected; how rides wear and
  plants dry; the staff windows' look; experience's grades; guards'
  chasing ([staff.md](systems/staff.md),
  [building.md](systems/building.md#wear-and-breakdowns)).

- **The park's windows of information**: which messages show over the
  park, the visitors' happy and unhappy bounds, the arrival rate and the
  park's rating, the map's fit to the park's cells, the camcorder's view
  ([park-windows.md](systems/park-windows.md)).

- **Special rides**: which staff kind learns each ability, how abilities
  are discovered, which are offered to learn, what the special
  rides' challenges measure ([special-rides.md](systems/special-rides.md)).

- **Options and the Park Map's layers**: what each map layer shows, and
  the windows' looks
  ([options.md](systems/options.md), [park-windows.md](systems/park-windows.md#the-park-map)).

- **The fly-in**: its pace along the path, 26 ms a frame, the fixed
  items with a cell stood up from it ([fly-in.md](systems/fly-in.md)).

- **The advisor**: what sets off each line, by one or two sightings
  each in the two recordings; each said once a park; his body alone
  shown; where he stands
  ([advisor.md](systems/advisor.md)).

- **Park awards**: how each is measured, the cells counted as the
  park's, whether one is announced, what `MinCellsOwned` and
  `MinCellsCovered` limit ([park-awards.md](systems/park-awards.md)).

- **Challenges**: what the triggers mean where their comments don't say,
  one challenge at a time, a kept measure failing at once, customer
  satisfaction as happiness, a failed one offered again
  ([challenges.md](systems/challenges.md)). The game's challenges played
  through would settle them.

- **Select A New Player, the shortcuts and tooltips**: what Select A
  New Player names its save and where it returns to; whether Backspace
  pays back what it takes up, and what Ctrl does to lines and tracks
  when placing several; the tooltips' wait, place and which show over
  the park and in the windows ([saving.md](systems/saving.md),
  [paths.md](systems/paths.md), [building.md](systems/building.md#placing),
  [park.md](systems/park.md#menus-and-tooltips)). A recording of the game
  using them would settle them.

- **Price letters, add-ons and "apply to all"**: when the price letters
  come and how many grumbles they need; how track add-ons are bought and
  placed, and what they do; what the windows' "Apply settings to all"
  takes ([building.md](systems/building.md#photo-kiosks),
  [tracks.md](systems/tracks.md#add-ons)).

- **The park's mood, the sliders and photo kiosks**: that the
  thermometer shows the visitors' average happiness and its faces'
  steps; what speed, capacity and duration do to a ride; how the ride
  window's sliders step, what its customer satisfaction and remaining
  life measure, where its arrows go, whether its window stays open after
  an item of its menu other than Buy upgrade; a
  photo kiosk's customers, its value for money past those two points,
  how long a new attraction's scrap value is its whole price; how
  photo kiosks are bought and sold from
  ([park.md](systems/park.md#the-hud),
  [building.md](systems/building.md#its-window-and-menu)). A recording
  of the sliders being moved and a photo kiosk being bought would settle
  most of it.

- **Go-kart and water tracks**: how the game lays them, from where by
  the station, on what grid, at what cost, and how their cars run; how
  the go-kart and water-ride awards are measured
  ([tracks.md](systems/tracks.md)). A recording of a track being laid
  would settle most of it.

- **Fences and hoardings**: what the hoardings' pieces (`ho_fos1` and
  the rest) are for, when other objects' hoardings stand and with which
  `miscmesh` picture, and the panels' exact size; that the billboard
  outside the gates is the world's `signpost` and goes to the next world
  open ([hoardings.md](formats/hoardings.md),
  [park-windows.md](systems/park-windows.md#the-overview-map)). A
  recording of a shop being built or upgraded would settle some of it.

- **Missions**: how long an obstacle's staff work at it, what clearing
  costs, what training teaches with no ability picked, and the staff numbering
  of `ObstacleStaff[n].StaffType` past 0, 1 and 5
  ([missions.md](systems/missions.md)). The game's Plughole played through
  would settle most of it.

- **Money**: how loans are repaid, how the annual report moves the
  share price, what the park's value counts, when the director warns of
  a low balance, how months in the red are counted, and the finance
  windows' looks ([finance.md](systems/finance.md)). A recording of the
  game's Finance menu and a year's report would settle much of it.

- **Research and upgrades**: how fast research goes and what it costs,
  the staff kinds of `RStaff[0].SType` past 1, 3 and 5, which staff
  member consults, that training teaches engineers Ride Upgrading, how
  long an upgrade takes ([research.md](systems/research.md)). The game's
  lab watched through a project would settle the rates.

- **Prices**: what's fair, and opinions as happiness and choice
  ([visitors.md](systems/visitors.md#what-they-think-of-prices)).

- **Weather, litter, sickness, pranks and thoughts**: when the weather
  changes and how it's drawn; how litter and sickness come about and
  wear off; which thought shows when; which sprite frames are litter and
  sickness ([weather.md](systems/weather.md),
  [visitors.md](systems/visitors.md#litter-and-sickness)). A recording
  of the game in rain, and close on its visitors, would settle it.

- **Where riders are drawn**: a seat's helper as the rider's head, a
  bouncer's as their middle ([md2.md](formats/md2.md#the-nodes)). A
  recording close to a ride would settle it.

- **How a sign is lettered**: its lines centred on a canvas 512 × 256
  split into its two textures, their letters widened to the font
  description's width and stretched by the line's percent
  ([sgn.md](formats/sgn.md#lettering-it)). A recording close enough to
  read a sign would settle it.

- **The Buy window's ratings and the price while placing**: the
  settings' excitement and working life as bars, out of 100; the price
  in the money's font at half size
  ([building.md](systems/building.md#the-buy-window)). The game's own
  sums, or a closer recording, would settle it.

- **Which of the queue's two bends is which way, and how a line is
  laid**: `quebnd1` where the bend's east side faces the path; a line
  laid with the path tool from an entrance
  ([paths.md](systems/paths.md#queues)). A queue seen close in the
  running game, or a save with more pieces, would settle it.

- **How the path tool lays a length**: straight, along whichever way
  is the longer, from the last click to the next
  ([paths.md](systems/paths.md#laying-it)). Laying path in the running
  game would settle it.

- **The Finance and Maps menus' order, and when a tooltip shows**: the
  table's order, the recording never opening them; a tooltip after half
  a second's rest, a little left of the pointer and above it
  ([park.md](systems/park.md#menus-and-tooltips)). A recording of them
  would settle it.

- **How fast a visitor walks, and steps**: a child 12 units a second,
  the others at their type's `SpeedMultiplier`; a walking frame a unit
  walked ([sprites.md](formats/sprites.md#in-reluva)). A recording
  closer in, with the camera still, would settle it.

- **The game leaves out faces seen from behind**, in every model: the
  front end's well shows the white floor through the beam's funnel, and
  two in five of all the models' faces have a twin wound the other way
  so they can be seen from both sides; a face's front is the side its
  vertices turn clockwise from ([md2.md](formats/md2.md#a-mesh),
  [front-end.md](systems/front-end.md#the-effects)). A model with
  one-sided parts seen from behind in a recording (the sleigh swing's
  runners) would settle it.

- **The flares at the front end's emitters are LaserRing**, the
  follow-on that FW1explosion's word 45 names, set off with each burst
  ([plb.md](formats/plb.md#an-effect)).

- **How the front end's particles fly and look**: the library's words 8,
  17 to 19, 23 and 30 read as size, spread, speed and count, in units
  set to the recording ([plb.md](formats/plb.md#an-effect),
  [front-end.md](systems/front-end.md#the-effects)). The game's own
  particles drawn beside Reluva's at the same moment would settle it.

- **How an effect picks its sound**: a group by the shares, a sound in
  it by a roll, at a volume between the group's two; the links not
  followed ([sound-maps.md](formats/sound-maps.md#the-effects-cat_sfxmap)).
  The game's own choices, heard over many plays, would settle it.

- **The front end's sounds come late in the recording because its
  computer slowed**: the script's waits run at half speed while the
  sparkles fly, the camera's path at its own
  ([front-end.md](systems/front-end.md#the-sounds)). A recording on a
  faster computer would settle it.

- **The front end's advisor speaks at the recording's times**: his
  three lines, found in the recording, and the portrait about them;
  the Personnel File opens 54 s in, after the last
  ([front-end.md](systems/front-end.md#the-music-and-the-speech)). What
  the game times them by would settle it.

- **The music's groups follow a value of the game's through their links'
  ranges**: the park's music climbs from group 1 to group 3 as its
  visitors grow, half their number fitting the readings there are; the
  front end's value is set to 0 on the path and 20 over the globe, as
  its music goes
  ([front-end.md](systems/front-end.md#the-music-and-the-speech)).

- **The Personnel File's portrait is the personnel director's**: the
  board's fifth, as `EMAIL_FROM_HR_DIR` is the fifth sender
  ([personnel-file.md](systems/personnel-file.md#what-it-shows)).

- **Where a release's Bullfrog logos go on the loading screen**: over
  the scene's QSound logo, at the bottom left
  ([loading-screen.md](systems/loading-screen.md#the-loading-screen)).
  The US release has none; a recording of another release's loading
  screen would settle it.

- **Which animation a script's number plays**: 0 `c`, 5 `m`, 9 `b`, 10
  `r` from the scripts' own use; 2 `i`, 3 `l`, 4 `s`, 6 `e`, 7 `u` and 11
  `o` from which files are there; a variant v the file numbered v + 1
  ([md2-animation.md](formats/md2-animation.md#which-animation-is-which)).
  A ride seen building, breaking and running in the game would settle
  them.
- **The front end's camera**: its field of view, 53° high, measured on
  the recording; the effects of its script's events
  ([front-end.md](systems/front-end.md)). The view drawn by the game at
  a known size would settle the first.

- **How the script machine runs** beyond what the sources show: turns
  ending after the header's 50 instructions, critical sections not
  keeping the turn, turns coming on the park's ticks rather than drawn
  frames ([scripts.md](systems/scripts.md)); what the game's
  instructions do, from how the scripts use them
  ([script-instructions.md](systems/script-instructions.md)). Rides seen
  running in the game, set beside a script's trace, would settle them.

- **How a world's sky is drawn** from its three pictures: a dome
  coloured by `sky_rgb.tga` and clouded by `sky.tga`, over the fog's
  colour as its alpha says, a band round the horizon from
  `sky_cyl.tga`, fog below ([sky.md](systems/sky.md)). The recordings
  match it for the Land of Invention and the Polar Zone, but how far
  out the horizon lies in the dome picture, and the band's height, are
  measured without the camera's view angle; the Arabian Nights' sky
  isn't recorded.

- **How the park's ground is painted** from its textures and masks:
  each layer's two textures mixed by its blend mask, the middle and top
  layers laid over the base by a cell's bytes 2 and 3 and their
  textures' covers, by a rule fitted by eye
  ([lnd.md](formats/lnd.md#behaviour)). Which mask is which, and the
  textures' scale, are measured; how weight and cover combine, and what
  the settings bytes do, are not. A recording of one patch of ground
  as it's built on would settle it.

- **How long the opening's splash stays**: 0.6 seconds, the recording's,
  unless a key or a click skips it; the game may keep it while its front
  end loads ([opening.md](systems/opening.md#open-questions)). Another
  recording of the opening, on a slower or faster computer, would settle
  it.
- **`stexture` folders hold a lower detail setting's textures**, smaller
  copies of their `textures` folders' ([fsh.md](formats/fsh.md#overview)).
  The game's detail options, seen running, would settle which it uses.
- **The last of a setting's name in one file counts**, where a name
  comes twice ([sam.md](formats/sam.md#a-setting)). A ride whose two
  values differ, seen in the running game, would settle it.
- **The speech and postcards in the cabinet's `Data` group are another
  language's**, perhaps Theme Park Inc's British English: the CD's
  American ones replace them, as setup does
  ([cd.md](formats/cd.md#behaviour)). Theme Park Inc's CD would settle
  it.
- **`Data/Challenges.sam` is SimCoaster's own**, not in Theme Park
  World: the "unknown release" detection needs it, so that Theme Park
  World isn't taken for SimCoaster (`src/engines/tpw/games.cpp`). A
  Theme Park World install would settle it.

## Settled

- **Which `.tgq` is the EA GAMES logo** (November 2026): both are, being
  the same file, byte for byte ([tgq.md](formats/tgq.md#overview)).
