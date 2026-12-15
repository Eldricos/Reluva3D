# Murder on the Orient Express: acts, scenes and the game's start

> **Status:** done · **Code:** `src/engines/awe/game/story.cpp`, `script.cpp` · **Checked against:** the code (`motoe.exe`, English 1.0), `acts.txt` and the 394 scenes; fades against a recording · **Confidence:** from the code unless marked

## Overview

The story of *Murder on the Orient Express* is in acts: `01A` to `09A`.
Each act has a row in `Text/acts.txt` that says what loads and what runs
when it starts. This page covers how an act starts, how scenes change,
and the state that goes with them: timers, time of day, weather, and the
train.

## How it works

### acts.txt

The table is tab separated, with a header row. Its columns are:

| Column | Read as |
|--------|---------|
| Act | `01A`. A name splits into a number (everything but the last character) and a letter (A = 1). |
| PreLoad | A script, run when the act starts (`fade out, movie teaser, movie intro`). |
| Location to Load | A folder of `Locations` (`sirkeci.market`). 06A, 06B and 07A have `calais.hall ` with a space after it, which Windows drops from a folder's name. |
| Post Load | A script, run once the location has loaded. It normally shows the first scene (`scene sirkeci.market_01 1 0, fade in, add ticket`). |
| Time of Day | Night (1) if the cell contains `night`, otherwise day (0). |
| Weather | 2 if it contains `blizzard`, 1 if it contains `snow`, otherwise 0. |
| Train Moving | 1 if it contains `yes`. |
| Completion Conditions | A [condition](../formats/ac2.md#conditions). |
| Event | A script, run when the condition holds. |
| Music | `sound\music\<cell>`. Every cell is `0`, so the column is unused. |
| What to do | Notes; the game doesn't read them. |

Cells may be quoted, with doubled quotes inside. A cell of `0` counts as
empty.

### `act <act>`

The `act` verb changes the act, unless its argument is shorter than two
characters. A bare `act` starts the current act again.

When an act starts, the dialogue tables are always reloaded: the
`gen_` tables plus the act's own `act<NN><x>.txt`.

If `acts.txt` has no row for the act, nothing else happens, and the
previous act's row stays in force. `act 01b`, 01A's Event, works this
way.

If there is a row:

1. The act's PreLoad is queued on the main script runner.
2. Once the main runner is idle (PreLoad has run, along with anything
   queued before it), the game leaves the current scene and loads the act's
   location behind a loading screen. The picture is
   `Interface\loading\loading_<place>.jpg`.
3. The act's Post Load is queued.

Scenes are kept once loaded, with a few exceptions:

- Before act 04A and from 08A on, moving to a new location drops every kept
  scene, because each location is a separate place.
- Inside the train (04A to 07A), only the scenes loaded on demand are
  dropped (those whose `LOAD` record is 0).

The act's time of day, weather and train state take effect when a scene
is left. The condition words `time`, `weather` and `moving` test them.

The Completion Conditions are checked each time the main runner's queue
runs dry. When they hold, the Event is queued. Only three acts have
conditions:

- 04A: `tag act04a >1, tag eavesdrop04a >4`.
- 05A: `tag act05a`.
- 05C: the ashes puzzle's two tags.

The other acts are moved on by `act` commands in scene scripts, dialogue
cells and Post Load cells.

### The game's start

When the program starts, it queues three commands:
`musica motoetheme`, `movie logos inscene` and `scene menu.main_01 1 0`.

The main menu's scene event is `reset`, which clears:

- tags, including the text tags;
- timers;
- the inventory.

It also sets the act to 01A. The menu's Play button runs a bare `act`,
which starts 01A. 01A then runs:

- PreLoad: the teaser and intro movies.
- Location: `sirkeci.market`.
- Post Load: `scene sirkeci.market_01 1 0, fade in, add ticket, add
  passantoinette`.

Market_01's scene event then plays the opening.

### Scenes

#### `scene <name> [<walk point>] [<flag>]`

The walk point defaults to 1, and so does the flag.

The game looks for the act's variant of the scene, `<name>_<act>.ac2`
(`salon_01_06a`), and falls back to `<name>.ac2`. A variant is loaded on
top of its base scene (`0x435990`, mode 2): the base's camera and
settings stay, even where the variant has its own (`Calais.14-15_14.02`
in 06A and 06B); the variant's music and events are added; its objects
are added unless the base has the same one (the same tag, file and
place; the player by its file alone). If the scene isn't in the current
location, the location is loaded first, behind a fade.

#### Leaving a scene

- Where the characters stood is kept, because the scene itself is kept.
- The act's time, weather and moving take effect.
- The scene's path becomes `lastscene`.

#### Entering a scene

1. Every character with walk points is placed at its walk point with
   the scene's number, or failing that at its first walk point
   (`0x4405d0`, called first by the switch-on `0x440690`). With -1, a
   kept scene leaves them where they were. A character placed at the
   point with the scene's number stands there whatever position was kept
   for it; one placed at its first point can still be moved by a kept
   position.

   **Walking in.** With a non-zero flag (the default), they then walk in
   (`0x440808`):
   - they play `walk` and go straight ahead along the walk point's
     heading, 100 units for the player and 50 for a follower;
   - there is no path-finder, and they move at the walk's own pace;
   - they end in `idle1`, eased in over 0.5 s.

   Nothing waits for them: the scene's events run meanwhile. No script
   writes the flag as 1; `scene <name> <n> 0` turns walking in off, and
   `previous`, `gotoscene` and loading a save enter with −1 and 0.
2. Music: every `MUSC` entry whose condition holds plays, looping. Sounds
   that were playing stay on if the new scene also names them; the others
   stop.
3. Events: the first `EVNT` entry whose condition holds is queued, and only
   that one.
4. `PUZZ` opens the scene's puzzle or menu screen.
5. The visit is noted. A text tag named after the scene's file
   (`Salon_01_06a.ac2`) gets the act added to it. This happens after the
   events, so `!beenhere this` holds during the first visit's event.

#### `savescene` and `gotoscene`

`savescene this|<scene> [<wp>] [<flag>]` keeps `<file> <wp> <flag>` in
the text tag `savedscene`. The walk point and flag default to -1 and 0.
Scripts use it before going to a closeup.

`gotoscene` runs `scene` with those words, taking `.ac2` off the name.

### Timers and conditions

| Command or condition | Effect |
|----------------------|--------|
| `timer <name>` | Adds a timer at 0. A second one of the same name can be added; the first is the one that counts. |
| (every second) | Each timer goes up by 1, stopping at 32000. |
| `time <n>` | Adds `n` to every timer: the radio's `time 60` makes `timer hamtimera >60` hold. |
| `timer <name> [<\|>n]` | Compares a timer (-99 if there is none). Without a number, holds if the timer exists. |
| `beenhere`/`beenthere <scene\|this> [<act>\|ever]` | Whether the scene was visited in this act, in that act, or ever. |
| `lastscene <name>` | Whether the scene left last was that one. |

## In Reluva

`Story` (`src/engines/awe/game/story.cpp`) handles the acts: it reads
`acts.txt`, starts acts, loads their locations, and checks their
completion. It also ticks the timers. `ScriptRunner` does `timer`,
`time`, `reset` and `savescene` itself.

The game starts a new game (in the data viewer's Scenes page, **N**
does): the main menu, then Play. The page then does the following:

- Loading a location works as the game's load state machine does. The
  location's scene files (the act's variants in place of their bases)
  are read one per frame behind the loading screen: the location's
  picture, with the wheel turning at its foot (5 pixels left of the
  middle, at y 550: 0x423051), faded in if the screen was
  faded out and faded out at the end. An act's Post Load then runs. A
  `scene` in another place fades out, loads, then shows the scene and
  fades in, and the event waits until then. Scenes themselves are read
  again when shown, so loading a new place only forgets how the scenes
  of the earlier one were left.
