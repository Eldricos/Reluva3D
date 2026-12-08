# Star Trek: Away Team: maps

> **Status:** partial · **Code:** `src/engines/stawayteam/game/map.cpp`, `src/engines/stawayteam/ui/map_screen.cpp`, `src/engines/stawayteam/ui/game_hud.cpp`, `src/engines/stawayteam/ui/map_interface.cpp`, `src/engines/stawayteam/ui/animation.cpp` · **Checked against:** the code; a recording of the original for the interface's clock, Pause Time, team bar and inventory; Reluva's run on the US English retail install's files · **Confidence:** from the code unless marked

## Overview

A mission is played on maps (`Levels/Mission NN/<name>.zax`, 33 of
them; the mission's `Map Name` is its first). A map is an object in
text ([formats/text-object.md](../formats/text-object.md)), a
`CLayerSaveData`: its size, where the camera starts, a ground of
textures blended by a grid of values, and its parts: models placed on
it, polygons laid on the ground, and what the game's AI and scripts
use. The game shows it in a view of the screen, `Rules.txt`'s `Screen
Pos=75,0` and `Screen Size=565,423`, the interface around it.

## How it works

### The map's file

At the top level of the `CLayerSaveData`:

- **`Width`, `Height`:** its size in pixels (Mission 01's Klingon
  Outpost: 3500 x 2700).
- **`View Position`:** where the camera is: the view's middle, its
  corner half the view up and left (`0x4f9433`). In a saved game's map
  (`Has Begin Been Called` 1), the corner itself *(inferred)*
  ([menus.md](menus.md)).
- **`Custom Map Properties`** (`CStarTrekLayerSaveData`): `Minimap Image`
  (`Cache/Levels/<name>.frm16`), `Map Song`, and the camera's scripts
  played as the mission starts.
- **`Plasma Ground`** (`CPlasmaTileMap`), the ground, below.
- **`Tree List`** (`CSortList2D`), its parts, each a `Level Part`, below.
- `Path Data` (its waypoints, in the map's `.way` file,
  [formats/binary-object.md](../formats/binary-object.md)), `Team Info`
  (where the team beams in), the sound's environment, and the rest the
  game's state saves.

### The ground

`Plasma Ground` (read at `0x536d70`, drawn at `0x537450`):

- **`Num Textures`, `Texture N`:** the textures, of `Cache/Textures`
  (`Qo'nos Exterior/Grass Dead 3`: 128 x 128 frames, a `CGroundTextureFrame`
  each giving its surface for footsteps).
- **`Elevations Row N`:** a value from 0 to 255 for each corner of the
  ground's cells, two hex digits each (Mission 01: 55 x 43). Cells are 64
  pixels square (`0x4ef471`); the map's cells are those between its
  corners (`0x53753e` keeps to the grid's size less 2).
- **`Seeds Row N`:** a number for each corner, the blending's
  randomness (mostly 0).
- **`Blending`:** how much of a texture's band blends into the next
  (0.25 unless the map says; Mission 01: 1).

What a value draws is in a table of 256 (`0x538d20`):

- **Its texture:** value x textures / 256, its whole part; the last
  texture blends into none.
- **The next texture over it:** past 1 - `Blending` into its band, as
  far as it is into the rest, from none to all. In 16-bit colour, the
  game's, a weight of 0 to 255 (`0x539259`); in 8-bit colour, the
  palette's 20/80 and 40/60 blends in steps of 0.2 (`0x538dbb`).

Each cell is drawn once into a picture of its own, kept, and put on the
screen as the view passes over it (`0x538060`, `0x4dd4e0`). Its values
are spread over its pixels from its corners by a fractal seeded by the
map's seeds (below), and each pixel drawn from the table (`0x5387a0`). In
8-bit colour only, a cell whose four corners draw one texture, unblended,
is that texture (`0x537d1d`). The flat polygons over the cell are drawn
into it too (`0x4ef460`). The textures repeat across the map from its
corner: a pixel's place masked to the texture's size, a power of 2
(`0x54006e`).

### The fractal

A cell's values are a picture of 65 x 65, its corners the four corners'
values (`0x538310`), filled by midpoint displacement with random numbers
from R250:

- **The random numbers:** each the XOR of those 250 and 147 back
  (`0x4abf1f`). As the map starts, 256 generators are made, the nth
  seeded with 946415 (n + 1) (`0x536991`): its 250 numbers by a linear
  congruential generator (x 1103515245 + 12345, bits 16 to 47 of the
  product), filled last first, then the 4th and every 7th after given a
  bit each, the top one first (`0x54c040`). A corner's seed picks a
  generator, a fresh copy each time (`0x54c0e0`).
- **The edges:** the top edge by its left corner's seed plus 0x55, the
  bottom by its left corner's plus 0x55, the left by its top corner's,
  the right by its top corner's; so the cells beside one another make
  their shared edge alike. Halved down to every pixel, each middle the
  average of its ends moved by a random amount from -m to m - 1, m
  starting at an eighth of the edge (8) and halving each time, until 0
  (`0x4abec0` along a row, `0x4ac310` down a column).
- **The inside:** by the cell's seed less 0x56. Square by square, each
  middle the average of its four corners, rounded; then each side's
  middle not made yet (0) the average of its ends, moved likewise, in
  the order right, left, top, bottom (`0x4abfd0`).
- **Moved values** past 255 are 255, and under 0 are 1, 0 meaning not
  made yet (`0x4ac290`).

### Water

A polygon of `Render Type` `Warped` (29 in the maps, in Missions 03, 04,
08, 10 and 14) is drawn as a textured one is (`0x54eb66`), its texture
its `Warp Effect`, a `Water Warp Effects/<name>.txt` (a
`CWaterWarpEffectFrame`): a `Static Texture` warped afresh each time the
game's time moves on (`0x5f5450`), into a picture of 128 x 128. The time is the game's own
clock (`0x71f128+0x44`), moved on by every step of the game's loop
whether the game's held or paused (`0x4d54b9`):

- **Its waves:** `V1 Wave`, `V2 Wave`, `H1 Wave` and `H2 Wave`, each a
  `CWaterWaveFormData` of `Num Waves`, `Amplitude` and `Pixels Per
  Second`. Each is a table of 128 whole pixels, the cosine of `Num Waves`
  turns across it times the amplitude, rounded (`0x5f3cf0`); at a time it
  has moved the time by its speed, rounded, round the 128 (`0x5f46ae`).
- **Its `Render Type`:** `Horizontal` moves each row along by its place
  in H1 and H2 together (`0x5f46a0`); `Vertical` each column down by its
  place in V1 and V2 (`0x5f4790`); `Horizontal Then Vertical`, the
  maps', a row along, then the column it took the pixel from down
  (`0x5f4890`); `Vertical Then Horizontal` the other way (`0x5f4ae0`);
  `Horizontal Then Vertical Animated` as `Horizontal Then Vertical`, on
  the frame of its `Animated Texture`.
- **The files:** `Generic Water` (`StarFleet Earth/waterFractal`),
  `Planet 01 Water` (`Planet1/Water 5`) and `!None`.

### Its parts

Each `Level Part` is an object of its class: `CEntityBase` (most:
walls, trees, crates), `CEntityAnimated`, `CEntityWalking` (characters),
`CRenderablePolygon`, `CFreeRangePoly`, `CWayPointsPolygon` and
others. They share `Visible`, `Collideable` and the rest; then:

- **A model:** `Model` (`Cache/Models/<name>.mdl16`), `Position X`,
  `Position Y`, `Rendering Height`, and `Cur Sequence` (`Idle`), drawn by
  its frames' origin at its place, lifted by its `Rendering Height`
  (below). A
  character's `Facing Angle` is in radians, 0 to 2 pi, its rotation
  sequence's `Rotational Range` turning through its directions (4.69 is
  about direction 9 of 12): the spawn points turn who spawns there by
  their degrees made radians (`0x415c49`); some have an `Overlay Model`, a
  head drawn over them (`Characters/Head Fed Generic 01`, 157 in all).
- **Its place in the drawing:** below.
- **A polygon:** `Polygon` (its corners, the first again at the end),
  `On Ground`, `Render Type` (`Textured` 872 in all the maps, `Black`
  1,285, `Shadow` 172, `Trans Blue`, `Trans Green`, `Trans Red`,
  `Warped` 29), `YSort`, and a textured one's `Static Texture`, an
  `Animated Texture` and a `Warp Effect` (water).

### The drawing order

The models are drawn back to front by a key for each picture, or each
strip of one (`0x4913c0`):

- **Where it's drawn:** at its `Position X` and `Position Y` less its
  `Rendering Height` (the window, trim and roof pieces on the StarFleet
  maps' walls: 200, 83, 76...), but for a sequence with `Render On
  Ground`, at its place; a sequence that `Is Shadow` is cast 0.7 of the
  height left and half of it down (`0x491444`).
- **Its strips:** a sequence's `Cutting Lines` (1,493 of the 7,480
  sequences in the models) are `CVerticalCut`s, each a `Cut Offset`, an x
  from the part's place, and a `Strip Sorting Y Offset`. A frame is cut at
  each into strips, the first from its left to the first cut, the last
  from the last cut to its right (`0x5518d0`).
- **The key:** where it stands (its y, not lifted), plus its model's
  `Sorting Y` (a model's, `0x4930f0`; for a model drawn over another, as
  a head, the two added, `0x51065e`), plus the strip's offset: the
  sequence's `Sorting Y Offset` for the first strip, the cut's `Strip
  Sorting Y Offset` left of it for the others (`0x5512c0`); that times 8,
  plus the layer drawn, the first 0 (`0x4915d2`). A wall cut so lets
  someone stand in front of one end and behind the other.
- **The layers:** a part's sequence is drawn, then the sequence it
  names next, and so on, each a layer further on (`0x491776`). The
  next is the unnamed number after a sequence's `Always Visible`: the
  index of another among the model's sequences, -1 for none; one that's
  `Editor Only` is passed over to the one it names (`0x50f810`).
  Almost every sequence names its own shadow (`Idle` → `Idle Shadow` →
  -1), so that's how the walls', doors' and characters' shadows are
  drawn. 640 of the models' 7,392 sequences go elsewhere, in 306
  models: the Turbo Lifts' `Idle 1` to `Idle 4` (four pieces of the
  round lift, each sorted by its own offsets, each with its shadow),
  the Warp Core's `Idle glow` and `Idle glow 2`, consoles' heads and
  pads, chairs' carpets. The six that reach an `Editor Only` sequence
  reach editors' handles. Reluva follows them so; a layer of an
  animated sequence keeps frame for frame with it, one of a still
  sequence goes by its own clock *(inferred)*.
- **Ties:** the list's sorted by `qsort` (`0x4a8170`), its comparison
  the key and then, for equal keys, where the picture's drawn across,
  its x (`+0x1c`, set at `0x4915b5`), the left first (`0x4a80e0`);
  equal in both, they're in no set order.
- **Two lists**, each sorted so, drawn one after the other: the first
  (`0x7206d0`) under the second (`0x720758`, both drawn at `0x4ef100`
  and `0x4eedda`). A model's strip goes into the first if its sequence
  is drawn on the ground, else the second (`0x49172a`); a polygon into
  the first if it's `On Ground`, else the second (`0x54ed6f`). `On
  Ground` is 1 unless the map says 0 (`0x54e6c8`); 2,020 of the maps'
  2,683 polygons say 0.
- **The ground's polygons among the ground's pictures:** a polygon on
  the ground is keyed as a standing one is (below, `0x54e950`) and goes
  into the first list with the strips drawn on the ground, so one whose
  foot sorts after such a strip covers it. Mission 14's 18 mine scanners
  are carpets (`Akira Ship/Living Quarters/carpet`), each under a
  textured polygon of paving or grass whose foot is lower: hidden,
  though they're `Visible` and scanned, and none shows in the footage.
  Mission 16's "Fake Rug" description spots and Mission 18's "fake door
  entry" gratings lie under theirs so too. Reluva draws the ground's
  polygons first and then, over each strip on the ground, those that
  come after it again, where the strip was drawn.
- **A polygon drawn standing** (not `On Ground`) has a key of its
  bounds' foot plus its `YSort`, times 8, and its bounds' left across
  (`0x54e9a3`); the bounds are its corners' rounded to whole pixels
  (`0x53c8f0`). So it's sorted with the models: the Borg Cube's 196
  black polygons, each with a `YSort` of 267, cover the walls whose
  feet are less than 267 below their own, the cube's solid parts drawn
  over what's behind them. Whatever a polygon's kind, it goes into one
  list or the other by its `On Ground` alone (`0x54ed6f`): 156 `Trans`
  polygons and 6 `Warped` ones say 0, so a guide's tint falls on the
  characters behind it and not on those in front, and water covers
  what's behind it. Reluva draws them all so.

### The interface

Around the view, each at its place in Rules.txt's Custom Rules (a
`CStarTrekCustomRules`, read at `0x599b00`), its pictures in
`Interface/Screens/<part>`:

- **The team bar** (`0x5e18f0`, drawn at `0x5e3290`) at `Team Pos`: for
  each officer, `Team Icon Spacing` apart from `Team Icon Pos`, the
  `Member Background`; their name, first and last, in their field's
  colour (Command and Security Trek Small Red, Engineering Trek Small
  Gold, Medical and Science Trek Small) at `Team Field Offset`; their head
  icon centred on `Team Icon Offset`; and `Health Bar Foreground` over
  its background at `Team Health Offset`, cut to its bottom rows: as
  many as the background's height times the part of their health they
  have, the fraction dropped (`0x5e2f50`, `0x5e2ff6`); with none left,
  the `Static Overlay` sequence's frames at random over their head
  (`0x5e3080`, [items.md](items.md#enhancement-and-overload)). Over the
  heads, two more passes (`0x5e3523`): `Hover Background` (`+0x140`, as
  `0x5e1a10`'s loads leave them) while an officer's hover time is above
  0, at its brightness (`0x5e2ac0`), and `Damage Background` (`+0x150`)
  while their hurt flag's set (`0x5e2be0`). The hover time goes toward
  1 while the pointer's over the officer on the map and toward 0 when
  not, 4 a second (`0x481760`); drawn at it as the toolkit's level, it's
  see-through by it, as the drawers blend a picture with what's under it
  by the level, in the 16-bit pixels' steps (`0x44dae0`, `0x44f8d0`,
  the level's table at `0x658178`). A drop in health, not to none, sets
  the hurt flag, the blink's quarter second if it wasn't blinking, and
  2 seconds of it (`0x481690`), when the drop came from their being
  hurt (`0x4a9ab0`, as the Psychic Rack's share of its target's hurts
  is, `0x43b961`), not from a plain change to their health (`0x4a99a0`);
  each step takes the time off both, the
  flag turned over each time the quarter second runs out, and cleared
  once the 2 seconds have (`0x481760`). It also says one of the
  officer's `Character/Sounds/<name>/Damage` lines, at random, if
  voice-overs are on and the last they said that way isn't playing
  (`0x4816fb`, `0x480b13`, the line's handle at `+0xec`); the hurt goes
  to every player (`0x4a9c1f`, `0x5c1c80`, `0x55e390`). Chosen by a click
  on them on the map or on their slot, an officer says one of their
  `Select` lines, at random, playing over whatever's playing, to the
  player who chose them alone, and only if they're chosen after it: not
  one taken away with Shift (`0x5bfba0`, `0x5e1de7`, `0x5b61b0`,
  `0x5c1e90`, `0x481820`). Chosen by a number key, `1` to `6`, the
  same (`0x5c88d3`, [the number keys](#the-number-keys)); chosen with the
  others of a group, or the first by a `CReplaceTeamAction`, they say
  nothing (`0x5b7ac2`, `0x5c75f5`). No one's chosen as a map begins: the
  item panel's empty, and every head as the last mission left it, till
  the player chooses (Missions 01 and 03's footage, 00:00 to 00:52 and
  00:24, all in colour; Mission 13's, Thatcher grey from its first frame,
  as she was in Mission 12's last). Each line's picked by the program's
  own generator (`0x54c120`, at `0x7706a0`) from what's in the folder
  (`0x56e640`). A recording shows the
  red blinking about 0.26 s on and off, the quarter second and a frame,
  till about 1.9 s after the last hit, and the hover fading in over
  about 0.2 s and out over about 0.5
  ([research/walkthrough-recording.md](../research/walkthrough-recording.md#the-team-bar)).
  Each head is drawn with its team member's own settings (`+0x28`,
  `0x5e2869`), which hold how much of its colour it has: 1 as they're
  made (`0x480780`), which is once for each character, as they're first
  on a team bar, and kept from then on (`0x5b8dc0` makes them only if
  the character has none, `0x5b8df7`). It goes toward 1 as the officer's
  chosen and 0 as they're not (`0x481820`), 4 a second (`0x4db610`).
  Each time anyone's chosen, every head's set so (`0x5c6170`), and not
  before, so till then they stay as they were. Drawn, each
  pixel's channels are taken toward its grey, halfway between its
  brightest and darkest channels, by that amount, then darkened by half
  of 1 less it, both in 255ths (`0x4db690`, `0x4db030`): so a head not
  chosen is grey at half brightness, a quarter second after.
  Over the head's corner, after it, the officer's field's icon,
  `Interface/Team Bar/<field> Icon` ("Medical Icon"; loaded at
  `0x480d8f`), by its top left at `Team Icon Pos` and `Team Class Offset`
  (0,36) from the slot, chosen or not (`0x5e2a72`): Mission 12's footage
  shows it on all four, the one chosen among them.
- **The button box** at `Button Box Pos`: the move, vision, sound,
  select-all, objectives and options buttons, and CANCEL ORDERS.
- **The info bar** (`0x4de730`) at `Info Pos`, under the screen's bottom,
  `Info Bar Visible` (60) rows of it showing, sliding up over `Info Bar
  Popup Time` (0.25 s) to show the rest (`0x4de991`): its open button,
  which Toggle Minimap (M) presses (`0x4dee47`), and the minimap
  (`0x4dddc0`) on `MiniMap Background` at `Info MiniMap Pos`, the map's
  minimap picture centred on `Info MiniMap Map Center Pos`. On the
  minimap (`0x4ddf50`), dots of a pixel (`0x4de3cb`): every entity
  shown (`Active` and `Visible`) of the `Player` or `Enemy` categories
  but not `Dead Bodies` (`0x504c51`), (128, 128, 255) for a `Player`,
  red (255, 0, 0) for an `Enemy`: the officers, a hologram, the enemies,
  and the dead among them still of `Enemy` (a Klingon's body is `Dead
  Bodies`). Then the points of interest, the parts with a
  `CMiniMapPointOfInterestAI` (187 in the maps, some given by a
  `CAddAIAction`), as squares of (64, 64, 255) whose half-width is 4 less
  a phase going up 1.5 a second and round at 4 (`0x4de220`). The info
  bar's other pictures (its objective, character and info windows) aren't
  named by the program.
- **The inventory** (`0x41ad70`, a strip of icons) at `Inventory Pos`:
  a place for each item type, `Inventory Icon Size` and `Inventory Icon
  Spacing` apart from `Inventory Bar Offset`, between its previous and
  next buttons. A place with none is darkened, (10, 10, 40) half
  see-through (`0x423fe2`); else one of its items in its `Item Frame`,
  over which the chosen one has its `Selected Icon Background`
  (`0x423190`, `0x422e2d`), its icon in the middle, and its count at the
  place's bottom left, 2 in and its text's height and 3 up: the item's
  `Count Format String` ("%d", the band's "Ready") above 0, its `Empty
  String` ("EMPTY") at 0, nothing for one that isn't used up
  (`0x422fa2`). On every bar place with an item, the `More Indicator`
  (`0x41ae65`, kept at the bar's `+0x118`) is drawn centred after the
  Selected Icon Background and before the icon (`0x422e69`, `0x422f9d`),
  whatever the item or how many the officer has; the pop-up's places are
  handed none (`0x424a85`). So its triangle, at 23–29 across and 2–6 down,
  shows only where the icon leaves that corner clear: all of it by the
  Phaser, the rifles, the grenades but EM Pulse's (21 of its 23 pixels),
  the Hypospray and Computer Systems; 10 by the Antimatter Charge, 5 by
  the Tricorder, 2 by the Holographic Projector, none by the Extractor
  and Terminal Repair, as a recording shows
  ([research/walkthrough-recording.md](../research/walkthrough-recording.md#the-inventory)). Inventory Next (`]`, the wheel down) goes along the
  chosen item's place, and past its last back to its first and on to the
  next place with any, its first (`0x423da0`); Inventory Prev back the
  same way, to the place before's last (`0x423e90`). Either shows the
  item's name for 1.5 seconds (`0x423e52`), in the strip's Trek Small at
  `Inventory Title Pos`.
- **Pause Time and the clock** at `Pause Pos` (118, 399; `+0x1e4`,
  `0x599600`): with time stopped, the `Pause Indicator` sequence (a red
  strip 513 by 18) is drawn there and "Pause Time Activated" in `Trek
  Title Red` 20 right of it and `TimeOffset Pos`'s 1 down (`0x5be1c1`),
  their brightness going up and down (`0x5be085`). The pause button
  (`0x5c3cb7`; `Pause Time Button/Pause Time Default`, `Hover` and
  `Press`, 92 by 18) is at the strip's right end, `Pause Pos` and the
  strip's width less its own (`0x5c3db1`): (539, 399). On it, at
  `TimeOffset Pos` (2, 1; `+0x1f4`), the mission's time (`+0x36c`,
  `0x5c4254`, the debriefing's TIME TAKEN, `0x48a730`) as hours, minutes
  and seconds (`0x5c4700`), in
  `Trek Title Blue`, or `Trek Title Red` with time stopped (`0x5c4060`).
  `TimeWindow Pos` (`+0x1ec`) isn't read there. A recording shows the
  strip and clock at the view's bottom and the clock stopped while
  paused ([research/walkthrough-recording.md](../research/walkthrough-recording.md#pause-time)). Time stopped is the game's flag at
  `+0x370` (`0x5ca750`), set while any hold is counted (`0x5beeb0`): the
  pause button's and every window's over the map, so the strip and the
  red clock show under the escape menu, the objectives and the End Game
  Menu too; the map's mouse and keys look only at the input lock
  (`+0x60c`, `0x5bf104`, `0x5c8820`), so orders are still taken.

### The number keys

The map's typed characters go to their own handler (`0x5c8800`), which
takes them only while the input isn't locked (`+0x60c`), no window over
the map takes them (`+0x350`, its `+0x68`) and no camera script or
screenplay plays (the slot both play in, the game's `+0xe0`, `0x5c8862`). By the character
(its table at `0x5c8f7c`), so by what the player's layout types; a
digit also comes from the Windows key `1` to `6` with Ctrl held, and
only then ([the program's keys](menus.md#the-programs-keys)):

- **`1` to `6`**, the keypad's too, as typed with Num Lock on: the officer at that place on the team (`0x50f8f0`). One
  fallen, or chosen by another player, isn't taken (`0x5c67a1`,
  `0x5c67c1`). Already the one the player has chosen, the player's view
  goes to them, to their map if it's another (`0x5c67e5`, `0x4fd4d0`,
  shown by the game's update, `0x5bfeb0`); else they're chosen alone,
  saying a `Select` line, the view going to their map if it's another
  (`0x5c6866`, `0x5c64b9`). It goes to the host as a message
  (`0x482940`, `0x4829e0`), its byte the place and four flags: the
  line, Shift, Ctrl and the view (`0x482976`).
- **Ctrl and the Windows key `1` to `6`**, the top row's, whatever it
  types (on a French layout, `&` `é` `"` `'` `(` `-`): the officers the player has chosen kept, in
  the team's order, as that group of the player's (`0x5c8899`,
  `0x4827d0`, `0x5b7900`).
