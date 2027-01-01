# Platformer: saved games, high scores and preferences (`.sav`)

> **Status:** decoded · **Code:** `src/engines/platformer/formats/save.cpp`, `src/engines/platformer/game/world_state.cpp`, `src/engines/platformer/frontend/game.cpp` · **Checked on:** the unit tests' and the engine test's saves · **Confidence:** Reluva's own

## Overview

Everything a game writes is in its save folder (the launcher's, for each
game), never in the game's own folder:

| File | What |
|---|---|
| `saves/slot1.sav` ... `slot6.sav` | The six saved games |
| `scores.txt` | The high-score table |
| `settings.ini` | The player's choices in Options |
| `times.txt` | Each level's best time, at each difficulty ([times.md](times.md)) |
| `scores-<id>.txt`, `times-<id>.txt` | A game of episodes': each episode's high scores and best times ([below](#episodes)) |
| `episodes.txt` | A game of episodes': those finished ([below](#episodes)) |

## Layout

The same text as levels' ([lvl.md](lvl.md#layout)).

### A saved game

One `[saved game]` section:

| Key | What |
|---|---|
| `name` | The name it was saved under |
| `episode` | The episode it's in, by its id ([game-ini.md](game-ini.md#episodes)), written only in a game of episodes; without it, the game's first |
| `skill` | 0 Easy, 1 Normal, 2 Hard |
| `players` | `2` for a two-player game ([front-end.md](../systems/front-end.md#two-players)), written only for one; without it, 1 |
| `score`, `next_life` | The score, and the score of the next extra life |
| `lives`, `ammo`, `drops`, `goals` | What the player has |
| `abilities` | The abilities found by power-ups ([objects.md](../systems/objects.md#abilities)), of `swim`, `pogo` and `shoot`, between commas; those the game starts with (game.ini's `abilities`) aren't, as the player has them anyway. Written only when there's one; without it, none found |
| `health_ups` | In a game with health, the health Health Ups have added to full ([objects.md](../systems/objects.md#health)); written only when there's some |
| `weapons` | The game's weapons had ([objects.md](../systems/objects.md#weapons)), each `<name>:<shots>`, between commas; written only when there's one. One game.ini no longer makes is passed over |
| `weapon`, `weapon2` | The first and second player's weapon in hand, by name; written only when it isn't the blaster |
| `items` | The game's items carried ([objects.md](../systems/objects.md#items-to-carry)), each `<name>:<count>`, between commas; written only when there's one. One game.ini no longer makes is passed over, and a count past an item's `max` is taken as its `max` |
| `item`, `item2` | The first and second player's item chosen, by name; written only when there's one |
| `map`, `map_x`, `map_y` | The world map the player is on, and where (pixels, the player's feet) |
| `level` | The level the player is in: going on goes on from its state ([below](#level-state)), or else starts it again |
| `done` | The levels finished, and the marks of the exits they were left by ([objects.md](../systems/objects.md#the-world-map)), between commas |
| `taken` | Goal items collected, each `<level>#<x>,<y>`, the goal's tile, between spaces |
| `place` | The name of the level or map it was saved in, as the menus and the launcher show it |
| `assisted` | `1` when Lives Never Run Out has kept the game going, so that its score goes in no high-score table; `0` |
| `cheated` | `1` when a cheat or a debug key has been used in the game ([front-end.md](../systems/front-end.md#cheats)), so that its score goes in no high-score table and its levels keep no best time; written only as `1`. The debug keys' God Mode and No-Clip themselves aren't saved |
| `saved` | When, in seconds since 1970, for the launcher's list |

Saved on a world map with wanderers ([objects.md](../systems/objects.md#wanderers-and-blockers)),
a `[map state]` section follows, the map as it was saved, in the lines
a level's state has ([below](#level-state)): the wanderers where they
were and the way each was going, the player, and where a wanderer sends
them back to. Going on, the map is made afresh and the state put on it;
one that isn't the map's (the map changed since) is passed over, and the
map starts as it does, the player at `map_x` and `map_y`. A map without
wanderers, or a game saved in a level, has no `[map state]`; a game
saved on a map without one goes on from `map_x` and `map_y` alone.

A saved game needs a `map` or a `level`; one with neither, or a value it
can't have (a number out of its range, `assisted` or `cheated` other than `0` or `1`,
an ability that isn't one, a weapon whose shots aren't 0 to 99 or whose name isn't one, an item likewise, an `episode` that isn't an id, or a level named as the game doesn't take names, [lvl.md](lvl.md#overview)),
isn't one. The name and the place are kept to their first 40 characters,
as they're written and as they're read, cut between characters, not in
one. A save without `place` is shown with its level's file name, or its
map's; one without `assisted` wasn't helped, and one without `cheated`
wasn't cheated.

### Level state

A game saved in a level has two sections more after `[saved game]`:
`[level state]`, the level as it was saved, and `[checkpoint state]`,
the level as it was at the last checkpoint touched (none if there
wasn't one). Each holds what has changed since the level began, a line
for each kind of thing, its first word saying which, then `key=value`
words (a value with spaces in double quotes, as in [lvl.md](lvl.md#objects)):

| Line | What |
|---|---|
| `world fingerprint=<16 hex digits> ticks= respawn_x= respawn_y= items_taken= secrets_found= bonus_given= exit=` | The level it is, by a fingerprint of its tiles and things as it began, the difficulty, and in a game with weapons or items their names in game.ini, in order; the ticks played (the tally's clock); where a lost life puts the player back, or on a map where a wanderer sends them (world units, 16 to a pixel); the items collected and secrets found, for the tally; whether the bonus has been given; the exit gone in at, -1 none. With two players, `players=2 lost= apart=` after: the lives lost by one falling while the other played on, and the ticks they've been too far apart ([physics.md](../systems/physics.md#two-players)) |
| `carried score= next_life= lives= ammo= drops= goals= abilities=` | What the player has; `abilities` all the abilities had, as bits (1 swim, 2 pogo, 4 shoot), those the game starts with among them; without it, those the level began with. In a game with health or weapons, after: `health_ups=`, `weapons=` (bits, by the weapons' places in game.ini), `weapon_ammo=` (8 numbers between commas) and `weapon=` (each player's in hand, by place, -1 the blaster), each only when it isn't 0 or none; in a game with items, `items=` (8 counts between commas, by the items' places) and `item=` (each player's chosen, by place, -1 none), likewise |
| `keys <red> <blue> <green> <yellow>` | Key gems held |
| `taken <x>,<y> ...` | This level's goal items collected, by their tiles |
| `random <numbers>` | Where the level's random numbers have got to: the generator's state as C++'s `std::mt19937` writes it |
| `player <field>=...` | Every field of the player: place, speed, state, timers, where a teleporter puts them (`warp_x=`, `warp_y=`) and the teleporter worked by touch they're on (`teleporter=`, -1 none); with two players, `out=` after, 1 for one out of the level waiting for a checkpoint. After, only when they aren't 0: `health=`, `knock=` (the ticks a hit's throw still steers nothing), `boost=` (1 invincible, 2 jump, 3 speed, 4 points) and `boost_ticks=` (the time left), `kick=` (the ticks a jump off a wall or rope still steers nothing), `hold=` (the thing number of the rope held; -1, none, isn't written) and `hold_at=` (how far down it, in units, to 32 tiles). A level of a game with health saved without `health` gives the player full health |
| `controls left= right= up= down= jump= pogo= shoot=` | The controls of the last tick, from which what's newly pressed is told; `weapon=1`, `item=1` and `next_item=1` after, each only when it was held |
| `player2 <field>=...`, `controls2 ...` | A two-player game's second player and their controls, as the first's |
| `tile <plane> <x> <y> <tile>` | A tile changed (plane 0 behind, 1 in front): opened, bridged, broken or found |
| `actors <count>` | How many things there are, those of the level's objects first |
| `actor <n> <field>=...` | A thing whose fields aren't as they were as the level began, with those fields only; one made in play (a shot, a dart, a flash, points rising, a collection's count, a broken tile's pieces, an enemy a boss summoned, a bomb, whose `kind` is its item's place and `timer` its fuse left, and a blast's ring) with its `type` and those that aren't a new thing's. A collection's items' count, a hidden exit shown and a boss's step in its pattern are fields like any other, as the parts a boss carries, which are things of the level's own, after the boss. A summoned enemy's `holds` is the object number of the enemy placed in the level that summoned it (or summoned its summoner), + 1, so that it falls with it; 0, as in a save from before it was kept, ties it to none, and it stays. A box's pickup is a thing of the level's own, after its box, its `state` 2 while it's in the box and 1 while it hops out; a box's `on` (shut) and `health` (its hits left), a device's likewise, and a word's `on` (not yet done) and `state` (1, broken) are fields as any other, so a level is saved mid-hop, mid-hits and part spelt ([objects.md](../systems/objects.md#boxes-devices-and-letters)). An enemy a spawner brought is one made in play, of its type, its `holds` the spawner's object number + 1, as a summoned one's is its summoner's; the scripted events keep what changes in their own fields ([objects.md](../systems/objects.md#scripted-events)): a trigger's `on` (still to work) and `state` (the players in it), a spawner's `on`, `timer` and `dx` (the enemies brought), a shake's `timer`, a rising liquid's `home_y` (its top), `dy` (its way) and `on`, a crusher's `y`, `state`, `timer` and `on`, and an auto-scroll's `state`, `on` and `home_x` (its view's place), so a level is saved part way through each; a crate's `x`, `y`, `vy` and `ground`, and a rope's `value` (its angle, in 1048576ths of a turn) and `speed` (its swing), so a level is saved with a crate pushed or falling and a rope swinging ([objects.md](../systems/objects.md#crates-and-ropes)) |

Going on, the level is made afresh from its file, at the saved
difficulty, and the state put on it. It is used only whole: if the
fingerprint isn't the level's (the level has changed since, or it's
another, or game.ini's weapons or items have, which the state has by
place), or a line can't be read, or would make something the level
can't have (a thing of the level's another type or from another object,
its area changed, a thing made in play of a kind that isn't, or a
summoned enemy of a type the game hasn't or carried, a tile out
of the level or the tileset, the player on a thing there isn't, a
second player in a one-player game or none in a two-player one), the
level starts again from its beginning instead, and the player is told
why. A line of a kind it doesn't know is passed over, for a later
version's. The state is the same text for the same level played the same
way, and played on from, the same as if it had never been saved.

### scores.txt

A `[scores]` section of up to eight lines, best first:
`<score> <goals> <name>`, the name in quotes where it has spaces. A line
that can't be read is left out.

### Episodes

A game of episodes keeps each episode's high scores in
`scores-<id>.txt` and its best times in `times-<id>.txt`, as
[scores.txt](#scorestxt) and [times.md](times.md) lay them out: the
same file name is another level in each episode's folder, and a score
of one episode isn't one of another's. The first episode reads
`scores.txt` and `times.txt` while it has no file of its own yet, so
that a game that gains episodes keeps the tables it had; it writes its
own from then on, and leaves them as they were. A game without episodes
reads and writes only `scores.txt` and `times.txt`, as it always did.

`episodes.txt` holds a `[finished]` section, a line to each episode
finished, by its id: won, with cheats or debug keys used or not
([game-ini.md](game-ini.md#episodes)); a cheated game keeps out of the
high scores and best times, but not out of this. A line that isn't an id, or a section's that isn't
`[finished]`, is left out, the rest read all the same; an id the game no
longer has is kept. A game without episodes never writes it.

The editor taking out the first episode
([editor.md](../systems/editor.md#episodes)) makes what was its by
being first its by name: a saved game without `episode` is given its
id, and `scores.txt` and `times.txt`, while it has no files of its own,
become `scores-<id>.txt` and `times-<id>.txt`. So the episode that's
first after it doesn't take its saves or tables.

What names no episode is whichever episode's is first, not one's by
name: the saved games without `episode`, made before the game had
episodes, and `scores.txt` and `times.txt` while the first has no files
of its own. Episodes reordered by hand in game.ini, another put first,
those go with the place, to the new first episode. Saved games made
since the game had episodes name theirs, and the tables named by id
stay their episode's wherever it is put.

```ini
# The episodes finished of a Reluva platformer game.
[finished]
valley
```

### settings.ini

A `[preferences]` section:

| Key | What |
|---|---|
| `sound_volume`, `music_volume` | 0, 25, 50, 75 or 100, in percent; 0 is Off |
| `score_box` | `1` shown, `0` not |
| `game_speed` | 100, 85 or 70, in percent |
| `endless_lives` | `1` Lives Never Run Out on, `0` off |
| `key_symbols` | `1` Key Symbols on, `0` off |
| `fades` | `1` Screen Fades on, `0` off |
| `level_timer` | `1` Level Timer on, `0` off |
| `effects` | Weather and Dark: `on`, `reduced` or `off` |
| `screen_shake` | `1` Screen Shake on, `0` off; written only when it's off, so a game without shakes writes the file as it did |
| `language` | The engine's words' language, by its code ([lang.md](lang.md)); written only for one other than English |
| `sound_effects` | Sound Effects: `card` Sound Card, `speaker` PC Speaker; written only when it isn't the game's own choice (game.ini's `sound_effects`), so that a player who never changed it has none ([front-end.md](../systems/front-end.md#options)). Passed over in a game that allows only one |

All of them but `screen_shake`, `language` and `sound_effects` are written each time one changes. A volume between the
levels is taken as the nearest (from 13 to 37, 25); one out of 0 to 100,
or a speed or a flag that isn't one of these, leaves the default: the
volumes 100, the score box, Key Symbols, Screen Fades, Weather and
Dark and Screen Shake on, the speed 100, and Lives Never Run Out and the Level Timer off. `sound` and `music`, each `0` or `1`, are read as Off
and 100% where there's no `sound_volume` or `music_volume`. A `language`
the game doesn't offer is played in English, and kept as it is. A
`sound_effects` that is neither `card` nor `speaker` leaves the game's
choice.

## Behaviour

Saved on the map, a game goes on from where the player stood, while that
spot is still inside the map and out of its walls (tiles solid all
round); if the map has changed so that it isn't, from the map's start.
A map with wanderers has them where they were, from its `[map state]`.
Saved in a level, it goes on from where it was, the level as it was
then, a "Back in" card first; a life lost goes back to its last
checkpoint as it would have. An older save, without the level's state,
or one whose level has changed since, goes on from that level's start
with what the player had when they came in
([front-end.md](../systems/front-end.md#saved-games)). The other keys,
the score and lives among them, stay as the level began: the level's
state holds what's carried as it is now. The launcher's
Continue Game lists a saved game only while its map or level is still in
the game, as its name (or "Saved Game") and, after a colon, its place,
difficulty and score: "Before the cave: Cave Mouth, Hard, score 1200"; a
two-player game's says so after the difficulty: "Cave Mouth, Hard, 2
players, score 1200". In a game of more than one episode the episode's
title comes first: "Before the cave: The Peaks, Cave Mouth, Hard, score
1200", and the level is looked for in that episode's folder. A save of
an episode the game no longer has isn't listed, and can't be loaded; one
without `episode`, from before the game had episodes, is the first's.

## In Reluva

`parseProgress`, `writeProgress`, `parseHighScores` and `writeHighScores`
(`src/engines/platformer/formats/save.cpp`); `World::saveState` and
`World::loadState` (`src/engines/platformer/game/world_state.cpp`), the
fields of each line written and read by one list; `loadPreferences` and
`savePreferences` (`src/engines/platformer/frontend/game.cpp`);
`episodeFile`, `parseFinished` and `writeFinished` for the episodes'
files. Files are
written to a new file and then put in place. `savedGames`
(`src/engines/platformer/platformer.cpp`) lists them for the launcher.

## Sources and checks

- **Where the facts come from:** the engine's own design. Weapons and
  items are saved by name, not by place, so that a game whose `[weapon]`s are
  reordered or added to keeps what a player had; a level's state has them by place, and
  its fingerprint their names, so that a level saved before game.ini's
  weapons or items changed starts afresh, with what the saved game
  keeps by name. The episodes'
  files are named by the episode's id, not its place in game.ini, so
  that an episode moved or put before another keeps the tables named by
  it and the saves that name it; the first falls back to the plain
  files, and a save without `episode` is the first's, so that adding
  episodes to a game loses nothing; what that leaves to the first's
  place follows the place when episodes are reordered by hand, and the
  editor's Delete names it by the first's id.
- **How it was checked:** `platformer.unit.formats` writes and reads back
  a saved game, with and without `place`, `assisted` and `cheated`, and the scores,
  and writes settings.ini and reads it back, reads one with the old
  `sound` and `music`, one with a volume between the levels and one with
  values it can't have, the Level Timer among them; `platformer.unit.state` plays each of the sample's
  levels a while, saves its state, loads it on a new world and plays both
  on with the same presses to the same state, and refuses states of
  other levels, other difficulties, changed levels and damaged lines;
  `platformer.unit.health` writes and reads a saved game's Health Ups
  and weapons, writes none of them without, refuses a weapon without its
  shots, plays on the same from a level saved mid-hit and mid-boost, and
  finds no word of health, a weapon or a boost in the state of a game
  without them; `platformer.unit.items` writes and reads a saved game's
  items and each player's chosen, writes none without, refuses an item
  without its count, plays on the same from a level saved mid-fuse,
  finds no word of items in the state of a game without them, and
  refuses a level's state once game.ini's weapons or items have changed;
  `platformer.unit.objectives` plays on the same from a level saved with
  a box's pickup mid-hop, a box part hit and a word part spelt;
  `platformer.unit.detection` lists saves as the launcher does; the engine
  test saves in a level from the menu and goes on with it there, and sees
  settings.ini written from Options; its `save in a level` case goes on
  after the checkpoint, loses a life back to it, and goes on with an older
  save and a changed level from the start. `platformer.unit.twoplayers`
  saves a two-player level with the second out, loads it and plays both
  on to the same state, refuses it in a one-player world and a
  one-player state in a two-player one, finds no word of a second player
  in a one-player state or saved game, and writes and reads `players=2`;
  the engine test's `two players` case saves a two-player game in a
  level and goes on with both where they were.
  `platformer.unit.episodes` writes and reads `episode`, finds none in a
  save without it, refuses one that isn't an id, reads and writes
  `episodes.txt`, a line it can't read left out alone, and names the
  episodes' files; its `editor` case takes the first episode out and
  finds a save without `episode` given its id, and `scores.txt` become
  its `scores-<id>.txt`; the engine test's
  `episodes` case saves in each of two episodes, lists both in the menu
  and the launcher with their episodes, goes on with each in its own, an
  older save without `episode` in the first, refuses one of an episode
  the game hasn't, and keeps the first's scores with the old
  `scores.txt`'s in `scores-<id>.txt`, `scores.txt` left as it was.
  `platformer.unit.abilities` writes and reads `abilities`, finds none in
  a save without it and refuses one that isn't, and saves a level with a
  power-up taken and plays it on the same; `platformer.unit.teleport`
  saves a level on a teleporter's way and plays it on the same; the
  engine test's `abilities` case saves a game with one found and goes on
  with it. `platformer.unit.wanderers` saves a map's state with its
  wanderers and plays it on the same, and writes `[map state]` only for
  a game saved on a map with one; `platformer.unit.lights` saves a level
  with its darkness and a light switched and plays it on the same; the
  engine test's `map wanderers` case saves on a map and goes on with its
  state.
