# Platformer: making a first game

> **Status:** done · **Code:** `src/engines/platformer/tools/project.cpp`, `src/engines/platformer/editor/editor.cpp` · **Checked against:** the code only · **Confidence:** Reluva's own

## Overview

A walk through making a small game with the engine, from an empty folder
to one ready to share: a level with a key gem and its door, a switch and
a bridge, a second level and a world map, goal items that win the game, a
story and an ending, a jump of the game's own, and tiles of its own. Each
step can be tried as soon as it's done, and each points to the page with
the rest: [editor.md](editor.md) for the editor,
[objects.md](objects.md) for what can be placed, and the format
pages for the files.

## How it works

### 1. A new game

```sh
reluva-tool platformer new-game mygame "My First Game" --empty
```

makes the folder `mygame`, with a `game.ini` and one level,
`levels/level1.lvl`: 40 x 15 tiles of sky over a strip of grass, a Player
Start at the left and an Exit Door at the right. It says:

```text
A new game written to mygame: add the folder to Reluva to play it, or open its level editor
```

Without `--empty` it writes the sample game, Skyseed Valley, instead: a
game to look inside, with every kind of object at work, backdrop
layers, a story in pages and a demo, and a readme that says where in its
levels each is ([sample-game.md](sample-game.md)). A folder that has a
`game.ini` already is left as it is.

