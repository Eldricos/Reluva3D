# Strata: the level editor

> **Status:** done · **Code:** `src/engines/strata/editor/` · **Checked against:** the unit tests, the engine test, and pictures from `reluva-tool strata tour` · **Confidence:** from the code unless marked

## Overview

The editor is part of the engine: **Level Editor** on the title screen,
or *Start In: Level Editor* in the launcher's Game Options, opens the
project's first map in it. It draws maps from above, shows them in 3D as
the game will, checks them for mistakes and plays them at once, coming
back to the same place.

The window has a toolbar along the top, the map in the middle, a panel
of what's selected on the right, and a status line along the bottom.

## How it works

### Modes and selecting

Four modes choose what's worked on: **Vertices** (1 or V), **Walls** (2
or L), **Sectors** (3 or S) and **Things** (4 or T). A click selects
what's under the mouse, Shift+click adds to the selection, a drag on
nothing selects what's in its box, and a drag on what's selected moves
it, snapped to the grid (G turns snapping off, `[` and `]` make the grid
finer and coarser). Dropped, it joins what it touches
([Joining what's dropped](#joining-whats-dropped)). What's
dragged stops whole at the map's edge, 32768 from 0 each way, keeping
its shape; Escape in the middle of a drag puts it back, and other keys
wait until it's dropped. Ctrl+A
selects everything. The right or middle button drags the view; the wheel
zooms.

What's selected, and what's under the mouse, show in pink what their
tags link them to, with a line to each, as play uses the tags. A wall
with a special shows the sectors it acts on (with tag 0, the sectors
either side of it, as it's used from either), the Teleport Destinations
it sends to, and, set off by tagged monsters dying, those monsters. A
sector shows the walls whose specials act on it, and a Teleport
Destination or a monster the walls that send to it or wait for it. A
message wall's tag is its message's number, which links nothing. Only
the first 16 of a selection show theirs, so a big selection stays quick
to draw.

### Joining what's dropped

Whatever is dragged, in any mode, is joined to what it touches where
it's dropped, in the same undo step as the drag (things dragged in
Things mode join nothing, and, as Insert has it, go inside a sector: one
dropped outside every sector puts the drag back):

- A corner dropped within half a unit of another becomes that one.
- A wall is split where a dropped corner lies on it, and a dropped wall
  where any corner lies on it, so walls that overlap in part meet end
  to end.
- Two solid walls back to back, of two sectors, become one opening
  between them: a room dragged against another opens onto it. Where the
  sector beyond has a higher floor or a lower ceiling, a side keeps its
  wall texture below or above the opening.
- A sector squashed flat, a corner dropped on its neighbour, goes; what
  was either side of it is left with one wall between, solid, in the
  squashed sector's wall texture, where there's nothing on one side.
- Of two walls made one, the lower numbered is kept, with its flags,
  special and tag, or the other's special and tag where it has none.

Walls that cross aren't joined, nor two sectors dropped one over the
other: their walls, facing the same way, stay two. Nor is anything
elsewhere, though it would join: two walls back to back that the drop
doesn't touch stay two, and vertices no wall used before stay. The
status line says what was joined.

What's dropped or pasted is compared only with what's near it, by
squares of the map, so the whole of a map of 45,000 walls dragged a
step, or a copy of it pasted, is joined in about a tenth of a second in
a release build, where comparing each of its vertices and walls with
every other takes from seconds to more than a minute.

### Drawing

- **Draw** (D): a sector corner by corner, each click a corner, closed by
  clicking the first again or with Enter. Backspace takes back a corner.
  The side being drawn shows its length and direction.
- **Rectangle** (R): a sector dragged out as a rectangle.
- **Shape** (N): a regular shape dragged out from its middle to one of
  its corners, with as many sides as the panel's *Sides of shapes* says
  (3 to 64; 8 to begin with, and many for a round room or pillar). Its
  corners are rounded to whole units, so 4 sides dragged along the grid
  give a square on it, and it shows its sides and size as it's dragged.
  One too small for its sides to be a unit long is refused.
- **Measure** (M): a line dragged out from one point to another, showing
  its length and direction (0 degrees east, 90 north), snapped as a
  corner is; it changes nothing, and stays until the next one or Escape.
- **Cut** (K): a line dragged across a sector from one of its walls to
  another cuts it in two with a new opening. Its ends catch on a corner
  near the mouse, or else on the wall, at the grid where the grid crosses
  it; an end on a wall splits the wall there. The part on the left of
  the line, as dragged, is the new sector, with the old one's settings,
  and is selected; a hole in that part (a pillar) goes with it. A cut
  that crosses a wall, goes over a corner on the way, ends off the
  sector's walls or ends on a hole's (which wouldn't make two parts) is
  refused, saying why. The tool stays for the next cut.

While corners are dragged, every wall one end of which moves shows its
length, 24 at most. A dragged corner snaps to another corner near the
mouse, never to itself or another being dragged, so it goes smoothly
with the mouse.

A wall selected in Walls mode is bent into an arc under **Curve**, at the
end of its panel: **Pieces** (2 to 64) says how many walls it becomes,
of equal turn, and **Bulge (out, or - in)** how far the arc's middle
is from the wall's, at most half its length, a half circle: out of its
front sector, a room's wall bowed outwards, or, less than 0, into it.
The ends stay where they are and the new corners are rounded to whole
units; the pieces keep the wall's settings, its textures carried on from
one to the next, and are left selected. With several walls selected,
each is bent the same way. A curve that would cross another wall, leave
a thing outside every sector or have a piece under a unit long is
refused, the map as it was; an opening's arc bends into the sector on
its other side.

A new sector drawn beside another shares their wall as an opening; one
drawn inside another is a platform, pit or pillar in it, its walls
openings from the outer sector. It takes its heights and textures from
the sector it's drawn in, or from the *new sector* settings on the
panel when drawn on nothing. A sector can't be drawn crossing walls.

Insert (or a double-click) adds a thing at the mouse in Things mode, or
splits the wall under it in the others. Delete deletes what's selected:
a vertex between two walls joins them; a sector inside another becomes a
solid pillar of the outer one's wall texture.

### Copying and pasting sectors

Ctrl+Shift+C, in Sectors mode, copies the selected sectors with their
walls, their corners and the things standing in them; Ctrl+Shift+V
pastes them at the mouse (at the middle of the view when the mouse is
off the map), and selects them. They're moved by whole grid steps, so
what was on the grid stays on it. This is apart from Ctrl+C and Ctrl+V,
which copy settings ([The panel](#the-panel)). In 3D, Ctrl+Shift+C
copies the sectors selected too, as a floor or ceiling clicked selects
its sector; the mouse isn't on the map there, so Ctrl+Shift+V and
Ctrl+Shift+P say to go back to the map view, and change nothing.

A paste is joined to what it touches as a drop is
([Joining what's dropped](#joining-whats-dropped)), and its walls that
lie over a sector open onto it, as a sector drawn there would: a crate
pasted in a room is a platform in it. One that would cross a wall, or
cover a wall, a part of one between its corners or a whole sector, or
whose sectors are all left with no area once joined, is refused, saying
why.

- **What's copied:** an opening onto a sector not copied becomes a solid
  wall, keeping the side facing the copy, with the *new sector* walls'
  texture where that side has none. Its other side's textures (a door's
  face, seen from the room it opens onto) aren't kept: a door pasted on
  its own keeps its special, but needs **Door** again for its face.
- **Tags:** a tag a copied sector or teleport destination has gets a
  number no tag in the map or the copy has (one number for both where
  they share it), and the copied walls naming it follow, so a copied
  lift or door with its switch, or a teleporter with its destination,
  works by itself, not with the one it was copied from. A tag naming a
  sector or destination that wasn't copied is kept: a copied switch
  works what it worked.
- **Monsters:** a wall set off when its tagged monsters die
  ([gameplay.md](gameplay.md#when-tagged-monsters-die)) names them by
  the tag its action works with, so the copied monsters take the copied
  wall's tag, whatever its action: a copied bridge rises, or a copied
  teleport goes off, when the copied guards die. A monster has one tag:
  where the walls its death sets off would be given different numbers
  (a message's and a sector's, say), it takes the lowest numbered one's.
- **Messages:** a copied terminal or message wall shows the same text:
  the map's message with that text, or a message added at the end. One
  naming no message shows none. A message wall set off by its monsters'
  deaths has its message's number as their tag: where monsters in the
  map, or other pasted ones, already have that number (the room copied,
  pasted back; two groups whose messages read the same), it shows
  another message with its text whose number no group has, or else its
  text added again, as many times as it takes to reach such a number, so
  the groups stay apart. Where its number is one another group copied
  with it keeps (a killed exit's, say), the two become one.

### Prefabs

Ctrl+Shift+P opens the project's prefabs: sectors saved to insert in any
of its maps, each a map file in its `prefabs/` folder
([smap.md](../formats/smap.md#prefabs)). Its first row saves what's
copied (Ctrl+Shift+C) as a prefab, by a name of letters, digits, `_` and
`-`, asking before it replaces one. Clicking a prefab inserts it at the
middle of the view as a paste is, selected to be dragged where it goes;
where it can't go, the status line says why, and Ctrl+Shift+V pastes it
at the mouse instead. A prefab that doesn't read, has nothing to
insert, or couldn't be pasted anywhere (its sectors have no area, say)
is refused with the reason, the map left as it was. A prefab
isn't changed by inserting it: to change one, insert it, change it, copy
it and save it again by its name. **Delete** beside a prefab deletes its
file, after asking.

### The panel

What's selected, to change: a vertex's place; a wall's sides and
textures, offsets, special, tag and flags, with **Flip** and **Split**
(and, after them, **Middle half see-through** and **Ladder**, then, for
an opening, under **Breaks**, **Damage to break (0: never)**, the wheel
moving it by 10, and once it breaks, **Broken texture**); a
sector's heights, textures, light, light effect, damage, secret flag and
tag (**New tag** picks one no sector has), and **Door**, keyed doors and
**Lift** (O and J), which set the sector and its walls up as one; with
more than one sector selected, **Stairs up** and **Stairs down** and
**Join**: the stairs start from the first sector clicked and go on to
the earliest clicked of the rest that has an opening onto the last
step, each 16 above (or below) it, which a player can walk up (24 is
the most); a ceiling that would leave less than a player's 56 rises
with its floor, and the openings get the new sectors' upper and lower
textures where they show a step and had none. A sector with no opening
onto the flight is refused, by number. **Join** makes the sectors one,
the first clicked's settings kept, the openings between them with
nothing on their middle gone; they need not touch. Under **Textures
moved**, at the end, the floor's and ceiling's offsets east and north
and the floor's scroll ([smap.md](../formats/smap.md#sectors)), the
wheel moving each by 8, then **Floor carries things**, for a floor whose
scroll carries what's on it; and under **Colour**, after them, its **Light
colour** and **Fog**, a click going on to the next, the wheel either
way. Under **Water**, last, **Filled with water** fills it to 64 above
its floor, with `WATER`, then **Water height** and **Water texture**
for its surface; copied from and pasted onto in the 3D view, the
surface is its own texture. Pasting every setting carries the colour and fog, and a room drawn
inside a sector takes them. A box selection, or
selecting by texture, has no order of clicks: the sectors go by number
after any clicked; a click on a sector that's the only one selected, as
one just drawn is, starts the order. Each is one step of undo. And a
thing's type (from a list with a preview of its sprite), facing, skills,
ambush flag and tag, and a terminal's message, or what a character says. A change to several
selected at once changes each. Textures are chosen from a grid of them
all, which a typed filter narrows. With nothing selected, the panel shows
the map's counts, the tools for
[replacing and finding textures](#replacing-and-finding-textures), the
settings new sectors and things are made with, and last, the **Skill**:
*Played at* (a click or the wheel; Standard issue to begin with) is the
skill F9 plays the map at, and *Only its things* draws only the things
on it, in 2D and 3D, and lets no other be clicked, boxed or selected
by Ctrl+A. Under them are that skill's totals: its monsters and their
health together, the health and armour its pickups give at most, each
added up (play stops health at 100, or 200 with bonuses, and a suit
sets armour rather than adding to it), and its ammunition of each kind,
from ammunition and weapons, doubled on the skills that double it; a
backpack's isn't counted.

A wall's special is chosen as **Ready-made**, from a list of the usual
ones (a door, a key door, a lift, an exit switch...), or a part at a
time: what it **Does**, what it's **Set off by** and the **Key** it
wants, each clicked, or turned with the wheel, through its choices
([gameplay.md](gameplay.md#specials)), and its **Speed** and **Wait**,
typed or turned, where its action has them: typed as 0, the action's
own. A floor or ceiling special also has where it **Goes to**, clicked
or turned through the places its action can go
([gameplay.md](gameplay.md#where-floors-and-ceilings-go)), with a
**Distance** typed or turned when that's a distance (64 at first; for
stairs, the **Step**); and a
special set off by something has **Monsters set it off**, on or off.
With several walls selected, they show the lowest numbered's special,
and a trigger, key, speed, wait, place or monsters set goes on each of
the others only if its own action has one: not a speed on an exit, a
trigger, key or monsters on a scroll, a ceiling's floor on a floor, nor
anything on a wall with no special. A new action keeps what of these it
can use, gives a special that had no trigger the action's own, and a
scroll none.

PageUp and PageDown move the selected floors by 8 (Shift: by 1; Alt: the
ceilings); `=` and `-` change their light; `,` and `.` turn things.

### Turning, mirroring and scaling

At the end of the panel for sectors, and for things, **Turn left** and
**Turn right** turn what's selected a right angle, **Mirror east-west**
and **Mirror north-south** mirror it, and **Turn by (degrees)** and
**Scale by** take a number typed: degrees counter-clockwise, and a
scale from 1/16 to 16. Each turns about the grid point nearest the
middle of what's selected (with the grid off, the nearest whole unit),
so what's on the grid and turned a right angle stays on it, and a turn
left undone by a turn right leaves the map as it was, to the last
digit. Sectors take what stands in them along, turned to face the same
way about them; their walls are turned end for end when mirrored, so
each side still faces its own sector. What's turned is then joined to
what it touches, in the same step, as a drop is
([Joining what's dropped](#joining-whats-dropped)). A wall of a sector
not selected that meets them at a corner is stretched with it, as in a
drag. The textures keep their offsets, so they may need lining up
again ([Lining textures up](#lining-textures-up)). A turn or a scale
that would take anything past the map's edge, a scale out of its range,
or things that would end up outside every sector, is refused, saying
why.

### Gradients

With three sectors or more selected, **Light gradient**, **Floor
gradient** and **Ceiling gradient**, under **Gradients**, spread their
light, floors or ceilings evenly from the first clicked to the last, in
the order they were clicked: a corridor fading into the dark, a ramp
of small steps. The first's and last's stay as they were; those between
take whole numbers, light from 0 to 255 and heights in map units. A
gradient that would leave a floor above its ceiling is refused, naming
the sector.

### Finding and selecting the same

Under **Select the same**, at the end of each panel, buttons select what's
like the first selected, in the same mode: for sectors, the **Same
tag**, **Same light** (its light, effect and colour), **Same heights**
(floor and ceiling) or **Same textures** (floor and ceiling); for walls,
the **Same special** (its action, or none), **Same tag** or **Same
textures** (every part of both sides); for things, the **Same kind** or
**Same tag**. With nothing selected, the panel's **Find**, last, has a
**Tag** to type, which Ctrl+F goes to: what has that tag is selected
and the view moved to it, in the mode in use if anything there has it,
else sectors, walls or things, the status line saying how many more
have it in the other modes. **Things of a kind** and **Walls with a
special** select those chosen from the lists.

### Tracing a picture

A picture can be drawn under the 2D map to trace over: a plan, a sketch, a
scan of graph paper. It's a PNG, JPEG, BMP, TGA or TIFF in the project's
`tracing/` folder, of at most 8192 pixels either way, named on the
panel's **Tracing picture**, last with nothing selected. Its south-west
corner goes at the map's 0, 0 to begin with, a map unit a pixel, half
see-through; **West edge** and **North edge** (the wheel moving each a
grid step), **Units a pixel** (halved or doubled by the wheel) and
**Opacity (%)** put it where it's wanted. I, or **Hide (I)**, hides and
shows it, and **Remove picture** takes it away. It's drawn over the grid
and under everything else, never in the 3D view, and changes nothing in
the map: its settings aren't undone, and are kept at once, for each map,
in `tracing/tracing.ini`, read again as the map opens. A packed game
leaves the folder out. A picture that can't be read, or a name with a
folder in it, is refused, saying why, and the picture stays as it was.
A map renamed or deleted leaves its settings behind.

### Backups

The editor keeps copies of each map in the project's `backups/` folder,
which a packed game leaves out ([pack.md](../formats/pack.md)). Saving
first keeps the file it replaces as `<map>-1.smap`, moving the ones
before down to `-2` and `-3`, the oldest going. Three minutes after a
change that hasn't been saved, the map as it is is written to
`<map>-auto.smap`, and again three minutes after the next change; saving
takes it away. A map opened whose `-auto` backup is newer than its
file, after a crash say, asks whether to open the backup: Yes opens it,
its changes unsaved, to save or undo. To go back to an older save, copy
its backup over the map's file. A map renamed or deleted leaves its
backups where they are.

### Copying and pasting settings

Ctrl+C copies the settings of what's selected (the lowest numbered, if
several are); in 3D, also the texture of the surface last clicked.
There are two pastes, onto everything selected:

- **Ctrl+V, the look:** a wall's textures and offsets; a sector's floor
  and ceiling textures; a thing's kind. In 3D, on a surface clicked, the
  texture copied from a surface.
- **Ctrl+E, everything:** the look, and a wall's flags, special and tag;
  a sector's heights, light, light changes, damage, flags and tag; a
  thing's facing, skills, ambush flag and tag.

A wall's look goes on part by part, as it fits the wall it's pasted on:

| Copied from | Pasted on a solid wall | Pasted on an opening |
|---|---|---|
| A solid wall | Its texture | Its texture as each side's upper and lower; the opening's grate, if it has one, stays |
| An opening | The front's upper as its texture, or the lower if there's no upper | Each side's parts on the same side; the grate as it is, none included |

Neither paste puts none where a texture is: a part copied with no
texture leaves the one there, so a solid wall keeps its texture and an
opening its upper and lower parts. The one exception is an opening's
grate, where none is a look of its own; but a wall inside one sector,
which shows only its grate, keeps that too. A wall's offsets go with its
textures; its pegging is among its flags. An opening's front goes on the
other's front, whichever way round the two were drawn; a wall inside one
sector, drawn from both sides by its front, gives its front to both.

### Lining textures up

**Align across** lines a texture up along the walls it runs on to, so it
carries on from one to the next without a seam: on the walls panel, for
each side, from the selected wall; in 3D, L, from the wall part under
the mouse. **Across and up**, and Shift+L, also line up the heights of
the texture's rows. It's one step of undo, and the status line says how
many walls it lined up; lining nothing up is no step, and leaves what
there is to redo. The side started from keeps its offsets; from it:

- **The way a texture runs.** A texel is a map unit along a wall, and a
  side's texture runs from its start, `fx` (`bx`) texels in, to its end
  ([smap.md](../formats/smap.md#walls)): a front from its wall's first
  vertex to its second, a back the other way. So a side going on from
  another starts at the vertex where the other ends, and has the
  other's offset across plus the other's length, as splitting a wall
  keeps it. As textures repeat, each offset is brought between 0 and the
  texture's width (an offset up, its height), which looks the same.
- **Which walls.** A side goes on from another if it shows the texture
  on a part the map draws: a solid wall's middle; an opening's upper
  where the ceiling beyond is lower, unless both are the sky, its lower
  where the floor beyond is higher, and its grate. A texture on a part
  the map doesn't draw, such as a doorway's upper between ceilings of
  one height, is left alone. Where several go on from one vertex, the
  straightest is taken, so a room's wall runs on past where the sectors
  in front of it change; of two as straight, the one facing the same
  sector. The walk goes on from the side's end, then back from its
  start, and stops at a wall it has lined up already, so round a closed
  room the seam is where it comes back to the start. It never turns
  round onto the other side of a wall it has been along.
- **The heights.** With Across and up, each side's offset up puts the
  texture's rows at the heights they are at on the side started from,
  from where each part's texture hangs (the table in
  [smap.md](../formats/smap.md#walls)), whatever its sectors' heights
  and its pegging. The parts of a side share one offset up, so on a side
  showing the texture on two, the one of the same kind as the side
  before's is lined up, else its upper, lower or grate, in that order.
- **A selection of several walls** is lined up only across those walls,
  each run of them from its lowest numbered wall, whose settings the
  panel shows; one wall alone, as far as the texture goes.

Not done: a wall not showing the texture breaks the run, a gap such as a
doorway included, and the texture isn't carried on across it; textures
aren't scaled, so a texel is always a map unit. A part with no texture
lines nothing up, and the editor says so.

### Replacing and finding textures

- **Replace a texture** (**Replace texture** with a selection) puts one
  texture for another, chosen in turn: on the walls' upper, middle and
  lower parts and on the floors and ceilings. From the panel with
  nothing selected, and with R in 3D on the surface under the mouse,
  it's across the map; on the walls panel, only on the walls selected,
  both sides; on the sectors panel, only on the sectors selected, their
  floors and ceilings and the sides of walls facing them. It's one step
  of undo, and the status line says how many walls and sectors it
  changed; finding nothing to replace is no step, and leaves what there
  is to redo.
- **Select walls**, **Select sectors** and **Select by texture** select
  every wall with a texture chosen on any part of a side, or every sector
  with it on its floor or ceiling, and say how many.
- **Missing textures**, which the map names but no file provides and the
  checks report, are listed in red when choosing the texture to replace
  or to select by, those the map has only; never where a texture is put
  on, a replace's new one included.

Both look at a wall's parts whether the map shows them or not, so a
texture left on a solid wall's upper part is replaced and found too.
(none) can't be replaced nor put in a texture's place, and selects
nothing: the editor says so and changes nothing.

### The map's and the project's settings

**Map** (H): the map's title, music, sky, next map, secret next map, par
time and its messages. Removing a message renumbers what shows those
after it: terminals, message walls, and the monsters whose deaths set
off a message wall, as its number is their tag too, so a group of
monsters moved onto another's number becomes one with it. What showed
the message removed shows none. Its monsters keep their tag, unless a
killed message wall's group moves onto it and no other killed wall has
it: then they take a number no tag has, so the two stay apart.
**Project** (Ctrl+O): the game's title, author, version, description
and episodes, the maps, and a new map. Each change is written at once,
to `strata.ini` or the maps folder:

- **Add an episode** adds one starting at the open map; **Remove** beside
  an episode removes it, after asking, leaving its maps. The only
  episode left can't be removed, as New Game needs one.
- An episode's **floors** are typed as its maps' names apart by spaces,
  floor 1 first ([gameplay.md](gameplay.md#floors)); a name no map could
  have is refused, and none is no floors. A travel special's tag is the
  floor it goes to, so pasting one keeps its tag.
- **Rename** beside a map renames its file, and what names it: the
  episodes that start at it, and the next and secret exit's map of every
  other map, which are written again by the editor (a map written by
  hand loses its layout and comments then). The open map's own copy
  changes too, and is saved if it had no changes of its own; renaming
  the open map renames what the editor saves to. A name another map has
  is refused. Its script, if it has one, is renamed with it. Saved
  games name the map they were saved in, so one saved in a renamed map
  can't be loaded.
- **Delete** beside a map deletes its file and its script, after asking, and says how
  many other maps go on to it, which the checks then report. The open
  map, and one an episode starts at, can't be deleted.

### The 3D view

Tab shows the map from a camera as the game draws it, things included.
W, A, S and D move it, Space and C up and down, the right button looks
around; a click picks the wall part, floor, ceiling or thing under the
mouse, and the panel shows it. In 3D, PageUp and PageDown move the floor
or ceiling under the mouse, the arrows shift a wall's texture, or a
floor's or ceiling's as on the map (right east, up north; 8 a press,
Shift 1, a run of presses one undo), T chooses
its texture, U unpegs it, L (Shift+L) lines it up across the walls it
runs on to, R replaces it across the map, Ctrl+C and Ctrl+V copy and
paste a surface's texture, Ctrl+Shift+C copies the sectors selected,
and Enter plays from the camera. Tab or Escape goes back to the map.

#### Doors and lifts moving

E sets off what's under the mouse (or, looking about, the middle), as
the game would, and the view shows it moving: a door opening, waiting
and closing, a lift going down and back up, a floor or ceiling raised or
lowered, stairs building, a crusher, an elevator, lights going on or off,
and a push wall sliding. It's the game's own movers that move it, at
their speed and wait, so what's seen is what play does
([gameplay.md](gameplay.md#specials)).

- **What's set off:** looked at, a wall with a special sets off that
  special, as used from the side it's seen from (a push wall from its
  front, whichever). A floor, ceiling or wall with none sets off the
  first special that would move its sector (on a wall, the sector
  beyond the step looked at): a wall beside it with no tag, used from
  the sector across, then a wall with the sector's tag, from the wall's
  front. A door special beside a room, which would work the door and not
  the room, doesn't count for the room. So looking at a door, a lift or
  a crushing ceiling and pressing E sets off what moves it; a plain wall
  of a room says "No special moves sector N."
- **However it's set off, whatever key:** a special walked over, shot or
  set off by monsters dying goes off as if used, and a door that wants a
  keycard opens without it.
- **Only what moves:** teleports, exits, messages and script triggers
  don't show without play, and say so: Enter plays from the camera to
  try them. Monsters, the player and pickups stay where they are; what
  stands on a lift's floor is drawn on it as it moves. A special that
  goes once goes once, until the map's put back; one set off again while
  it moves does what the game does then.
- **A copy:** it moves in a copy of the map, drawn in the map's place
  with a line at the foot of the view, and the map itself isn't
  changed, nor marked as changed. Shift+E puts the view back to the map
  as it is; so does any change to the map (the copy is dropped, and the
  change made to the map as it is), undo and redo, opening a map, and
  leaving the 3D view. Several can be set off, one after another, in the
  same copy.
- **Not shown:** sounds (the editor has none), light effects (flicker,
  strobe, glow) and scrolling textures, which the 3D view shows still,
  as it always has; and a switch's texture, which stays as the map has
  it.

### The script page

F4, or **Script** on the toolbar, shows the open map's script
([script.md](../formats/script.md)) in place of the map, to edit; F4 or
Escape goes back to the map, and F4 again to the script as it was left,
its cursor and its undo kept.

- **Colours:** each word is coloured by what it is where it stands, as
  the compiler reads it: keywords (`on`, `end`, `if`, `else`, `not`),
  events, commands, the names of actions, sounds and kinds of thing,
  numbers, quoted text, comments, variables and comparisons. A word the
  compiler wouldn't take there, such as a command, an action, a sound or
  a kind of thing it doesn't know, or a quote left open, is red.
- **Problems as it's typed:** the script is compiled at every change.
  Its mistake, with which it wouldn't run, is listed under the text, its
  line underlined in red and its number red. So are its warnings against
  the map, in amber: a tag nothing on the map has, or a Run Script wall
  whose trigger it has no block for, as the checks give them
  ([Checks](#checks)). A problem clicked puts the cursor on its line;
  four are shown, and F5 lists them all.
- **Completion:** a word being typed offers what it could be there, in a
  list under it: `on` outside a block; a command, `if`, `else` or `end`
  in one; an event after `on`; an action after `special`, a sound after
  `sound`, a kind of thing after `spawn` and something to pick up after
  `give`; the script's variables, `not` and the comparisons in `if`,
  `set` and `add`; and where a tag goes, the map's tags of that kind
  (sectors' for `special`, `light` and `on enter`, Run Script walls' for
  `on trigger`, monsters' for `on killed`, Teleport Destinations' for
  `spawn`). Ctrl+Space offers them where nothing's typed yet. Up and Down
  choose, Tab or Enter, or a click, takes one, and Escape closes the list.
- **Indenting:** Enter indents the new line a step of two spaces for
  each `on` and `if` it's inside, and an `end` or `else` typed on a line
  of its own goes back a step at once. Tab and Shift+Tab move the lines
  selected a step in or out; the spaces either side of a line broken by
  Enter go. Indentation is drawn wider than a space, so blocks show.
- **Tags:** Ctrl+click on a tag (after `on trigger`, `on enter` or
  `on killed`, in `special`, `light` or `spawn`) goes back to the map
  with what has it selected, as [Ctrl+F](#finding-and-selecting-the-same)
  does.
- **Editing:** the arrows, Ctrl with them by words, Home (to the line's
  text, then its start), End, Ctrl+Home and Ctrl+End, PageUp and
  PageDown, Shift with any to select, a click or drag, and a double-click
  for a word. Ctrl+A selects it all; Ctrl+C, Ctrl+X and Ctrl+V copy, cut
  and paste by the system's clipboard, with other programs. Ctrl+Z and
  Ctrl+Y (or Ctrl+Shift+Z) undo and redo, 500 steps, apart from the
  map's undo: a word typed is one step.

The script is kept with the map: Ctrl+S, or **Save**, saves both, the
script to the map's `.script` file, and a script left empty takes its
file away. Until then its changes show as the map's do (**Save\***), and
leaving the map or the editor asks first. The checks (F5) and test play
(F9) use the script as it is on the page, saved or not. Opened with no
changes of its own, the page reads the file again, so a script changed in
another editor since is what's shown; with changes, it keeps its own.
A map renamed takes its script, and the page's changes, with it. A
map's backups ([Backups](#backups)) don't include its script.

### Checks

F5 lists the map's problems, then its project's, errors first; choosing
one selects what's at fault and goes to it.

| Error: the map can't be played right | Warning: likely a mistake |
|---|---|
| No player start | More than one player start; a thing on no skill; a thing `things.ini` makes from a place, which does nothing |
| A thing of no kind Strata has, or outside the map | A thing stuck in a wall or too big for its sector |
| A sector with no walls, or whose floor is above its ceiling | A terminal's or character's message missing; a station that gives neither health nor ammunition |
| A sector not closed (a vertex with an odd number of its walls) | A missing lower or upper texture on a step; a sector with no floor or ceiling texture |
| A wall of no length, or with no front | A solid wall with no texture; a key door with no keycard on the map |
| A teleporter with no destination; a special's tag no sector has | No exit; a teleport destination with the tag of one before it, which teleporters never go to |
| Walls that cross, or lie along each other | Two vertices in the same place but not joined; a vertex on a wall that isn't split there |
| A wall whose front sector isn't on its left, or back sector on its right; a solid wall with a sector behind it, which lies on that sector rather than being cut out of it | An opening too low for the player to get through even crouching (32); a step up higher than the player can climb (24), where nothing else leads up: a ladder does, and so does water, whose surface is a floor to climb out from; a step up to a water's surface with no lower texture, as any step up needs one |
| A texture neither Strata's own nor a picture in `textures/`, said once with how many places have it; a sky that's no texture | A secret exit on a map with no secret next map, which goes where the exit does; a secret next map with no secret exit to it |
| A next or secret next map that isn't in `maps/`, so the exit ends the episode; music neither Strata's own nor a file in `music/` | |
| The project's: an episode starting at a map that isn't in `maps/`, or with a floor that isn't; a frame a thing or a weapon shows, in play or in the editor, that's neither Strata's own nor a picture in `sprites/` | |
| A wall set off when its tagged monsters die with tag 0, or a tag no monster has | A special with no trigger; a walk trigger on a wall nothing can cross; a scroll with a trigger or key; a speed or wait its action doesn't use; a floor that carries things but doesn't scroll |
| The map's script's mistake, by its line ([script.md](../formats/script.md)), with which the map plays without its script | A Run Script wall whose tag has no `on trigger` block in the script; a script's `on trigger` no wall sets off, `on enter` for a tag no sector has, or `on killed` for one no monster has; a script's `special` or `light` for a tag no sector has, or `spawn` for one no Teleport Destination has |
| | A wall set off when its tagged monsters die on a skill none of them is on, or with a key |
| | A ladder between level floors, with nothing to climb; water at or under its sector's floor, which is dry |
| | A solid wall set to break, which can't; an opening that breaks with no middle texture, stopping all unseen |
| | A push wall not on a free-standing block, so there's nothing to push; pushed against a wall, so it can't move; meeting a wall short of its distance (how far it gets, and how far it would go); pushed by walking over or shooting it, which does nothing |
| | In a project, a travel when no episode has floors, or to a floor beyond the most any has (a map's checks don't know which episode it's in); a travel for monsters too. A travel counts as the map's exit |

A name that names nothing is an error, as a thing Strata doesn't
know is: it's never meant, and play makes do without it (a
warning pattern, the first sky, silence, the episode's end). Maps and
music files are found in any case, as play finds them. A music file
that's there but can't be played isn't found by the checks. Every frame
of Strata's own things and weapons comes with it; the frames that can be
missing are those `things.ini` gives a thing or a weapon, the thing's
`editor_frame` among them ([things.md](../formats/things.md)), when
`sprites/` has no picture of that name.

A sector drawn with an edge close beside an existing wall finds the
sector between the two from a point a quarter unit out from the edge,
nearer than any other wall can be. That's how a block drawn 1 unit
from a room's wall gets the room as its outside on that side too.

The shapes are checked as the editor joins them: points within 0.5 of
each other are in the same place, and a vertex within 0.5 of a wall is
on it. Walls lie along each other when the shorter's ends are within
0.5 of the longer's line and they share more than 0.5 of it; they cross
when each has its ends either side of the other and no end on it. A
wall's sides are tested a little beside its middle, a quarter of a unit
or a quarter of its length out, whichever is less. Sectors that aren't
closed, or have walls crossing or on each other, aren't tested for which
side of their walls they're on, as their inside means nothing until
that's mended. Each wall is compared only with those in the same cells
of the map's wall grid, so a map of 45,000 walls is checked in about a
twentieth of a second in a release build, where comparing every pair of
its walls takes about twenty seconds.

The heights are checked for the player
([gameplay.md](gameplay.md#the-player)). An opening is too low when the
space between its higher floor and its lower ceiling is less than 56,
though its floors are within a step of each other; with a sill too high
to climb as well, it's a window, which the player can't reach to try.
A step is found by walking the map from the first player start: up 24 at
most, down any height, through openings 56 high, and by teleporters to
the first destination with their tag, as play takes them. A sector
reached across no opening but one too high to climb, which the player
fits, is said once, at the first such wall.
Jumps aren't counted, so a ledge meant to be jumped onto is warned of.
Openings that are impassable are left out, as are those with a door,
lift, floor or crusher special and no tag, and those of a sector such a
special moves: they're low or high until they move, and count as a way
through. With a tag, a special moves the sectors tagged so. With none, a
door moves the closed sector beside it, which it opens from the other
side, and a lift, floor or crusher the sector across from where the walk
can set it off, if play would move that sector from the heights the map
gives it: a lift down to a floor beside it more than half a unit lower,
a lowered floor to any lower one, a raised floor to a higher one, and a
crusher's ceiling down to 8 above its floor. One that goes off once is
used up the first time it moves something. So the room a special is set
off from is still checked unless play can move it too: a lift used from
on top finds nothing lower beside the room below to take it to. Making
an opening impassable says it's meant to stop the player, as a window
does.

### Undo, saving and testing

F1, or **Help** on the toolbar, lists every key of the editor, in 2D
and 3D; Up, Down, PageUp, PageDown and the wheel scroll the list.

Ctrl+Z and Ctrl+Y undo and redo, 200 steps. What turns out to change
nothing, like a click that selects or light already at its limit, takes
no step and leaves what there is to redo. A nudge repeated is one
step: the wheel on one of the panel's fields, PageUp and PageDown, the
light's + and -, and the 3D view's arrows on a wall's offsets, again and
again to the same selection (in 3D, the same floor, ceiling or wall
side), each within two seconds of the last, with nothing else changed
between and nothing undone since. Undo and redo bring back the mode and
the selection the map had, as well as the map: undone, what was
selected before the change; redone, what was selected when it was
undone. Each step keeps the map without what's worked out from its
shape, the grid of walls and each sector's list of walls, which are
worked out again when it comes back. Ctrl+S saves the map,
whatever its problems, saying how many errors it has. F9 plays the map
from its player start at the skill chosen on the panel, Shift+F9 from
the 3D camera; in play, Escape and **Back to the Editor** return to the
editor as it was. Quitting with the map unsaved asks first.

## In Reluva

`Editor` (`src/engines/strata/editor/editor.cpp`, with its drawing in
`src/engines/strata/editor/editor_draw.cpp`, its input in
`src/engines/strata/editor/editor_input.cpp`, its panel and popups in
`src/engines/strata/editor/editor_panel.cpp`, and joining what's dropped,
copying and pasting sectors and prefabs in
`src/engines/strata/editor/editor_geometry.cpp`); the operations on maps,
which the tests use too, in `src/engines/strata/editor/edit_ops.cpp` and,
for textures (lining up, replacing, finding and pasting the look),
`src/engines/strata/editor/texture_ops.cpp`, and the checks in
`src/engines/strata/editor/checks.cpp`.
`reluva-tool strata check` runs the same checks on a project and every
map in it, through `checkAll()`: it lists first what of the project's
textures, sprites, sounds and `things.ini` couldn't be used (as
warnings, which the editor doesn't list), then the project's problems,
then each map's, and exits with 1 if a map doesn't read or there's an
error. Given `demo`, it checks the demo's maps as built, with only
Strata's own music.

## Sources and checks

- **Where the facts come from:** Strata's own code; the editor is its
  own.
- **How it was checked:** `strata.unit.maps` draws, deletes and checks
  maps with the editor's operations, joins what's dropped, pastes
  sectors and reads prefabs with them, and lines up, replaces and pastes
  textures; `strata.unit.checks` makes a map
  for each of the checks of shapes, heights and names, and one too big
  to check pair by pair, and checks a project's episodes and frames,
  and what `reluva-tool strata check` lists of a project made to have
  a problem of each kind, and of the demo; `strata.unit.editor` pastes
  settings, lines up and replaces textures and selects by them with the
  keys and the panel, and drags rooms together, copies and pastes them
  and saves and inserts prefabs; `strata.engine` draws a room in the editor with
  the mouse and saves it; `reluva-tool strata tour` pictures the editor
  in 2D and 3D ([TESTING.md](../TESTING.md#automated-checks)).
