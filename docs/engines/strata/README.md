# The Strata engine

Strata is an engine of Reluva's own, not a reimplementation: it runs
first-person shooters in the style of the early 1990s, on maps of
sectors with floors and ceilings at any height, and has a level editor
built in. Each game made with it is a folder of its own, a *project*,
so the engine is for a family of games, all of one kind. Its id is
`strata`, in `src/engines/strata/`.

## Games

Every folder with a `strata.ini` is a game, as is a folder holding one
packed into a `.spak` file ([pack.md](formats/pack.md)); the launcher
shows it by the title that file gives.

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| Any Strata project | `project` | Its own author | Reluva | Every folder with a valid `strata.ini` ([project.md](formats/project.md)) | Playable, with the editor |
| Any packed Strata game | `project` | Its own author | Reluva | A folder holding one `.spak` file with a valid `strata.ini` ([pack.md](formats/pack.md)) | Playable, not editable |
| Outpost Strata (the demo) | `project` | The Reluva contributors, 2026 | Reluva | Made by `reluva-tool strata new` | Three maps, played start to end |

## Where it stands

A whole game runs: a title screen over a slowly turning view of the
first map, new games at five skills, saved and loaded games (eight
slots, a quicksave and an autosave), an options menu, the 3D view with a
status bar, an automap, terminals with the map's messages, a tally after
each map and an ending. The world has doors, keyed doors, lifts,
switches, walk-over lines, raising and lowering floors, crushers,
teleporters, scrolling walls, flickering and glowing lights, damaging
floors, secrets, six weapons, six monsters, armour, powerups and keys
([gameplay.md](systems/gameplay.md)).

The editor draws, changes and checks maps in 2D and 3D, and plays the map
being edited at once ([editor.md](systems/editor.md)). Everything a game
shows or plays is made by the engine itself until a project brings its
own: textures, sprites, sounds and music ([content.md](systems/content.md)).

Demos are recorded in the game and played back by its title
([recordings.md](formats/recordings.md)). Two to four can play co-op or
deathmatch on one screen split between them
([gameplay.md](systems/gameplay.md#several-players)), or over a network,
each on their own machine, found on the local network, through a
meeting server or by address
([interface.md](systems/interface.md#network-game)). What's still
missing is listed in
[KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#not-yet-as-the-original).

## Using it

To try the demo, make it and add its folder to the library:

```sh
reluva-tool strata new ~/Games/outpost-strata
```

`reluva-tool strata new <folder> empty` makes a project of one room to
start a game of your own from. **Add Game** in the launcher finds either.
To hand a game out, `reluva-tool strata pack <project folder> <file.spak>`
puts it in one file, once the checks find no errors in it.

The keys, all of which **Game Controls** can change: W, A, S, D to move
and step aside, the arrows to move and turn, the mouse to turn and look,
the left button or Ctrl to fire, E or Enter to use (doors, switches,
terminals), Space to jump, Shift to run (or walk, with *Always Run*),
1 to 6 or the wheel for the weapons, Page Up and Page Down to look and
End to look ahead again, Tab for the automap, F6 and F9 to quicksave and
quickload, T to say something in a network game, Escape for the menu. A gamepad works as well
([interface.md](systems/interface.md#controls)).

**Game Options:** *Start In* opens the title screen or the level editor;
*Detail*, *Always Run*, *Autoaim*, *Mouse Look* and *Brightness* set what
the game's own Options menu starts with.

In the editor, F1 lists every key; [editor.md](systems/editor.md) has
them all. F9 plays the map from its player start, Shift+F9 from where the
3D view stands, and Escape in play then **Back to the Editor** returns.

**In the launcher:** its details, icon (the project's `icon.png`), window
title, readme, Verify Game Files (every map read, every episode's first
map there), Continue Game, Game Controls and Game Options. Manual pause
and the frame cap aren't offered, each with its reason in the details
panel. With the launcher's mouse confinement on, the window holds the
pointer only in play and while the right button looks around in the
editor's 3D view; the menus and the rest of the editor let it go.
Controllers are read as SDL gives their events, so Game Controls can
tell when two bindings are the same input.

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| [formats/](formats/) | [project.md](formats/project.md) (a project's folder and `strata.ini`), [smap.md](formats/smap.md) (maps), [things.md](formats/things.md) (`things.ini`), [saves.md](formats/saves.md) (saved games and options), [recordings.md](formats/recordings.md) (demos), [lockstep.md](formats/lockstep.md) (lockstep play's packets), [network.md](formats/network.md) (a network game's packets), [pack.md](formats/pack.md) (a game packed into one file), [script.md](formats/script.md) (a map's script) |
| [systems/](systems/) | [gameplay.md](systems/gameplay.md), [rendering.md](systems/rendering.md), [content.md](systems/content.md), [interface.md](systems/interface.md), [editor.md](systems/editor.md) |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | What it leaves out, and what's added around it |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been tried by hand yet |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | How it was made, as there's no original to work out, and the tools |

## Code

| Path | What |
|---|---|
| `strata.cpp` | The `MetaEngine` (detection, the launcher's hooks) and the `Engine`, switching between the game and the editor |
| `project.cpp` | A project's folder and `strata.ini` |
| `world/` | The map: vertices, walls, sectors, things, and the specials walls and sectors have |
| `formats/` | The `.smap` map files |
| `content/` | The palette, and the built-in textures, sprites, sounds and music |
| `render/` | The 3D view: walls through openings, floors, ceilings, sky and sprites |
| `game/` | The rules: the player, monsters, weapons, items, movers and specials |
| `app/` | The game's front end: menus, the status bar, the automap, saves, sound, controls |
| `editor/` | The level editor, its operations on maps, and its checks |
| `starter/` | The demo episode and new projects |
| `metadata/` | The launcher's details for Strata's games |
| `tools/` | `reluva-tool strata` commands (`reluva-tool help strata` lists them) |

## Tests

- `reluva-tests strata` runs its unit tests and its engine test
  (`tests/engines/strata/`).
- There's no game-files test: every test makes the project it needs.
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Project:** a game made with Strata, a folder with a `strata.ini`
  ([project.md](formats/project.md)).
- **Sector:** an area of a map with one floor height and one ceiling
  height, bounded by walls ([smap.md](formats/smap.md)).
- **Wall:** a straight line between two vertices; one-sided bounds the
  map, two-sided is an opening between two sectors.
- **Special:** what a wall does (its action: open a door, start a lift,
  end the map) when its trigger sets it off (used, walked over, shot,
  its monsters killed) ([gameplay.md](systems/gameplay.md#specials)).
- **Tag:** a number joining a special to the sectors it works on, and to
  the monsters whose deaths set it off.
- **Mover:** a floor or ceiling on its way somewhere: a door, a lift, a
  crusher.
- **Unit:** the maps' measure: the player is 32 wide and 56 tall.
- **Tick:** a sixtieth of a second, the step the world moves in.
