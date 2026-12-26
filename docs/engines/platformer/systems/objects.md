# Platformer: what's in a level

> **Status:** done · **Code:** `src/engines/platformer/game/objects.cpp`, `src/engines/platformer/game/actors.cpp` · **Checked against:** the code only · **Confidence:** Reluva's own

## Overview

Everything in a level or a world map that isn't a tile is an object: a
line of the level's `[objects]` ([lvl.md](../formats/lvl.md#objects)),
placed and set in the editor's Objects layer. Each type below says where
it can go (a level, a map or both), and its properties, with their
defaults.

## How it works

### Every object

An item or an enemy with `skill=normal` is only there at Normal and Hard,
`skill=hard` at Hard only; the default, `easy`, is there at every
difficulty. A difficulty changes more, as game.ini's `[easy]`, `[normal]`
and `[hard]` say ([game-ini.md](../formats/game-ini.md#easy-normal-hard)):
the lives and shots a new game starts with, the enemies' speeds across
(not a hopper's hop up, a flyer's waves or a dropper's drop and climb),
their shots to stun, and the shooters' intervals. By default Easy has 2
more lives and 5 more shots, enemies at three quarters of their speed
and darts at half as long again between; Hard has enemies at a quarter
more speed and darts at three quarters of the time; Normal is as the
level says. An object stands on the bottom of its tile, in its middle.
Objects with an `id` can be the `target` of a switch, a floor plate, a
holder, an enemy or a teleporter. A property not set takes its default, as does a choice that
isn't one of its own; a number outside its range is taken as the nearest
it can be, and one that isn't a number as its default.

### The player

| Type | Where | What | Properties |
|---|---|---|---|
| `start` | Both | Where the player starts; one in each level and map | |
| `checkpoint` | Level | Touched, it lights up, unless the player dies that tick; losing a life after, the player comes back at it, with the level as it was when it was touched, and a moment out of reach ([physics.md](physics.md#hazards)) | |
| `exit` | Level | Up at it leaves the level, finished; where to after is the map, or the level's `next`, unless it says ([front-end.md](front-end.md#finishing)) | `to` (Leads To: a level or map in place of the map or `next`; unset), `arrive` (Arrive At: the `id` of an object on the map it goes back to, where the player is put), `mark` (Marks Done: a name kept with the levels finished, for gates) |
| `sign` | Both | Up at it (on a map, jump) shows its message, a page at a time ([front-end.md](front-end.md#playing)) | `text` (Message: Hello!; up to 4096 characters, line breaks kept, typed in the editor's box) |

### Items

Collected by touching. Points show their value rising from where they were.

| Type | What | Properties |
|---|---|---|
| `points` | Points | `value`: 100, 200, 500, 1000, 2000 or 5000 (100) |
| `drop` | Game.ini's `drops_for_life` of them make an extra life | |
| `life` | An extra life | |
| `ammo` | Shots, up to 99 | `amount` (5) |
| `key` | A key gem, for a door or a holder of its colour | `color`: red, blue, green, yellow (red) |
| `goal` | One of game.ini's `goal_count`; each is taken once in a game, and known by its tile | |

The score passing each multiple of game.ini's `extra_life` is an extra
life as well; lives go up to 99.

### Enemies

All but the shooter are fatal to touch while they aren't stunned, and
the dropper while it hangs isn't either. A shot stuns an enemy
once it has taken its `shots` (1; a charger's 2; up to 50): it hops up, falls to
the ground and stays there, harmless, with stars over it, and its
`points` are added to the score, rising from it as an item's do (a
walker's 100, a hopper's, flyer's and dropper's 200, a charger's 500; 0
for none). A stunned enemy lying on a conveyor is carried, so it can be
brought to a floor plate.

An enemy with a `target` works it once stunned: opens a door, switches a
bridge, starts or stops a platform or a zapper, as a switch does. Enemies
with the same target are fought together, as an arena: it's worked once,
as the last of them is beaten, and one that falls out of the level
before it's stunned counts as beaten. Those left out of the level at the
difficulty played don't count. With `boss=on` (Health Bar in the
editor), the enemy's shots left show as a bar across the top of the
screen while it's in view and not yet stunned: for a tough one, many
shots to stun and worth many points, guarding the way on.

With `stomp=on` (Pogo Stuns in the editor; off unless set), the walker,
hopper, flyer, charger and dropper can be fought on the pogo stick as
well: coming down on one, the feet above its middle as the tick began,
counts as one of its shots (a fall that reaches the floor and bounces in
that tick too), and the player bounces off its top as off
the ground, higher with jump held. That works while the player is out of
reach after a lost life too. From the side or below, or not on the pogo
stick, it kills as ever. The guard and the shooter never take it.

| Type | What | Properties |
|---|---|---|
| `walker` | Walks to and fro at 8 units a tick, turning at walls and at edges | `dir`, `shots`, `points` (100), `stomp`, `target`, `boss`, `skill` |
| `hopper` | Every half to over a second hops towards the player, a random height | `dir`, `shots`, `points` (200), `stomp`, `target`, `boss`, `skill` |
| `flyer` | Flies to and fro at 10 units a tick, turning at walls, in waves 12 pixels up and down each second and a half; its middle height drifts towards a player within 10 tiles across | `dir`, `shots`, `points` (200), `stomp`, `target`, `boss`, `skill` |
| `charger` | Walks; a player ahead of it within 8 tiles, at its height, it charges at 4 times the speed for 2 seconds or to a wall | `dir`, `shots` (2), `points` (500), `stomp`, `target`, `boss`, `skill` |
| `dropper` | Hangs from the top of its tile, harmless; a player below it, within 2 tiles across and 10 down, it drops, waits a second where it lands (on a platform, riding it or falling off it) and climbs back a pixel a tick | `shots`, `points` (200), `stomp`, `target`, `boss`, `skill` |
| `guard` | Walks to and fro; a shot only stops it for 40 ticks | `dir`, `skill` |
| `shooter` | Fixed, and can't be harmed; fires a dart each `interval` ticks (120) | `dir`: left, right, up or down; `interval`; `skill` |

A dart flies straight at 3 pixels a tick until it meets a wall, for 10
seconds at most.

The speeds here are Normal's; a difficulty can change them, as above.
Walking enemies standing on a conveyor are carried by it as well. A
spring throws the enemies that fall (all but the flyer and the
shooter) as it does the player, and in water they walk and charge at
half their speed, hop a quarter as high and sink slowly; the flyer and
the shooter go on as in air. game.ini's `enemy_springs` and
`enemy_water` turn each off ([physics.md](physics.md#springs),
[physics.md](physics.md#water)).

#### A game's own enemies

A game makes enemy types of its own in game.ini, each from the parts the
engine's seven are made of: a way of moving (walking, hopping at the
player, flying in waves, charging, dropping from a ceiling, or staying
put), its numbers, and whether it shoots, harms on touch, takes a stomp
or shows a health bar
([game-ini.md](../formats/game-ini.md#enemy-types)). The parts go
together: a walker that hops when the player comes near, a flyer that
fires at the player, a charger that can't be stunned and pauses at each
shot, a walker without gravity that floats along at its height. Each is
placed as an `enemy` object, the Game's Enemy in the editor, its type
named by `kind`:

| Type | What | Properties |
|---|---|---|
| `enemy` | One of game.ini's types, which `kind` names; an object whose type game.ini hasn't isn't in the level | `kind`; `dir`; `shots`, `points`, `stomp` and `boss`, each its type's unless set; `target`; `skill` |

It is what its type's parts make it, as the engine's enemy that moves so
does, its numbers the type's: a walker whose `hop` isn't 0 hops, as a
hopper does (every `hop_every` ticks and a number below
`hop_every_random`) but straight up, still walking, and with `hop_near`
only with the player that near across; a hopper with `hop_near` sits
still until the player comes so near. A stunned one falls and lies
there, with stars, as the engine's do, whether it had gravity or not;
one with `shots=0` is never stunned, a shot only stopping it its `pause`
ticks if it has one, and is worth no points, nor takes a stomp or shows
a bar. One that falls (hopping, dropping, or with gravity, but not
flying) takes springs and water as the engine's do; one without gravity
or that flies moves over and through them as in air. One that shoots fires a dart, as a shooter does, from its middle
the way its `aim` says (towards the player, across, takes the player's
side as the dart is fired), each `shoot` ticks, a difficulty's
`dart_interval` applied, and only with the player within `shoot_range`
tiles across, if it has one; a shot that pauses it pauses its darts as
well as its moving, though it still falls. The difficulty's `enemy_speed` applies to its speed across,
and `extra_shots` to its shots, as to the engine's. With `touch=safe` it
doesn't harm the player.

Drawn, it has its own frames where the game's sprites.ini has them, its
`sprite` and `0` and `1`, turned in turn every 8 ticks, and `.stun`
stunned ([sprites-ini.md](../formats/sprites-ini.md)); without them it's
drawn as the engine's enemy its `looks` names, so a type the game hasn't
drawn still shows where it is.

What a game's own type can't do: anything the seven's parts don't
(climbing walls, swimming, splitting in two, carrying the player, a
path of its own, a dart that falls or turns); more than one way of
moving at a time, or one at one time and another at another; a sound of
its own. A dropper's hang and a charger's charge come with their moves,
not as parts of another.

### Platforms

| Type | What | Properties |
|---|---|---|
| `platform` | Two tiles wide; moves `speed` units a tick (12) in `dir` (right), or with `on=off` waits for a switch to start it; reverses rather than leave the level, on any side, or carry the head of the player standing on it out of the level's top | `id`, `on`: off or on at first (on), `dir`: any of eight directions or stop, `speed` |
| `arrow` | Unseen in play: a platform reaching it moves its way after; `stop` stops it | `dir` (up) |
| `fallplat` | Two tiles wide; sinks a pixel a tick while the player stands on it, to two tiles below the level at most, and rises back half a pixel a tick after. It sinks through tiles, but not those under the player's feet: it stops level with them, to rest there while the player stays | |

A platform is stood on from above only, by the player and by enemies,
and carries them with it, but not into a ceiling: lifted to one, they're
left under it, and fall once it has gone on through.
An arrow turns a platform when the middle of the platform's left tile
reaches its own.

### Mechanisms

| Type | Area | What | Properties |
|---|---|---|---|
| `switch` | | Up at it, or a shot, as `by` says, switches its target; with `ticks` set, its target switches back that many ticks after | `target`, `by`: up, shot or either (up), `ticks` (0: it stays) |
| `plate` | | A floor plate: while the player stands on it, or a stunned enemy lies on it, its target is switched; once they leave, it switches back, `ticks` later | `target`, `ticks` (0: at once) |
| `bridge` | 4 x 1 | The front tiles in its area come and go with a switch | `id`, `on`: off or on at first (off) |
| `secret` | 3 x 2 | A secret area: once the player's body first touches it, the tiles drawn in front of the player (`front`, [tiles-ini.md](../formats/tiles-ini.md)) in its area that do nothing else (of no `kind`: not water) go, from both planes, fading out over half a second, with a sound, and it counts as found | |
| `holder` | | Takes a key gem of its colour, touched, and works its target, once | `color`, `target` |
| `door` | 1 x 3 | Its front tiles go when the player touches it with a key gem of its colour, or a switch, plate or holder opens it; `color=none` takes no key | `id`, `color` (none) |
| `zapper` | 1 x 4 | A beam along its area (down a tall one, across a wide one), fatal while lit: on for `on_ticks`, off for `off_ticks`, starting `delay` ticks late; a switch turns it off and on, and with `on=off` it starts off | `id`, `on` (on), `on_ticks` (90), `off_ticks` (90), `delay` (0) |

A switch's, plate's, holder's or enemy's target can be a bridge, a door, a
platform (stopped and started) or a zapper. A door or a holder takes one
key gem, and each key gem is one.

A switch a shot works stops the shot, as a wall does, so one can be put
out of reach; one only Up works lets shots by. Each time a switch is
worked it switches its target over, and back the next time. With `ticks`,
it stays on only that long: it blinks meanwhile, quicker in the last
second, and a tick sounds each half second, then each sixth; worked again
while on, its time starts again. A plate counts only the player standing
on the ground and stunned enemies lying there, not the pogo stick's
bounces or enemies walking by; with `ticks`, it blinks and ticks the same
while its time runs, and pressed again meanwhile, its target stays as it
is.

Switching back undoes what the switch did: a bridge's tiles go or come
back, a platform or zapper stops or starts again. A timed switch while
on, and a plate from its press till its time runs out, hold their
target: only the first of them to hold it switches it, so two on one
target don't undo each other, and once the last lets go it goes back as
it was then, whatever a switch without `ticks` did to it meanwhile. A
bridge doesn't bring
its tiles back over the player: it waits till they're out of its area,
so a bridge that starts on, its tiles a wall, makes a timed door. An
opened door can't shut again, so a timed switch, or a plate, opens one
for good; Check says so.

A secret area hides a room behind tiles that look like a wall but are
drawn in front and aren't solid: the engine's hidden dirt and stone
([art.md](art.md)). Its other tiles stay, so its walls and floor can be
in it too, and so can water, which is drawn in front as well. The status window counts the level's secrets found, and the
level's end gives game.ini's `secret_bonus` for each
([front-end.md](front-end.md#finishing)). A breakable wall
([tiles-ini.md](../formats/tiles-ini.md)) can close one off as well.

### Effects

| Type | Area | What | Properties |
|---|---|---|---|
| `light` | | Lights a dark level round its tile's middle ([lvl.md](../formats/lvl.md#effects)), in a level or a map; drawn alone, it does nothing to the play and isn't in the world, so that placing one changes no level's ticks. The editor shows it as a lantern | `radius` (Reach: pixels, 8 to 256; 48) |

### The world map

| Type | Area | What | Properties |
|---|---|---|---|
| `entrance` | | Jump (or shoot, or pogo) on it to play its level; once done, it is marked, and can't be played again unless `replay=yes`; standing on it shows its level's name ([front-end.md](front-end.md#playing)) | `level`, `replay` (no), `id` |
| `gate` | 1 x 1 | Its front tiles go as the map starts, once it has all it needs | `level` (Opened By; unset), `needs` (Also Needs: levels' files and exits' marks, between spaces or commas), `levels_done` (Levels Done: how many levels finished, 0 to 1000; 0), `goals` (Goal Items: how many collected, 0 to 10000; 0) |
| `teleport` | | Jump on it to go to its target teleporter | `id`, `target` |

A gate needs each of the names in its Opened By and Also Needs finished,
at least its Levels Done of levels finished, and at least its Goal Items
collected, all together; one that needs nothing stays shut. The levels
finished count only levels, not exits' marks. A mark is a name the game
can keep: up to 64 letters, digits, `-`, `_` and `.`, not ending `.lvl`
(in any case), so it's never taken for a level. So a level with two
exits can open two ways on the map: its plain exit marks only the level
done, and a hidden one with `mark=secret-way` opens a gate that needs
`secret-way` too. An exit with Leads To set can go straight to a secret
level, or on to another map; with Arrive At, the player comes back
beside the way the exit opened rather than where they went in. Marks are
kept in a saved game with the levels finished
([sav.md](../formats/sav.md)).

### Two players

In a two-player game ([front-end.md](front-end.md#two-players)) every
object works for either player, as for one:

- **Enemies** go for the nearer of the two: nearer by how far across
  and up and down together, in the world's units, the first player on a
  tie, and never one who's out or falling. So a charger charges, a
  hopper turns, a flyer drifts, a dropper drops and a game's enemy aims
  and shoots at whichever is nearer; either can be hurt by one, and
  either can bounce on one with the pogo stick.
- **Items, key gems and goal items** are the two's: one picked up by
  either counts for both, and a key gem either holds opens a door or
  fills a holder the other is at.
- **Switches** work for either pressing up, **plates** stay down while
  either stands on them (or a stunned enemy lies on them), and a bridge
  coming back waits till neither is in its way.
- **Platforms** carry both, each as one player alone; a falling
  platform sinks while either stands on it, and stops at the higher
  ground under either.
- **Checkpoints** are lit by either, and bring back one who's out
  ([front-end.md](front-end.md#two-players)); **secret areas** are found
  by either; the **exit** gone in at by either finishes the level.
- **Bosses' arenas**, enemies with one target, work on the last of them
  stunned, by whichever player's shot.

### Checking a game

The editor's Check, and `reluva-tool platformer check`, read the whole
game: game.ini, and each level in `levels/` named so the game can use it,
with `.lvl` in any case (the editor checks the level open, and game.ini,
as they are in it, saved or not). A level is known by its file's name in
any case, as the game finds it, in game.ini's `start`, a `next`, an
entrance's `level` and an exit's `to`. They say what the game would play
around, and what would keep it from being finished. In a level:

- no Player Start or more than one, two objects with one name, a type
  the engine hasn't, an object of a map in a level or of a level in a map;
- a Game's Enemy with no `kind`, or one whose `kind` game.ini doesn't
  make (and the nearest it does, one or two letters off), which isn't in
  the level; and one whose type is never stunned that sets `shots`,
  `points`, `stomp`, `boss` or `target`, which do nothing (a target it
  shares with others is never worked, as it's never beaten);
- a target that isn't there or isn't set (an enemy's may be unset), a switch, plate, holder or enemy
  whose target isn't something it can switch, and a timed switch or a
  plate whose target is a door, which opens for good;
- a level that isn't in the game (the level's `next` among them), and a
  level with no exit;
- a value a property can't have (and what the game uses instead), and
  two goal items on one tile;
- a door that nothing in its level opens: no switch, plate, holder or enemy
  works it, and it takes no key (`color=none`) or the level has no key
  gem of its colour; and a holder of a colour the level has no gem of.
  Key gems aren't carried from level to level, so only the door's own
  level counts; a gem counts whatever its difficulty;
- a door, bridge or gate with no front tiles in its area, which opening
  or switching leaves as it was;
- a gate that needs nothing, so never opens, and one that needs a name
  that is neither a level of the game nor a mark; an exit whose Marks
  Done can't be a mark;
- a light in a level that isn't dark, which lights nothing;
- music or a backdrop that isn't in `music/` or the game's folder;
- a gate that needs a world map: a map has no exit, so it's never
  done, and the gate stays shut. An entrance to a map is no problem: it
  goes from map to map, and is never marked done;
- a gate that needs a mark no exit makes, more levels done than the game
  has, or more goal items than its levels have;
- an exit whose Arrive At names nothing on the map it goes to (its Leads
  To when that's a map; else any map the level is played from: one with
  an entrance to it, or to a level whose exit's Leads To leads on to it),
  or that leads to a level, where there's nowhere to arrive.

In the game as a whole:

- the start level, or game.ini's title or map music, isn't there;
- an enemy type's part that does nothing as the type is, a key it
  doesn't know (and the part it's nearest), and a type that neither
  harms the player, nor shoots, nor can be stunned
  ([game-ini.md](../formats/game-ini.md#enemy-types));
- `goal_count` is more than the goal items of all the levels together;
- in a game with a world map (one reached from the start level, by
  `next`, a map's entrances or exits' `to`), a level finished goes back
  to the map, so
  only a level with `final=1` (the editor's Wins Game) or `goal_count`'s
  goal items win it: with neither, nothing does;
- in a game without one, each level reached from the start that has no
  `next`, no `final=1` and an exit with no `to` (or no exit): finished
  by it, it ends the game with "Well done", not `ending.txt`
  ([front-end.md](front-end.md#finishing));
- the files in `levels/`, `music/` and the game's folder named so the
  game can't use them ([lvl.md](../formats/lvl.md#overview)), and a level
  that can't be read;
- the editor's stamps ([stamp.md](../formats/stamp.md)): one that can't
  be read, one with tiles past the game's `tiles.png`, which can't be
  pasted, one with an object of a type the engine doesn't know, and a
  `.txt` in `stamps/` named so that it isn't listed;
- the art and sounds the engine passes over: a frame in sprites.ini the
  engine never draws ([sprites-ini.md](../formats/sprites-ini.md)); a
  game's own enemy type that names its `sprite` but whose `0` frame
  sprites.ini hasn't, so it's drawn as its look, and one with its own
  frames but no `.stun` that can be stunned, so it's shown stunned as
  its `0`; a file
  in `sounds/` that isn't a kind the engine plays, isn't named as one of
  the engine's sounds, is passed over for another of its name, or can't
  be played ([sound.md](sound.md)), and a file in `music/` that isn't a
  kind the engine plays or can't be read as its kind. A name one or two
  letters from one the engine knows, and nearer it than any other, is
  given: "(jump.wav?)";
- a tile group's rule that uses a letter the group doesn't say what it
  asks, a letter it never uses, a letter for a group that isn't there,
  and a rule never used because one before
  it fits wherever it does ([tiles-ini.md](../formats/tiles-ini.md#groups));
- a line of `story.txt` or `ending.txt` the game can't follow (a line
  of motion so shown as text), a picture either names that isn't in the
  game's folder or can't be read, and a sprite frame, a sound or music a
  page's motion names that the game hasn't, each by its line: "ending.txt: line 1: the picture gone.png isn't in
  the game's folder"
  ([game-ini.md](../formats/game-ini.md#story-and-ending)). In the
  editor, Check looks at the texts as they're being edited, not as
  saved;
- the translations of the engine's words in `lang/`
  ([lang.md](../formats/lang.md#behaviour)): a file that can't be read, a
  line left out (a key the engine hasn't, and the nearest it has; the
  wrong placeholders), a file named so that it isn't used, words with
  characters the font hasn't, and words too long for their place.

`reluva-tool platformer check` says after them how many sprite frames and
sounds are the game's own, of how many the engine has.

## In Reluva

The types and their properties are `objectSpecs()` (`src/engines/platformer/game/objects.cpp`),
which the editor's panels are made from; `World::spawn` turns each into
what moves in play, and `World::tickActor` moves it
(`src/engines/platformer/game/actors.cpp`): a game's own enemy by
`tickGameEnemy`, from the same part functions as the engine's seven
(`hopPart`, `flyPart`, `chargePart`, `dropPart`, `fireDart`), each
built-in enemy calling them with its own numbers, so that it moves as
it did before there were parts. Check is `checkLevel` for a
level, `checkGame` for a game's levels and game.ini, and
`checkGameFolder` for a game's folder, which the editor and
`reluva-tool platformer check` both use (`src/engines/platformer/game/objects.cpp`),
with `mediaProblems` for the art and sounds
(`src/engines/platformer/render/view.cpp`, `src/engines/platformer/audio/sound.cpp`).

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** `platformer.unit.twoplayers` checks a charger
  going for the nearer of two, the first on a tie and never one who's
  out, an exit gone in at by the second finishing the level, a key gem
  picked up by one opening a door at the other, and the lives as
  [front-end.md](front-end.md#two-players) says.
  `platformer.unit.gameplay` checks each type in
  a level built for it, enemies' points, targets and arenas, the health
  bar, secret areas and each difficulty's settings among them; `platformer.unit.formats` checks that the
  sample passes Check, and each of Check's problems in a level or a game
  built to have it; `platformer.unit.worldmap` checks gates' needs, exits'
  marks and arrivals, and what Check says of them;
  `platformer.unit.enemies` checks the game's own enemy types: each
  move and part in a level built for it, parts together, each
  built-in's numbers as a type of its own moving tick for tick as the
  built-in does, overrides by the object, a level saved mid-play and
  played on the same, Check's problems, and drawing with and without
  the game's frames; and enemies on springs and in water, each kind as
  [physics.md](physics.md#sources-and-checks) says.
