# Strata: the 3D view

> **Status:** done · **Code:** `src/engines/strata/render/renderer.cpp` · **Checked against:** pictures drawn by the tools · **Confidence:** from the code unless marked

## Overview

The view is drawn in software, a column of pixels at a time, in 256
colours: walls of any length at any angle, floors and ceilings at any
height in each sector, a sky, see-through grates, and sprites for
monsters and items, all darker with distance and in dim sectors. Walls
always stand upright; looking up and down moves the horizon.

## How it works

### Columns

For each column of the picture, a ray goes from the eye across the map.
In the sector the eye is in, the nearest wall the ray leaves by is found
(so a sector needn't be convex). A solid wall is drawn from the
column's top window to its bottom window and ends the column. An
opening draws what of the next sector's ceiling and floor is lower and
higher than this one's, as the upper and lower parts of the wall, then
narrows the column's window to the opening, and the ray goes on into the
next sector. Between walls, the column's spans of ceiling and floor are
drawn down to and up from them. Up to 256 sectors are crossed in a
column.

In the next sector the ray looks for a wall it leaves by a little past
where it came in, so as not to meet that wall's neighbours again at the
corner it came by. A ray in exactly at a corner may leave there at once,
so when it finds nothing past its way in, it leaves by the wall through
that point. An eye standing on a wall of its own sector (the editor's 3D
view can stand anywhere) starts its rays a thousandth of a unit inside,
as from the wall itself the rays leaving by it would find nothing to
draw.

### Floors, ceilings and the sky

A floor or ceiling pixel's distance follows from its row and the plane's
height; its texel is the map point there, a texel a unit, so a floor's
texture lines up across sectors whatever their shapes, moved by the
sector's offsets and, for a floor, its scroll by the tick drawn
([smap.md](../formats/smap.md#sectors)). The whole texels they move it
by are added to the texel's column and row as whole numbers, and only
the rest to the point, so an offset of the texture's size draws it
exactly as none does. A ceiling of `SKY` shows the
map's sky instead: a picture wrapped once around the view, moving with
the view's angle, not its place.

### See-through walls and sprites

A middle texture on an opening (bars, a grate) and every sprite are
drawn after the walls, farthest first, each pixel only where it's nearer
than what's there. A sprite is scaled by its distance, stands on its
thing's floor (or hangs from the ceiling), and is lit by its sector,
unless it glows: a frame whose colours are all in the palette's last 16
is drawn at full light, as are flashes and explosions. A `shadow`
thing darkens one pixel in four of what's behind it, a different one
each tick.

A monster is drawn as the side of it the eye sees, of eight, by the
angle from it to the eye less the way it faces
([content.md](content.md#sprites)). A side drawn as the opposite one
mirrored is mirrored about the thing's place, so a picture standing off
its middle stands as far the other way. In the editor's 3D view a
thing's `editor_frame` turns the same way, by the angle it's placed
at.

A `translucent` thing, or the middle of a wall flagged so, is drawn
half see-through: each pixel half its own colour and half what's behind
it, as the nearest of the palette's opaque colours, from a table of
every pair built the first time one's drawn. A half see-through wall is
drawn after its strip's sprites, still farthest first, so a thing behind
it shows through and a thing before it covers it; a half see-through
thing before another such wall is seen through to what's beyond the
wall, not to the wall.

### Light

The palette has 15 colour ramps of 16 shades and 16 glowing colours
([content.md](content.md#the-palette)). 32 light levels are tables from
each colour to its darker shade. A pixel's level is its sector's light
(0 to 255), a quarter brighter close by and falling with distance, to
half that at 1,400 units.
Walls running north and south are drawn a little darker than those
running east and west, so corners show. Sectors' lights can flicker,
strobe or glow ([gameplay.md](gameplay.md#sectors)).

A shot lights the view: while a weapon's muzzle flash lasts, its
`flash_light` ([things.md](../formats/things.md#weapons)) is added to
every sector's light before it falls with distance, up to 255, so near
walls brighten most and a dark room shows. Its last tick adds half, so
the light falls away rather than going out at once, and *Less Flashing*
makes it a third. Doom brightens the view as its guns fire, which is
where the idea comes from (*inferred*, from how it looks in play); how much, and the
half on the last tick, are our own design, from what looked right on the
demo's maps, not Doom's numbers. Things that glow and the weapon in hand,
already at full light, don't change.

With light goggles on ([gameplay.md](gameplay.md#items)) the view is
drawn at full light with no fading by distance, as if every sector had
light 255; sector fog still hides what's far in it.

A sector's light can have a colour, and a sector can have fog
([smap.md](../formats/smap.md#sectors)). Each colour and fog has its own
light tables, made from the plain ones the first time a sector with
them is drawn: each colour darkened as by the light, its red, green and
blue then each scaled by the tint (white's are all 1), and then, in 16
steps by its distance ahead, the way from that to the fog's colour,
wholly at 1,024 units. Every pixel in the sector takes them: walls,
floors and ceilings, masked walls, and the things standing in it. A
glowing colour keeps its colour in a tint, but not in fog. The weapon
takes its sector's tint, not its fog, being so near. A sector with
neither is drawn by the plain tables, exactly as before.

The light and fog belong to the sector a pixel's surface is in, not the
one the view is in: looking from a foggy room into a clear one, the
clear one is clear, and an opening's upper and lower walls are drawn as
the near sector's. A colour map is 256 bytes, so all of a colour's and
fog's tables are 128 KB, made only for the ones a map uses.

### Looking up and down

The view's pitch moves the horizon up or down the picture, up to 45% of
its height either way, so that verticals stay vertical. Climbing and
swimming keep to the same limit: what needs to go straight up or down
does so with keys ([gameplay.md](gameplay.md#swimming)), not by looking
further, so the view is never more than a sector's floors and ceilings
can draw.

### Water

A sector's water is drawn as one more plane, in place of the floor from
above the surface or of the ceiling from under it: so its surface is a
floor or ceiling drawn as any other, the depth buffer hiding what's
beyond it, things in the water among them, as solid as a floor. The
surface isn't see-through, and doesn't move but as its texture's
animation does; offsets and scrolls aren't applied to it. Under the
surface, the view is tinted ([interface.md](interface.md#the-status-bar)).
Where the surface is higher than the floor beside it, the wall between
needs a lower texture there, as any step down does, or the gap is drawn
empty: the map checks say so.

### Openings that break

An opening's middle texture, a grate's, is drawn once from the
opening's top (or, lower unpegged, up from its bottom). One that breaks
([gameplay.md](gameplay.md#what-breaks)) has its texture repeated up and
down instead, so a cracked wall or a pane fills the opening whatever its
height, as it stops whatever its height; after it breaks, its broken
texture is repeated the same way.

### Marks on the walls

A wall's holes and scorches ([gameplay.md](gameplay.md#marks-on-the-walls))
are drawn over its texture where it's drawn, each pixel within a mark
darkened: shaded again by a darker colour map. A hole is nearly black
in its middle and darker round it; a scorch is darkest in its middle,
ragged at its edge by a pattern of 2-unit squares made from the mark's
own number, so that it stays put on the wall and no two are alike. Marks
are found by their wall, so a column looks only at its own wall's, and
the later are drawn over the earlier. Under fog, a mark darkens the fog
as well as the wall, so it shows a little more through fog than the
wall does. The editor's 3D view shows none: they're the game's.

### Between ticks

The world moves 60 ticks a second ([gameplay.md](gameplay.md#how-it-works)),
and each frame is drawn between what the last tick began with and what
it left, by how far the clock has gone towards the next tick: the
player's place, eye, angle and pitch, each thing's place and height, and
each sector's floor and ceiling move smoothly at any frame rate. The view
is so drawn up to a tick (1/60 s) behind the world, all of it by the same
clock, so what rides a lift stays on it. The angle goes the short way
round, past west as anywhere else. The eye moves as a whole, not only
the feet under it, so its bob and its easing back after a step or a
landing are smooth too. A plane that something moves at once within a
tick is drawn moving over that tick. A menu holds that clock still with
the world, so on resuming the view goes on from where the menu stopped
it, not back towards the last tick's start.

The mouse is the one exception to that clock: it turns the view, and
looks up and down, as it moves, not a tick later. Its motion that no
tick has taken yet is added to the drawn angle and pitch (the pitch
still stopping at 45%), and once a tick takes it, it's drawn whole, not
eased in again, so the view doesn't step back. What the pitch couldn't
take past 45% isn't kept, so the view looks back the moment the mouse
does; and a tick that centres the view eases it level from where the
mouse had it. Motion shown just as the game pauses, or as a quickload
finds no quicksave, is kept for the next tick played, so the view
doesn't turn back under the menu. This is for the feel of
the mouse, which would otherwise answer a tick late. It's no guess: the
next tick turns the player by exactly that motion, whereas where the
player will be a tick from now can't be known before the tick is played
(a wall, a step, a lift). So turning with the mouse is drawn up to a
tick ahead of the place; turning with the keys or a pad, like everything
else, is drawn between ticks. A dead player's view doesn't follow the mouse, as
their ticks take no turning.

A jump is drawn at once, not swept to: the map's start, a loaded game,
the player put somewhere (the editor's test play from its view), and a
teleport (a tick's, or one that Kill Every Monster sets off), after
which everything is drawn as the teleport left it until the next tick,
what the mouse turned and looked in the last one too.

Only the picture moves so: the world's rules see only the world's own
state, the sectors' own heights among it, so a map plays out the same at
any frame rate. The automap keeps to the sectors' own heights too: it
shows only whether two sides' heights differ, which a tick's difference
can't be seen in.

### Picking

For the editor's 3D view, the renderer can keep what each pixel shows
(which wall and which part of it, which floor, ceiling or thing, and how
far away), so a click selects it ([editor.md](editor.md#the-3d-view)).
A thing's distance is kept apart from the walls' and planes', as things
don't hide one another by it: they're drawn from the farthest to the
nearest.

## In Reluva

`Renderer` (`src/engines/strata/render/renderer.cpp`) draws into a
`Frame` of palette indices; the game turns it into the window's colours
at its *Detail* (640 by 400, 320 by 200 or the whole window), with the
palette's tints for damage, pickups, the hazard suit and the shield.
Drawing a column at a time, it keeps the picture, the distance of each
pixel and what each shows column by column, and turns the picture into
the `Frame`'s rows only once it's done: in a `Frame`'s rows, each pixel
down a column would be a row's length from the last, in a cache line of
its own, which took half a frame's time at 1280 by 720. A picture of
320 by 200 or more is drawn on every core, in strips of 16 columns each
drawn whole by one thread: its columns, then the things over them,
clipped to them, farthest first. A thing's pixels need only their own
columns' distances, so the picture is the same however the strips are
shared out, to the pixel; only the list of walls seen is written by
every strip. Smaller pictures, which take less time to draw than threads
do to start, are drawn on one.
`playerCamera`, `worldSprites` and `drawnPlanes`
(`src/engines/strata/app/view.cpp`) place the view, the things and the
planes between ticks, from the previous state the `World` keeps for
drawing (and never saves), and `Game::camera`
(`src/engines/strata/app/game.cpp`) adds the mouse's motion not yet
ticked; `Renderer::render` draws the planes at the
heights it's given, and at the level's own when none are given (the
editor's 3D view, `reluva-tool strata render`) or not one for each
sector.
`reluva-tool strata render` draws a map's view to a PNG: from its player
start, at eye height, or from `x y z angle pitch` given (the angle in
degrees, the pitch from -1 to 1), 640 by 400 or a `width height` from 1
to 8192. Anything else, a number not finite or a place no map could
reach, gets its usage and no picture.

## Sources and checks

- **Where the facts come from:** Strata's own code. The method (rays
  through the openings between sectors, a column at a time) is a
  textbook one, written anew for this engine.
- **How it was checked:** by looking at pictures from
  `reluva-tool strata render` and `reluva-tool strata tour`, of every
  demo map ([TESTING.md](../TESTING.md#last-checked)); and by
  `strata.unit.render`, which draws every pixel of views from all over
  the demo maps, their walls and corners included, keeps checksums of
  fixed views, and checks what's picked and that a wall hides a thing.