Given the folder, the launcher's Add Game... lists the game by its
title, My First Game. Started, it shows its title screen; any key brings up the
main menu, and its Level Editor opens the editor. The game's option Start
In: Level Editor, among its settings, starts it in the editor instead. The
main menu's Controls lists the keys as they're bound; the launcher's Game
Controls change them ([README.md](../README.md#using-it)).

### 2. Ground, a start and an exit

The editor opens the game's first level. Along the top are Back, Front
and Objects, for what's edited; the tools Draw, Box, Fill, Pick, Erase
and Select; Grid, Undo and Redo; and the panels Level, Game, Open and
Check, then Save, Play and Help. The tiles are on the right, and the
status line at the foot says what was done, and the place and number of
the tile under the mouse. F1 lists the keys.

A level has two planes of tiles. The front plane is what the player
stands on and bumps into; the back plane is scenery, and nothing more:
ground drawn on it looks like ground, and the player falls through it.

- Front (2) and Draw (D): click a tile on the right, and drag over the
  level. Grass is tile 1, the second of the top row, and dirt tile 2; the
  panel under the tiles names the tile clicked. Box (B) draws a rectangle
  of it, dragged corner to corner, and Fill (F) fills the tiles alike and
  touching the one clicked. The right button, or Erase (E), erases.
- A (or the Group Brush row, under the tile's settings) paints with the
  Grass group instead: Draw, Box and Fill put down grass with its edges
  and dirt below, each tile picked by those round it, and erasing gives
  the ground left its new edges. Groups, beside it, chooses another
  group (the caves' floor, a pole, lava) and makes groups of a game's own
  tiles ([editor.md](editor.md#tile-groups)).
- Erase a gap of three tiles in the ground, and draw planks (tile 10, the
  first of the second row) over it, a few tiles up: planks are stood on,
  and jumped up through from below.
- Back (1) for what's behind: tree trunks and leaves (38 and 39), caves
  and walls, drawn with the front plane dimmed over them.
- The arrows, the wheel and the middle button move the view; + and -
  zoom.

Objects (3) shows Objects to Place, an icon for each type; those without
a picture show the first letters of their name (Do for the Door, Br for the
Bridge). Click one, then the level: an object stands on the bottom of the
tile clicked. The level has its Player Start (the first icon) and Exit
Door (the third) already; a level has one Player Start, and placing
another moves it. A click on an object chooses it and shows its
properties, a drag moves it, and the right button deletes it. Up at the
Exit Door leaves the level, finished.

F5, or Play, tries the level: the arrows walk, Ctrl (or Z) jumps, higher
the longer it's held, Alt (or X) starts the pogo stick, Space (or C)
shoots, and Up works doors, switches and signs. Losing a life puts the
player back where they started, or at the last checkpoint touched, and
lives aren't counted. Esc goes back to the editor. Ctrl+S, or Save,
saves the level; Ctrl+Z undoes a step, Ctrl+Y redoes it.

A part made once can be copied: Select (S), drag over it, and Ctrl+C
takes both planes' tiles and the objects in it. Ctrl+V pastes it with its
top left at the tile under the mouse, and it's then the region, to be
dragged into place, giving back the tiles it was pasted over. The copy is kept when another level is opened, to be
pasted there ([editor.md](editor.md#selecting-copying-and-moving)).
A part worth keeping for good, a room with its switch and door, is a
stamp: Ctrl+Shift+C saves the region under a name, in the game's
`stamps/` folder, and Ctrl+Shift+V lists them; one clicked is on the
clipboard, for Ctrl+V in any level, later too
([editor.md](editor.md#stamps)).

### 3. A key gem and its door

A door is front tiles that go when it opens: the tiles are drawn first,
then the Door object over them.

1. On Front, a column of three red door tiles (27, the eighth of the
   third row), standing on the ground in the way to the exit.
2. On Objects, the Door (Do): click the lowest of the three. A door is 1 x
   3 tiles, standing on the tile clicked, so it covers them.
3. Its Key: a click goes to the next choice, red; the right button goes
   back.
4. A Key Gem before the door, its Colour red as it's placed.

Touching the door with the gem collected, its tiles go. A door can be
opened by a switch, a floor plate or a Gem Holder instead (its Key left
none), linked as in [the next step](#4-a-switch-and-a-bridge). Check
names a door that nothing in its level opens: without the gem, "The Door
at 20,9 takes a red key gem, but the level has none, and no switch, plate
or holder opens it".

### 4. A switch and a bridge

A bridge is front tiles that come and go.

1. Erase a pit four tiles across, and put spikes (tile 22) at its foot.
2. On Front, planks (10) across its top, where the bridge is to be.
3. On Objects, the Bridge (Br), clicked on the leftmost plank: it's 4 x 1
   tiles, over them. Its At First is off, so they're gone as the level
   starts. Shift and a drag from a bridge sizes it, or its Size row, typed
   as 6x1.
4. A Switch before the pit. Chosen, click its Target row, then the
   bridge: the status line says "Linked to bridge1", and a yellow line
   joins them while the switch is chosen. Whatever a switch works has a
   name (its Name row), given as it's placed or as it's linked to.

Up at the switch brings the planks. Its Worked By takes up, shot (it can
then be out of reach) or either. Ticks Back makes it a timed switch: at
300, the bridge goes again 5 seconds later, while the switch blinks and
ticks. A Floor Plate in its place works the bridge while the player
stands on it, or a stunned enemy lies on it, and switches it back as they
leave, or Ticks Back later. A switch or a plate can also work a door, a
Moving Platform (stopping and starting it) or a Zapper Beam; a door can't
shut again, so a timed switch or a plate opens one for good, and Check
says so ([objects.md](objects.md#mechanisms)).

An enemy can be given a Target too: stunning it works the target. Give
three enemies the same door, and it opens once the last of them is
beaten, for an arena; Health Bar on, and more Shots and Points, make one
of them its boss. A Secret Area (Se) over hidden dirt (106) or stone
(107), with a cave (32) behind on Back, hides a room until the player
walks in; a wall of cracked brick (104) shot through can close it off.
A level's Par, on the Level panel, gives a time bonus at its exit.

### 5. A second level and a world map

Open (Ctrl+O) lists the game's levels. Its New Level asks on the status
line for a file name: level2, then Enter, makes `levels/level2.lvl`, 60 x
20 tiles of sky and ground with a start and an exit, and opens it. A level
with changes not saved is asked about first: Save, Don't Save or Stay.
The Level panel has the level's Name (level2, until it's changed), which
the game shows as the level starts, and its size, with buttons to add or
take away rows and columns at each side.

A level whose Wins Game is Yes wins the game as it's finished, whatever
comes after it, and Level 1's is Yes in a game made with `--empty`.
Levels can follow one another without a map: Level 1's Next Level
level2.lvl and its Wins Game No, and Level 2's Wins Game Yes. This game
has a map instead.

1. Open, New Map, world: `levels/world.lvl`, 40 x 30 tiles of grass
   edged with trees, with a start. On a map the player walks in eight
   directions, and the front plane's solid tiles are walls. The map's
   tiles are 64 to 75, in the last two rows the panel shows: on Back, a
   path (65); on Front, trees (68), rocks (69) and water (66).
2. On Objects, a Level Entrance on the path. A click on its Level row
   gives the first of the game's levels, level1.lvl; each click the next.
   Another further along, for level2.lvl.
3. A Gate keeps level 2 shut until level 1 is done: on Front, a wall of
   trees across the map from edge to edge, between the two entrances,
   with the map's gate tile (75) in it where it crosses the path; on
   Objects, the Gate (Ga) on the gate tile, its Opened By level1.lvl. A
   gate is 1 x 1, and Shift and a drag from it sizes it over more tiles.
4. Game, the game's own panel: First Level, clicked until it's
   world.lvl, so that a new game starts on the map.
5. Open level1.lvl, and in its Level panel set Wins Game to No.

A level finished goes back to the map, its entrance marked done (and not
played again, unless its Replay is yes) and its gates open. On the map,
standing on an entrance shows its level's name, and a jump goes in.
Tried in the editor, an entrance says which level it would go into, and
the map goes on.

A gate can need more than one level: its Also Needs, level files typed
between spaces ("level1.lvl level2.lvl"), its Levels Done, a count of
any levels finished, or its Goal Items. And a level can have a second,
hidden Exit Door, with its own Marks Done, say `secret-way`: a gate
whose Also Needs is `secret-way` opens only for a player who found it.
Set its Hidden to Yes and it isn't there at all till something shows
it: give it a Name, then make that a switch's Target, or a Collection's
(Mechanisms) and give five drops that Collection, so that taking all
five shows the way ([objects.md](objects.md#secrets-made-of-parts)).
An exit's Leads To sends the player straight to another level or map,
and its Arrive At, the Name (`id`) given to an entrance or teleporter on
the map, puts them there when they come back
([objects.md](objects.md#the-world-map)).

A game can keep things from the player until they're found. In the
Game panel's Abilities page, Swim set to Found: now water up to the
player's middle drowns them, until a Power-Up (Po) whose Gives is Swim
is taken; it's kept for the rest of the game. On the map, a river of
water tiles (66) on Front and on Back, with a Gate over its Front tiles
whose Ability is Swim, opens once the player can swim. Pogo and Shoot
work the same way. Check says if a gate or a switch needs one that
nothing gives ([objects.md](objects.md#abilities)).

Inside a level, two Teleporters (Te), each the other's Target, are a
door between two places: Up at one goes to the other, or, with Worked By
Touch, walking onto it does.

A map can have things that move on it. A Wanderer on the path, its
Moving down and two Platform Arrows at the path's corners, walks its
round; met, it sends the player back to the last entrance they stood on.
Given a Plays Level, it plays that level when met instead, and once the
level is done it's gone: a guard to beat on the way. A Blocker on the
path, its Leaves After level1.lvl and its Message "Finish the meadow
first.", stands there as a gate would, and says why
([objects.md](objects.md#wanderers-and-blockers)).

In a dark level, a Darkness (in the Effects) given a Name, and a Switch
whose Target it is, by the cellar's door: Up at the switch lights the
whole level, and with Ticks Back, only a while. A Light with a Name and
At First Off waits for its own switch, and a Moving Platform's Lamp
carries a light with it ([objects.md](objects.md#effects)).

### 6. Goal items, a story and an ending

Now nothing wins the game, and Check says so: "Nothing wins the game:
with a world map, a level finished goes back to it, so a level needs
Wins Game, or game.ini a goal_count". A level whose Wins Game is Yes does;
so do goal items:

1. In the Game panel, Goal Count 2, and Goal Name what they're called,
   as the status window (Enter, while playing) shows them: moon pearls.
2. A Goal Item in each level.

Leaving a level by its exit with the last of them collected wins the
game. Each is collected once in a game, and remembered by a saved game.
Check names a Goal Count more than the levels have: "game.ini:
goal_count is 3, but the levels have 2 Goal Items, so collecting them
can't win the game" ([game-ini.md](../formats/game-ini.md#game)).

The story and the ending are text files beside `game.ini`, written in any
text editor, or in the level editor: T, or Story, Ending, Readme at the
foot of the Game panel, shows each beside a preview of it as the game
shows it ([editor.md](editor.md#the-games-texts)):

- `story.txt` puts Story in the main menu.
- `ending.txt` is The End, shown once the game is won, before the high
  scores; without it, or with nothing but blank lines in it, the game
  says "Well done: you have finished My First Game!".

Each line of them is a paragraph, wrapped to 46 columns, 12 lines to a
page; up and down read on, and an empty line is a gap. The launcher has
`story.txt` and `readme.txt` under the game's Manual and Documents, as
Story and Readme ([front-end.md](front-end.md#finishing)).

A picture can go with them: put a PNG beside `game.ini` and, on a line
of its own, `[picture sunrise.png]` before the text it goes over, or
`[picture sunrise.png left]` beside it; each picture starts a page,
turned with Enter, and `[page]` starts one with no picture
([game-ini.md](../formats/game-ini.md#story-and-ending)).

The title screen plays a demo after twenty seconds: the engine's own
player runs through the first level. To show the game better, record
one: try a level (F5), press F9, play, and press F9 again. It's saved in
`demos/`, and the title screen plays it, and any others there in turn
([front-end.md](front-end.md#demos)).

### 7. The jump

The Game panel's Player rows are game.ini's `[player]`, in units, a
sixteenth of a pixel (shown "/16 px"), and ticks, 60 a second
([physics.md](physics.md#jumping)). A row clicked takes a number
typed, then Enter. F5 tries the level with it at once; Save writes
game.ini too, its `[player]` with only the numbers that aren't the
default.

- Jump: the speed a jump starts at.
- Jump Held: how many ticks a held jump keeps that speed. A tap keeps it
  for none.
- Gravity: taken off the speed up each tick, after that.

How high the feet go, in tiles:

| Jump, Jump Held, Gravity | Tapped | Held |
|---|---|---|
| 56, 10, 4: the defaults | 1.4 | 3.6 |
| 56, 14, 4 | 1.4 | 4.5 |
| 56, 6, 4 | 1.4 | 2.7 |
| 64, 10, 4 | 1.9 | 4.4 |
| 48, 10, 4 | 1.0 | 2.9 |

A held jump at the defaults lands on a step 3 tiles high; higher, the
player can grab its edge and pull up
([physics.md](physics.md#ledges)), or bounce on the pogo stick.

Coyote Ticks and Jump Buffer, 6 each, make the jump forgiving: jump
pressed up to 6 ticks after walking off an edge still jumps, and pressed
up to 6 ticks before landing, jumps as the player lands; 0 turns either
off. The other rows (Walk, In the Air, Fastest Fall,
the pogo stick's, Climb, Slide, the shots') are in
[game-ini.md](../formats/game-ini.md#player). What can be jumped changes
with them: the levels are to be tried again, and Reach
([editor.md](editor.md#reach-and-the-ruler)) shows the new paths at once.

How the view follows is on the Settings row's Camera page, game.ini's
`[view]` ([game-ini.md](../formats/game-ini.md#view)): a bigger Lead
shows more ahead, for a quick player; a bigger Fall Shows, more below a
fall, for levels of long drops; Look Up and Look Down how far up and
down held move it.

#### An enemy of its own

The Game panel's Settings row, clicked round to Enemies, makes enemy
types of the game's own ([objects.md](objects.md#a-games-own-enemies)).
New asks for its name and makes it, a walker; its Moves row picks how it gets
about (Hop, Fly, Charge, Drop, Fixed), and the rows under it are the
numbers that go with that way, Parts going on to its fighting (shots to
stun, a shot's pause, touch, stomp, points, health bar), its shooting,
and its looks (its name in the editor, its sprite, the engine's enemy
it's drawn as). For a beetle that leaps at the player:

- Moves: Walk; Hop 44, Hop Near 5: it walks, and hops when the player
  is within 5 tiles;
- Parts, Fighting: Pogo Stuns On, Points 300;
- Parts, Looks: Looks Charger.

It's then in the Objects layer's list, at the foot of the Enemies, with
a small yellow mark: placed, it's an `enemy` object whose Type is its
name. Its row in the properties sets what the type leaves to it: which
way it faces, and shots, points, Pogo Stuns and Health Bar of its own.
F5 tries it at once; Save writes the type into game.ini as an
`[enemy <name>]` section ([game-ini.md](../formats/game-ini.md#enemy-types)).
Its looks' Frame 0, Frame 1 and Stunned buttons draw its own frames in
the Pixels panel, begun from those it looks like.

Parts' last page, Boss, makes a fight of one. A boss that walks, fires
a fan of darts, rests, and charges harder once half beaten:

- Fighting: Shots to Stun 10, Health Bar On; Looks: Width 32, Height
  32, Drawn Size 2;
- Shooting: Fires Player;
- Boss: Pattern `walk 90, shoot 5, rest 30, charge 60`, Phase 2 At 5,
  Phase 2 As a second type, made the same way, that charges more and
  rests less (Pattern `charge 40, shoot 7, rest 10`).

Placed with a Target, the door to the way on, it opens it once beaten.
Its Weak Spot rows make only a part of it hurt, and Attached puts other
types on it to shoot off first
([game-ini.md](../formats/game-ini.md#bosses)).

#### Keen style or not

A new game plays as the genre's games of one hit and one gun did: a hit
kills, the blaster is the only weapon, and nothing gives more than a
moment's help. That's a game of care, where every enemy is to be got
past or shot, and the levels are laid out for one. The Settings row's
last five pages change it, each on its own:

- **Health:** a number over 0 is how many hits the player takes, each
  throwing them back. Health items, and Health Ups that raise it for the
  game, are then in the Objects list. With it, enemies can be closer
  and more of them, and a level can ask more of a jump; falling out and
  deep water still kill.
- **Weapons:** New makes one, then its rows: At Once and Fanned By for a
  spread, Held Fires and Fires Every for rapid fire, Pierces, Damage
  and its shots. A Weapon object in a level gives it.
- **Boosts:** each one Yes is a Boost object's choice.
- **Items:** New makes an item the players carry and use when they
  choose, then its Use: a bomb (its Fuse, Blast Reach, Damage, whether
  it Hurts Players and how far it's Thrown), a card that a door or Gem
  Holder's Needs Card asks for (used up, or Kept), health back, or a
  boost. An Item to Carry object in a level gives it; Use Item and Next
  Item play it. A bomb breaks the cracked tiles, and tiles of the game's
  own marked `kind=blast`, which nothing else breaks, so a level can
  hide its ways behind walls only a bomb opens.
- **Objects:** Item Boxes, crates to open from below, by a shot, on the
  pogo stick or with a bomb, each holding any pickup; Devices, machines
  to shoot or bomb down, for a door they open or a Collection; Bonus
  Letters, which spelt in the order of their Bonus Word give its bonus.
  A Collection counts enemies with its name as their Collection too, in
  any game, so "beat every enemy here" opens the way on. The scripted
  events: Trigger Areas, which work their target as a player comes in;
  Spawners, bringing waves of enemies; Screen Shakes; Rising Liquids,
  water or lava rising and falling; Crushers; and Auto-Scrolls, a view
  that moves on its own ([objects.md](objects.md#scripted-events)).
  Each is set off as a door is opened, so a plate, a switch, a boss
  beaten or a place reached can flood a cave or start a chase. A game
  that leaves them out plays in the classic way, the player alone
  choosing where the view goes. Then Crates, pushed by walking into
  them, to stand on, to hold down a floor plate or fill a gap; and
  Ropes, swung on across a gap ([objects.md](objects.md#crates-and-ropes)).

And from the tiles, not a page: ladders (tile 108, `kind=ladder`),
climbed up, down and along, their tops stood on; and vines (109 and
110, `kind=vine`), hung from and climbed. The genre's first games had
only poles and ledges; a game that wants those alone uses no ladder or
vine tile ([physics.md](physics.md#ladders-and-vines)). The Tiles page's
Wall Cling lets the player cling to a wall falling against it, and jump
off it, as the genre's later games did; a slick wall (tile 111,
`kind=slick`) can't be clung to, so a level can still have walls only a
jump clears.

And how it sounds: the Title page's Sound Effects, PC Speaker, makes a
game beep at first as the speaker of a PC without a sound card did, one
sound at a time, the ones that matter not cut by the rest; PC Speaker
Only leaves the player no other. Sound Card, the default, plays the
game's own sound files and the engine's, and the player can still
choose the speaker in Options ([sound.md](sound.md#the-pc-speaker)).

A game can have any of them, or none, and keep the rest as they were:
health with the one blaster, or weapons with one hit, or bombs and
cards in a game of one hit and one gun. What a level has
that the game doesn't, Check names.

### 8. Tiles of its own

```sh
reluva-tool platformer export-art mygame
```

writes the engine's own art into the game's folder, to draw over:

```text
112 tiles and 140 sprite frames written to mygame
```

- `tiles.png`, 256 x 112: tiles of 16 x 16 pixels, 16 a row, numbered
  from 0 at the top left, row by row; tile 0 is always empty. With it, the
  game uses its own tiles and none of the engine's. Rows added at the
  foot are more tiles, up to 4096; a pixel with alpha under 128 is clear
  ([tiles-ini.md](../formats/tiles-ini.md)).
- `tiles.ini`: what each tile does. A game's `tiles.png` without one has
  tiles that do nothing: no floor, no wall.
- `sprites.png` and `sprites.ini`: the player, the enemies and the
  objects, and where each frame is in the picture
  ([sprites-ini.md](../formats/sprites-ini.md)). The engine's frames are
  used for any the game hasn't. Deleted, the two leave the game the
  engine's sprites; kept, even unchanged, they're its own, and its key
  gems and holders have each colour's shape drawn over them, unless
  Options' Key Symbols is off.

Draw over `tiles.png` in any paint program. The editor reads the pictures
as it opens: Esc, with nothing left to put down, leaves it for the title
screen, and the main menu's Level Editor opens it again.

Or draw in the editor itself: Draw Pixels, under a tile's settings (or
I), puts the tile over the level, 16 times its size, with a pencil, a
fill, a colour picker, lines, boxes and ellipses, a selection to copy,
paste, flip and turn from tile to tile, the engine's colours and the
tile's own, and its own undo; Add Tiles there gives the game a row of new
tiles to draw. The Art panel's Draw Pixels does the same for a sprite
frame, with its animation playing beside it. Save writes `tiles.png`, or
`sprites.png` and `sprites.ini` with the frame drawn, the engine's
tiles copied in first for a game without its own
([editor.md](editor.md#the-pixels-panel)).

What a tile does is set in the editor: right-click it on the right, and
its settings show under the tiles: Solid from the Top, Bot, Lft and Rgt,
its Slope, its Kind (pole, hazard, ice, ladder, vine, slick and the
rest), In Front (drawn in front of the
player), and Turns Into and After Ticks, for a tile that animates. A tile
with none set is scenery. Only the front plane's tiles do anything. Save
writes `tiles.ini` with the level. A game without its own `tiles.png`
gets the engine's written into its folder as its settings are first
saved, so that the settings have their pictures: from then on its tiles
are its own ([editor.md](editor.md#tiles)).

### 9. Checking it

Check reads the whole game, the level open and game.ini as they are in
the editor, saved or not: the open level's problems first, then the
game's own, then each other level's. A problem about an object, or in
another level, is a button: clicked, it opens its level (asking about
changes not saved), shows the object and chooses it, and the panel stays
open for the next. Check Again looks again. The same from a command line:

```sh
reluva-tool platformer check mygame
```

prints a line for each problem, after its level's file where it's in one
("level1.lvl: The Switch at 24,11 has no target", "art: ..." for the
pictures and sounds), then how many sprite frames and sounds are the
game's own (`art: 0 of 140 sprite frames and 0 of 38 sounds the game's
own, the rest the engine's; tiles the engine's`), and how many levels
and problems it found, `3 levels, 0 problems` when there are none, and
exits with 1 if there are any, 0 if not. What each problem means is in
[objects.md](objects.md#checking-a-game).

Check doesn't play the game: whether an enemy is fair, only playing
says. Whether a gap can be jumped, the View panel's Reach (R) shows
before playing: the paths a jump, held or tapped, and the pogo stick
take from the tile under the mouse, with the game's own numbers, the
level's platforms and enemies moving from where they start
([editor.md](editor.md#reach-and-the-ruler)). Try each level with F5 at each difficulty (the
Level panel's Try At), with the abilities found before it (Try
Abilities), and the game from its title.

### 10. Sharing it

The game is its folder. Saved games, high scores and the player's
Options are kept in the launcher's save folder for the game, never in the
game's own ([sav.md](../formats/sav.md#overview)), so the folder can be
copied or packed as it is, and the player who gets it adds it with Add
Game.... Before then:

- The Game panel's Editor Shown, No, takes the Level Editor off the main
  menu, and the launcher's Start In with it (game.ini's `editor=0`);
  [Releasing a game](#releasing-a-game) has a Reluva with none at all.
- A `title.png` of 320 x 200 is the title screen's picture, in the
  middle of a widescreen one ([front-end.md](front-end.md#screen-shape)),
  and an `icon.png` the game's icon in the launcher's library.
- A level's Backdrop, on the Level panel, is a picture behind its tiles;
  Add gives it more layers, each with its own speed, so that far hills
  move slower than near trees ([editor.md](editor.md#backdrop-layers)).
- Music is MIDI files, tracker modules (`.mod`, `.s3m`, `.xm`, `.it`)
  or recordings (`.ogg`, `.flac`, `.mp3`, `.wav`) in `music/`, chosen in
  the Level panel's Music and the Game panel's Title Music and Map Music;
  sounds are WAV, Ogg Vorbis, FLAC, MP3 or VOC files in `sounds/`, each
  named for the sound it replaces ([sound.md](sound.md)). The PC
  speaker's are lines of `speaker.txt`, beside game.ini: a sound's name,
  `=`, and its tones and sweeps, such as `jump = 300-1200x8`
  ([sound.md](sound.md#a-games-own-speaker-sounds)).
- Check names the files the game can't use for their names
  ([lvl.md](../formats/lvl.md#overview)), and the sprite frames, sounds
  and music the engine passes over: a frame it never draws, a sound
  misnamed or of a kind it doesn't play, music it can't read, a line of
  `speaker.txt` it passes over ([objects.md](objects.md#checking-a-game)).
- The editor's Art panel shows each sprite frame, an animation moving,
  and plays each sound and tune ([editor.md](editor.md#the-art-panel)).

#### More episodes

A game that grows can be split into episodes, each chosen from New
Game, one locked till another is finished
([front-end.md](front-end.md#episodes)). In the Game panel's Episodes
page, New Episode asks for an id, `peaks` say: the game's levels so far
become its first episode, where they are, and the new one has a folder
of its own, `levels/peaks/`, with a first level in it. Its Title, Blurb
and Picture are what the menu shows; Needs, the first episode's id,
locks it till that one is won; its Lives, Shots and Story are its own
where set, else the game's. The Open panel's Episode row switches
between them, and Check looks at all of them, saying which episode each
problem is in ([game-ini.md](../formats/game-ini.md#episodes)). Each
episode keeps its own high scores and best times; the saves say which
episode they're in. The saves and tables from before the game had
episodes are the first's by its place: move another episode's section
first in game.ini by hand and they become that one's
([sav.md](../formats/sav.md#episodes)).

```sh
reluva-tool platformer new-game trips "Three Trips" --episodes 3
```

makes an empty game of three, each a level in its own folder, each
needing the one before.

#### Releasing a game

Two ways keep players out of the editor:

- **`editor=0` in game.ini** (Editor Shown, No): the main menu has no
  Level Editor and the launcher no Start In, for this game alone. The
  editor is still in Reluva: a player who sets `editor=1` again gets it
  back, and other games keep theirs.
- **A Reluva built without the editor,** for a game released with a
  Reluva of its own:

  ```sh
  cmake -S . -B build-release -G Ninja -DRELUVA_PLATFORMER_EDITOR=OFF -DRELUVA_DEVELOPER_KEYS=OFF
  cmake --build build-release
  ```

  The editor's code isn't in it at all: no game has a Level Editor or a
  Start In, whatever its game.ini says, and a Start In: Level Editor kept
  from another build starts the game. The game plays as it does with the
  editor; demos made in the editor play on the title screen.
  `reluva-tool platformer` keeps its commands, which don't use the
  editor: its `check` says what the editor's Check would.

The debug keys ([front-end.md](front-end.md#debug-keys)), God Mode,
No-Clip, Go to a Level and the rest, help while making a game: F2
to F7 in play, with the launcher's Developer Mode on. A Reluva built with
`-DRELUVA_DEVELOPER_KEYS=OFF`, as above, has none, whatever the launcher
says; the `player-release` preset (`x64-player-release` on Windows)
builds so ([DEVELOPMENT.md](../../../DEVELOPMENT.md#build-folders)).

The players' cheats ([front-end.md](front-end.md#cheats)) are the
game's unless turned off:

- **`cheats=0` in game.ini** (the Game panel's Title page, Cheats
  Allowed, No): none for this game.
- **The launcher's Allow Cheats,** off: none for any game, in that
  Reluva, till it's on again.
- **A Reluva built with `-DRELUVA_CHEATS=OFF`:** none at all, and no
  Allow Cheats.

A game played with a cheat or a debug key keeps no high score and no
best time, so the tables are only of games played without.

#### Translating

The engine's own words, its menus, windows and messages, are English
until the game has a `lang/<code>.txt` ([lang.md](../formats/lang.md)):

```sh
reluva-tool platformer export-words mygame/lang/fr.txt
```

writes every one in English, each with how many characters fit its
place; change the words after each `=`, keeping each `{placeholder}`;
a line left as it is, or taken out, stays English. The game's
Options then has a Language, English or the file's `language`. A
`lang/en.txt` changes the English words themselves: `menu.scores = Hall
of Fame`. What the game says itself, its title, levels' names, signs,
story and ending, is in its own files, in its own words. Check says
which lines it leaves out, which have characters the font hasn't, and
which are too long.

## In Reluva

`reluva-tool platformer new-game`, `check` and `export-words` are in
`src/engines/platformer/tools/project.cpp`; the editor is
`src/engines/platformer/editor/`, its Check `checkGameFolder` in
`src/engines/platformer/game/objects.cpp`. `RELUVA_PLATFORMER_EDITOR`
(`src/engines/platformer/CMakeLists.txt`) leaves `editor/` out of the
build; `kEditorBuilt` (`src/engines/platformer/frontend/editor_built.h`)
takes away the ways into it. The steps use only what those
and the game do; nothing here is done differently.

## Sources and checks

- **Where the facts come from:** the engine's own code, as the pages
  linked from each step describe it. Keen style or not is the engine's
  own advice on its own choices, made so that a game sets each alone.
- **How it was checked:** the commands were run as written, on a game
  made with each step's files; Check's sentences are those it gives for
  them. The jump heights are `platformer.unit.physics`'s *jump numbers*.
