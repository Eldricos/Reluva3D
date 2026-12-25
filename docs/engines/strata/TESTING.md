# Strata: testing

## Automated checks

### Unit tests

`tests/engines/strata/unit/`, a file per topic, each a suite
`strata.unit.<topic>`, on projects and maps made in the tests:

| Suite | What it checks |
|---|---|
| `strata.unit.detection` | Finding projects: none in an empty folder or one whose `strata.ini` has no `[game]`; the demo and an empty project found by their titles; Verify Game Files failing on a broken map and a missing first map; the launcher's hooks (controls, options, icon, reasons) |
| `strata.unit.editor` | The editor driven by the mouse and keys: Delete and Ctrl+Z doing nothing in the middle of a drag, the mouse moving on between them; Escape putting a drag back; what the 3D view picked, then undone, and a new map opened, changing nothing; the renderer's wall picks naming the sector they're seen from |
| `strata.unit.frontend` | A menu line that can't be chosen choosing nothing when clicked, and a menu just opened taking no clicks meant for the one under it; the launcher's options against the game's `options.ini`, each holding until the other changes it; the tally after an exit waiting its half second before a key goes on, at 30 frames a second as at 240; the ending holding its first second though the key that left the last tally is still down |
| `strata.unit.maps` | Every demo map written as `.smap`, read back and written the same; broken maps refused with the line at fault, and a vertex too far out; an unknown texture kept, and one with spaces in its name; drawing rooms beside and inside each other; deleting sectors, vertices and walls, several walls at once, and a vertex where another not joined to it stands; a selection dragged to the map's edge stopping whole; splitting walls in half, and one too short left alone; removing a message and renumbering what shows the others; making doors and lifts; the editor's checks finding what's wrong, and nothing on the demo's maps; `things.ini`'s values out of range warned of and left as they were; `strata.ini` written back with what it didn't know; a new project refusing a folder with a project or maps in it, whatever the case of their names |
| `strata.unit.specials` | Every action set off by every walk, use and shoot trigger in rooms built for it, the once ones used up and the repeat ones doing it again; a key on any trigger wanting its keycard; every name maps used before `trigger=` read as it was and written the new way; the new form read in any order and written back the same, speeds and waits to their least and most; unknown names, speeds and waits out of range, and a trigger, key, speed or wait with no special, refused at their line; every action set off by the last of its tagged monsters dying, once and only then, its key ignored; the death by a shot, an explosion, a crusher, a telefrag and the cheat, a second monster's death waited for, a lamp or barrel with the tag not counting, a killed wall's teleport telefragging the next tag's last, no monster on the skill played never setting it off, and a save between the deaths; a wall's own speed moving each kind of mover, and scrolling, that fast, and its own wait holding a door open and a lift down that long; a mover saved midway going on as it started, whatever its wall has after; a used special staying used in a save, and a trigger, action, key, speed or wait out of range refused, a mover's too; the editor's checks of specials nothing sets off, walk triggers nothing crosses, scrolls with triggers and speeds and waits their actions don't use, and killed walls with no tag, no monster with theirs, a skill none of them is on, or a key; a new action in the editor keeping the trigger, key, speed and wait it can |
| `strata.unit.world` | Played on the demo's maps: a door opening, letting the player through and closing, from either side and from inside, the secret closet behind its door left alone, and a door made before the room beyond it; the blue door wanting its keycard; the courtyard lift; the exit switch; the bridge raised by its switch, and by the brute's death; the reactor's teleporter; finding the secret closet; picking up a clip; the coolant floor hurting, and not in the hazard suit; the pistol killing a grunt; a monster waking and coming, and waiting its reaction time; more monsters on a harder skill; a brute hurt by a rocket's blast, though not by another brute's; a monster blasted against a blockmonsters line held; a terminal read only in front of the first wall, and not down in a pit below the player's feet; a saved world loaded into a new one going on tick for tick as the one saved; a save of another map refused, one whose textures were added in another order loaded by their names, and damaged saves refused |

### The basic engine test

`strata.engine` (`tests/engines/strata/engine.cpp`), without a window: it
makes the demo project, then, as the launcher would, plays it from the
title through New Game into its first map, walks, quicksaves and closes
the window; continues from the quicksave, and refuses a save that isn't
there; opens the editor, draws a room with the mouse and saves the map;
and checks the project still verifies. What it sees is compared with
`tests/engines/strata/data/engine-record.txt`.

### The game-files test

None: Strata needs no files but those its tests make.

### What the automated checks don't cover

- **How it looks and sounds**: `reluva-tool strata tour <project folder>
  <out folder>` plays a project through its title, its first map, the
  menu and the editor, and saves pictures to look at; listening needs a
  playthrough.
- **Whether the demo is fun**, and how hard its skills are
  ([UNCONFIRMED.md](UNCONFIRMED.md#guessed)).
- **A gamepad**, and the launcher's focus pause.

## A playthrough by hand

1. `reluva-tool strata new <folder>`, add the folder in the launcher, and
   start it: the title over a turning view of *Arrival*, its music
   playing.
2. **New Game** at each skill: the monsters on the easy skills are
   fewer.
3. In *Arrival*: read the terminal on the platform; open the door (Use);
   find the secret closet behind the hall's south wall; ride the
   courtyard's lift to the ledge; use the switch in the exit room. The
   tally shows kills, items, secrets and time against the par.
4. In *Reactor Depths*: the coolant pit hurts, and the hazard suit stops
   it; the blue keycard is on the balcony up the steps; the reactor's
   pad teleports to the hub; the red door wants the red keycard.
5. In *Command Spire*: the switch in the arena's west wall raises the
   bridge over the lava, and so, without it, does killing the brute; the
   ending after its exit.
6. Quicksave (F6) and quickload (F9) in the middle of a fight; save to a
   slot, quit to the title, and load it; **Continue Game** in the
   launcher.
7. The automap (Tab): only the walls seen, until the map scanner shows
   the rest.
8. **Game Options → Start In: Level Editor**: draw a rectangle (R), make
   it a door (O), check the map (F5), play it (F9), return with Escape and
   **Back to the Editor**, undo (Ctrl+Z), save (Ctrl+S), and quit with
   the map unsaved to be asked.
9. A gamepad: move, turn, fire, use and the menu.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | The demo, as `reluva-tool strata new` makes it | Linux, without a window | Every automated check above, and `reluva-tool strata tour`'s pictures of the title, the first map, the automap, the menu and the editor in 2D and 3D |
