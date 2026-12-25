# Strata: testing

## Automated checks

### Unit tests

`tests/engines/strata/unit/`, a file per topic, each a suite
`strata.unit.<topic>`, on projects and maps made in the tests:

| Suite | What it checks |
|---|---|
| `strata.unit.checks` | The editor's checks of maps and projects, each found on one made to have it and quiet on rooms drawn beside and inside each other: walls crossing, and lying along each other; vertices in the same place but not joined, and on a wall not split there; a solid wall turned round, an opening's sectors swapped, a room dragged into another and one lying on another's side; an opening too low, but not as a door, a window or made impassable; a platform too high to climb, said once, but not a step of 24 nor with a stair, a lift or a teleporter to it; a texture no file has, said once, but not on a solid wall's back; a sky that's no texture; a secret exit with no secret next map, and the other way round; in a project, next maps, secret next maps and music that aren't there, found in any case, and nothing looked for out of one; an episode starting at no map, and a frame gone, of a thing and of a weapon, and each of a thing `things.ini` makes with frames `sprites/` hasn't; what the editor lists for a map of the demo, and with these added; what `reluva-tool strata check` lists, and how many errors, for the demo and for a project with a missing episode start, a next map that isn't there, a map that doesn't read and a picture that isn't one; and a map of 45,000 walls checked in under a second; a thing's `editor_frame` that `sprites/` hasn't, found as its states' frames are |
| `strata.unit.detection` | Finding projects: none in an empty folder or one whose `strata.ini` has no `[game]`; the demo and an empty project found by their titles; Verify Game Files failing on a broken map and a missing first map; the launcher's hooks (controls, options, icon, reasons) |
| `strata.unit.editor` | The editor driven by the mouse and keys: Delete and Ctrl+Z doing nothing in the middle of a drag, the mouse moving on between them; Escape putting a drag back; a room drawn south of the hall and dragged against it opening onto it, the hall's texture above, and one undo taking the drag and the join back; a triangle's corner dropped on another's taking the triangle away; Ctrl+Shift+C and Ctrl+Shift+V copying that room and pasting it at the mouse, opening onto it and selected, while Ctrl+V's settings had nothing to paste, and one undo taking the paste away; that room saved as a prefab from the Prefabs popup, a bad name refused and a prefab replaced once asked, then inserted: refused across a wall, pasted at the mouse instead, and inserted where there's room; a broken prefab, and one gone since the list was drawn, refused with the reason, the map left as it was; what the 3D view picked, then undone, and a new map opened, changing nothing; the renderer's wall picks naming the sector they're seen from; Ctrl+V pasting an opening's look onto a solid wall leaving it a texture, and a solid wall's onto an opening keeping its back and adding no grate, Ctrl+E pasting the special and tag too, and a sector's look its floor's texture but not its height; L and Shift+L in 3D lining the texture up as the edit operation does, each undone in one step; the panel's Align across from one wall and across two selected; R in 3D replacing the texture under the mouse across the map; the panel's Replace a texture, and Select walls with a texture; the panel's Speed, Wait, Set off by and Key, with several walls selected, changing only those whose actions take them |
| `strata.unit.frontend` | A menu line that can't be chosen choosing nothing when clicked, and a menu just opened taking no clicks meant for the one under it; the launcher's options against the game's `options.ini`, each holding until the other changes it; the tally after an exit waiting its half second before a key goes on, at 30 frames a second as at 240; the ending holding its first second though the key that left the last tally is still down; the view turning and looking with the mouse before a tick takes the motion, the world only as it does, that tick moving the view no further, the view stopping where looking up does, and a dead player's view not following the mouse; with the same keys held, every tick the world plays the same at 30 frames a second as at 240; a weapon with no ammunition, whichever it is, named in the status bar's slot for it |
| `strata.unit.maps` | Every demo map written as `.smap`, read back and written the same; broken maps refused with the line at fault, and a vertex too far out; an unknown texture kept, and one with spaces in its name; drawing rooms beside and inside each other; deleting sectors, vertices and walls, several walls at once, and a vertex where another not joined to it stands; a selection dragged to the map's edge stopping whole; splitting walls in half, and one too short left alone; what's dropped joined to what it touches: a room against another's wall opening onto it, whole and in part, with the right textures and facing, a corner merged onto another, a collapsed triangle taken away, alone and between two sectors, and rooms dropped over each other left as two; sectors copied with their walls, things and messages, an opening onto a sector not copied made solid, then pasted against the original, opening onto it, the copied lift and teleport destination given tags of their own and the switch raising another sector keeping its tag, the message found by its text, or added in another map; a paste refused, the map left as it was, across walls, around a room, over a whole sector, and with nothing copied; a crate pasted inside a room opening onto it, and against its wall; a pasted room's monsters given the new tag of the wall their deaths set off; a prefab saved in the project's prefabs folder, listed with the files that aren't map files left out, found in any case and read back as written, and broken, empty, wall-less, far-flung and missing ones refused, naming the file and what's wrong; removing a message and renumbering what shows the others; making doors and lifts; pasting a wall's look part by part, solid and opening either way, and everything, and a sector's; lining a texture up round a room, along a back side, on straight into the next room rather than up a step, with its rows at the same heights pegged or not, and only across the walls given, and nothing lined up from a part with no texture or a solid wall's back; replacing a texture across the map, in a sector and its walls' sides facing it, and in a wall, and refusing (none) and the same texture; finding the walls and sectors with a texture; the editor's checks finding what's wrong, and nothing on the demo's maps; `things.ini`'s values out of range warned of, naming their lines, and left as they were, and a weapon's that it can't have or naming nothing; new sounds named by their files in `sounds/`, numbered after the built-in ones whatever the folder's order, one that can't be read silent, and `things.ini` giving them to a monster and a weapon; `things.ini` making new things from Strata's and from each other, whatever their order, their states copied with their frames renamed, their kinds, flags and categories set, a map holding one and the checks knowing it; and refusing new things with no base, a bad name, a base naming nothing or bases in a ring, and the settings only a new thing may have in a built-in thing's section; runs of states given in `things.ini` to new things and Strata's, each going on where its last says, what went to a run replaced going to the new one, a corpse sharing its monster's states keeping the old; and runs that can't be read, or would leave the thing stuck, refused; `strata.ini` written back with what it didn't know; a new project refusing a folder with a project or maps in it, whatever the case of their names; a run going on to the brute's `melee`, which was its `missile`, going on to the new `missile`; `frames=` with a good old part and no good new one renaming nothing; a refused `editor_frame` leaving the editor showing a new `spawn`'s first frame; a thing's `spread` set, and one out of its range warned of and left as it was; a sound's files tried in their order until one can be read, and a sound of Strata's own kept when none can |
| `strata.unit.specials` | Every action set off by every walk, use and shoot trigger in rooms built for it, the once ones used up and the repeat ones doing it again; a key on any trigger wanting its keycard; every name maps used before `trigger=` read as it was and written the new way; the new form read in any order and written back the same, speeds and waits to their least and most; unknown names, speeds and waits out of range, and a trigger, key, speed or wait with no special, refused at their line; every action set off by the last of its tagged monsters dying, once and only then, its key ignored; the death by a shot, an explosion, a crusher, a telefrag and the cheat, a second monster's death waited for, a lamp or barrel with the tag not counting, a killed wall's teleport telefragging the next tag's last, no monster on the skill played never setting it off, and a save between the deaths; a wall's own speed moving each kind of mover, and scrolling, that fast, and its own wait holding a door open and a lift down that long; a mover saved midway going on as it started, whatever its wall has after; a used special staying used in a save, and a trigger, action, key, speed or wait out of range refused, a mover's too; the editor's checks of specials nothing sets off, walk triggers nothing crosses, scrolls with triggers and speeds and waits their actions don't use, and killed walls with no tag, no monster with theirs, a skill none of them is on, or a key; a new action in the editor keeping the trigger, key, speed and wait it can; a killed exit and teleport setting nothing off while the player lies dead, nor the body sliding over a walk exit or teleport, nor a bolt fired as the player died hitting a shoot exit; things counting for a killed wall, in play and in the checks, by their kind and not their heading in the editor; a shoot wall set off by a hit-scan shot through its opening, and by a bolt or rocket only hitting it |
| `strata.unit.world` | Played on the demo's maps: a door opening, letting the player through and closing, from either side and from inside, the secret closet behind its door left alone, and a door made before the room beyond it; the blue door wanting its keycard; the courtyard lift; the exit switch; the bridge raised by its switch, and by the brute's death; the reactor's teleporter; finding the secret closet; picking up a clip; the coolant floor hurting, and not in the hazard suit; the pistol killing a grunt; a monster waking and coming, and waiting its reaction time; more monsters on a harder skill; a brute hurt by a rocket's blast, though not by another brute's; a monster blasted against a blockmonsters line held; `things.ini` making the pistol a heavy gun firing shells, then rockets three at a time, and a launcher needing no ammunition picked up; a guard `things.ini` makes from a grunt waking, shooting in frames and states of its own, and not counted, and one given a see run of its own chasing in it and saved and loaded as it does; a chase in a spawn run and a look in a see run waiting out their steps rather than beginning themselves without end; the view halfway between ticks halfway turned (past west too), looked up and bobbed, the last frame before a tick the first after it, and drawn at once after the map's start, the player put somewhere, a teleport and a load; an opening door drawn halfway up between ticks as the map would be drawn with it there, heights for another map's sectors left for the level's own, and a loaded game's door drawn from where the save had it; a terminal read only in front of the first wall, and not down in a pit below the player's feet; a saved world loaded into a new one going on tick for tick as the one saved; a save of another map refused, one whose textures were added in another order loaded by their names, an actor's state kept as a place in its thing's states, loaded right where `things.ini` numbers the states otherwise and refused where its thing has fewer, and damaged saves refused; the fists drawn in their blow's frame for its first 10 ticks, or all of a shorter cooldown, and idle after it |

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
   the map unsaved to be asked. In 3D, Shift+L on the hall's striped
   wall: the stripes run on round the hall without a step.
9. A gamepad: move, turn, fire, use and the menu.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | The demo, as `reluva-tool strata new` makes it | Linux, without a window | Every automated check above, and `reluva-tool strata tour`'s pictures of the title, the first map, the automap, the menu and the editor in 2D and 3D |
