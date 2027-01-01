# Strata: known differences from the original

Strata has no original: it's an engine of Reluva's own, in the style of
the early first-person shooters, not a copy of any of them. This page
says what it leaves out of what such games had, what it does its own
way, and what Reluva adds around it. What hasn't been tried by hand is in
[UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **Its own maps, textures, monsters and sounds.** Strata reads no other
  game's files and draws on none of their looks: its maps are its own
  text format ([smap.md](formats/smap.md)), and everything it shows or
  plays is made by its own code ([content.md](systems/content.md)).
- **Mouse look.** The view looks up and down, as later games of the kind
  did, by moving the horizon, so walls stay upright
  ([rendering.md](systems/rendering.md#looking-up-and-down)). *Mouse Look*
  off, with *Autoaim* on, plays as the earliest ones did.
- **Jumping.** Space jumps about 43 units, which no map needs: the demo is
  made to be played without it.
- **Marks on the walls.** Bullets leave holes and blasts scorches
  ([gameplay.md](systems/gameplay.md#marks-on-the-walls)), as the games
  after them did; theirs left none.
- **Walls and scenery that break** when shot or blasted
  ([gameplay.md](systems/gameplay.md#what-breaks)), as the games after
  them had.
- **Crouching, ladders and swimming**, from the games after them
  ([gameplay.md](systems/gameplay.md#the-player)). None of the three
  had them; a map that uses none of them plays as before.
- **A larger window.** The game draws its menus and status bar at
  1280 by 800, and the 3D view at 640 by 400 (*High*), 320 by 200 (*Low*)
  or the full window.
- **Saving anywhere, and an autosave** at the start of every map.
- **The level editor is part of the engine**, as it was in none of the
  games of the time, and plays the map being edited without leaving it.

## Bugs fixed

None: there's no original to have them.

## Not yet as the original

What games of the kind had that Strata doesn't:

- **Network play is for one game at a time**
  ([network.md](formats/network.md)). Nobody joins once a game has
  started, and a player who leaves ends it for everyone. The input delay
  is chosen at the start and kept. Players behind one router, or met
  through a meeting server, play through the host.
- **A network game can't be saved**, only recorded: every machine would
  have to save on the same tick. A split screen game can be saved and
  recorded, a network game recorded from part way through its map.
- **Players 2 to 4's pads have a fixed layout:** the launcher binds
  player 1's controls only.
- **A demo is one map** ([recordings.md](formats/recordings.md)): it
  ends with the map, and loading, or starting a map from the menu, ends
  it too. One of a map changed since isn't played.
- **A scrolling floor carries nothing:** its texture moves, as drawn, but
  what stands on it stays put.
- **A project's moving textures are frames, not rules:** numbered
  pictures (`NAME_1`, `NAME_2`…) or a painted texture's `frames=` in
  `textures.ini` step from one frame to the next; nothing scrolls or
  warps a wall's texture as it's drawn.
- **No sloped floors, and no rooms over rooms.** A place on a map is in
  one sector, with one floor and one ceiling.
- **No swimming:** water and slime are floors that can hurt.
- **A push wall moves in tick steps:** the view draws it where it is at
  each tick, not between ticks as it draws moving floors, so its slide
  looks a little less smooth than theirs. A push wall needs a block
  standing free, not a wall of the room
  ([gameplay.md](systems/gameplay.md#push-walls)).
- **Classic Rules are for one player.** A game of several has no lives:
  a player killed comes back, as in Doom
  ([gameplay.md](systems/gameplay.md#score-and-classic-rules)).
- **The launcher's pause and frame cap aren't offered**, not yet having
  been tried by hand on displays; Escape pauses the game in its menu.

## Additions outside the game

- `reluva-tool strata` commands to make projects, check and draw maps,
  render views and play a project through without a window
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-tools)).
- The launcher's details, icon, readme, Verify Game Files, Continue Game,
  Game Controls and Game Options ([README.md](README.md#using-it)).