- Entering a scene plays its music and queues its event.
- `scene` and `gotoscene` keep the player's place for walk point -1.
- `fade` steps the screen's darkness by 8 of 255 every 0.01 s
  (`0x40c33b` calls `0x415850` with 8 and 0.01; `0x4158e0` steps it), so
  it takes about a third of a second. The game takes at most one step a
  frame, so it's slower when frames are. In a recording of the game,
  fades to black took 0.27 to 0.47 s, as straight ramps.
- Movies play full screen with their subtitles, and Escape skips them
  (see [script.md](script.md#movies)).
- `act` and every cell of `acts.txt` are handled. The Event of 08A,
  `act09a`, isn't a command (no space), but 08A has no conditions, so it
  never runs; 09A is a developers' test act (its "What to do" says so).

### Playing the acts headless

`reluva-tool awe game-run <install> [act|slotN...]` plays without a window
and without a player. Each act is started as `act <x>` starts it (its
PreLoad, its location, its Post Load), or each developers' save is loaded
(`preload slotN, load`). Then the game runs on, with movies skipped,
lines cut short and choices taken (each time the one taken least so far,
so a quiz's wrong answers are all tried), until nothing runs. It lists
the commands Reluva doesn't do, scenes it can't find, and events that
never end. `-hotspots` then clicks every hotspot and character of that
scene (and uses on it the items it asks for), each from the start again;
`-explore n` plays on for n clicks (or items used, or items combined in
the inventory where `combinelist.txt` has a row for them), each the one
tried least in its scene. `-v` prints the whole script log. A
developers' save is loaded as the load screen loads one (`preload slotN,
load, fade in`).

With no arguments it plays every act and every developers' save; on the
English install that takes seconds, and finds nothing Reluva doesn't do.
What each act needs, and where the explorer gets to in 600 clicks:

| Act | What it does | What it needs |
|-----|--------------|-----------------|
| 01A | Sirkeci market: the opening, then trading for the tile, the bowl and the parasol | The explorer stays in the market (the trades and quizzes need answers it doesn't find). From the save in Sirkeci's hall (slot 1) it plays on through 02A and 03A into 04A. |
| 02A | Dinner, a conversation of six parts, then `act 03a` | Plays through. |
| 03A | Belgrade station | Reaches 04A. |
| 04A | The Calais coach at night: the water glass, listening at doors; ends when `tag act04a >1, tag eavesdrop04a >4` | Listening at doors needs `(use waterglass \| tag autoeavesdrop nouse)`: brackets and `use` in conditions. |
| 04B, 04C | Peeping out of the door | Each goes on to 04D: the dialogue's `terminate` and the like. |
| 04D | The scarlet kimono | The woman is clickable only during `unlock, wait 6.25, lock`: the runner's lock. |
| 05A | The challenge; ends on `tag act05a` | Reaches 05B. |
| 05B, 05C | The murder scene; the ashes puzzle | The fingerprint cards and passports (`startprint`, `startpass`). |
| 06A, 06B | Restoring the heat; evidence | Dragomiroff's room in 06A and 06B: its variant has a camera of its own, and keeps its base's door. `cantalk` decides between conversations. |
| 07A | Poirot thinks; Barnaby's radio (`timer`, `time 60`) | From the developers' last save (slot 14) it plays on through 08A's three solutions, the coda and the credits to the main menu. |
| 08A | The three solutions, as quizzes | `(!tag failsuspects), tag winsuspects`: a condition in brackets in a script. |
| 09A | A test act in the forest | Runs. |

Throughout: `gen_characters.txt`, every character's generic lines and
goodbyes, whose first heading is a name, so it isn't found by reading
the tables by their headings; and a missing tag compares as -99, not as
missing.

#### A playthrough from a new game: `-solve` and `-play`

The explorer above clicks at random, and gets stuck where the game wants
a player who knows what to do: 01A's market, 04A's eavesdropping, 04D's
kimono, and the evidence of 06B and 07A. `awe game-run <install> -solve
<out.txt>` searches instead for a way from a new game (the main menu,
Play) to the end credits, and `awe game-run <install> -play <out.txt>` plays
one back from a new game. On the English install the search, from a new
game, takes about a quarter of an hour (854 s, with `-mouse -characters`)
and finds a way of 1,075 actions, which plays back in a minute and
reaches the credits.

**The playthrough** is a text file, an action a line: `new` (a new game),
`click|<scene>|<object>|<n>|<choices>` (the n-th clickable of that name in
that scene), `use` (the same, with an item in hand), `combine`,
`decombine`, `flip` (an item's back looked at, its Examine Event),
`compare` (two fingerprint cards under the magnifier), `read` (Evil
Under the Sun's notebook document, its Event), `travel` (a car of the bar), `solve` (a puzzle screen). `<choices>` are the dialogue's
choices made while the action ran (`2.1.1`), and a last field
`<object>#<n>` clicks that object as soon as the game takes a click
while the action's script still runs. After each action the game runs on
till it settles: nothing running and nothing said for 3 seconds of game
time, movies skipped, lines cut short. The file names objects, items and
scenes only (no game text); `-play -list` shows what could be done at
its end, `-log n` the script log from the n-th action on. With `-v`
the log numbers each choice taken (`choice 1104c12: 1 of [...]`, the
12th choice of action 1104), and `-shot <n> <out.tga>` saves the screen
just before action n, `-shot <n>c<k> <out.tga>` just before that choice
is taken, `-shot <n>l<k> <out.tga>` a second into the k-th line said in
action n (with `-sound`, so lines last) (drawn: with `-3d`, the 3D under
the 2D); `-shots <dir>` saves one before every action.
`-times` puts the game's clock on every action's line. The movies
the tools skip count at their length, so a route's acts and scenes can be
timed against a recording of the original.

`-reloadeach` saves the game after every action and loads it again, as
the save and load screens do, plays on from the loaded game, and lists
anything in the story state (act, scene, tags, items, conversations,
scenes seen) the loaded game lost or gained. On the English install the
route plays to the credits so with no difference. The tool loads as a
real load does, from the load screen: loading from the game's own
scene, leaving it would mark that scene's "met them here" tags as an
earlier visit's.

`-wander <n> <seed>` strays from the route every n actions: up to 30
actions (`-wandersteps`) picked at random among what a player could do,
one in eight an item from the bag used on anything clickable, the game
saved and loaded again now and then, after which the route goes on from
where it was left. It lists an action that sticks or fails, a load that
loses or gains something, a script verb not done, a missing scene, and
a scene with nothing to do. On the English install three runs (seeds 1
to 3, every 10 actions) made 9,900 actions off the route in about 190
scenes, with 330 loads, and found nothing.

**Checking a change: `reluva-tool awe game-check <install> <route.txt>
[-3d] [-quick]`** runs the whole-game checks one after another and ends
with a summary, "all passed" or which failed (its exit code 1):

1. the route by the mouse with sound (`-play -mouse -sound`, with `-3d`
   a window's renderer, else `-characters`);
2. the route by the player's hand alone (`-hand`);
3. saved and loaded after every action (`-reloadeach`);
4. wandering off the route every 10 actions (`-wander`, seeds 1 and 2;
   seed 1 only with `-quick`).

Each passes when the credits are reached and nothing is listed. The
route file is a playthrough from `awe game-run -solve`; it isn't in the
repository, as it names the game's own files. If it isn't there,
`awe game-check` searches for one first (with `-mouse -characters`, a few
minutes) and keeps it there for next time. On the English install the
four quick checks take about ten minutes.

`-hand` plays the route as a player's hand does, by the mouse and keys
alone, each input made through the page's own event handling and
decided from the screen as it is (`ScenePage::handStep`): an item is
taken up from the inventory window's items page (its page turned to
first) and the window put away before it's used; a car is gone to by
bringing the bar down with the mouse at the top and clicking it; parts
go in the combine page's boxes (what else is there taken out by its X)
and the gears are turned; the examine and fingerprint pages are worked
by their arrows and buttons. While the game runs, `handWhileRunning`
clicks the dialogue's choice in its row, clicks lines through, answers
the yes/no box and skips movies with Escape. On the English install the
route plays so to the credits with 4,788 inputs and nothing done the
tools' way.

**What a player can do** in a state (`Player::actions`, the Scenes page's
tool functions in `scene_autoplay.cpp`): click each hotspot, character,
picture or movie (Evil Under the Sun's Arlena floating off the beach is
a `BINK` with a click box) that has a script and whose condition holds; use on it each
item the cursor would show it takes (`0x419e90`: a conditional script
asking for it that holds with it in hand, or a `uselist.txt` row), on
Antoinette too; combine the items of each `combinelist.txt` row that can
be combined, take apart those that can be (`Can Decombine`); turn over
each item with an Examine Event; compare each pair of fingerprint cards
the magnifier would match (a thing's card whose Flipped Description names
the person's); travel to each car the bar offers; read each of Evil Under the Sun's
notebook documents that has an Event; solve the puzzle shown.
The puzzles are solved as the mouse would solve them, worked out from the
puzzle's own checks (`ScenePage::puzzleStep`): the box's next correct
move (`boxMoveCorrect`) clicked on its piece and arrow; each piece of the
torn letter picked, turned upright with the arrows and dragged to its
cell; the safe's 6-6-6 entered a press and a release at a time, then its
handle. Dialogue choices are a player's too: an action is first played
with the choice taken least in it at each point (so a conversation's
topics are all heard), then again with each other answer at each of its
first eight choice points.

**The search** branches by saving the game to memory in the game's own
format and loading it again (`saveToMemory`, `loadFromMemory`), as the
save and load screens do; the scene left last goes with it, as a saved
game doesn't keep it and `lastscene` is tested (the closets show the shoes
of the compartment come from). The scene's characters go before the
save is read, as they do for the load screen's scene, so none of their
routines runs on into the loaded game (And Then There Were None's beach
gull would set `nogull01`). States are told apart by the act, the
scene, the scene left last, the tags, the items' states and the
conversations' progress. From the root, states are taken best first:
those with something new to their scene (a story tag, an item, the scene
come from: not the conversations' progress, nor the "met them here"
tags) before those with nothing new, then those where an item can be
used, then the furthest on. A state with something new to the act's story
(a story tag, an item's state or a conversation's progress never had in
the act; of a tag's value only if the game compares it, `tag alibis >9`,
as the conditions tested so far show; a visit in the act to a scene a
tested condition asks about, `beenthere ext.tennis_court01`) becomes the
new root: an enforced hill climb. A root that leads to nothing new within 5,000 states is a
dead end, and the search goes back to the root before, where what was
new is new again, except the story tags the dead end was climbed to for,
which aren't new again from that root or below (its conversations,
items and visits are); nor is the dead end's story (its tags, items,
conversations and visits), or any part of it, climbed to again from
there (Evil Under the Sun's ten
test tubes, filled in any order, would otherwise be thousands of dead
ends). Backing off further forgets them: one of the engine's parts,
short of the budget from one root, may be done from another. A tag the game has
been seen to take away again is a switch, not a reason to climb (Evil
Under the Sun's engine caps, open and shut by a click). A new root that meets no more of the act's completion conditions
than the root before waits, still new, while the level looks on, half
of its budget, for one that does, and else takes the nearest the root of
those it put off (Evil Under the Sun's act 4 asks nothing of
the chemist's bench, nearer than Will's ride to the island). That is
only in a game whose acts end by counting their clauses: Orient
Express's are mostly `0`, ended by scripts, and every root would wait. A tag's value counts as new only up to the highest number the game
compares it with. A new act starts afresh. Two things keep it quick: an action that changed nothing before
is skipped where every clause of the conditions it had tested
(`GameState::onTest`) comes out the same, and the inventory's actions and
travel are tried once a story state, not in every scene.

What each act needed (actions in the playthrough found):

| Act | Actions | What it took |
|-----|---------|--------------|
| 01A, 02A | 41 | The market's trades and quizzes, by trying each answer; Michel and Poirot in the hall. 02A plays on by itself. |
| 03A | 28 | Belgrade's platform and the engineer. |
| 04A | 105 | The water glasses from the Salon car's bar, listening at the doors (with the glass in hand once, then by itself: `tag autoeavesdrop nouse`), Michel locking the baggage car; the puzzle box on the way. |
| 04B, 04C | 2 each | Back to bed. |
| 04D | 24 | The kimono: the woman clicked between the scene's `unlock` and `lock`. |
| 05A, 05B | 14 | The murder scene and Constantine. |
| 05C | 62 | The hat frames, the burnt paper held in the curling tongs, the spirit lamp from the restaurant lit with the matches, the ashes puzzle. |
| 06A | 229 | The engineer's hammer (for his teeth, then the sap), the snowshoes from the baggage car's crate, put on Antoinette in the forest, the wolves, the hut's padlock and its stove pipe, the fireman's gloves; the torn letter on the way. |
| 06B | 447 | Every passport and fingerprint card, the prints compared, the shoes compared in the closets (thirteen times; one pair counts each time it's compared, as its script tests `shoesa1415515b` and sets `shoesa141515b`), the safe, the suspects' timetables and alibis; then Poirot. |
| 07A | 142 | Barnaby's radio: its battery built in the radio (the voltaic cell the inventory can make of the same things is no use there), the questions sent and, after `time 60`, the answers; the kidnapping; then Poirot. |
| 08A | 1 | The three solutions, with the choice taken least, to the credits. |

What the search depends on, as the game does it:

- **Items used on Antoinette.** The game looks `uselist.txt` up for the
  player's character as for the others (`0x41c0bb` when an item is used,
  `0x419ec7` for the cursor: `PCXX` or `NPCX`); looked up only for the
  others, the snowshoes couldn't be put on.
- **A conversation's extras and threads count only with a line to offer**
  (`0x43a470`, `0x43a9d9`; see [dialogue.md](dialogue.md)). Otherwise a
  character's fingerprint offer whose first line's condition fails keeps
  a heard part going, and `talk dia_hubbard a+` never gets to part b.
- A new game closes any puzzle or options screen still open.
- A Scenes page that doesn't draw (a tool's) doesn't copy the screen
  each frame, decode video loops or move particles, and the dialogue
  tables are read once: the search is ten times faster for it.

And in the tool: the dialogue's choices are asked for only when the game
would take one (the box slid in), not every frame.

No walkthrough of the game was consulted: where the search stuck, the
scenes' scripts and the dialogue tables said what was missing, and the
tool was made to find it.

#### As a player plays it: `-mouse`, `-characters`, `-3d`

The search above clicks objects, not points on the screen, and loads no
characters. Three options bring the player closer to one at a mouse:

- **`-mouse`.** Each click and use is made at a point the game's pick
  (`ScenePage::pickAt`) finds the object at (`ScenePage::pointFor`: first
  in the object's rectangle, then anywhere on the screen), as mouse-move,
  button-down and button-up events, with the item taken up first for a
  use. An object the pick finds nowhere is reported. With `-solve`, the
  search offers only objects the pick can find.
- **`-characters`.** The scenes' characters load with a renderer that
  keeps and draws nothing (`NullRenderer`), so their routines run and the
  pick finds them by their bones, with no display needed.
- **`-3d`.** The same with a window's real renderer (under a display, as
  Xvfb's), for the drawing.

A page that isn't drawing makes no 3D frame, so 30 actions with the
characters take 8 seconds.

Played back this way, the playthrough found without characters needs
these, each as the game does it:

- **A turn's pace.** It's the turn summed along the animation, not the
  root's turn from start to end, which is about 0 for a full turn (the
  vendors' `rotatel`).
- **`setchar`.** It doesn't carry over from one script to the next. Each
  script given to a runner starts with the runner's own character
  (`0x408c80`): the main runner's is the player's (`0x408cd8`), and a
  routine's or a line's runner keeps its character's (`0x40598f`).
- **Kept places.** A scene is named before its characters load, so
  each is put where it was kept in this scene, not in the one before.
- **Finite base animations.** One such as `standup` handing over to
  `idle1` as it ends is told as done; otherwise `anim standup` waits for
  ever.
- **Routines.** Michel's routine in 04A's restaurant sets
  `seenmichel04a` as Antoinette comes in, which takes away the shadow
  the playthrough found without characters goes through to the baggage
  car: without characters the routine never runs.
- **Doors the mouse can't reach.** In 04A the Calais hall's doors to
  rooms 12, 14 and 16 are the act's (to eavesdrop) over the base's (to go
  in). Both stay when the scenes are merged, as the game keeps both
  (`0x42b680` drops only the same object again), and the pick finds the
  act's. 06B's kitchen door is the same: the act's needs `klausbaggage`,
  the olive oil and vinegar brought to Klaus.
- **The pick's characters.** The game tries a character's bones when it
  has no rectangle (`0x435fd1`), not when it has one. Antoinette in
  the forest has none, and the snowshoes are put on her there, as a
  recording of the game shows.
- **Two of an item.** The game's `take` adds an item every time
  (`0x41bc10`), so the Salon car's five water glasses are five, and both
  spouts can be carried. Kept one to a name, the second glass and spout
  would be lost, and 06B's olive oil could never be poured (see
  [interface.md](interface.md#in-reluva)).

The search, run again as a mouse player with the characters
(`-solve <out> -mouse -characters`), finds a way of 1,105 actions from a
new game to the credits. It can be found in parts, each resumed from
the last (`-from`); with the pick sped up (an object's point looked for
only within its outline or rectangle, and a character's bones posed once
per frame), the part from 06B to the end takes ten minutes. Played back
the same way, all 966 of its clicks
and uses are made through the game's pick.

With `-sound` the player has a mixer that the game's clock drives (no
audio device). Voices and waited-for sounds take their own time, and
lines play out rather than being cut short; `-wav <file>` keeps what's
mixed. Played so, the same playthrough reaches the credits, and every
line said has its voice, except two kinds that have none in the game:
Barnaby's ham radio in 07A (its messages are read as text) and act 8's
evidence choices (lines with no speaker, chosen as pictures). In Sirkeci
market the gaps between the cleaver conversation's voiced lines come
within 40 ms of a recording of the game's (each voice found in both by
its loudness envelope). `awe files-check -sound` decodes all 3,423 sound files
of the English install, about four and a half hours.

A sample was also played in a real window (Xvfb, with clicks from
xdotool), from the main menu through the opening, Klaus's cleavers and on
to the market's third scene. It matches a recording of the game, the
characters standing where they were kept.

## Sources and checks

### How this was worked out

This comes from `motoe.exe` (English 1.0), read in a disassembler to make
Reluva work with the game:

- the game object's act and scene code, `0x422470..0x423d40`;
- the runner's `act`, `scene`, `savescene`, `timer` and `time` verbs;
- scene entry, `0x4362b0`, and the evaluator's `timer`, `beenhere` and
  `lastscene` words.

The results were then checked against `acts.txt` and the 394 scenes of
the English install.