- **`!` `@` `#` `$` `%` `^`**, however they're typed (Shift and `1` to
  `6` on a US layout; `!` its own key on a French one): that group
  chosen again (`!` the first, by the table) (`0x5c891e`, `0x482850`, `0x5b7a70`). One
  never kept does nothing; else the player's choice is cleared and each
  of the group added, saying nothing, leaving out those fallen, chosen
  by another player or on another map (`0x5c68a0`, `0x5c6853`).

Ctrl and S (its character 19) opens the keyboard screen
([menus](menus.md#the-keyboard-screen)) over the map (`0x5c8980`), even
while a camera script plays; the handler's only checks are its own, the
map shown and its input not held. Already open (`0x4eaf00`, the open
one kept at `0x7205c0`), nothing. While it's open the map's input is
held (`0x5ca130`, a count at `+0x60c` raised, lowered again as it
closes, `0x5ca170`), and the game too, Pause Time shown, as under
every window over the map
([objectives](objectives.md#the-end-game-menu)); closing it marks the
game's controls changed (`+0x300`, `0x4eaa20`) *(inferred)*. Reluva
does the same.

Reluva does the same: the characters typed, as the system's layout
types them, choose and call back, and Ctrl with the key in the top
row's place for `1` to `6` keeps a group. A digit typed while Ctrl's
held is left alone, the key having kept the group already, as some
systems type one with Ctrl and Windows doesn't. The groups are kept in
Reluva's saves.

The keys press the box's buttons (`0x476b90`): Cancel Orders
(Backspace) CANCEL ORDERS, Toggle Vision Cones (V) the vision button,
Select Entire Team (A) the select-all button, Display Objectives (O) the
objectives button. The vision button has three states, `Vision
Default`, `Vision Select` and `Vision Press`, a press going on to the
next and round (`0x51a600`); V from the second goes back to the first
(`0x476c1c`). CANCEL ORDERS (`0x476b6b`) sends a command (`0x5c9c70`,
handled at `0x481b20`) for each of the player's chosen officers
(`0x5b80e0`): their `CPlayerAI`, if it has orders (`+0x41`), drops them,
the one under way and those queued (`0x539fe0`); the process they're
going through is let go in the game's list of those held, the text they
show for it cleared, and they're sent a `CProcessDoneMessage`
(`0x5b8150`). Choosing, the cursor is the `Vision Cursor` (`0x5c5e4e`).
The button's state goes as a command (`0x5c8510`, `0x481e50`) to the
player's `Vision State` (`0x5b6bc0`); on, the player's `Vision Cone`, a
`CEntityAnimatedViewArea` made the first time (`0x5b6b00`), is shown,
off hidden (its flag `0x800000`). It stands on the enemy it's
`Watching` and faces as it does, and each update asks the enemy's
`CSkeletonBaseAI` (`CBorgAI`'s `0x435360`) for how far and wide it
sees: its Targeting's `Max Distance` and `Vision Cone` (in degrees,
`0x615ec8`), or nothing while its state says it sees nothing: Inactive,
Stun and Dead (`0x401030`; every other state, Patrol among them, sees,
`0x47c1a0`). The cone's cut into segments, `Angle Per Segment` (40, by
default) to a whole turn, one more than fit (`0x49d088`); each
segment's edges are swept with what's in the way into a list
(`0x49cef0`), and made into triangles from the enemy (`0x49d9d0`), each
point's height from the enemy scaled by the map's Y to X ratio, 0.712766
(`0x616fbc`), so the cone's drawn flattened though the enemy's sight is
measured on the map round (`0x4fe857`). The view's drawing list fills
them (`0x49e260`, `0x49b2d0`) as a `Trans Blue` polygon is filled: their
fill, mode 2, adds 10 to each pixel's blue of 31, at most 31
(`0x5429e4`; the 10 at `0x6438e0`, which nothing writes), so the cone is
see-through blue with no outline, as a recording shows it. The class has
a drawer of white lines round the cone too (`0x49e380`, the colour at
`0x49e3b6`), not seen drawn.

The mouse's pointers are Rules.txt's `Mouse Cursors`, the sequences of
`Interface/Game Cursors` (`0x5c5d2f`), each's origin its hotspot; the
usual one `Interface/Cursors/Pointer` (`0x4f566a`). At the view's edges
the `Move Up`, `Move Up Left`... cursors, with which way each scrolls
(`0x5c25ee`). An item's cursors are named by its definition: its
Process's `Process Cursor` and `Can't Use Cursor` (`0x546d9e`), its
`Entity Hovering Cursor` (`0x5d8e10`), and its `Obscured Cursor` with
`Show Obscured Cursor` (`0x5d8fed`): the phaser's are `Phaser`, `Phaser
Active`, `Phaser Inactive` and `Phaser Obscured`. A part's processes have
their own (`Generic Use` and `Generic Can't Use` for 253). `Out Of Range
Cursor` is an old key: read from an item file that has it, it's taken as
a number into the definition (`0x5dacf0`); no file has it, and no cursor
is shown for a place out of range.

Which is shown is asked each frame (`0x5bf440`): over a part of the
interface, that part's cursor; otherwise one of four functions of the
process lists' cursor object (`0xb8a82c`, its table at `0x62dca4`), by
what's under the mouse and whether the player's chosen officers have an
item chosen (`0x5c8fe0`): over a part with an item (`0x43c7e0`), over a
part without (`0x43cb90`), over nothing with an item (`0x43cc60`), and
over nothing without one, or with nobody chosen (`0x43cd00`), which
gives none. None (-1) is sent as the player's cursor (`0x55edb0`), and
the pointer shows. In reach means within the item's `Item Range` of a
chosen officer whose chosen item is of the same kind, any of them
(`0x5c7940`, going through the chosen at `0x5b6580`), up and down
counted 1.403 times (any reach without a range); out of sight, that
none of those has it in reach with nothing between, which counts only
for an item that Shows Obscured Cursor (`0x5c6d30`; `Need LOS` would
make sight a part of reach, but no item has it).

- **Over the ground, an item chosen:** one used `Only Execute If
  Hovering` (the tricorders, the hypospray: 10 items) its Can't Use
  Cursor; out of sight, its Obscured Cursor; in reach its Process
  Cursor, else its Can't Use Cursor.
- **Over something, an item chosen:** in reach, a part's process of the
  item's `Process Type`, or else its `Use` process, gives its Process
  Cursor, or its Can't Use Cursor if its `Required Selected Item` isn't
  the one chosen or its `Required Item In Inventory` isn't carried.
  Otherwise, in reach: an officer, for an item that `Can Target Players`
  0, the pointer; with an Entity Hovering Cursor, its Can't Use Cursor
  out of sight, else the Entity Hovering Cursor over a character with
  health left, or for a `Scan`, or its Obscured Cursor over a solid part
  with an outline. Out of reach, its Obscured Cursor out of sight, else
  its Can't Use Cursor. Failing those, its Process Cursor over a
  character or a part with processes.
- **Over a part, nothing chosen:** its `Use` process's cursor as above,
  else the pointer.

So the phaser shows `Phaser` on the ground in reach and sight, `Phaser
Obscured` beyond, `Phaser Active` on an enemy in reach and sight, and
`Phaser Inactive` on one in reach behind a wall.

Zoom In (keypad +), Zoom Out (keypad -) and Zoom Reset (keypad *) are
sent to the view as 1, 2 and 4 (`0x5bf25c`), which scales it: its scale,
the map's pixels to the screen's, 0.01 less each frame Zoom In is held,
down to 0.5, and 0.01 more for Zoom Out, up to 1.5; Zoom Reset 1; held
neither, a scale within 0.125 of 1 eases back to it at 0.1 a second
(`0x4f6f00`). The scale's held so the view shows no more than the map,
its size less one rounded down to 128 (`0x4f97a0`). Which of 1 and 2 is
which key is by their order *(inferred)*.

### The camera

The view's corner is kept from 0 to the map's size less one, rounded
down to 128, less the view's, the second winning on a map smaller than
the view (`0x4f1f10`). It scrolls with a velocity (`0x5c0de0`): each
frame a way's held, by the keys or the mouse at the view's edges, the
options' Scroll Acceleration is added to it that way, and it's held to
the Scroll Speed; held none, it's slowed by a factor from 0.95 at the
least acceleration (7.5) to 0.5 at the most (75), 0.5 + 0.45 (1 - (a -
7.5) / 67.5) (`0x5bc6a6`), each part under 0.05 stopping; the view moves
by it times the frame's time. Rules.txt's `Camera Bound Width` and
`Height` are for following a character (`0x4f93fe`).

The options button opens the "Esc Menu" (`0x5ba9bf`), on `Escape
Menu/Escape Menu Background`, its buttons of `Button Background` in
`Placar Condensed`, a column 69 in, the first 26 down and each 8 under
the last: CONFIGURE, SAVE GAME, LOAD GAME, RESTART MISSION, END GAME,
and RESUME 27 above its bottom. In a network game, for either player,
SAVE GAME, LOAD GAME and RESTART MISSION aren't made, END GAME coming
under CONFIGURE (`0x5bab3e`: the game's network object, `+0x2b0` of the
maps' holder, its byte `+0xc` set as a game's made or joined,
`0x512900`, `0x512a90`). RESTART MISSION asks "Are you sure you want to restart this
game?" (`0x5bb1cd`, `0x649148`); yes sends every player a message
(`0xb8a584`, `0x5bb085`) whose running marks the game to begin again
(`0x5b9d60`, `+0x364`), which it does as its next update comes
(`0x5c13dd`): the team and the score kept, the mission begun as at
first (`0x5c2a70`'s state 11), with its start save and its briefing
([menus.md](menus.md#saved-games)); END GAME "Are you sure you want to quit the game and exit to
the main menu?" (`0x5bb190`).

### The team on the map

- **Where they start:** the map's spawn points, `Model=Editor/Spawn
  Point` parts named `Away Team Spawn Point 1` to `6`, hidden, each with
  a `CSpawnPointAI` facing them (`Facing Angle=225`). Each officer, in
  the team's order, takes a spawn point given for them, else the one
  named `<their name> Spawn Point` (`Sheila Thatcher Spawn Point` in
  Mission 13, where the others' points take them hostage), else the
  first numbered one no one's taken (`0x5bc2b0`, `0x5bc160`). Between
  the last two the program tries the numbered points (`<name> 1` to
  `6`, `%s %d`) named after the officer's field (`Character/Field`, the
  list at `0x71d850`, by `0x4a9f30` and `0x4affc0`): `science 1` in
  Mission 10's Planet Surface and Mission 13, matched without regard to
  case; a point given by name is tried as itself, then numbered the
  same way.
- **Which way they face:** a `CSpawnPointAI`'s `Facing Angle` is in
  degrees (registered as `Deg`, 180 if left out, `0x415874`); with its
  `Set Facing Angle` on (30 points have it off), whoever spawns there is
  turned to it, as radians (`0x415c49`, by `0x496890`), the models'
  directions turning through them as through characters' angles.
- **What they look like:** the officer's portrait's definition names a
  `Body Model` and a `Head Model` (`Characters/Generic Male Body`,
  `Characters/Head Cpt Marcus Refelian`). Each has the same sequences
  (`Idle`, `Walk`, `Run`, `Crouch`...), 12 directions each; the head is
  drawn over the body frame for frame (the body's entity's `Overlay
  Model`), a `<sequence> Shadow` under them. Direction 0 faces left, and
  they turn anticlockwise on the screen: 3 faces the viewer, 6 right, 9
  away, as the frames show. `!Unknown Model` names no model, as it's
  the program's default for its model fields (`0x41d79c`, `0x490b07`):
  Ambassador Worf's portrait has it for his head, his body model being
  the whole of him, and Mission 08's recording shows just him; the
  archive's `!Unknown Model.mdl16` is the editor's red-and-blue cube.
- **Walking:** a moving sequence's frames say how far it goes
  ([formats/binary-object.md](../formats/binary-object.md)): the
  Generic Male Body's walk 26 pixels across, or 19 down, a 10-frame cycle
  at 14 frames a second.
- **Walking, running, crouching:** the actions bound to Run, Crouch and
  Walk set the officer's move state (0 crouching, 1 walking, 2 running;
  the body's entity starts at 1), and Cycle Movement presses the button
  box's move button, which goes round them (`0x476b90`): its states are
  its `Crouch Button`, `Walk Button` and `Run Button` (`0x4764e5`), the
  move states shown on it walking as 1, running 2, crouching 0
  (`0x4769a0`), with `MultiMove Button` over it while those chosen move
  differently (`0x51a640`); a press goes on to the next, after the last
  the first (`0x51a600`), and sends that one (`0x476a2f`, `0x5c84e0`):
  walking, running, crouching, walking. Crouching moves
  by `Crouch` and stands by `IdleCrouch`; running by `Run`.
- **The waypoints** (`<map>.way`, a `CWayPointMap`): points
  `MinDistBetweenWayPoints` (15) apart over where walkers can go, lines
  joining those within `MaxDistToConnect` (29).
- **Going round one another:** only as the way is planned. A walker's
  move (`CEntityBehaviorMoveToPos`) plans its way along the waypoints as
  it starts (`0x4492c0`), and not again: first with a plain checker
  (`0x6523b8`), whose lines clear of what's fixed (`0x438cb0`, as the
  other's) each cost 1 (`0x435d20`), so it only asks whether there's a
  way at all; then, if there is, with its `Path Collide Checker`
  (`CPathCollideChecker`, `0x449548`); with no way by either, it stays where it
  is, its destination set to where it stands, and the move fails
  (`0x44960a`, `0x4495ef`). Reluva walks it straight there instead, the
  test of the straight line that comes before the search (`0x52d9d0`)
  not traced *(inferred)*. The
  way runs from the waypoint nearest the start to the one nearest the
  end, each taken only if some waypoint is within four times the map's
  `MaxDistToConnect` (29 in every map) of that end (`0x52f230`, then the
  nearest, `0x52ece0`; no way otherwise, `0x52e8a4`). The search is A*
  (`0x52b860`, `0x52bab0`): each waypoint reached keeps the cost so far
  (the one it came from's and the line's length times the checker's
  cost), the straight distance on to the end (`0x52bc0d`), and their
  sum, by which the list still to look at is kept in order
  (`0x52bc6f`); one already done is passed over (`0x52bb16`). The
  search (`0x52bb5d`) asks the checker of each line whether it's clear
  of the unnamed, unmoving parts in it (`0x438cb0`: anything movable or
  named doesn't count), and its cost: the walker's outline swept along
  it meeting nothing, 1; only characters, 5; anything else, 0, the line
  not taken (`0x438d90`: the outline swept from the line's one end to
  the other, `0x53ba20`, tested against the map's parts, `0x4ef720`). So a way past someone standing costs five
  times its length, and is taken only if going round is dearer. Walking,
  they go through one another: the move ignores one character meeting
  another (`0x497c60`). One with `Tries To Collide` off (the team, and
  442 of the 768 characters in the maps) doesn't collide at all
  (`0x497c0f`): it's set where it's going. One with it on is tested
  there, and if it meets something it's put back where it was, after
  its collision's handled (`0x4effe0`, `0x4f0089`). So a closed door
  stops only those as they walk; the rest it stops only in their
  planning. A destination with nothing collideable
  but a character on it is gone onto (`0x449481`, `0x438f10`). A
  wanderer's AI keeps a `TimeOfLastChangeDirectionDueToCollide`.
- **Joining the team:** `CAddToTeamAction` (`Who To Add`: Data, Ambassador
  Worf, Brexen Ijoula, Ivan Verov, and `$Trigger` 19 times) makes a
  character of the map one of the team (`0x57a9f0`): only a
  `CEntityStarTrekTeamMember` (4 in the maps), the same character, given
  a `CPlayerAI` if it has none, made of the `Player` category and put on
  the team (`0x5be8e0`); `CRemoveFromTeamAction` (17) takes one off it.
  Its `Team Member Info` names its entry in the roster
  (`Character/Starting Roster`): Data, Worf, Brexen Ijoula, Asunder... It keeps its
  own model and items: the map's Data carries a Phaser Damage Increase,
  where the roster's has a Phaser.
- **Making the team anew:** `CReplaceTeamAction` (`0x57a620`; Mission
  06's Bridge) passes its `Team List`, `Delete Old Team` and `New Spawn
  Point Name` to `0x5c74f0`. That takes every player's character off
  the team, from the last to the first (`0x5bea30`), and deletes it with
  `Delete Old Team` (`0x4fe200`). Then it makes the team from the names
  (`0x5be640`). A character of that name already on the map is used as it
  stands (`0x4f8360`). Otherwise one is made from the roster (`0x5c23c0`)
  and put at the spawn point. The first is chosen, saying nothing
  (`0x5c75f5`). In Mission 06 it leaves Marcus Refelian alone on the bar.
  T'Andorla, Sheila Thatcher and Matrina Sedik are on Deck 02 by then,
  and Ivan Verov stays a character walking to Marcus. At the camera
  script's end (38 s; the footage's 0:43), `CAddToTeamAction` puts Ivan
  back on the team.
- **First Load Action:** a map's `First Load Action` (`CLayerSaveData`,
  `0x63f578`) runs once, the first time it goes on. Mission 06's Bridge,
  07's Borg Cube, 12 and 13 have a `CMultipleActionsAction` there; 02,
  03, 04, 08, 15 and 17 have a `CSetNextMissionAction`. Where the program
  runs it wasn't found. It runs after the team's spawn points have run
  theirs *(inferred)*: on the Bridge, three of the team are sent to the
  transporter deck before the team's made anew.
- **Rescues:** a prisoner is a character with an enemy's AI whose `Valid
  Targets` are none (Mission 01's scientists). The map's actions rescue
  them: in Mission 01, Computer Systems on a panel lowers the force field
  (a door), gives the scientist a touching trigger, and an officer
  reaching them sets off a dialog, a camera script (`Pause Actors`) with
  `CPauseActorAction` and `CUnpauseActorAction`, the scientist beamed out,
  and the objective's count. Who speaks is chosen by `CCheckForClassAction`
  (116), the officer's field (`Class` Security, Science, Medical).
- **Letting actors go:** `CUnpauseActorAction`'s `Target` names one or
  more, by commas, and lets each go of a `CPauseActorAction`'s hold and
  of a playing script's `Pause Actors` alike *(inferred: from Mission
  17's ending, where the Vulcans named walk in and speak while the script
  holding the team plays, as the footage shows)*.

### The camera's scripts

`Custom Map Properties`' `Camera Script Manager` (a
`CCameraScriptManager`) holds steps (`CCameraScript`) played one after
another as the map starts:

- **Panning** (`0x477560`, `0x4776a0`): from the view's middle to the
  part named `Where To Pan` (found as triggers find theirs, by
  `0x410dd0`: letter case and runs of spaces aside, `0x5dfea0`, so
  Mission 02's opening finds its `Home` as "home"); to its place as the
  program takes a part's (`0x4fd4d0`): where it stands, and its shape's
  box's middle, which for a polygon, its corners on the map and no
  `Position`, is its corners' box's middle (Mission 02's turbolift
  tutorial pans to its own trigger polygon by the lift) *(inferred)*;
  over `Time To Pan` seconds, eased in and out, (1 - cos(pi t)) / 2 of
  the way at t of the time; without `Pan To Position` there at once,
  though the step still takes its `Time To Pan`.
- **Its map** (`0x477575`): one named in `Map Name -- Blank for
  current` (16 steps, in Missions 02, 06, 10 and 15: Mission 02's vent
  movie goes from the Security Deck to the Leyte Gulf Bay and back) is
  found among the mission's maps (`0x4f83f0`); blank, it's the map of
  the step's instigator, else of its trigger, else the one shown
  (`0x477593`). The step shows that map, as a relocation does (the maps'
  holder's `0x5bf6f0`, `0x4775c6`), and pans on it from its view's
  middle.
- **Then** its `Destination Action`, and `Time To Wait` seconds before
  the next step. A manager a `CAddCameraScriptAction` adds keeps that
  action's instigator and trigger (`0x57f220`), and its steps' actions
  are run with them (`0x4777e9`, `0x4782e0`): Mission 02's brig movie,
  set off by the officer who hacked the console, has that officer speak
  its lines. The map's own have none. The step sets the view each frame of its pan
  (`0x47779c`) and leaves it while it waits (`0x4776d1`). With its steps
  done, the manager's kept on while the info dialog's still up
  (`0x4781bc`).
- **Skip In-game Movie** (Space) goes to the host as a message
  (`0x5bf1ac`), which marks its player (`0x5c8770`); the playing
  script's manager then goes to its last step: the view to that step's
  place at once and its `Destination Action` run, the steps before it
  passed over, neither begun nor their actions run (`0x5bff89`,
  `0x478280`), and the manager's done (`0x4782d0`). The last step's begun
  (its map shown, `0x477560`) only if it isn't already the one playing;
  then its pan's made done and one update of no time places the view and
  runs its action (`0x4776a0`), its wait put to none. Each player is sent an empty info line (`0x5c9d80`). A
  manager the last step's action adds plays as ever, so each press skips
  one.
- **The characters held:** a manager with `Pause Actors` (49 of the
  maps' and missions' 93) sends every active part of every map a
  `CPauseActorMessage` to stop as it starts, and one to go on as its
  steps are done (`0x478246`, `0x5ca760`, `0x4780f5`); one with `Pause
  Game` (2) stops the game instead (`0x47822b`).
- **Mission 01's actions:** `CMultipleActionsAction` (its `Action`s at
  once), `CDelayAction` (its `Next Action` after `Delay` seconds),
  `CInfoDialogAction` (a line in the info dialog), `CAddEffectToTeam`
  (the team beams in: `Warp Sound`, and a `CStarTrekTransporterEffectBehavior`
  of `Warp Time` 1.75 s with the `Transporter Effect` and `Transporter
  Overlay` sequences), `CAddCameraScriptAction` (more steps), and the
  relays and activations of the map's triggers.
- **The team is hidden** till then: each spawn point's `CSpawnPointAI`
  makes who spawns there invisible (`CMakeVisibleAction`).

### Screenplays (banter)

A `CScreenPlay` is lines said one after another in the info dialog.
Each has `Required Actor`s, `Actor Lines`, `Pause Game When Run` and a
`Finished Action`. Two actions play one; both are used on every
mission's maps.

- **`CAddBanterAction`** (`0x4474c0`) plays its `Screen Play` if every
  `CRequiredActor` has one of its `Actor`s on the team. One with no
  names isn't met. Otherwise nothing happens, not even the `Finished
  Action`. Its instigator isn't used.
- **`CDoRandomBanter`** (`0x581e20`) draws a number from 0 to 99 and, if
  it's below `Percent Chance` (15 to 100 in the maps), plays the first of
  Rules.txt's `Banter` (`CBanterManager`, 14 screenplays, `0x446ff0`)
  not played yet whose actors are on the team. That one is marked in
  the game's `Banter Used` flags (`0x5b49c0`), kept with the game's save
  data across missions, so each plays once a game. Mission 05's player
  trigger waits 5 s and then has a 50% chance.
- **Actors are roster files**, matched against each team member's `Team
  Member Info` on any of the mission's maps (`0x5b4a10`): `Boa Rand` is
  Sheila Thatcher and `Chad Verax` is Ivan Verov.
- **Each line** (`CActorLine`) is said by the first of its holders
  (`CActorLineHolder`) whose `Actor` is on the team, or who has `Must Be
  On Team` 0 (`0x4467cd`). So Data speaks Mission 07's ending from the
  ship. A line no one can say is passed over. The line is the holder's
  `Script` and `Line`, shown with the roster entry's head, in their own
  recording if they have one, else the levels' voice-over (`0x5c9d80`,
  `0x5c9f3b`).
- **Timing:** a line lasts at least half a second (`0x4468af`), and
  until the dialog's gone: its voice, then a quarter of a second. The
  next line follows at once (`0x4468e0`).
- **`Pause Game When Run`** counts a hold on the game's time as the
  screenplay starts, with Pause Time Activated and the red clock shown
  (`0x5beeb0`). The hold is let go when the screenplay is deleted
  (`0x446150`). Mission 07's footage shows its opening banter at
  `00:00:28` that way: Sheila Thatcher, then T'Andorla.
- **The slot:** a screenplay plays in the slot the camera's scripts play
  in (the game's `+0xe0`, `0x5c3830`). Starting either skips and ends
  what's there, so a banter ends a camera script, and a camera script or
  another banter ends a banter, running its `Finished Action`. The slot
  is the game's, not a map's, so a banter started on a map the team
  has left plays over the one shown: Mission 15's Start lift starts one
  1.25 s after it sends the team to Engineering, and the footage shows
  it there. Reluva moves such a screenplay to the shown map, running its
  `Finished Action` on the map that started it *(inferred: where the
  original runs it from wasn't traced)*.
- **Ending:** the `Finished Action` runs, with no instigator, as the
  last line ends, on a skip, or when it's put out of the slot
  (`0x446a60`). Mission 07's win beams the team out and shows the
  mission completed from it.
- **Input:** Skip In-game Movie (Space) ends a screenplay whole: the
  info line is cleared and the `Finished Action` runs (`0x5bff89`). The
  number keys and the team bar's slots take nothing while one plays
  (`0x5c8862`). It doesn't go on under a window (`+0x60c`). The program
  clears the players' input each frame while the slot is full
  (`0x510fe0`), but whether clicks on the map are lost wasn't checked.
- **Saved:** the game's save data has no screenplay, so one playing as
  a game is saved isn't in it *(inferred)*.

### A mission's maps

Six missions have more than one map (02, 04, 05, 06, 09 and 15; Mission
04 five). The team goes from one to another by a
`CStarTrekRelocateTeamAction` (43 in the maps; a `CSwitchMapActionBase`):
`New Map Name` ("Mission 02/02 Security deck.zax", its case not the
file's; Mission 09's without `.zax`), `New Location`, `Who To Switch`
(`$Instigator`), `Touching Poly` (the officers in it go), `Make this map
active` (1 for 51 of 54), `Only on this map`, and `Only Relocated
Selected Members` (13). The places they arrive at are parts numbered for
each officer ("to lower bay 1" to "to lower bay 4" on the Security
Deck), or a list (Mission 15's "space1,space2,space3,space4").
`CStarTrekRelocateAction` (7) moves `Who To Switch` alone, `Relative
Position` or not; one of Mission 16's names no map, moving them on the
same one. `CStarTrekRelocateGroupAction` (4, all Mission 18's) moves a
`Group Name`: the movement group of a process's `CGotoTargetsAI`, the
officers it sent to "video room #1-5#". Every relocation in the game
moves officers: Mission 16's "Brexen Ijoula" is one of its team.

A `COtherMapAction` (67 in the maps, 30 of them Mission 02's) runs its
`Action` on the map its `Other Map Name` names, by the same instigator
(`0x579f10`): the map is looked for among those loaded, by its name
without the extension (`0x4f83f0`), and nothing's done if it isn't one.
Mission 02's Vent Movie fires the Bay's `floor door relay` and `cooling
terminal relay` this way, the latter giving the cooling terminal the
Engineering Tech Kit's process that ends the mission. Reluva runs it on
the map if that's open, after the map's update. As maps are loaded
ahead (below), Mission 15's Engineering lift reaches Deck 09 so.

Who goes (each action's execute):

- **`CStarTrekRelocateTeamAction`** (`0x574a50`): with a `Touching Poly`,
  the team's officers on that polygon's map inside it, nothing if no
  polygon has the name ("Couldn't find specified polygon",
  `0x64595c`); without one, the whole team, those on the mission's other
  maps too, less those not chosen with `Only Relocated Selected Members`
  (`0x5b8440`) and those on other maps with `Only on this map`. Its
  `Who To Switch` isn't read. Its three flags are bytes at `+0x20` to
  `+0x22`, the first and last 1 unless set (`0x5747e0`).
- **`CStarTrekRelocateAction`** (`CSwitchMapActionBase`'s execute,
  `0x4ca510`): the parts `Who To Switch` names.
- **`CStarTrekRelocateGroupAction`** (`0x575010`): the team's officers
  whose movement group is its `Group Name`, an exact match. An officer's
  group is set as a `CGotoTargetsAI` starts with them, to its `Movment
  Group Name` (`0x437790`, `0x4aa0e0`), and cleared as their process lets
  them go (`0x5b7f91`, `0x5b81a5`, `0x5b835f`).

Each part's move (`0x4ca560`) is queued (`0x5ca7f0`), one entry a part,
and the queue's taken after the game's update (`0x5c11f4`, `0x5ca9b0`):
the map loaded if it isn't (`0x4f7d10`), each part taken off its map
and put on the new one, then each placed in turn (`0x5be560`). An
officer's place (`0x5bc2b0`) is the first there is of:

1. a part named `New Location`, whole: a list's commas aren't split
   (`0x56a910`), so Mission 15's "space1,space2,space3,space4" names
   none;
2. the first free of "`New Location` 1" to "5" (`0x5bc160`), free where
   the officer's shape meets nothing that collides, the officers already
   placed among it (`0x4375d0`, `0x4f0f80`);
3. "*name* Spawn Point" (`0x649608`), then the first free of "*name* 1"
   to "5", *name* the officer's;
4. the first free of "Away Team Spawn Point 1" to "5" (`0x6491b4`).

None found, the program says "Couldn't find spawn point for team
member" (`0x649618`). The officer stands on its place, as they were but
for that (`0x4f8a10`), and a `CSpawnPointAI` there is told (`0x415c20`):
with `Set Facing Angle` it turns them to its angle, and it runs its
`Spawn Action`, the officer its instigator and the point its trigger,
as at the start: "Team 1" to "5"'s send an AI Done, "video room"'s run
a series. It also points the first of the game's player-controlled
characters (`0x4f9270`) that way, by its `CPlayerControlAI`
(`0x415c68`, `0x53ac30`), if it's the one arriving: nothing in the
game's maps or models has a `CPlayerControlAI`, so that never happens. Every
relocation in the maps finds a place: all but two by a numbered name,
Mission 10's and 16's by one whole, and Mission 06's empty one and
Mission 15's lists at the spawn points. `New Map Name` "$return" would
send a part back where it last came from (`0x63e198`); no map has it.

Reluva queues the action, not each part's move, so an officer it names
who's already gone is left where they are: each officer using Mission
02's turbolift panel sends those in the lift, and the program, moving
them at the first, would find none left for the rest *(inferred)*. An
officer chosen stays chosen, as a recording shows.

Every map loaded is updated each frame, whether anyone's looking at it
or not (`0x4f7420`, `0x4f0880`): the maps the team's left go on.

### The music

A mission's `.MDS` has its `Primary Song` and `Random Song`, an array
(of `Music/`), under its `Music` group (`0x507014`): "Mission 01 Full
Mix.ogg" and its two "Sub Mix"es, for Missions 01, 02, 03, 04, 05, 07
and 17. Each map has its own `Map Song`: "Scavenger Briefing.ogg",
"Stasis Briefing.ogg" or "Munro's Briefing.ogg" for the rest, and
`!None.ogg` for Missions 16 and 18.

The mission's `Briefing Music` and `Debriefing Music` play on those
screens; as its maps start, its Primary Song, queued with a 0.2-second
fade (`0x5c3258`, `0x4d5c00`): the song playing, the briefing's, goes
down to -33.33 dB, evenly in dB (-3333 hundredths at the end,
`0x621ba0`), and when the time's up the new song starts at full,
whether anything was playing or not (`0x4d5640`, `0x4d5cb0`). The game plays a song queued by name, else,
with none playing, asks the mission for the next (`0x4d5d23`,
`0x4e4200`, `0x5bcbd0`): the next of its Random Songs from a list of
them shuffled, each in turn swapped with one chosen by chance, and the
last played put at the end if it would come first; the list played
through, it's shuffled again (`0x507460`, `0x507380`). The mission
asked is the current one, read as it's wanted (`0x5b72c0`): on every
screen, the main menu's and the briefing's too, so no song plays over
and over while its mission has Random Songs (all 18 have 3). Without a
mission, the song last queued again (`0x5bcbeb`). Nothing reads a map's
`Map Song`: it's never played. Rules.txt's `Startup Song` is started as
the game starts (`0x4f629b`, `0x4d5b80`), the program's current
mission its table's first (handle 0, `0x5b512e`): the table's the
`MDS` files a search of `Levels` finds (`0x507847`, the search's list
taken as is, `0x4acde0`), and Mission 01 comes first in the archive's
order and in the names' alike, and `Startup.wav` by the main menu
(`0x503555`). Nothing else stops the music: going back to the main
menu, the song playing goes on.

### The map's triggers

Parts with AIs (`Activity`) make the map's events happen: hidden
markers (`Editor/Trigger Icon, Proximity`, `Editor/Relay`) named for
scripts to find. Mission 01 has 103 `CRelayAI`, 31
`CTouchingOvalTriggerAI`, 3 `CTouchingPolygonTriggerAI`, 5
`CRepeatTimerTriggerAI`, and others (`CPassThroughTriggerAI`,
`CollideTriggerAI`, `CProcessListAI`...). Their fields:

- **Every part:** `Active` (the arrows and goto-spot markers start
  inactive, and are switched on and off to blink) and `Visible`.
- **A touching trigger** (`CTouchingTriggerAI`'s kinds): an oval about
  the part, `X Radius` across and `X Radius` x `YX Ratio` down, or the
  part's polygon; who sets it off (`Triggered By Name`, `Players`,
  `Enemies`, `Anything`); `Enter Action`, `Exit Action`, and `Repeat
  Action` every `Repeat Every` seconds while someone's there; `Trigger
  Only Once` and `Auto-Flip Switch` (`CTriggerAI`). The map's own
  characters set triggers off while the opening pans, before the team
  beams in: Mission 15's "dying borg" walks its "path of the dead" into
  a trigger's 150 points of pain then, and its body beams out (its
  `Destroyed Action`, 4 seconds on) as the team beams in, as in the
  footage. *(inferred)* from the footage: the team, hidden till then,
  sets none off.
- **An anything-touching trigger** (`CAnyTouchingOvalTriggerAI`, 114 in
  the maps, `CAnyTouchingPolygonTriggerAI`, 21; `0x443140`): asks the
  layer for the Active parts of its `Triggered by` categories about it
  and takes the first whose shape's in it (`0x443b60`). As one comes in,
  its `Enter Action` waits `Enter Action Delay`, the one found its
  instigator; as the last leaves, its `Exit Action` waits `Exit Action
  Delay`, with none; either takes the place of one still waiting
  (`0x443226`, `0x44324c`).
- **An every-touching trigger** (`CEveryTouchingOvalTriggerAI`, the
  stasis field's, none in the maps; `0x444570`): every `Check Time`, its
  `Exit Action` for each gone from its list since, then its `Enter
  Action` for each new to it, each its instigator.
- **A team-touching trigger** (`CTeamTouchingPolygonTriggerAI`, 3;
  `0x5ec930`): while it can still go, counts the Active parts of the
  `Player` category (`0x4f5ca9`) whose shapes meet its polygon
  (`0x53daa0`); as many as the team has (`0x516b10`), its `Action`, the
  part its trigger, and with `Trigger Only Once` no more. The team's
  count takes in every officer, those on the mission's other maps and
  those fallen; a fallen officer stays Active, as `Main Players`' death
  behaviours clear only `Collideable` and `Tries To Collide`, so it
  counts where it lies. A hologram of the `Player` category in the
  polygon counts too, so then the count is more than the team and it
  doesn't go.
- **A relay** (`CRelayAI`): its `Action`, and `Trigger Only Once`; a
  `CTriggerRelayAction`'s `Relay Name` (a list, commas between: "Sniper
  Rom Pauser for Movie, 1st Rom Pauser for Movie") runs the relays of
  those names.
- **A repeat timer** (`CRepeatTimerTriggerAI`): its `Action` every
  `Delay Between Actions` seconds, give or take `Plus or Minus`.
- **The actions** they run (over 50 kinds in Mission 01): most often
  `CMultipleActionsAction`, `CTriggerRelayAction`, `CDeactivateAction`,
  `CDelayAction`, `CActivateAction`, the AIs' messages, `CTricorderDialogAction`,
  `CPlaySoundAction`, `CInfoDialogAction`; `$Instigator` names whoever
  set the trigger off. A `CPlaySoundAction`'s sound under `Sounds/ENEMIES/`
  (the enemies' speech, 82 files) or `Sounds/Voice Overs/` plays only
  while the options play voice-overs (`0x4c9140`).
- **A line an officer says** (`CCharacterDialogAction`, 59 in 22 maps,
  each naming the instigator as its `Target` and `!None` as `Who is
  speaking`): said by its Target, if they're a character, with their
  head, in their own words, the line of that name in the script named
  after them (`Levels/<name>.RDS`, all but Data's and Worf's there);
  without it, the action's own `Script` and `Line`, still with their
  head; not a character, the action's line with none (`0x4df8e0`). Said
  in their own words, its voice-over is first their own recording,
  `<line>.Wav` among what's under `Character/Sounds/<name>/Missions`
  (220 lines: each officer recorded the lines any of them may say),
  else the one under `Levels` as for any line (`0x5c9f9c`, `0x480bd1`).
- **What an officer says of an item, or as they can't do something**
  (121 each, in the `Done action` of a process, behind a
  `CConditionalAction` whose `CCheckForInventoryItemAction` or
  `CCheckForClassAction` decides between them, `Who to Play` always the
  instigator; and one `CPlayGenericFailSoundAction`):
  `CPlayItemInfoSoundAction` says `Info/<Item>.WAV` from under
  `Character/Sounds/<name>/` (`0x57ce00`, `0x481460`);
  `CPlayClassFailSoundAction` one of the lines under `Fail/<Class>`, at
  random, or of `Fail/Generic` if there are none (`0x57c5d0`,
  `0x481370`); `CPlayGenericFailSoundAction` one of `Fail/Generic`
  (`0x57c9c0`, `0x481300`). Each goes, as a message, to the first player
  who has the officer chosen, and to nobody if none has (`0x5b8d30`,
  `0x55d880`, `0x55d930`). Each is picked by the generator at `0x770ea0`
  and played over whatever's playing. Without voice-overs, the line
  written for it in the script named after the officer is shown, with
  their head, for as long as the recording would play: for an item, the
  line named after it; for a failure, `<Class> <the recording's name up
  to its dot>`, or `Generic ...` (`0x4814d2`, `0x481072`). None of the
  game's scripts has such a line, so nothing shows. The program would
  write "You need a%s %s Officer to do use that." (`0x63b6a0`, `a`
  becoming `an` before a vowel) for an officer with no lines at all
  (`0x481227`), but its callers never reach that.

A part's **processes** (`CProcessListAI`, on 337 parts in the maps, all
but 5 of them with a model) are what an officer does with it: its
`Process` array of `CProcess`, each with a `Process Type` (`Scan` with
the Tricorder 80, `Use` with nothing chosen 69, `Item use` with Computer
Systems 54, `Medical Scan`...), `Required Selected Item`, `Required Item
In Inventory`, its cursors, `Default Use Sound`, and its `Process
Activity`, the officer's AIs one after another: `CGoToAI` to its
`Destination` (`$trigger` the part) and `Offset`, the point the program
takes for the part's place (`0x4d83e7`, `0x4fd4d0`): a polygon's its
corners' box's middle, as Mission 14's "antimatter placement" spots
have no place of their own, `CGotoRadiusAI` within its `Radius`,
`CGotoTargetsAI` to its `Target` ("leave #1-4#"), and `CActionAI` with
its `Action`, most often a `CTricorderDialogAction` (89), whose line
shows on the tricorder's panel. A `CGotoRadiusAndGiveItemAI` goes within
its `Radius` too, then (`0x4da010`): with `Must Have Item`, only an
officer already carrying the item goes on; then its `Test Pickup
Action`. Failing either, its `Fail Pickup Action`; else its `Item to
Give`, its `Sound to Play` and its `Succeed Pickup Action`, and the part
is taken off the map (`0x4fe200`).

A model can have processes of its own too: its `Model Activity` (`CModel`
+0xc), searched after the part's own (`0x5474c0`, the model through
`0x493670`) and sent the part's messages with them (`0x491237`), shared
by every part of that model. Mission 11's isolinear chip is one: a map
part with no AIs, its model's `Use` process a `CGotoRadiusAndGiveItemAI`
(`Radius` 20) giving the chip and completing `obtain chip`. A part counts
as having processes for the pointer by its model's as well (*inferred*:
the pick's own test, `0x5cb579`, isn't traced into the model): the chip
lies on an end table, and the original's footage shows it picked up
(02:49). `CAddAIAction` gives a part an AI (59
processes, 28 points of interest, 8 triggers), and `CRemoveAIAction`
takes one away by its class's name.

**Which process, and who.** A click on a part with an item chosen
(`0x43d100`) takes its first process of the item's own `Process Type`
(the part's AIs' lists, then its model's, `0x5474c0`), else its `Use`
process; failing both, the item's own process aimed at the part, as a
gun's at an enemy (`0x43d23a`). With nothing chosen, its `Use` process
(`0x43d280`). The process goes (`0x5c7160`), with `Allow Multiple
Members`, to each chosen officer it suits (`0x5c71f8`); without, to one
of them: the first whose chosen item is its `Required Selected Item`,
one with uses left before one without (`0x5b8730`); else the first
carrying that item, so (`0x5b88a0`); else the first carrying its
`Required Item In Inventory`, then its `Hint Item In Inventory`; else
the first chosen in the team's order (`0x5b69c0`). An officer's given it
(`0x5c6ac0`) only if they have what it needs chosen and carried, and
the part's in reach of the item: its Item Range on the ground, with
sight if it Needs LOS (`0x5c6d30`); one out of reach isn't given it
(`0x5c6cd2`), so nobody walks up to come into an item's range. Its own
activities may walk them there: a `CGoToAI`, or a strike's
`CStrikeTargetAI`. `Allow Multiple Members` (a byte at `+0x29`,
`0x547104`) is read only there: nothing holds a process to the officer
going through it, and another sent to it later goes through it too.
An officer's process ending lets them go (`0x5b8150`): their movement
group's cleared.

A `CGotoTargetsAI` (`0x437840`, by states) puts its officer in its
`Movment Group Name` as it starts (`0x437790`), and chooses its target:
of the parts its `Target` names, "#1-5#" numbering them, the first the
officer fits at, their shape there meeting nothing that collides
(`0x4376e0`, `0x4375d0`); none, and it gives up (state 9). It plans its
walk there and chooses again each second on the way (`0x437936`,
`0x4379af`), so one sent after another to "video room #1-5#" goes on to
the next room once the first's taken; it's done as its walk is
(`0x4379c7`). It gives up, too, when no walk can be planned
(`0x43793f`), when a choice on the way finds none free, and when its
walk fails as it comes to the target, someone there first
(`0x4379e2`, `0x437a00`). Giving up (`0x437ae4`), it tells its officer
it's done with "AI Done" (`0x637f60`, its flag 0), drops its target and
walk and ends, its `Done Action` not run.

The 5 without a model are polygons: Mission 16's four gas clouds, each
with a tricorder `Scan` ("Gas in Area") and a `Medical Scan` ("Dead
Borg"), and Mission 10's `Holocontrol activate poly`, whose list is
empty: it's the `Hot Spot` of the holo control panel's list. What's
under the pointer is picked by the pictures drawn: the program gathers
the drawn pictures of the parts there (`0x5c01bf`) and goes through
them from the one drawn last, at the pointer and then the 8 pixels
round it, in the order of its table at `0x649ac0` (here, up, left,
right, then the corners and down); first for a character or a part
with a process list (`0x5cb520`), then for any part (`0x5cb4b0`). A
picture is there by its strip's bounds (`0x4834d0`) and then the
image's own test of that pixel (taken as its not being see-through
*(inferred)*). One whose list names a
`Hot Spot` is kept only with the pointer in that part's shape
(`0x5c0396`, `0x53c620`), so the panel is used by its polygon beside
it, as is Mission 10's last panel by its own. A process with `Execute if
Hovering` runs with nothing clicked: as the pointer's over its part, the
one for the chosen item, or else the one to `Use`, is started only if
it's flagged so (`0x43cd10`, `0x43d020`); the gas clouds' scans, and
the carpets' in them, which carry the same two, are. A touching trigger's `Triggered by`
lists whom it answers to (`Enemy,Player` on 111 `CAnyTouchingOvalTriggerAI`;
the stasis field's `CEveryTouchingOvalTriggerAI`).

A part's `Default Death Type` names its death behaviours, `Death
Behaviors/<type>.txt` (`Klingon` for 540 parts, `Borg` 206): the
sequences played and actions run as it's killed. A Klingon's give its
body a process for the Teleportation Brig Controller, and set its
categories (`CSetCategoryAction` `Dead Bodies`, `CClearCategoryAction`
`Enemy`). Its `Category` is a list (`Electronic Equipment,Enemy`); a
`CDoOnAllWithinRadiusAction`'s `Who To Affect` picks by it, and each
category's `MiniMap Color` (`Categories/`) colours it.

The other triggers:

- **Anything touching** (`CAnyTouchingOvalTriggerAI`, 116;
  `CAnyTouchingPolygonTriggerAI`, 21): its `Enter Action` once anything
  of its `Triggered by` is in it, after `Enter Action Delay`, its `Exit
  Action` once nothing is, after `Exit Action Delay` (0.5): the doors'
  `COpenDoorAction` and `CCloseDoorAction` (`Door Name` `$trigger`).
- **The team touching** (`CTeamTouchingPolygonTriggerAI`, 3): its
  `Action`, setting objectives.
- **Colliding** (`CollideTriggerAI`, 47): its `Action` as one of those it
  answers to runs into the part, its movement meeting the part's outline
  (`Triggered By Players`, `Enemies`, `Anything`, `Projectiles`; the
  part's AIs told of the collision, slot `0x7c`, `0x412c40`). A move
  tells of it only when it's stopped: one that `Tries To Collide`, or a
  thrown thing, swept along its step, the nearest part in the way that
  doesn't let it through is told, and the mover too (`0x4effe0`,
  `0x4ef720`, the part's slot `0xf0`, `0x494a60`); what lets it through
  is told otherwise, which this AI passes over (`0x412c4b`). The
  planner's sweeps tell nothing. So it acts on every step that's
  stopped, and the team, whose moves don't collide, never sets one off
  walking. The first time, or once `Disallow Retrigger` seconds have passed since it last
  ran (`Last Trigger Time`); within them, its `Action for Failed
  Retrigger`, which is empty in all 33 that have one. 41 of the 47 are
  on collideable polygons, force fields' edges; 3 on Romulan guards.
- **Passing through** (`CPassThroughTriggerAI`, 6): its `Action`. A
  collideable part with one lets what runs into it through, and is only
  touched: its AIs are asked whether it lets the mover through
  (`0x4ef966`, `0x492e40`), and that one says yes (`0x43a640`), where a
  `CollideTriggerAI` and the touching triggers say no (`0x43d0f0`).
  With `Triggered By Anything`, a thrown thing crossing it too, the
  instigator; Mission 01's and 08's check it's of `Grenades` (the
  grenade model's `Default Entity` `Category`) and make a bouncer
  polygon active for half a second.
- **Triggered By Enemies** on 66 touching triggers.

A touching trigger has one in it at a time (`0x417670`): each update
it takes, of those it answers to in its shape, the last found
(`0x4162f0`, `0x417840`). Its `Enter Action` runs as it goes from empty
to someone, them its instigator, and its `Exit Action` as it empties,
the one it held its instigator; a second coming in, or one of two
leaving, runs neither. Its `Repeat Action` runs as someone's first in
and every `Repeat Every` after while anyone is. One put where they are
fewer than 4 updates ago (a character's `Updates Since Relocate`,
counted up each update while it's active, `0x4965a4`, and set to 0 as
the team's relocated, `0x4ca596`) doesn't set it off (`0x417753`): it's
held all the same, so the trigger doesn't go till it's empty again. In
the maps nearly every character starts at 0 (1,904 of them), so one
standing in a touching trigger as the map starts doesn't set it off.

**Which is found first.** The layer keeps its parts in a grid of
64-pixel cells (`0x569f00`), each cell a list of the parts whose bounds
reach into it. A character's bounds are every one of its model's
sequences' bounds (a `CSequence`'s own four numbers) joined, about
where it stands, lifted by its `Rendering Height` but for sequences on
the ground, a shadow's cast down and left (`0x4928bc`); the map's edges
hold the cells. A part's put into its cells as it comes onto the map,
the map's own parts first and the team after them; whenever its cells
change, it's taken out of each (the lists closing up, `0x5698b0`) and
put at the end of each new one (`0x569a20`). The search of an area
(`0x56a450`), the trigger's bounds for a trigger, goes down its rows of
cells, along each, and through each cell's list in order, finding each
part once. So of two in a trigger, the one whose cells start in a
higher row is found first, then the one further left, then the one that
came into its cells sooner. A touching trigger holds the last found; an
anything-touching one's instigator is the first; an every-touching
one's actions go in the order found (`0x4445f7`).

Whom a trigger answers to (`0x417f10` for the touching ones, `0x562ee0`
for colliding and passing through): its `Triggered By Name`, the whole
name in any case; then, with `Trigge Must Have HP` (46 triggers), not
one with no health left; then `Anything`, then `Players` and `Enemies`
by the part's flags, then
`Projectiles`: anything with a `CShotAI` among its AIs or its model's
(`0x417fb3`). Only an energy weapon's shot has one (`0x5c95d0`, from
`CShootEnergyWeaponAction`); a thrown thing's AIs are its
`CThrowGravityAI` (a `CGravityParticleAI`) and a `CIgnoreParentAI`, so
it's answered to only by a trigger `Triggered By Anything`. A touching
trigger looks at every `Active` entity in its oval or polygon
(`0x417670`, `0x4f1d30`), so a thrown thing among them, flying or
lying. No touching trigger in the maps is `Triggered By Anything`, and
the one `Triggered By Projectiles` (Mission 15's Borg beamer) answers to
the officers too. That one starts inactive and nothing in the mission
makes it active (no action names it, and the radius actions reach only
`Enemy`), so in the game as it was sold it never goes. The energy weapons' shot is a `CPhaserShot`, a bolt
whose head goes on from the muzzle along its way each frame, up to its
range, meeting what's in its way as it goes (`0x535c00`).

**Doors** (`CDoorAI`, 237 parts): `Is Locked` (12), and actions run
before and after they open and close (`Before Open`, `After Opened`,
`Before Closed`, `After Closed`: some relocate the team). A door's model
has `Closed`, `Opening`, `Open` and `Closing` sequences, and its
`Activate Sound` and `Close Sound`. `CLockDoorAction` and
`CUnlockDoorAction` lock and unlock them. A door doesn't open by itself:
its anything-touching trigger opens it. Its `Triggered By Players` and
`Triggered By Enemies` are for the ways walkers plan: asked whether it's in the way of one planning
(`0x48e070`, the walker marked so by its path collide checker,
`0x438cb0`), a door that isn't locked lets players or enemies by as
they say, as it'll open for them; locked, it's in everyone's way, and
in the way of sight always. Opening, a door stays `Collideable` till it's
all the way open: as it reaches Open it plays that, is made not
collideable, and runs its After Opened (`0x48e460`); as it starts
closing it's collideable again at once (`0x48e353`).

### The enemies

A character with hit points and a `CGoToAI` of its own, but no
`CBorgAI`, goes to its `Destination` once active and runs its `Done
action` there, then does nothing more; it can be shot as an enemy can.
Only Mission 17's Vulcan leader is one: he beams in with the ending's
camera script, walks to his spot and says his first line, about 4
seconds after the beam-in starts in the footage *seen*, 4.5 in Reluva
(every part's
activities run alike, so his AI runs as it would under a `CBorgAI`
*(inferred)*). Mission 09's troop transport has one too, but no hit
points, and isn't.

A character with a `CBorgAI` (the enemies' AI, whatever their race) is a
state machine: `Patrol`, `Alert`, `Attack`, `Pursue`, `Investigate`,
`Stun`, `Dead`, `Retreat` and others, each a state object
(`CBorgStatePatrol`...) holding a tree of small AIs, its `Start Action`
and `End Action`, and `Current State` the one it starts in (`Patrol`).

- **The game's steps:** each frame, the time since the last (at most
  1/6 second) is run in steps of at most 1/30 second, a remainder under
  1/90 kept for the next (`0x4d5410`, the three set at `0x4f4b6a`), then
  the frame's drawn; the camera's scrolling and the zoom take a step
  each frame drawn (`0x4f73e2`, `0x5bfe20`, `0x4f6f00`), so as many a
  second as the machine draws.
- **Sight** (the AI's `Targeting`, a `CBorgSetClosestTarget`, holding
  its fields in all 773 enemies' AIs in the maps; the cone's read from
  the targeting object at the AI's `+0xa0`, the distance kept at
  `+0xac`, `0x435360`): `Max Distance`
  (300 unless it says, `0x5dd316`; 375 in the Romulan's model, 430 in
  Mission 01), `Vision Cone` (125 degrees) and `Valid Targets`
  (`Player,Team Member`). Its target is the nearest of its Valid Targets
  nearer than Max Distance and within half the cone either side of its
  facing, a cone of 0 or of 360 degrees or more seeing all round. The
  class has a finder of its own (its vtable `0x616f48`, slot 20,
  `0x4259d0`, where its parent's `0x62f6f8` has `0x5dd690` and
  `0x4fe710`): it measures on the ground, the distance up and down the
  view times 1.403 (`0x616fb8`, `0x425b30`) and the angle with it over
  0.712766 (`0x4fd820` given `0x3f3677d4`, `0x425b78`), as the vision
  cone's drawn, so it sees 300 across but only 214 up or down the view.
  The parent's measures on the view itself. The finding has no test of sight past what
  stands between, but the states test their target with one
  (`0x434e90`, from Got a Target, `0x42e260`, and the others): the line
  from the enemy to the target swept as a noise's is (`0x497d40`).
- **The patrol's AIs:** `CSeriesAI` (its `AIs` one after another),
  `CLimitedTimeAI` (`What To Do` for `Max Time`), `CIdleAI` (its `Idle
  Behavior`'s `Num Seconds`), `CPatrolPathAI` and `CFollowPathAI` (below),
  `CScanAreaAI`
  (turning from `Starting Angle` to `Ending Angle`, degrees, at `Turning
  Speed`), `CGoForwardAI`, `CGoHomeAI`, `CRandomWaitAI`, the area
  patrols (below) and others.
- **A place** (`CGoToAI`, vtable `0x61ce80`): each time it begins
  (`0x4d7e90`), its `Starting Action` runs on its next update, its own
  `AI Instigator` and `AI Trigger` or, where they're empty, the enemy
  as both (`0x4d7ef0`, by `0x410340`). It then walks to its
  `Destination` and `Offset` as an officer's does (`0x4d8350`), and its
  `Done action` runs there. Mission 15's borg starter, given a
  `CBorgAI` from Engineering, plays the Borg's movie on Deck 09 by one.
- **An area** (`CPatrolAreaAI`, 198 in the maps, vtable `0x627e08`; and
  `CPatrolAnAreaAI`, 64, about its `HomePos`): walking to a point a
  random distance up to its `Radius` from where it stands, at a random
  angle, its up and down times 0.712766 (`0x616fbc`, `0x531890`), at its
  `Moving`'s `Play Ratio`; there, another, never done (`0x5317e0`). A
  point it can't walk to is tried again, up to five times, then a second
  later (`0x531977`). That's what the move's start says of it
  (`0x4493a0`), here a way found by the waypoints *(inferred)*. Mission
  02's Captain Jurai, given his AI in his cell, turns on it till he sees
  the scientist.
- **Alert:** `CTurnToTargetAlertAI` for `Alert Time` (2 s), its `Start
  Action` relaying to the mission's voices (`Attack Voice Relay`).
- **Attack:** `CStarTrekStandGroundAttackAI`, shooting with
  `CShootWeaponBehavior`, aiming at the target.
- **A path** (`CPatrolPathAI`, 309 in the maps, vtable `0x627fe8`, and
  `CFollowPathAI`, `0x628080`, the same but for its defaults: `Order` Go
  To End, where the other's is Back and forth, and an `End of path
  action` of its own, `0x55ced0`): along the corners of the polygon
  named `Path Poly`, made absolute by its part's place, at its `Moving`'s
  `Play Ratio`, routed by the waypoints. The polygons close on their
  first corner again, and the last is never walked to, nor the one before
  it with `Ignore last point` (`0x532e39`). Begun, it makes for the corner
  nearest the enemy, the last left out and a closing one not counted
  (`0x532d20`, `0x53c9e0`). There, within 10 (`0x532ceb`), it goes on
  by its `Order` (`0x532e20`): Go To End to the last and ends;
  Back and forth down to the first, ends and turns to Forth and back;
  that up to the last, ends and turns back; `Loop` round, ending each
  time it's back at the first; `Random` to another of them, the first of
  five tries with a clear way (`0x497cc0`), never ending. Its move
  stopped short, it tries again half a second on. At each end it runs
  its `End of path action`, its `AI Instigator` and `AI Trigger` (each
  the enemy if blank) its instigator and trigger (`0x53301a`). It's
  never done of itself: a series goes on to its next AI when told so,
  the end's action a `CSendAIDoneMessage` to `$Trigger`, the enemy.
- **Back on patrol** (`0x429400`): the state's `Start Action`, then its
  `Patrol AI` begun again (`0x42942a`): a `CSeriesAI` at the AI it was on,
  from its first only past its last or with `Restart Series Next Begin`
  (`0x55c9c0`), that AI begun again; a path at the corner nearest where
  the enemy stands, not the one it was making for.
- **Going home to recharge** (`0x4297d0`): Patrol's `Time to Patrol`
  (20 to 50 for Mission 13's Borg, -1 for good for most) is copied into
  its `How long have Patrolled` as the state begins (`0x42944d`), which
  counts it down, despite its name, to 0 (`0x429813`). Then it walks to
  a spot 38 (`0x617320`) before where it began, the way it began facing
  (the AI's `Start Position`, the part's `Start FacingAngle`), steps
  onto its start, turns as it began, and goes to Recharge, state 1
  (`0x429aa7`); its patrol isn't run meanwhile. With no way to either
  spot it patrols on and tries again a second later (`0x429932`); and
  likewise when the walk fails on the way (`0x429982`): the flag it
  tests is the move's `Failed Last Path` (`+0x68` bit `0x40`,
  `0x448c75`). Put back by something it meets, the move isn't failed:
  further than 4 from where it's going (16 squared, `0x449f37`) it finds
  a way again from where it stands, and only finding none sets the flag
  (`0x449f4a`, `0x449f64`); it's set too when no way's found as the move
  begins, or the move's stopped (`0x449635`, `0x4492ff`). Mission 13's
  Borg by the force field at 1575, 408, its last step home catching the
  panel beside its alcove, goes round it and in, as the recording shows
  it back in its alcove at 0:48. A map's `Start
  Position` is 0, 0: `CBorgAI`'s begin sets it (`0x4347b1`) to the
  middle of the part's shape, its model's `Bounds Poly`'s box from
  where it stands (`0x4fd4d0`), as the program takes a part's place for
  its moves: the retail save's Romulans' are 2, 11 from where they
  stand, their box -7 to 11 across and 4.6 to 17.4 down. Saved games
  with a Borg's start where it stands had them walk to before their
  alcoves and go back on patrol, never in.

The program's AI code is traced only in part: how its state changes
are made (below), its choice of a target ([The enemies](#the-enemies)'
Sight), and the Run Away rule; the rest is read from the maps. In Mission 01's 32 enemies, `Attack` is a
`CStarTrekStandGroundAttackAI` in all, `Pursue` a `CChasePursueAI` in
29; their `Target If Hit` is 1 in 30 of them; a `Damage Action` and a
`Stun State` (`Stun`) are given too.

In all the maps' 776 enemies:

- **Pursue:** a `CChasePursueAI` in 761, a `CGoToAI` in 6; the state's
  `Move Mode` `Run`.
- **Retreat:** `Retreat At Percent` of their health, 0 for 639; 134
  retreat, 48 of them by a `CGoToAI` whose `Destination` is an alarm or
  a security panel ("alarm center 5"), with a `Done action`. In Mission
  08, a Klingon reaching one sets off the alarm, and the mission's lost.
- **Stun State:** `Stun` for 628, `Attack` for 145 (the Borg's). A map
  can set an enemy's weapon to stun, its inventory item's `Weapon
  Setting` (`Stun` for 34 Borg guns). The `Stun` state's `Next State`:
  `Investigate` for 358, `Recharge` for 130.
- **The states' numbers** (`0x6379c8`): Any 0, Recharge 1, End Recharge
  2, Patrol 3, Got a Target 4, Lost a Target 5, Alert 6, Attack 7, Pursue
  8, DoSomething 9, Investigate 10, Investigate Dead Body 11, Retreat 12,
  Run Away 13, Stun 14. `Got a Target` and `Lost a Target` choose the
  next: `GotATarget`'s `Acquired a Target` (Attack), `Had a Target`
  (Investigate for 755) and `Dead Body` (Investigate Dead Body for 728,
  Patrol for 42); `LostATarget`'s `Had a Target` (Investigate for 756) and
  `Default` (Patrol for 687). The `Alert`'s `Next State` is `Got a
  Target` for 746.
- **How they choose:** the AI keeps a place to go to, and two flags: it
  has one, and it's a body's. Attacking or alerted, the target's place
  is taken (`0x429610`, `0x42a67e`); stunned, where the stun's
  instigator stands, whoever it is, the target dropped (`0x42cdd8`); a
  stun with no instigator leaves it as it is, not even stunned
  (`0x42cdd6`); a body seen, its place, and the body
  put in the AI's `Dead Bodies` (`CDeadBodyInfo`) so as not to be
  looked at again. `Got a Target` (`0x42e1d0`), with a target in its cone (`0x42e237`)
  and in sight (`0x42e260`), its reaction time past, not dead, and in its
  Valid Targets, goes to `Acquired a Target`, else `Default`; the
  reaction time is 2.5 seconds from being hit by someone other than its
  target (a `CHitTargetMessage`, `0x434617`), counted down each run
  (`0x434806`); without one, to `Dead Body` with
  a body's place, `Had a Target` with another, else `Default`. `Lost a
  Target` (`0x42d970`) goes to `Had a Target` with a place, else
  `Default`. Investigate goes to the place.
- **Attacking** (`0x42af70`): its target, there, not dead (its sequence
  not `Dead`, `0x4350c0`) and of its Valid Targets, in its cone and in
  sight at any distance (`0x434e20`, `0x434e90`) and its reaction time
  over, or else Lost a Target; the target further than its Max Distance
  (`+0xbc`), Pursue (`0x42b069`); else its Attack AI, after the Run Away
  rule below. A target stunned is still one.
- **Pursuing** (`0x42b9a0`): the same test (`0x435120`), or else Lost a
  Target; within its Max Distance again, Attack (`0x42ba78`); else its
  Pursue AI, chasing them.
- **Going to retreat** (`0x434477`): hit, not retreating already, its
  health's whole percent at most its Retreat At Percent (0 for 639).
  Most have no Retreat AI: they stand, doing nothing (`0x43014f`).
- **Retreating** (`0x4300e0`): its Retreat AI, and nothing else, while
  its health's at most its `Retreat At Percent`; healed past it,
  Investigate. There, a `CGoToAI`'s Done action is run once, and it
  waits: it doesn't fight.
- **Seeing a target** in a calm state: on patrol, Alert (`0x4297b5`);
  investigating, looking at a body or doing something (`0x42ec80`,
  `0x42f850`, `0x430f10`), straight to Got a Target (`0x42ed60`,
  `0x42f947`, `0x4310ae`), facing them, their place taken. Doing
  something and Investigate Sounds, a noise heard does the same, its
  place the noise's.
- **Hit** (`0x4343db`): one whose `Target If Hit` is set, hit while it
  isn't attacking, turns to whoever hit it, takes where they are as its
  place (`0x4352a0`) and goes to Investigate (`0x434432`).
- **Bodies** are seen on patrol and alerted (`0x4295db`, `0x42a550`):
  a candidate its targeting turns up, in its sight and reach, that's a
  dead walker or not a target, of the game's dead bodies' category,
  and not in its list.
- **Running away** (`0x4306e0`): its `CRunAwayRetreatAI` is given a
  quarter of its weapon's range (`State/Weapon Dist`, `0x617400`), and
  goes to a spot 0.83 to 1.2 times that from its target, within 45
  degrees of straight away from them, on the ground unforeshortened;
  with no way there, anywhere round them, and with none, tries again a
  second on (`0x5530f0`, `0x5531a0`).
- **Recharging** (`0x427e70`): its Recharge AI each frame, for its `Time
  To Recharge` (none: for good), then End Recharge; `Current Recharge
  Time` is what's left of it, set from the Time To Recharge as it begins
  (`0x427e5a`). A
  `CRechargeHealthAI` takes its `Hit Points` a second off the damage
  taken, to none (`0x43c610`); it's never done of itself. It looks for
  no one, as Patrol does (`0x4296ae`, `0x4297b5`): only a
  `CDamagedMessage`, `CInvestigateMessage` or `CGotoHereMessage` stirs
  it (`0x427f00`). So the team walks past a Borg in its alcove, as the
  Mission 13 recording's Thatcher does.
- **Their actions:** Start and End Actions on every state: the Alert's
  relay to a voice (307), the Stun's (184 and 265), the Investigate Dead
  Body's relay, mostly to an alarm (254), the Attack's (300 or so).
- **Transitions** (`Transitions`, a `CBorgTransitionHolder`; 215 enemies
  have some): each a `Trigger` (`Every Time`, `First Time`, `Once Per New
  Target`), `From State` and `To State` (`Any` for either), and an
  `Action`, mostly relays: `Once Per New Target`, Any to Attack, on 154.
- **A change of state** (`0x4347d0`): asked for, it's made as the AI
  next runs: the state left's exit (its `End Action`), then each
  transition from it to the new one not done (`0x426550`), then the new
  state's entry (its `Start Action`), the new one keeping the old as its
  `Last State`. The states' actions are run with the enemy as both
  `$Trigger` and instigator (`0x42b8da`, `0x426978`); a transition's
  with its target as instigator, or the enemy itself without one
  (`0x426561`, `0x4265cf`). A transition `Every Time` fires each time; one `First
  Time` or `Once Per New Target` is done once fired, the second made
  ready again whenever the enemy's target changes (`0x4352d9`). Every
  matching transition fires, in their order.
- **Valid Targets:** `Player,Team Member` for 350, `Player` for 263,
  none for 84 (prisoners and scientists), `Enemy` for some Klingons.
  `CBorgSetTargetTypeAction` (504) changes them.
- **Run Away If Too Close** (757): with its target within a twentieth of
  its weapon's range, it runs away (state 13) for three seconds
  (`0x42b084`), by a `CRunAwayRetreatAI`; else, its energy weapon short
  of a shot's energy for more than a quarter of a second, it runs away
  that long, a second at most (`0x42b0e2`, `0x42aee0`): the time its
  Energy Use less its energy takes at its Energy Recharge.
- **Recharge:** 80 start in it; its `Recharge AI` (a `CSeriesAI`, a
  `CGotoRadiusAI`, a `CRechargeHealthAI` giving back `Hit Points`) and
  `Time To Recharge` (-1 for 521, 2.5 for 130); `End Recharge`'s AI, a
  `CGoForwardAI` (624) or `CActionAI`.
- **Inactive:** a `CBorgStateInactive` on every enemy; its own `Current
  State` the phase it starts in (`Shutting Down`), its
  `PlaySequenceBehavior` a sequence (`shutdown` for 85, `Idle` for 583).
  An AI deactivated (`CSendDeactivateAIMessage`, 15 in Missions 07 and
  16, `$Trigger`: Borg shut down) goes to it and plays it; activated
  (`CActivateAIMessage`), it plays it again and goes back to its `Last
  State` (`0x42c410`, `0x42c4b0`). One enemy starts in it.
- **DoSomething:** 17 start in it, its `DoSomething AI` a
  `CRepeatTimerTriggerAI` running its `Action` every while.
- **Others of its Valid Targets:** a few enemies' `Valid Targets` name
  `Enemy`: Mission 01's trapped Klingons (themselves `Electronic
  Equipment`, freed to fight the Romulans) and two Borg in Mission 06.
- **Shots:** the program's weapons draw no random numbers
  (`CShootEnergyWeaponAction`'s code, about `0x5f66d6`, never calls its
  `0x54c120`): a shot doesn't miss by chance.
- **Investigate Dead Body:** a `CChaseInvestigateAI` (737), to the body.
  A body is a part of category `Dead Bodies`: a Klingon's death
  behaviours make it one.
- **`CSetPatrolAIAction`** gives an enemy a new `Patrol AI`.

They tell one another, by actions:

- **`CSendInvestigateHereMessageAction`** (1,029 in the maps): its
  `Target` is sent to look where the action's instigator is: the message
  is made from it (`0x578060`) and sent to the target, which hands it to
  its AIs as they are then and to its children (`0x4fdb80`, its vtable's
  `+0xe0`): one without an AI yet doesn't keep it (Mission 02's `look
  over here`, sent to Jurai before his CBorgAI is added).
- **`CSendInvestigateTargetMessageAction`** (213): its `Target` is given
  the instigator as a target (`0x578b70`).
- **`CDoOnAllWithinRadiusAction`** (719; a `CDoOnAllInsideAction`,
  run by `0x575830`): its `Start Action`, then its `Touching Action` for
  each active part of `Who To Affect`'s categories (`Enemy`, `Dead
  Bodies`; `0x5758f2`), the dead as well as the living, about its
  `Target Entity` (`$Trigger` or `$Instigator` mostly) within an oval
  `Radius` across and `Radius` times `Y To X Ratio` up and down
  (`0x576750`, `0x5767d0`), named its `Name Filter` (`Who To
  Affect/Name Filter`) in full in any case (`0x575800`: `borg` is the
  Borg named `borg`, not `borg 2`), but not `Who To Ignore`; each its
  `$Instigator`. Then its `Done Action`. In the alert and
  attack states' Start Actions and the Damage Actions, it calls the
  others near to look (`Touching Action` a
  `CSendInvestigateHereMessageAction` to `$Trigger`) or adds an effect
  to them (`CAddEffectAction`, 330): a transporter's (`CStarTrekTransporterEffectBehavior`,
  `Warp Time` 1.75, `Delete When Finished`), beaming them out, with the
  race's `Warp Sound`.
- **`CDoOnAllTouchingPolygonAction`** (25; the other
  `CDoOnAllInsideAction`): the same for those standing in its `Target
  Entity`'s polygon, its middle the place it's about *(inferred)*.
  Mission 18's lava is one, a `CTouchingPolygonTriggerAI`'s `Repeat
  Action` each half second: 15 to officers in it, 25 to enemies.
- **`CExecuteActionOnTeamAction`** (24; `0x57b150`): its `Action` once
  for each on the team, each its `$Instigator` (passed to the action's
  execute, slot 20, through `0x410500`); tried, it fails. Mission 18's
  skill checkers ask each officer, by a `COrAction` of
  `CCheckForInventoryItemAction`s, for Computer Systems, the serum or a
  Psychic Rack, and turn off the relay that ends the mission failed
  ("Your team lost Comp No Serum") if anyone has one; without it, the
  relay was never turned off, and a camera's nanites ended the mission.
- **`CExecuteActionOnTarget`** (25; `0x43f450` through `0x410ee0`): its
  `Action` for each its `Target` names, that one its `$Instigator`, as
  its uses need: a serum used up by the officer a camera caught
  *(inferred)*.
- **`COrAction`** (3; a `CMultipleActionsAction`, `0x4c3b50`): tried,
  each of its actions in turn, passing if any does; with `Early Exit`,
  none after the first that does. Run, each of them.
- **`CSucceedAction`** (48; `0x4c3ea0`): its `Action`, if any; tried, it
  passes.
- **`CCloneAction`** (56; a `CCreateLayerPartAction`, `0x4c5050`): a copy
  of the part its `Source Name` names, named `New Name`, at each place
  its `New Location` names (`$Instigator`, or parts, through
  `0x410ee0`), its AIs running as a made part's; a character's copy is
  an enemy by the same `CBorgAI` (Mission 09's guards at the stairs).
  Every part copied in the maps is inactive, kept to be copied; the copy
  is active *(inferred: Mission 18's pod infection area's copy is
  deleted 12 seconds after, never activated)*. `Random Location Delta`
  moves it by chance (`0x4c5147`), and `Copy Height` and `Warp Behavior`
  are read; all are 0 or empty in every use, and Reluva leaves them.
  Mission 18 copies a burst of `Teleporter Warp Particles` over an
  officer a camera's nanites catch, and over the temple's nine Vulcans
  as the mission ends.
- **`CPainAction`** (`0x4cc4a0`, its execute `0x4cc4d0`): its `Sound`,
  then its `Target` hurt by its `Hit Points` of its `Damage Type`, for
  the instigator, by the character's own hurt (its vtable's `+0x174`).
  Mission 02's Captain Jurai's Attack state starts with one, a second
  late, of 12,000 on the brig's scientist (`Cur Damage` -9999, so no shot
  kills him).
- **Others' characters as targets:** an enemy's `Valid Targets` can name
  a category no enemy has, as Jurai's names `Decoy`, the scientist's: a
  character standing of it, seen as an officer is, is gone after and
  shot as one *(inferred)*. Given a `CBorgAI` by a `CAddAIAction` (as
  Jurai's, by `Shoot scientist`), a character is an enemy from then; one
  given it while a camera script holds the actors isn't held by it
  *(inferred: the pause message goes only to those there as it starts,
  `0x478246`)*.

### Fighting

- **Weapons** are item definitions (`Inventory/Item Definitions`, the
  enemies' in its folders, `Enemy Weapons/Vulcan Phaser`): `Weapon
  Damage`, `Reuse Delay` (seconds), `Item Range` (pixels), `Max Shoot
  Angle` (degrees), `Discharge Action` (`CShootEnergyWeaponAction` for
  phasers and disruptors, `CShootProjectileWeaponAction` for the sniper
  rifles, `CStrikeTargetAction` for a Targ's jaws and the neural
  disrupter, `CThrowProjectileWeaponAction` for grenades, none for
  mines), `Discharge Sequence` (`Shoot1`), `Shot Sound`, `Shot Flash`
  and `Hit Flash` (models: `Enemy Shots/Enemy Shot Flashes/Phaser
  Flash`, one direction, `Idle` at 15 a second), `Shot Duration`,
  `Stun Duration`, and its `Default Inventory Item`'s `Weapon Setting`
  (`Kill`, or `Stun`). The Phaser: 25 damage, every 0.35 s, 375 pixels;
  the Romulan Disruptor: 30, every 0.75 s, 375.
- **Who has what:** a map's part's `Inventory`, its `Inventory List`'s
  items' `Definition Index` (30 of Mission 01's 32 enemies have a
  weapon); a model's `Default Entity` has one too; the officers have the
  roster's. A `CRemoveInventoryAction` takes all its `Target` carries,
  a `CRemoveInventoryItemAction` what's of its `Inventory Definition`:
  Mission 13's six captives' spawn points take theirs, then give them
  what the mission means them to have (Sheila Thatcher a Hypospray and
  a Medical Tricorder, as the original shows her) *(inferred)*. An item
  added, not to one they had, becomes the chosen one (`Cur Focus Index`,
  `0x4192a6`); the chosen one taken, the first is chosen (`0x4193b6`),
  and none once nothing's left (`0x4192d0`). Clicking an empty place
  chooses none, whatever's carried.
- **Health:** a model's `Hit Points` (the Romulan's 100) less a part's
  `Cur Damage` (`+0x88`), the hurt it's taken: a hurt adds to it, up to
  the Hit Points, and one whose hurt has reached them is dead and takes
  no more (`0x495220`, `0x4952a2`); dying sets it to them (`0x495419`).
  A map sets some of its own (62 characters): its dead bodies (34)
  their model's whole Hit Points (the Borg's 105, the Klingon's 95), 25
  characters a hurt to begin with (20 Romulans at 50), 2 at -9999, all
  but unhurtable, and an infected Borg at 70, past its 60, unhurtable;
  and a saved game's are as they stood; the team
  bar's `Health Bar Background` and `Foreground` at Rules.txt's `Team
  Health Offset` (54, 7) in each officer's slot. The characters'
  models have `Shoot1`, `Death`, `Dead` and `Throw` sequences.
- **The officers' hurts and healing:** a part keeps the hurt it's taken
  (`+0x88`), a hurt adding to it (`0x495220`), healing taking it off down
  to none (`0x4951f0`). An officer's own (`CEntityStarTrekTeamMember`'s,
  `0x4a9ab0`) first takes the difficulty's share of a hurt, 0.55 of it on
  easy and all of it on normal (`0x5c6080`, the table at `0x63cdb8`;
  above normal, more by a third of it a level, up to twice it), then
  divides it, and any healing (`0x4a99a0`), by their `Stamina` (the
  roster's, of 100) times 1.5, and a half: with the roster's 15, a hurt's
  1.38 times as much.
- **What hides what:** a model's `Bounds Poly` is its outline on the
  ground about where it stands, in floats (the Klingon wall's from 47.3,
  118.6 round to -87.1, 101.5); a part's `Collideable` and `Full Height`
  (and `Half Height`) say whether it's in the way and whether it stands
  tall enough to hide anyone *(inferred)*. Triggers turn
  `Collideable` with a `CSetCollidableAction` (12 in Mission 01).
- **Shooting by a process:** an officer given a gun's process, or the
  enemy the Psychic Rack's taken over, shoots by its `CShootWeaponAI`
  (`0x5600a0`, by states). Its range isn't looked at: the process was
  given only in reach (`0x5c6cd2`), and after that it shoots however
  far off the target goes. Each shot it waits for the weapon to be
  ready (`0x55fd80`, the weapon's own test), turns to the target, then
  tries the line from where it stands to its muzzle (`0x4ef660` at
  `0x5603fc`): the muzzle the last fired weapon's offset (`+0x170`, set
  by `CShootEnergyWeaponAction`, `0x5c9622`), turned the way it faces,
  its across part times 0.7128 (`0x4a65f0`); the line asks for parts
  Active, Collideable and Full Height of the Enemy or Player categories,
  not the shooter (`0x4ef771`, `0x4f5c94`, `0x5603b2`), so only another
  character there blocks it, never a wall, and before a first shot it's
  a point. The way to the target isn't tried: the bolt meets what's in
  it (`0x535c00`). Blocked, it lets the target go and is
  done, its `Done action` run, even with `Fire Until Dead`; clear, it
  plays its `Shoot Sequence Name` and fires, waits its `Fire Delay`,
  and with `Should Recover` plays its recovery. With `Fire Until Dead`
  it goes round again while the target's alive (`0x56016e`), else it's
  done after one shot. It turns to face the target every 0.2 seconds
  meanwhile (`0x55ffd0`).

The rest of the program's weapon code isn't traced yet: how these act
is read from the fields.

### Borg shields

141 of the maps' Borg have a `CShieldAI` (137 with `Who To Adapt` Enemy,
4 with it empty), its `Render Effect` the `Special Effects/BORG SHIELD`
model's `Hit`. Each AI of a part that's hurt can change the hurt
(`0x4952bc`, its slot `0x6c`); the shield's (`0x43de10`) keeps a level
for each damage type, `Adaptation Level List`. A hit by a type whose
definition (`Damage Types/`) is `Unavoidable damage` (Physical,
Unavoidable, the EM Pulse Grenade's and the mines') is left alone, as is
every hit on one without a Render Effect. Otherwise, below 1 the level
goes up by 0.33 if the type's the `Last Damage Type`, else 0.2, the hit
taken in full; the type becomes the last, and the level is given to
every shield of the parts its Who To Adapt names (`0x43dc40`): all the
Borg learn together. At 1 or more the hit does nothing (`0x43df19`):
the shield's Render Effect is started again (`0x510800`) and the hit
goes no further (`0x4952e2`), so no damage action, nothing else. A
phaser (`Phaser Type 2`) so gets four hits in, the fourth taking the
level to 1.19; the phaser rifle's, the disruptors' types each have
their own four; the sniper rifle, grenades and mines are Unavoidable.

### Security cameras

A `CSecurityCameraAI` (`0x55a100`, begun at `0x559fe0`) watches with a
scan of its own inside it (a `CScanAreaAI` at its `0x18`). Mission 03's
Romulus has two, a `Romulus Camera` on each `Camera Base`; Starfleet's
maps have others.

- **Its fields:** `Max Distance` (300), `Vision Arc` (radians, pi/2),
  `Valid Targets`, `Time Before Alert` (3 seconds), the actions `Saw
  Someone`, `Alert Action` and `All Clear`, and the scan's own
  `Turning Speed`, `Time Between`, `Start Out Waiting`, `CCW`, `End Turn
  Action` and `Exec Each Turn`, copied to its scan as it begins.
- **Beginning:** its scan's Starting and Ending are its model's
  sequence's `Rotational Offset` and `Rotational Range` (`0x551440`), as
  degrees from its facing, its facing first put between them
  (`0x505d70`). The Romulus Camera's: offset 0, range 2 pi.
- **A scan** (`CScanAreaAI`, begun `0x556480`, run `0x556550`) begins
  only once, unless its `Reset Each Begin`: it turns from its facing to
  Ending (Starting if CCW) at its Turning Speed in degrees a second,
  eased by half a cosine; waits Time Between; turns back; and so on,
  each end swapping. Its End Turn Action is run as a wait ends, after
  the turn back unless Exec Each Turn; the maps send their series done
  with it (`CSendAIDoneMessage`), so the scan never ends by itself.
- **Seeing:** it keeps whom it sees while they stay within half its arc
  either side of its facing and in reach (`0x55a3a0`, `0x55a3e0`), else
  takes the nearest it sees (`0x559d70`): within Max Distance, the
  distance up and down counted 1.403 times, in the arc, and nothing in
  the way by sight's line test above. Those it can see are characters
  and dead bodies its Valid Targets name (`0x5b6d3c`): the team's
  officers, an enemy only as Enemy. The line starts within its own
  base's outline, and goes out through it unstopped.
- **Its states** (`0x94`): Scanning, its scan running; seeing someone,
  its Saw Someone action, and Targeting with Time Before Alert left;
  that counting down, and at 0 its Alert Action and Alerting; losing
  them, while Targeting or Alerting, its All Clear and Scanning again,
  its scan begun again. Its actions run with the camera as instigator
  and whom it sees as trigger (`0x410500`).
- **On Romulus** the Saw Someone action fails the `Camera` objective
  ("Avoid Romulan security towers"); the recording's debriefing shows
  it done, the team having kept out of sight.
- **Its cone** is shown as an enemy's: the vision button and a click on
  the camera, the cone turning with it.

### Noise

The team's footsteps and shots make noises, which the game keeps in a
list (`CNoiseManager`, at the game's `0x334`; added at `0x5194e0`, each a
`CNoise`: where, its radius, and its time left of its age). Only the
team's: a footstep's noise is made only by one of the team's category
(the game's `+0x324`, tested at `0x518729`), and a weapon's discharge
makes its noise only if its shooter is on the team bar (`0x5c68c0`, at
`0x5f6584` and its like). The enemies' footsteps (their models have
them) and shots are silent to the others; an action's noise
(`CAddNoiseAction`, `0x5173d0`) is made by whoever runs it.

- **Footsteps** are in the officers' body models' walking sequences
  (`Walk`, `Run`, `Crouch`): their `Trigger`, an action for each of a
  direction's frames, has a `CAddFootstepAndSoundBySurfaceTypeAction` on
  two of them (frames 3 and 8 of the walk's 10) whose `Footstep Noise` is
  a `CAddFootstepNoiseAction`: `Radius` 100, `Age` 1, `Attribute`
  `Stealth`. The action plays its sound by the ground under the foot
  (`0x4c9a50`), then makes the noise (`0x518748`): its `Default Sound`,
  or one of its `Specializations` (`SyfaceTypeSoundItem`s, a `Surface
  Type` and a `Sound`), the surface being a ground texture frame's
  (`CGroundTextureFrame`'s `Surface Type`; `Surface Types/*.STY`:
  Carpet, Dirt, Generic, Grass, Hollow Metal, Metal, Stone, each with a
  `Max Distance`, 45 to 100, which the noise doesn't use). In all the
  game's 3,738 models it's `!None.ogg` with no specializations: the
  footsteps are silent, and `Sounds/PLAYER/FootstepLeft.ogg` and the
  others there are used by nothing.
- **How loud:** the Radius (`0x518100`) times the maker's attribute's
  quietening, 0.5 + 0.5 x (1 - value / 100) (`0x5e54b0`, its half from
  `0x5180be`, the 100 an attribute's whole at `0x5e5830`; 1 without the
  attribute), times Rules.txt's modifier for how they move (`0x5c9530`):
  `Crouch Noise Modifier` 0.25, `Walk Noise Modifier` 3, `Run Noise
  Modifier` 6. An officer with Stealth 30 walking: 100 x 0.85 x 3, 255
  pixels; running 510; crouching 21.
- **Shots:** a weapon's `Discharge Action` has its own `Noise Radius`
  and `Time` (the Phaser's 250 for 1 s; 14 weapons have 250), with the
  shot's `Forward Position`, `Lateral Position` and `Height`, and its
  beam's `Outside Color` and `Middle Color`.
- **Beams:** a `CShootEnergyWeaponAction` (`0x5f6ec0`, `0x5c95d0`) makes
  a `CPhaserShot`, a `CEntityAnimatedLine`. It copies the action's
  colours, takes the weapon's Shot Duration as its time (`+0x138` to
  `+0xf0`, `0x536120`), its way (`0x536180`) and its muzzle as both its
  tail (`+0x104`) and head (`+0x10c`, `0x5361a0`). The muzzle is on the
  ground, the shooter's place and the weapon's Forward and Lateral
  Position turned the way they face, the across shortened to 0.7128
  (`0x4a7ce0`, `0x4a7e2a`); the shot is drawn the weapon's `Height` up
  (its Rendering Height, `0x5c9879`). Its way is toward the shooter's
  `Debug/Current Target` (`+0x10`, `0x4fcbf3`) where one's set, or else
  their `Targeting Point` (`+0x14`, `0x5f6f84`), that point taken
  `Height` lower on the ground (`0x5c9675`): drawn, the one as high on
  the target as the muzzle, the other down to the point itself. An
  officer's gun clicked on a character sets both, the character the
  Current Target (`0x43d1ab`, `0x5c78a0`); a click on a place sets the
  point with none. An enemy's `CShootWeaponBehavior` sets none and aims
  200 ahead the way it faces (`0x561bea`, `0x561c42`, `0x61b924`); its
  hit and the CStunMessage set its Current Target to whoever hit it
  (`0x4342bc`) till Got a Target clears it (`0x42ecb8`). Each update
  (`0x535c00`) its head goes on at 1500 a second (`0x6283cc`) while it's
  growing (`+0xec`), its length (`+0x114`) with it, till that reaches its
  furthest (`+0x118`, `0x5c98a5`: the weapon's slot `0xa4`, an energy
  weapon's `Item Range`, a quarter more while it's enhanced, `0x5cdf00`)
  or it meets someone, where its head stops
  (`0x535e5c`); when its time's out it stops growing and its tail
  (`+0xed`) follows as fast; at no length it's deleted (`0x535d4d`),
  with the two sprites it keeps at its ends (`0x5361e0`): its `Starting
  Flash`, the weapon's Shot Flash (`+0x5c`), on its tail (`+0x120`),
  shown from the start, and its `Ending Flash`, the Hit Flash
  (`+0x11c`), on its head (`+0x124`), hidden till its head meets
  someone (`0x535e6e`); each faces as the shooter does, 2 below its end,
  and goes round its frames (`0x535fd2`). A
  `CEntityAnimatedLine` (`0x499b3e`) has its `Outside Color` and `Middle Color` (the line's
  own (205, 20, 25) without them, `0x499b66`), and is drawn as three lines
  (`0x499470`), the middle from `Start` to `End` in the Middle Color, and
  one each side of it, by its `PerpenNormal`, in the Outside Color. The
  Phaser's (255, 83, 0) and (255, 255, 0), the Romulan Disruptor's
  greens, the Borg gun's blues.
- **Hearing** (`0x519440`): a listener hears the newest noise it's inside,
  its distance up and down counted 1.403 times (the view's
  foreshortening), whose maker is on the same map, with nothing standing
  between: `0x497d40` sweeps the line from the listener to the noise as
  sight does (`0x4ef660`), the listener left out, and a noise behind a
  wall is passed over for an older one. There's no test of sides: any
  noise is heard. A noise is where its maker stood as it was made
  (`0x5194e0`), and one with no maker isn't heard. An enemy's AI asks it
  when its `Investigate Sounds` is 1 (23 of Mission 01's 32).
- **A bolt's noise:** a Team Member's bolt meeting something makes a
  noise of 200 for 1.5 seconds where it meets it (`0x535ef4`, made by the
  bolt's head).
- **Investigating:** the `Investigate` state's `Investigate AI`, a
  `CChaseInvestigateAI` in 30 of Mission 01's enemies: `Run To
  Investigate`, `Time To Investigate` (5), path finding on, and its own
  `Investigate AI`, a `CScanInvestigateAI` whose `AI` is a `CScanAreaAI`
  (-30 to 30 degrees). It goes through states (`Debug/State`, `0x47ea60`,
  its jump table at `0x47ee00`): chasing, walking to the place, running
  with Run To Investigate, till it's there or within `Radius to
  Investigate Point` (0 in the maps), measured with up and down counted
  1.403 times (`0x4fe320`); turning to face the place, its timer set to
  Time To Investigate (`0x47eba3`); investigating, its own Investigate
  AI run while the timer counts down (`0x47ec76`); and done, sending its
  enemy a message that it's finished (`0x47edc1`). Two more states walk
  it back and turn it to its starting facing.
- **Shown:** each noise grows to its radius over its age, by sin(time
  gone / age x pi/2), handed to the player's display of noises
  (`0x5197c0`, `0x519870`), which draws it in blue (`0x5199b1`) as four
  arcs (`0x519970`): a quarter turn each to its right and left (-45 to
  45 degrees, 135 to 225) at its radius and at 15/16 of it
  (`0x626c0c`), flattened up and down by 0.712766; each arc in its
  radius / 4 straight pieces, 10 to 25 of them (`0x4ff090`). The button box's
  sound button, and the key bound to Toggle Sound Cones (S), press it
  (`0x476c3f`); Toggle Vision Cones (V) presses the vision button
  (`0x476c01`).

The info dialog (`0x435db6`) is `Dialog Window/Background` at Rules.txt's
`Dialog Pos`, the speaker's icon at `Dialog Icon Pos`, the line from its
script in `Dialog Font` at `Dialog Text Pos`, wrapped to `Dialog Text
Width`, typed out: the mission's typed text (`+0xa0`, set afresh as a
line's shown, `0x5b4f60`) goes on 90 characters a second (`0x568d68`,
`0x568eb0`) each frame the map takes input, its time stopped or not,
but not under a window (`0x5b59a8`), and what's typed so far is drawn,
wrapped as it stands (`0x436079`). A recording shows it so, about 80 a
second (Mission 17 at 1051.8–1055.2). Its voice-over plays with the options' voice-overs on; it's shown
while that plays, or, with them off, for the voice-over's length
(`0x4362f1`), and a quarter of a second more (`0x5c9eb9`; a recording
shows about half a second after the voice is heard to end, the
voice-overs' own silent ends being 0.05 to 0.15 seconds); a line of
plain text, such as "You need a%s %s Officer to do use that.", has 2.5
seconds added to what's left (`0x5c9e37`). The time doesn't run while
the voice-over plays or a window holds the game (the input lock,
`+0x60c`, `0x5ca120`), and at none the dialog's put away (`0x435f54`).
With time stopped by Pause Time it runs on, so a screenplay's lines go
on with time stopped ([screenplays](#screenplays-banter)).

## In Reluva

`loadMap` (`game/map.cpp`) reads a map's size, camera, minimap and song,
its ground, and its parts' models, places and polygons. `MapScreen`
(`ui/map_screen.cpp`) draws it in `Rules.txt`'s view. What the player
does to the game there (a click of the Move or Action Button, a box, a
key or a button that chooses, orders, uses or sets something) becomes a
`Command` (`game/command.h`), as the program sends its players' to the
host ([network.md](network.md#a-mission-over-the-network)), and
`MapScreen::apply` carries it out: which officer, enemy or part a click
meant is worked out there, as the host does. The camera, the zoom and
the windows stay the player's own. Alone, a command is applied as it's
made; the unit tests drive the map by commands.

- **The ground** by the program's table, a cell at a time into a kept
  picture, its values spread by the program's fractal
  (`game/ground_fractal.cpp`); the 8-bit colour's shortcut isn't there,
  as the game draws in 16-bit.
- **Polygons on the ground:** `Textured` with their texture repeated,
  `Black` black, `Shadow` halving what's under it (`0x542378`); the
  `Trans` colours, while they're active, adding 10 steps of 16-bit
  colour to their channel, red and blue of 31 and green of 63, at most
  full (`0x5429e4`, `0x53fe85`, `0x53f985`); `Warped`, water, over the
  ground each frame, warped by `game/water_warp.cpp` to the game's time,
  which goes on while it's paused or held, as the program's clock does
  (`0x5f545e`, moved on each step, `0x4d54b9`); the waypoints' and
  free-range ones aren't drawn. The textured, black and shadow ones not
  on the ground are drawn the same way, each in its place among the
  models.
- **Models:** each part's model's sequence and its layers, its first
  direction's frames in time, lifted, cut into strips and drawn back to
  front as above, those on the ground under the rest; a part's head
  over its body, in its strips; the officers by
  where they stand and their body's `Sorting Y`, uncut. Ties drawn as
  they come *(inferred)*.
- **The camera:** starting at `View Position`, kept on the map as the
  program keeps it, scrolled by the keys bound to Scroll Map Left,
  Right, Up and Down (the arrows) and by the mouse at the view's edges,
  speeding up and slowing as the program's does; the program's frames
  aren't fixed (each frame drawn takes one), and Reluva takes 30 a
  second for them, the program's longest step.
  Esc asks before going back to the main menu.

The interface (`GameHud`, `ui/game_hud.cpp`) around it, its parts at
Rules.txt's places: the team bar with each officer's slot, name, head and
health (the bar's foreground cut to what's left of it, from the
bottom, as a recording shows); each head's colour going to none and
half brightness as its officer's not chosen, and back as they are, as
the program does, kept with the officer from mission to mission (the
campaign's, so a new game's heads begin in colour, and a game loaded's
too: whether the program's saves keep them isn't traced *(inferred)*);
their field's icon over the head's corner; Hover Background over the head of the officer
the pointer's over in the view, fading in and out at 4 a second, and
Damage Background blinking a quarter second on and off from their health
going down till 2 seconds after, as the program times them, and one
of the officer's `Damage` lines said, none over another, the host's
heard by the player who joined; one of their `Select` lines as a click
on them or their slot chooses them, heard by that player alone, each
picked by the map's own random numbers, not the program's generator; the
pointer over a slot as over its officer, the Action Button there acting
on them, and the slots taking no clicks while a camera script plays; the button box's buttons as they start *(inferred)*; the
info bar raised and let down only by its open button or M (Toggle
Minimap), over its Info Bar Popup Time, back the way it came if pressed
while it moves, starting down (`0x5462c0`, `0x4dea23`, `0x4dee5a`,
`0x546046`), its minimap with the view outlined, a click on it
moving the view there *(inferred)*, and on it the officers on the map
and the parts shown of Player or Enemy, not Dead Bodies, as dots, and
the points of interest pulsing; the chosen officer's items in the inventory's places, the
places one for each type but `!None`, shown whether the officer has
any or not (`0x423621`, `0x4241a8`), left to right in the types' order,
as the program sorts them (`0x424261`, `0x424dda`): Gadget, Offensive Gadget, Primary,
Secondary, Skill, Special; Inventory Next and Prev, and the previous and next
buttons *(inferred)*, going along them as above, each place drawn as
above, the More Indicator under each icon, and the
item's name centred on Inventory Title Pos *(inferred)*; and the pause
button at the strip's right end, the mission's time on it, as the
program has them.

The mouse pointer (`ui/map_interface.cpp`) is the game's own, as the
mouse is: the Pointer over the interface and in the menus, the edges'
arrows, the Vision Cursor choosing; over the map, as the process lists
choose them above, reach measured from the officer chosen. Zoom In and
Out, held, scale the view as the program does, a step each of its
frames; the program has no rate of its own for them (its frame
counter shows 30 a second or more green and under 20 red, `0x4d57e0`),
and Reluva takes 30 a second. Zoom Reset back to its size.

A click on a part with a process for the chosen officer, one for their
chosen item first, else one to Use with nothing (carrying its Required
Item In Inventory), sends them through its Process Activity: walking to
each place, then running its actions, they the instigator and the
part `$trigger` *(inferred)*; a numbered target the first they fit at,
chosen again each second on the way; with none, or one already there
as they reach it, the step's given up without its Done Action and
their process goes on to its next, as the program's does: its
`CPlayerAI` takes the "AI Done", whatever its flag, as the order's end
and starts the next, the process let go after the last (`0x53a3e0`,
`0x53a680`, `0x5b8150`); their walk done within 4 pixels of it
*(inferred)*; one for their item from
within its Item Range, as items are ([items.md](items.md#using-one))
*(inferred)*. A
`CTricorderDialogAction`'s line is typed on the instigator's tricorder
panel, or on every officer's for an instigator who isn't one
(`0x5f13e0`). A `CCharacterDialogAction`'s is said by its Target, as
above, an enemy as anyone who isn't an officer, with no head. An item's
recording and the failure lines are said to the player who has the
officer chosen, the host passing them to the player who joined; on that
copy they're always played, never written.
`CAddAIAction` gives its parts the AI, a trigger watched from then on;
`CRemoveAIAction` takes away theirs of that class, stopping its triggers
*(inferred)*. `CAddProcessAIAction` gives the officer its `Target` names
its `Process AI` as a process of their own, what they were doing
dropped: each clicking Mission 02's turbolift door walks into the lift,
or out of it (all 32 in the maps give a `CGotoTargetsAI`, 30 of them to
`$instigator`) *(inferred)*. A `CConditionalAction` tries a
`CCheckCurSequenceAction`, whether a part `Target Name` names shows its
`Animation`, case aside, an enemy "dead" once it's down (24 ask
"closed", 15 "dead"), and a `CCheckTouchingAction`, whether its `Target`
stands in the polygon `Target Polygon` names *(inferred)*. A
`CCheckForInventoryItemAction` asks after the instigator's own items:
passed when they carry at least `Count` of `Inventory Item Definition`,
one with unlimited uses counting 1, its `Legacy Succeed` or `Legacy
Fail Action` run as it decides (`0x419b70`, `0x4190b0`). Mission 11's
gate is one: once `vision dude`, an unseen enemy at the gate, sights
the team, `gate tester`'s radius checks each officer within it for the
isolinear chip, and relays to the gatekeeper either "let you pass" or
"kill" (`0x575830`, each touched one the instigator, `0x57594b`). A
`COtherMapAction` tried passes when the map it names is open, whatever
its own action finds there: it answers whether it could send it
(`0x579f10`), and the conditional goes by that answer (`0x4114f0`).
Mission 04's Win Action checks for `did camera fire` on the academy's
map that way, so Avoid Starfleet surveillance detection ends ticked, as
the recording shows. The actions run as the gadgets need them
([items.md](items.md#in-reluva)): a radius's action picks by Who To
Affect, the officers too when it names Player or Team Member, its
$instigator in its Touching Action the one it's on and the place it's
about where they're sent to look *(inferred)*. A killed enemy's death
behaviours' actions run; an enemy's categories and Default Death Type
are its model's where the map leaves them out, Enemy without either
*(inferred)*.

The buttons (`ui/map_vision.cpp`, `ui/escape_menu.cpp`): the pause
button or Pause (Enter) stops time, the view still moved and orders
still given, till it's pressed again *(inferred)*; meanwhile the Pause
Indicator and its words at `Pause Pos`, along the view's bottom, and the
clock red, all three going brighter and darker as the program's
are. CANCEL ORDERS or
Backspace drops the chosen officers' walking, attacking, items' tasks
and processes. The vision button goes off, choosing, showing: a
click on an enemy while choosing shows its sight, or pressed on to
showing, the one watched before, if any (`0x5b6bfc`); a click on a part
without a character's AI while choosing does nothing (`0x5bfc71`).
Cycle Vision Cones (Tab, `0x5b6c90`) takes the parts in the view the
grid's search finds, Visible and Active, with a character's AI, one with
an enemy's only of the Enemy category; watches the next after the one
watched, round to the first, or with either Shift held the one before,
round to the last (the command's message carries the Shift keys,
scan codes `0x2a` and `0x36`, `0x5bf303`; `0x5b6df3`); the first if
it's none of them; with
none in the view, the sight goes off. Its sight is drawn as the
program's: blue added inside the cone as a `Trans Blue` polygon's, 40
segments to a turn, flattened, nothing while it's Inactive or stunned; each ray stops at the
first edge it meets of the outlines of what's Visible, Active,
Collideable and Half or Full Height (`0x49d5a9`, `0x49cef0`), the
characters among them by their models' Bounds Polys (a Romulan's about
18 across), all but the one watching (`0x49d5ca`); one lying stunned
has put its Collideable aside. The officers are collideable and full
height: every character's Collideable (`0x40000`) and Full Height
(`0x20000000`) of its flags are set by their defaults of 1 as it's made
(`0x4fc43e`, `0x4fc59b`, `0x548860`), and `Rules.txt` sets neither.
The options button, or Esc, opens the escape menu, holding the game
still, as the program counts it on its holds (`0x5ba9f9`): CONFIGURE the
settings over the map, RESTART MISSION, as asked, beginning the mission
again from its briefing with its start save, END GAME as asked, RESUME or
Esc back, Enter pressing the button with the focus
([menus.md](menus.md#the-programs-keys)); SAVE GAME and LOAD GAME the
save screens ([menus.md](menus.md#saved-games)).

The map's other characters face their `Facing Angle`, their shadow (their
sequence's layer, above) on the ground and their head over them, as the
officers are *(inferred)*.

The camera's scripts play as the map starts, the view panned by them and
not by the player meanwhile *(inferred)*. Only the mission's first map's
own: the mission's start puts the shown map's `Camera Script Manager` in
the game's one slot for a camera script (`0x5c38b0`, `0x5c39dd`, the slot
at `0x5c3830`), and no other map's is ever put there. Mission 10's Space
Station has a copy of the first three steps of the Planet Surface's
opening, ending in a beam-in; the footage shows them once, from the
Planet Surface's script, and nothing when the view comes back to the
station at 00:44 or 02:29. While a step of a manager with
Pause Actors plays, the officers don't walk and the enemies and the
fighting stand still *(inferred: what a character does with the
message isn't traced)*. A manager with Pause Game instead holds the
game's time as the Pause Time button does, for as long as it plays: it
calls the game's hold as it begins and its release as it ends
(`0x47822b`, `0x4780e9`; the game's `0x5beeb0` and `0x5bef00`, its
pause count), sending no pause to the characters. The clock, the
delayed actions and everything else on the map stop, "Pause Time
Activated" is shown, and the script's own pans and waits go on *seen*:
in Mission 16's footage the clock stands at 00:42:00 through Brexen's
20 seconds of speech, and the Captain's line, 3 seconds after the
mission's won, comes about 22.5 seconds after it starts. Skip In-game Movie is a
command (`Command::Kind::kSkip`), so in a network game it goes to the
host: it ends the playing manager as above, each manager's last step
marked as it's read, and clears the info line. A last step already
playing isn't begun again, nor its action run again once it has been; one
naming another map is played there at once. A step passed over that
would have beamed the team in leaves them hidden, as in the program:
only the transporter's effect, put on each as `CAddEffectToTeam` runs,
makes them Visible again (`0x5797b0`, `0x583984`), and the steps passed
over run nothing (`0x478280`). In 13 of the 15 first maps' opening
scripts with a beam-in it's the last step, which the skip runs. Mission
16's beams the team in at its first step, so a skip after it shows them;
Mission 10's Planet Surface's at its fourth, and its last step relays a
second beam-in (`Backup Beam in of Team`) that the beam-in step itself
turns off.
A step naming another map moves the script, from that step on, to that
map, opened if it isn't, which is shown (`MainMenu::moveOfficers`); a
blank one plays on the map whose action added the script, its
instigator's. In a network game both copies move it, to show its map,
the host's world bringing the script as it plays there; a joined copy
whose own maps haven't come to the step stays on the map it shows.

The triggers (`ui/map_triggers.cpp`): a part is drawn while it's visible
and active, its triggers acting while it's active *(inferred)*. A
touching trigger answers as above, to the officers and enemies, with
one in it at a time: its Enter Action as it's first entered, its Repeat
Action then and every Repeat Every while anyone's in it, its Exit
Action as it empties, and nothing for a character put there fewer than
4 updates ago. With Trigger Only Once it's done after the first that
runs, and with Auto-Flip Switch its part is then turned off. Which of
several found at once it holds is the last the grid's search finds, a
thrown thing among them: one's put in its cells as it's thrown, after
those there already, as any part coming onto the map is (`0x569a20`). Relays, repeat timers, and these actions are run: several,
random, series (each time the next), delays, info and tricorder lines
(the tricorder's in the info dialog), relays, activating, deactivating,
showing, hiding, deleting and destroying parts by name, sounds, checks
whether a part's there (other checks fail), the team beaming in, and
camera scripts *(inferred)*. Names compare without regard to case
*(inferred)*. The team beams in or out, fading as their warp says and
under its noise ([items.md](items.md#in-reluva)), and the `Transporter
Overlay`'s sparkle over them *(inferred)*. A line
stays a quarter of a second after its voice-over, as the program's, and
2.5 seconds without one, as its lines of plain text *(inferred)*, typed
out 90 characters a second as the program's, the typing held under a
window over the map. Every window over the map (its own, the escape
menu, the objectives, the End Game Menu, and those the main menu opens
over it, the settings, keyboard, sound, save and load) holds the game
and its time, the mission's other maps too, with Pause Time and the
red clock shown, as the program's holds do. While
the scripts play the view's scrolled and the clicks taken, as the
game's update stops neither but for an in-game movie (`0x5bff1a`,
`0x5c0139`), a script's pan setting the view after them. Without
scripts, the view starts on the team.

The team, the team selection's or, without one, the officers the mission
says start, at the spawn points as the program chooses them, each
running its point's Spawn Action.
Each is drawn from their body, its shadow and their head,
standing (`Idle`, by the time) or walking, in front of and behind the
map's models as they stand; the one chosen has the selection's marker
(`Interface/Selection`) under them, their slots lit. A click on an
officer, or their slot on the team bar, chooses them alone, with Shift
adds them or takes them away. The slot goes by the number keys' rule
(`0x5e1c90`, `0x5c6790`, with its view flag): a click on the one chosen
alone, without Ctrl, moves the view to them (`0x5c6806`), so a double
click chooses them and shows them; one on another map is chosen and
the view set to their map at their place (`0x5c6410`, `0x5bdfa0`),
with Shift nothing (`0x5c6853`). A
slot takes no clicks while a camera script plays (`0x5c3820`,
`0x5e23c8`). The pointer over a slot is over that officer for the
cursor: the bar sends them as the player's officer under it
(`0x5e20b0`, `0x5c1b70`, `0x481f60`), and the cursor's asked at their
place on the map (`0x5bf4da`), the chosen item's over them. The Action
Button on a slot acts as on them on the map, with someone chosen
(`0x5e1f80`, `0x482010`, `0x5c6640`): the chosen item used on them, a
hypospray healing them, without choosing them (a recording, Mission 15
at 1325); the Move Button there chooses (`0x5e1c90`, `0x5c6790`). A
box dragged on the map with the Move Button chooses those in it, or if
none, leaves those chosen as it began; with Shift, adds them to those;
with Ctrl, flips each of them, those chosen as it began taken away and
the others added (`0x5c0706` keeps who's chosen as it begins;
`0x5c07e7`, `0x5c0962`, `0x5c0a61`). Those in it are the team the box
touches: the grid's search (`0x5c087f`, `0x56a450`, `0x569f00`) takes a
part whose sequences' bounds and then whose drawn figure overlap it
(`0x56a2bd`, `0x56a324`), a character's figure its current frames'
pictures, body and head, not those on the ground, raised by its
Rendering Height (`0x492640`, `0x49287d`, `0x492712`). Reluva takes the
figure as its clicks do, 12 either side and from 20 above where they
stand to 24 below *(inferred)*; Select
Entire Team's key (A) and the select-all button choose everyone. The
mouse's buttons go by the options' Control Scheme (`0x5bec60`): normally
the left is the Move Button and the right the Action Button, reversed
the other way round, the middle the third; each goes to what's bound
to it (`0x52ee50`). The Move Button "moves the selected team to the
current mouse position", the Action Button has them "execute an action
in the world" (Rules.txt's help texts). The scheme makes the buttons the
game's three (`0x5bec60`: normally the left its second, the right its
first, the middle its third; reversed, the left the first and the right
the second), each kept as pressed, released and double-clicked
(`0x482ca0`, `0x510e10`). Its second, the Move Button, clicked
(`0x5c06a7`, `0x5bfba0`): on a character the player may choose, chooses
them (with Shift, adding or taking away; `0x5c6790`); else, with the
vision button choosing and a `CSkeletonBaseAI` part clicked, shows its
sight (`0x5b6ee0`); else cancels the chosen ones' orders and sends them
there, with Ctrl running (move state 3, `0x5b6650`: run, the move they
had given back as they're done, `0x4aa000`, `0x4a9fa0`). Held and
dragged, it boxes (`0x5c06dc`, `0x510f60`), with Shift adding. Its
first, the Action Button, clicked (`0x5c05c6`, `0x5cb2b0`), goes by
the part under the pointer and the chosen item (`0x62dc94`'s four): an
item on a part, as above (`0x43d100`); no item on a part, its `Use`
process (`0x43d280`); an item on no part, used at the point
(`0x43d2e0`); neither, nothing. It chooses no one. Running, the body's
sequence plays at the officer's `Speed` attribute over 100 and a half
more, 1.5 without one (`0x4aa063`, `0x5e54b0`): Boa Rand's 65, 1.15.
In Reluva the buttons do so. The third, the middle, does nothing on the
map: its clicks are only cleared with the others' (`0x5bff32`,
`0x5c0d9e`); like the wheel, it runs whatever's bound to it ("Mouse
Button 3"), which by default is nothing. The wheel does what it's bound
to (Inventory Next down, Prev up). A Move Button
click elsewhere on the map sends those chosen walking there, every one to
the place itself: the game cancels their orders (`0x5b80e0`), gives
each the point (`0x5bfcdb`, by `0x5c78a0`) and starts each moving to the
first one's point (`0x5b8050`, `0x5b7e50`), and a place with only a
character on it is walked onto, so they end up together on it, each by the waypoints (`loadWayPoints`, the
shortest way along their lines by A*, then straight to the place),
facing the way they go, at their walk's own pace, its
frames by how far into its cycle they are. In the game a moving
sequence moves whoever plays it: each update its time goes on by the
update's seconds times its frame rate times the entity's play speed
(`+0xd4`, 1 unless an action sets it, `0x449fb9`), and the frames'
movement between the old time and the new (`0x5512e0`: the cumulative
distance at each, interpolated between frames, whole cycles counted by
the first frame's distance, `0x5511d0`) is added to their place
(`0x44a044`), so they go the way their direction's frames go, at each
frame's own pace: the movement's an x and a y, the frames' own
(`0x5512e0`, a whole cycle's from the direction's first frame,
`+0x40`), the x counted leftward (a walk going left is 26 across).
Taken rightward, every walker went the mirror of its way across: Mission
13's Borg walked off the map's edge, and a save with them there crashed
the program as it loaded. Reluva's walkers (`Animation::walk`) go as far as their frames
do in the time, enemies' at their Play Ratio as their play speed, the
way their direction's cycle goes (`Animation::cycleWay`), turned toward
where they're going again each update, the last step straight onto it
*(inferred)*: how the program's move ends isn't traced. The keys bound to
Walk, Run, Crouch and Cycle Movement, and the move button, set how the
ones chosen move, the button going walk, run, crouch, as the program's,
and the button shows it.

A new game reaches it after the briefing (mission 1) or the team
selection's START MISSION.

The enemies (`ui/map_enemies.cpp`), while their parts are active: on
patrol, their patrol's AIs as above, a path as the program walks one
but that its walk's tried again each frame rather than after half a
second, its end's action run with the enemy as instigator and trigger
whatever its `AI Instigator` and `AI Trigger` say, and a `CFollowPathAI` without an `End of path action` (none in
the maps) telling its series it's done *(inferred)*, a scan as the program
turns one (above, [Security cameras](#security-cameras)); seeing an officer (the nearest in Max Distance and half
the Vision Cone either side of their facing, as the program finds it,
and nothing standing full height between: the line test sight asks
with mode 2 (`0x435024`) takes what's Active, Collideable and Full Height
by its `Bounds Poly`, seen or not (`0x4ef771`), a side stopping the
line only as it goes in, the side facing it (`0x53d091` in `0x53d050`),
so a line from inside an outline isn't stopped by it, the line from the
shooter's weapon, its Forward and Lateral Position turned to the target
and flattened (`0x434fcc`); Reluva starts it where they stand), alerted: the Alert's Start Action, turning to them, and after
Alert Time its Next State, through GotATarget's Acquired a Target for
Got a Target *(inferred)*: mostly attacking, the Attack's Start Action,
facing them; attacking and pursuing as above, a target out of its cone
or sight lost at once, to its Lost a Target's Had a Target, mostly
looking where they were seen last; one seen past its Max Distance
pursued at its Pursue's pace, straight at them; one seen out of its
weapon's range, but within its Max Distance, walked toward
*(inferred)*. Hurt to
its Retreat At Percent, one whose Retreat AI goes somewhere runs there by
the waypoints, runs its Done action, and waits there, as above. A state's Start and End Actions have the enemy as both their
`$Trigger` and their instigator; a transition's, the enemy as `$Trigger`
and its target as instigator, or the enemy without one.

Each change of an enemy's state runs the state left's End Action, the
transitions that match it (Every Time; First Time once; Once Per New
Target when its target's another), and the new state's Start Action,
in that order, as the program does; at once, where the program waits
for the AI's next run, a frame on. One whose Valid Targets don't name Player or
Team Member doesn't see the officers. Losing its target, it goes by its
LostATarget's Had a Target: Investigate, going to where it saw them last.
Up from a stun, its Stun's Next State: Investigate, going to where the
one who stunned it stands, officer or enemy, or Recharge. Recharging, it
runs its Recharge AI, its Hit Points back a second to whole, for its
Time To Recharge if it has one, then End Recharge, whose AI runs one
update before it asks for its patrol (`0x426dc0`), so a Borg's step out
of its alcove is a step; recharging it doesn't see the team, and from
its patrol it does. Going home, a step stopped by something has it find
its way again, back on patrol only if there's none. A target within a twentieth of its weapon's
range, one that Runs Away If Too Close runs off three seconds, then
back at them; to the retreat's spot as above, tried in its cone and
then anywhere, with no way there trying again a second on, running away
till its time's out all the same (`0x430760`). On patrol or alerted, a dead body it sees and
hasn't before: its target dropped, its GotATarget's Dead Body,
Investigate Dead Body, going to look at it, then back on patrol. A
CSetPatrolAIAction's AI is its patrol from then. With no officer to
go after, one whose Valid Targets name another enemy's category fights
the nearest it sees as it would an officer: alerted, then shooting in
range and going after them out of it, giving up out of sight; the one
shot fights back if its own Valid Targets name the shooter *(inferred)*.
Deactivated, it shuts down (Inactive), its sequence played once and
held, seeing nothing, till activated, back in the state it was in.
Doing something, its repeat timer's Action every while, give or take,
watching as on patrol *(inferred)*. A CForceStateChangeAction puts it in
its State, Investigate looking about where it is. Beamed out (an effect
naming it, Delete When Finished), it's held still under its warp's
noise and overlay, fading as its behaviour says, then is gone
([items.md](items.md#in-reluva)).

Walkers' ways (`ui/map_screen.cpp`) are planned as above, round the
officers and enemies where they stand as the way's planned: the
walker's outline (its body's or model's `Bounds Poly`) moved from one
end of a line to the other, as the hull of it at both ends (as
`0x53ba20` sweeps it), meeting a character's outline where they stand
makes the line cost five times its length; for a model without an
outline, a character within 18 pixels of the line does *(inferred)*.
Walking, they go through one another, and onto one standing where
they're sent.

A character added to the team (`ui/map_mission.cpp`) becomes an officer
where they stand, standing for the same character: the roster's entry
its Team Member Info names, with its own model as their body, its own
items (the map's for it, else its model's), the hurt it's taken and its
facing. Reluva makes an officer of it and takes its part away, its AI
with it, where the program keeps the one character with its other AIs:
nothing in its joining takes any off (`0x5be8e0`, `0x57a9f0`), so a
joiner keeps its `CBorgAI` and its point on the minimap, if the map
leaves them on. A `CBorgAI` runs each update whatever its character's
category, held only while a `CPauseActorMessage` pauses it (`0x4347d0`,
`0x4341d0`): Data's, left on, would never alert or attack, having no
Valid Targets, but its patrol, a look about, a walk to his spot for the
movie and a look about (20 degrees either way at 4 a second), would go
on turning him. No map leaves one so: Mission 05's takes Data's `CBorgAI` off
(a `CRemoveAIAction`) as he's found, before he joins, and Mission 06's
Ivan Verov and Mission 18's joiners are dealt with likewise; the others
have none. Reluva drops one left on, a difference only a map of
someone's own would show. A character whose `CBorgAI` is taken off
stands where it is and does nothing of itself, nor can its sight be
shown; its other AIs go on.
They're on the team bar, the team's table being the game's, not a
map's (`0x5b6ff0`), and on the mission's other maps as away from them. One put
on the team goes at the bar's end, unless already on it (`0x5b6ff0`):
Mission 06's footage ends with Marcus Refelian and Ivan Verov first,
then those met on Deck 02 in the order they were. A number key sends
its place, 0 to 5 (`0x5c88d3`), taken as the place on the bar
*(inferred)*. Taken off the team (`0x57ada0`, `0x5bea30`),
they're taken off the team bar, those under them moving up
(`0x5b7060`), and stay on the map, a part of it in their place: their name, body and head, where they stood
and facing their way, with the AIs given them before (`$Instigator`
of the action taking them off is that part after). So Mission 13's
hostages, laid out by a temporary task's `dead` (the officers' models'
`Dead`: a sequence is found whatever its case, as the original shows
them lying *(inferred)*), have a process each for
a hypospray; used on one (the hypospray, on no officer, goes to a part's
process), the officer walks over, uses one up (`CUseInventoryItemAction`)
and adds them back (`CAddToTeamAction` on `$trigger`): the same officer,
where the part was, the part gone *(inferred: the program keeps the one
character)*. An officer off the team is off every map's team bar. A
team made anew is made across the mission's maps: everyone is taken off
on every map, and those named are brought back. Each comes back where
their part stands on the map that asked, else at its spawn point, and
their part on another map goes *(inferred)*. One not in the mission yet
joins from the roster. `CAddToTeamAction` naming an officer off the team
brings them back where their part is. A map read back from a save
doesn't run its First Load Action again. A screenplay asked for starts
as the map next goes on, so one asked for by a camera script's step
doesn't end the script from inside it. It skips the camera's scripts
playing as the skip key does. A camera script added ends a screenplay
playing, but one added while another plays still waits its turn, as
Reluva has always queued them. A screenplay isn't kept in Reluva's
saves either. The dialog's time runs with time stopped. `CPlayAnimationAction` plays its `Animation` once, then
its `End Sequence Name`. A polygon with processes is picked with the
pointer in it, when no picture's there or the one there has none,
and an item's range is measured to where it's pointed at; a process run
on hovering starts once as the pointer comes onto its part *(inferred)*.
A part's picked by its pictures as last drawn, its body's and its
head's, not its shadow's *(inferred)*, as the program does (above). A paused actor's held still till
unpaused. A touching
trigger on a character goes where they go. A class check is of the
officer's field.

The triggers (`ui/map_triggers.cpp`): the anything-touching, team,
collide and pass-through ones as above *(inferred)*. A thrown thing in a
touching trigger Triggered By Anything is one in it as a character is.
A collide trigger goes as the program's: on every step of an enemy that
Tries To Collide that it stops, and every turn it gives a thrown thing,
with Triggered By Enemies or Anything, the stopped one its instigator; a
part's outline nearest the one stopped is told, as the program's sweep
tells the nearest (`0x4ef720`, `0x4effe0`). A thrown thing sets off a
pass-through one by
its polygon only. An energy weapon's shot is a bolt flying from
the shooter at 1500 pixels a second, as the program's: a touching
trigger Triggered By Projectiles the stretch it flew crosses runs its
Enter and Exit Actions, once, the shooter their instigator *(inferred:
its shape against the trigger's isn't traced)*. A door
(`ui/map_gadgets.cpp`) opens unless locked: its Before Open, its Activate
Sound, Opening played and then Open, out of the way only then, and its
After Opened; closing likewise, back in the way at once. A way's planned through a closed
door's outline only if it's not locked and answers to the walker's kind,
officers by Triggered By Players, enemies by Enemies; without a way,
they stay where they are and the move fails (`0x44960a`; Reluva walks
them straight there, above). An enemy
that Tries To Collide doesn't take a step that would put its outline
into a part that collides, a closed door too; the rest walk through. The messages
above are acted on: told to look, one on patrol or looking goes there,
one looking taking the new place and starting its look again
(`0x42f07c`); done looking about, its Investigate state asks for its
patrol (`0x42f10b`);
given a target, it attacks them; a radius's action reaches the enemies,
and the other parts of its categories, in its oval, a part its own
`$Instigator` in the Touching Action.

Fighting (`ui/map_combat.cpp`): sight is blocked by the outlines (`Bounds
Poly`) of the parts shown that collide and stand full height, about
where they stand, a line crossing one's edge *(inferred)*; the enemies
themselves don't block it. Each character has their map part's `Cur
Damage` as the hurt they've taken, out of their model's Hit Points, or
100 without *(inferred)*, and the first weapon of theirs whose
Inventory Type is Primary, as an enemy attacking takes (`0x42945a`,
`0x418d70`); without one, the first that shoots, or else one that strikes
*(inferred)*, which for all 600 of the maps' enemies is the same. An enemy attacking shoots its
target while it sees them in its weapon's range, aimed within its Max
Shoot Angle, each Reuse Delay; one it sees further off it walks straight
at *(inferred)*. A click on an enemy with a weapon chosen runs the
weapon's own process on it, the enemy having no process of the weapon's
Process Type nor a Use one (`0x43d23a`): each chosen officer it's in
reach of (Allow Multiple Members, as every gun) shoots it by the
process's `CShootWeaponAI`, Fire Until Dead; one out of reach isn't
given it. Reluva has them shoot each Reuse Delay, however far off it
goes, standing where they are, and done with it if another character
stands between their feet and the muzzle as they come to shoot, as the
program does, the muzzle the last weapon they fired's offsets, whatever
they hold now, and their feet before their first shot (`0x4a7d75`,
`0x4a6ade`; a save's `LastDischargePosX` and `LastDischargePosY`), a wall left to the bolt; one is in the way within 8 of
that line, for their shapes *(inferred)*; walking elsewhere, or the
enemy fallen, they stop. A shot hits the first standing on its line
from the shooter, by a figure's width either side, the one aimed at if
no one's before them (lying stunned, only if aimed at); an officer's
passes the other officers. It's a bolt (`CPhaserShot`) going at 1500
pixels a second, as far as the weapon's range or the one aimed at,
whichever's further, each frame trying its whole line from its start to
its head for the first standing in its way, the shooter left out and,
for a Team Member's, the Team Members (`0x535c19`, `0x535dcf`,
`0x535df6`, `0x535e05`), and stopped by a wall; a beam's line is tried
for as long as the beam's out, so one walking into it is met, one
walking out before its head comes isn't. Its Shot Sound, the shooter's
`Shoot1` played through, the Weapon Damage taken off. A beam
weapon's beam is drawn as the program's bolt line: from its muzzle
(Forward Position along the way to the target, Lateral Position across,
shortened to 0.7128, Height up) toward the target as high up for an
officer's, or down to the ground 200 ahead the way they face for an
enemy's; a target behind the muzzle, as
the shooter has it, the way they face, its across 0.7128 of it (the
map's foreshortening, `0x5c9717`), as three lines,
its head going out at 1500 a second and stopping where its bolt meets
someone or a wall; after its Shot Duration its tail follows as fast and
it's gone when that catches up, its Shot Flash going round on its tail
and its Hit Flash on its head once it meets someone. Its head's
furthest is the weapon's Item Range, a quarter more while enhanced.
A footstep plays its Default Sound where it has one (none do); the
surfaces' sounds aren't looked up, none being given. An enemy
hit runs its Damage Action, and with Target If Hit, not attacking, goes to look where whoever hit it is;
a weapon set to stun puts it down as below, then back on patrol, unless
its Stun State is Attack, when it attacks *(inferred)*.
A Borg shield adapts and blocks as above, the Render Effect's sequence
played once over the Borg, following it; a Who To Adapt other than Enemy
is taken to share with none *(inferred)*.
A weapon set to stun sends its target a `CStunMessage` (`0x5cf4d0`)
with its Stun Duration by the difficulty (`0x5dae70`): on easy 1.66 of
it, on normal all of it, above less by a quarter of it for each level,
at most three quarters; and its Show Stun Effect. An officer's
`CPlayerAI` drops their orders and frees their process, and makes a
`CStunAI` theirs (`0x53a46b`); an enemy's Stun state's own `CStunAI`
takes the time and the flag (`0x42cdb7`). A `CStunAI` (`0x5e0c50`)
with Show Effect puts a warp effect on the character, the transporters'
(`CSimpleWarpEffect`, [items.md](items.md#in-reluva)) with the
sequence `Stun Effect` (`0x5e0cc9`): 19 frames of 64 by 64 orange noise
at 30 a second, so its frame goes with the game's time, round them
(`0x564be9`), at 0.6 of the way, as an effect with a frame rate always
is (`0x563f9c`); it plays its `Die
Sequence` (`Death`, `0x5e04da`) once, then its `Dead Sequence` (`Dead`);
fallen, it puts aside the character's `Collideable` and makes it
`Immune to Psyche Displacement` (`0x5e0e9a`); it counts down its `Time
To Stun`, takes the effect off, plays its `Stand Up Sequence` (`GetUp`)
into `Idle`, or without one its Die Sequence backwards, and once that's
done puts the flags back (`0x5e1008`) and is done (`AI Done`). Reluva
lies them down so, an enemy out of the way meanwhile; the officers are
never in the way, and with the weapon's Show Stun Effect under the Stun
Effect's noise from their fall till they get up. Down, they can't move or shoot, and are unseen as a
target *(inferred)*. With no health left a character plays `Death` once
and lies `Dead`; a fallen officer can't be chosen or sent.

Noise (`ui/map_noise.cpp`): an officer's walk makes its footsteps'
noise as its frames pass them, as loud as the program reckons; an
officer's shot makes its weapon's. An enemy with Investigate Sounds, on
patrol or investigating, that hears the newest noise it's inside goes
there by the waypoints (running with Run To Investigate), turns to face
the place, and looks about by its own AI for Time To Investigate, as
the chase investigate AI does. Done, its `CDoneInvestigatingMessage`
puts it back on patrol (`0x42f10b`); another noise heard meanwhile, a
`CInvestigateMessage`, sends it there instead, its look started again
(`0x42f07c`); an officer seen meanwhile takes it straight to Got a
Target (`0x42ed60`). Its patrol's begun again as above: a path at the
corner nearest it.
A wall between stops a noise, and an officer's bolt makes a noise of
200 for 1.5 seconds on the enemy it meets. The sound button, or S, shows the
noises as the program draws them: blue arcs either side, at the ring's
size and 15/16 of it, flattened up and down; the button's held down
meanwhile *(inferred)*.

A mission's maps (`ui/main_menu.cpp`): loading a map loads every map
its relocate actions' `New Map Name`s name, and theirs in turn: the
relocate actions' load hook (slot 7, `0x573e70`) loads its map if it
isn't (`0x4f83f0`, `0x4f7d10`, `0x4f7e30`), then calls that map's own.
So all of a mission's maps are loaded as it starts, its parts as they
start, and kept while it lasts, those the team isn't on going on
meanwhile. The mission's time is the game's, counted once a step
(`+0x36c`): Reluva counts it on the map shown only, each other map's
going on without it: Mission 18's temple is loaded with the wardens'
map, and counted on both the clock would run twice as fast. The
footage's intro lines come 8 and 20 seconds after the first, as
Reluva's do.
Reluva loads them as the mission begins, and with a map
first loaded by a relocation; a saved game's are those it holds. A relocation's
officers are found as above; Reluva keeps an officer's movement group
while their process lasts. They leave their maps and arrive one by
one at their places (`MapScreen::arrivalPlace`), as they were but with
nothing under way, a spawn point's `CSpawnPointAI` turning them and
running its Spawn Action as at the start; one with no place stays where
they stood *(inferred)*. Each stays chosen by the player who had them
chosen, as a recording shows (Mission 18 at 1291.6, the five heads in
colour and their rings on the new map), and each placed sets the view of
the first player who has them chosen (`0x5cad46`, `0x5b8d30`,
`0x5cad98`), its map shown the next frame (`0x5bfeb0`): the view on the
last of theirs placed; a player with none of them chosen keeps the map
and view they had. `Make this map active` only tells the other players
(`0x5caac0`), and `0x5bf6f0` only sets the map seen
(`0x4f7ee0`). An officer on another map is out of this one's:
not drawn, chosen or seen. Their slot chosen on the team bar shows
their map, them in the middle of the view, as above. The mission's objectives, end and time are the
same on all its maps, the time counted while one's shown.

The music (`MusicQueue`, `ui/music.cpp`, played by `MainMenu`): the
startup song, then the first mission's Random Songs; as a mission
begins, its Briefing Music queued; as its maps start, its Primary Song;
as they end, its Debriefing Music; each song ending followed by the
mission's Random Songs, shuffled as the program does. The startup
mission's Random Songs are Mission 01's, the program's table's first. Reluva's random numbers aren't the
program's.

A `CSendMessageAction`'s messages in the maps are `particle system on`
(51, [particles.md](particles.md)) and `stop animation` (9, to the
door power panels of Missions 07, 13 and 16). A part's sequence
player takes `Start Animation` and `Stop Animation` in any case
(`0x4a5570`): start plays it, and stop lets it run on to the end of the
time through it's in and stop there, on its last frame (`0x4a5534`).

Enemies don't throw or lay weapons: the four `Enemy Weapons` shoot
(the Borg Gun and the Vulcan Phaser energy, the Klingon Sniper Rifle a
projectile, both flown as bolts here) or strike (the Jungle Creature's
jaws), and no part in the maps carries a grenade or a mine.

## Sources and checks

- **Where the facts come from:** `Star Trek.exe`, disassembled with
  `objdump`, at the addresses given; the maps and textures in
  `DATA.dat`; a recording of the original's Missions 01 to 09, where
  the text says so
  ([research/walkthrough-recording.md](../research/walkthrough-recording.md)).
- **How it was checked:** Reluva run on the retail files, Mission 01's
  Klingon Outpost at its start and scrolled: the paving, dirt and dead
  grass blending, walls, buildings and crates in place and in front of
  one another as they stand; the whole ground drawn small, beside the
  map's minimap; the interface around the view, the info bar rising under
  the mouse with the minimap; the team at their spawn points, Marcus
  Refelian chosen and walking where clicked, round the walls; Mission
  01's opening, the view panning over the crates with Data's lines and
  home, the team beaming in and Marcus Refelian's line; the Klingons and
  Romulans facing their ways, the fallen lying as they fell. Not yet
  against the original running. Unit tests (`stawayteam.unit.maps`) read
  a map made in the test, and check a cell's textures blended by its
  values, a polygon on it, the camera kept on the map, a way found along
  the waypoints' lines, an officer at their spawn point walking where
  sent, a camera's script panning, eased, showing a line and beaming
  the team in, the team chosen by key, Shift and box and sent together,
  a guard walking its route, looking about, seeing an officer, alerted
  and attacking; a wall hiding an officer from a guard, the guard
  shooting her down once she's past it, and an officer sent to shoot it
  walking into sight and killing it; footsteps as loud as Stealth and
  the move make them, a noise too far up not heard and one near heard,
  the guard going to look, looking about and back on patrol; a guard's
  alert calling another in its radius to look, but not one out of it or
  ignored, its stun gun downing an officer unhurt, a hurt guard retreating
  to its alarm and setting it off, and one sent after an officer going
  after him unseen; and an officer walking into a trigger that relays to an
  arrow, on and a second later off, once only. Mission 01 run on: the
  opening's delayed relays bringing Data's lines that teach selecting and
  moving the team; the four officers sent at the nearest Romulan, round
  the walls till they see it, killing it with their phasers, one of them
  hit and his health bar down, the shots' flashes on them and on it, and
  it falling; the team running towards a Klingon that listens, the
  rings of their footsteps shown, it coming to look, and back on patrol
  seven seconds later; Mission 01's enemies' Valid Targets read (one, a
scientist, none; three Klingons Enemy), a Romulan attacking the team,
losing them and going to look where it saw them last; the inventory's six places, Inventory Next going
along them and the item's name shown, the pointer at the edges and over
a Romulan out of sight (`Phaser Obscured`), Ivan Verov's tricorder on
the first Romulan walking into range and showing its own line ("Romulan
centurion with trace signatures of a bio-chemical imbalance."), the
minimap held up with the team, the Romulans and the crates' squares,
and the view zoomed out and in. Unit tests also check the bar's places
and going along them, the pointer, a process walked to and run, a point
of interest added, and the zoom; a prisoner without Valid Targets not
attacking, a stun's Start Action, its transition and Next State, a
guard investigating a body once, a recharge's time and its End Recharge
going forward, an enemy beamed out and gone after its warp time; a door
opening for an officer near and its After Opened, closing after she's
gone, a crate bumped into, a wire set off by an enemy sent to it, and
the team in a square; an officer walking round another and stopping
short of one on her spot, a prisoner joining the team, an actor paused
and let go, and a class check. Mission 01: Ivan Verov using Computer
Systems on the panel (the pointer its Generic Use), the force field
lowered, walking to the first scientist, and the scientist beamed out
after the dialog and camera script; a trapped Klingon joining the team
and walking where sent. The team firing on the first Romulan, the
phasers' beams drawn from an officer's muzzle to it. Every model's
footsteps read: none has a sound. A unit test checks a beam's ends and
colours and its going after its Shot Duration. Every relocation in the maps checked: its map
  found and its places on it. Mission 08 run on: the team charging the Klingons,
  one hurt retreating to its alarm, and the mission lost to it.
- **The fractal and the water:** traced in the program, then Reluva run
  on the retail files: Mission 01's and Mission 03's ground with ragged
  blending and no seams between cells, cells side by side checked to
  share their edges; Mission 03's pond rippling from frame to frame.
- **The polygons' colours:** the span fillers each `Render Type` calls
  (`0x53ec66`) read for what they do to a 16-bit pixel.
- **Every mission's maps:** all 41 maps of the 18 missions loaded on
  the retail files and played three minutes with the team standing
  still: none failed to load or stopped; Mission 12's and 18's officers
  shot where they beam in, a patrol seeing them across open ground, as
  the program's would; Mission 13's team, all taken hostage at their
  spawn points, till Sheila Thatcher's own point was found to come
  first; then, with the Borg shut down, Sheila walking to Yraxys,
  using a hypospray, and Yraxys back on the team where she lay; a unit
  test of a hostage revived.
- **The drawing order:** traced in the program; a unit test of a cut
  wall and a lifted crate; Mission 05's StarFleet HQ on the retail files,
  its roofs' trim, windows and canopies up on the buildings where they'd
  lain on the pavement, and Mission 01 as before.
- **The camera, the zoom and enemies' targets:** traced in the program;
  unit tests of the scrolling's speed and slowing, the zoom's steps and
  easing, and the nearer of two officers chosen; Mission 01's fight run
  again on the retail files.

## Open questions

- **Choosing:** a figure's own frame's bounds for the box, Reluva taking
  the one its clicks do.
