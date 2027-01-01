# The Platformer engine

An engine of Reluva's own, not a reimplementation: for side-scrolling
platform games in the style of the early-1990s PC shareware platformers,
with a world map between levels, a pogo stick, poles and ledges to climb,
key gems and switches, and enemies a shot stuns. Each game is a folder of
plain files, made and changed in the engine's own level editor. It comes
with a sample game, Skyseed Valley. Engine id `platformer`, in
`src/engines/platformer/`.

Everything here (its code, art, sounds, music and levels) is new: no other
game's names, characters, pictures, music or levels are used or copied,
and it reads no other game's files.

## Games

Any folder whose `game.ini` says `engine=platformer` is a game of this
engine's ([game-ini.md](formats/game-ini.md)), listed in the library by
the title in it. The engine runs any number of them.

| Game | Game id | Publisher, year | Platform | Releases recognised | State |
|---|---|---|---|---|---|
| A game made with the engine | `platformer` | Its maker's | Any Reluva runs on | Any folder with an engine=platformer `game.ini` | Partial: plays, saves, edits; see [Where it stands](#where-it-stands) |
| Skyseed Valley, the sample | `platformer` | The Reluva contributors, 2026 | Any Reluva runs on | Written by `reluva-tool platformer new-game` | Its five levels played through by scripted presses at Normal, its map's gates opened in turn, and its demo |

## Where it stands

- **Playing:** the title screen, with a demo after a while on it, the
  game's own recorded or the engine's player's; the main menu (new game for
  one player or two together, at three difficulties, six saved games with where and when each was saved, a
  level saved part way gone on with from there,
  options for sound and music levels, the sound card's or the PC
  speaker's sound effects, the game's speed, a help that
  keeps the last life and a level timer, the controls as bound, the story,
  high scores), each level's best time kept, cheats for players and
  debug keys for makers,
  a story and an ending in pages with pictures, which can move (sprites
  walking over them, a picture sliding in or panning, words typed, a
  sound and music on cue) and be skipped to their end,
  the world map with level entrances that show their level's name, gates
  that need several levels, a count of them, goal items or an ability,
  and teleporters, wanderers that walk it and send the player back or
  play a level, and blockers in the way; abilities (swimming, the pogo stick, shooting) a game
  can make found, by power-ups; teleporters inside a level; exits that lead somewhere of their own and open a way of
  their own; and levels with every object type of
  [objects.md](systems/objects.md): secret areas, points for stunning
  enemies, enemies that open doors and arenas, and health bars among
  them; collections that work a target once all their items are taken,
  and exits hidden till something shows them; bosses with attack
  patterns, phases, a weak spot and parts shot off on their own. Each
  game chooses whether it plays as the one-hit, one-gun games, by
  default, or has health (hits that take some, thrown back, with
  pickups and Health Ups), weapons of its own (spread, rapid fire,
  piercing, each with its shots) and timed boosts (invincibility, a
  higher jump, speed, double points)
  ([objects.md](systems/objects.md#health-weapons-and-boosts)), and items
  to carry and use when the player chooses: bombs that break walls and
  stun enemies, cards that doors ask for, health and boosts
  ([objects.md](systems/objects.md#items-to-carry)), and item boxes,
  devices to destroy and bonus letters that spell a word, with
  collections that count enemies beaten, boxes opened and devices
  destroyed ([objects.md](systems/objects.md#boxes-devices-and-letters)),
  and scripted events a game can choose: trigger areas, spawners,
  screen shakes, rising water and lava, crushers and auto-scrolls
  ([objects.md](systems/objects.md#scripted-events)), and more to
  climb and move: ladders and vines, walls to cling to and jump off
  ([physics.md](systems/physics.md#ladders-and-vines)), crates to push
  and ropes to swing on ([objects.md](systems/objects.md#crates-and-ropes)),
  each a game's choice, so that one can keep to poles and ledges. The status window, the score box, signs' messages, checkpoints,
  extra lives, a level's end marked, with its tally and bonus where it
  has one, short fades between screens, layered backdrops, a level's rain, snow,
  leaves or dust and its darkness lit round the player, lights and
  glowing tiles (each drawn alone, the play the same, and turned down or
  off in Options), lights and the darkness itself switched, and lamps
  carried by platforms, a widescreen
  choice, difficulties that change the lives, shots and enemies, the
  ending, and high scores at the end of a game. A game can be up to
  eight episodes, chosen in New Game with a picture and a line on each,
  one locked till another is finished, each with its own levels,
  saves, high scores and best times ([front-end.md](systems/front-end.md#episodes)).
- **Moving:** walking, jumping higher the longer jump is held (just off
  an edge, or pressed just before landing, too), the pogo stick, poles,
  grabbing ledges, slopes, ice, conveyors, springs, water to swim in
  (springs throwing enemies too, and water slowing them),
  tiles a shot or the pogo stick breaks, planks and platforms stood on and dropped
  through, looking up and down, and a view that looks ahead and below a
  fall, each of its numbers the game's own to change
  ([physics.md](systems/physics.md)).
- **The level editor:** both planes of tiles and the objects, drawn with
  a pencil, a box or a fill, brushes of several tiles, regions of both
  planes and their objects copied, cut, pasted (into another level too)
  and moved, several objects chosen and set at once, every
  object's settings, the level's and game.ini's, the tiles' own, undo of
  each of them, a check for problems, and any level tried at once; zoom
  from 25% to 400%, a minimap, planes hidden, the backdrop and the
  game's screen shown, where a jump reaches and a ruler; long messages
  typed in a box; levels renamed, copied and deleted, every name of them
  following; the game's sprite frames and sounds shown and played; tile
  groups that pick a ground's top, edges and ends by their neighbours as
  they're painted (whether each is the group's, a tile, another group's,
  solid or empty), the engine's own grounds, poles, lava and water among
  them; and a tile's or a sprite frame's pixels drawn, with lines, shapes,
  a selection copied between them and its own undo, saved as the game's
  tiles.png, made taller for new tiles, or sprites.png; the story, the
  ending and the readme typed, selected, copied, pasted and searched beside
  a preview drawn as the game shows them;
  and a trial recorded as a demo for the title screen; episodes made,
  switched between, set and deleted, and checked all together
  ([editor.md](systems/editor.md)).
- **Sound:** sound effects of the engine's own or the game's (WAV, Ogg
  Vorbis, FLAC, MP3 or VOC), or, chosen in Options or by the game, the PC
  speaker's, one at a time by priority, the engine's or the game's own
  from its `speaker.txt`; and music: MIDI through Reluva's FM
  synthesiser, or a SoundFont or DLS file chosen as the engine's Music
  Instruments; tracker modules (MOD, S3M, XM, IT); and recorded tunes
  ([sound.md](systems/sound.md)).
- **Not yet:** see [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#not-yet-as-the-original).
  No game has been played through by a person.

## Using it

[making-a-game.md](systems/making-a-game.md) walks through making a first game,
step by step, from an empty folder to one to share.

- **A new game:** `reluva-tool platformer new-game <folder> "<title>"`
  writes the sample game into a new folder (`--empty` for a game.ini and
  one level only, which wins the game; `--episodes <2-8>` for an empty
  game of so many episodes, each a level in its own folder, each needing
  the one before). Add the folder to Reluva's library as any game's:
  a game of episodes is one entry, its episodes chosen in its New Game.
- **The editor:** the main menu's Level Editor, or the launcher's game
  option Start In: Level Editor. F1 in the editor lists its keys. A game
  whose game.ini says `editor=0` has neither: the main menu has no Level
  Editor, and the launcher no Start In. A Reluva built with
  `-DRELUVA_PLATFORMER_EDITOR=OFF` has no editor at all, for releasing a
  game ([making-a-game.md](systems/making-a-game.md#releasing-a-game)).
- **Widescreen:** the engine's setting Screen Shape, for all its games or
  one: Widescreen 356x200 (16:9), a picture that shows more of each
  level ([front-end.md](systems/front-end.md#screen-shape)).
- **The keys, playing:** arrows to walk and look, Up to use a door, a
  switch or a sign; Ctrl (or Z) to jump, Alt (or X) for the pogo stick,
  Space (or C) to shoot, Right Shift for the next weapon in a game
  with weapons; B (or Right Ctrl) to use an item and Tab for the next in
  a game with items; Enter for the status window, Esc for the menu.
  A gamepad's D-pad, A, B, X, Y, shoulders and Back do the same. The launcher's Game
  Controls change any of them; the main menu's Controls shows them as
  they are.
- **Cheats and debug keys:** players' cheats are words typed in a level
  (`plenty`, `lively`, `jumpover`), unless the launcher's Allow Cheats, a
  game's `cheats=0` or a build with `-DRELUVA_CHEATS=OFF` turns them off.
  The maker's debug keys, F2 to F7 (God Mode, No-Clip, every key and
  shot, Go to a Level, collision boxes, skip the level), are developer
  mode's alone. Either keeps the game out of the high scores
  ([front-end.md](systems/front-end.md#cheats)).
- **Two players:** New Game's Two Players. The second plays with W A S
  D to walk and look, F to jump, G for the pogo stick, H to shoot, Left
  Shift for the next weapon, K to use an item and Q for the next,
  or Player 2's controller, which the launcher's Game Settings assigns;
  both share one screen, the score, lives and key gems
  ([front-end.md](systems/front-end.md#two-players)).
- **A game's own art and sound:** a game's folder can hold its own
  `tiles.png` and `tiles.ini`, `sprites.png` and `sprites.ini`, sounds
  in `sounds/`, PC-speaker sounds in `speaker.txt` and music in `music/`; the engine's own are used for
  what it hasn't ([art.md](systems/art.md)). `reluva-tool platformer
  export-art <folder>` writes the engine's own art out to start from.
- **Another language:** a game's `lang/<code>.txt` translates the
  engine's own words, its menus, windows and messages, chosen in Options'
  Language; `reluva-tool platformer export-words <file.txt>` writes them
  in English to start from ([lang.md](formats/lang.md)).
- **Checking a game:** `reluva-tool platformer check <folder>` reads its
  game.ini, art and every level and says what's wrong with each and with
  the game as a whole, such as a door nothing opens or a game nothing
  wins, as the editor's Check does, and names the files the game can't
  use for their names and the frames, sounds and music the engine passes
  over ([objects.md](systems/objects.md#checking-a-game));
  `reluva-tool platformer render <folder> <level.lvl> <out.png>` draws a
  whole level as it starts, at Hard, without its weather and dark.
- **Saved games** are in the game's save folder, `saves/slot1.sav` to
  `slot6.sav`; the launcher's Continue Game goes on with them.

## This folder

| Page | What's in it |
|---|---|
| This page | The games, where the engine stands, how to use it |
| [formats/](formats/) | The game's files: [game-ini.md](formats/game-ini.md), [lvl.md](formats/lvl.md), [tiles-ini.md](formats/tiles-ini.md), [sprites-ini.md](formats/sprites-ini.md), [sav.md](formats/sav.md), [times.md](formats/times.md), [demo.md](formats/demo.md), [stamp.md](formats/stamp.md), [lang.md](formats/lang.md) |
| [systems/](systems/) | How it plays: [physics.md](systems/physics.md), [objects.md](systems/objects.md), [front-end.md](systems/front-end.md), [editor.md](systems/editor.md), [art.md](systems/art.md), [sound.md](systems/sound.md), [sample-game.md](systems/sample-game.md), and making a first game, step by step: [making-a-game.md](systems/making-a-game.md) |
| [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md) | What it doesn't do yet, and what it adds |
| [UNCONFIRMED.md](UNCONFIRMED.md) | What hasn't been checked by a person playing |
| [TESTING.md](TESTING.md) | The tests, and what to check by hand |
| [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md) | Where its design came from: no other game's code or data |

## Code

| Path | What |
|---|---|
| `platformer.cpp` | The `MetaEngine` (finding a game by its game.ini, saved games, options, Music Instruments, Screen Shape) and the `Engine`, going between the game and the editor |
| `formats/` | The files: `level`, `project` (game.ini), `tileset` (tiles.ini, sprites.ini), `save` (saved games, high scores), `times` (best times), `story` (story.txt and ending.txt in pages), `demo` (demos), `words` (the engine's own words and their translations), `text_file` (what they share) |
| `game/` | The game's rules: `world` (a level or map being played), `world_state` (it as text, for a game saved in a level), `player`, `actors` (everything else in it), `objects` (the object types and their settings), `trial` (the moves Reach and the demo player try) |
| `frontend/` | `game` (the screens and menus, saves, high scores, Options), `demo` (a demo played on the title screen, and the engine's own player, which looks ahead), `controls` (the launcher's bindings, and their names for the Controls page) and `editor_built.h` (whether the build has the editor) |
| `editor/` | The level editor, left out of a build with `RELUVA_PLATFORMER_EDITOR` off: `editor` (editing, files, trying a level), `editor_draw` (its screen), `edit_history` (undo and redo), `reach` (where a jump goes, by the game's physics), `text_edit` (text typed, with a cursor, a selection and lines broken at words), `level_files` (a level's names in the game, renamed), `autotile` (painting with tile groups), `pixel_edit` (pictures drawn pixel by pixel, and frames put in a sheet), `editor_pixels` (the Pixels panel) and `editor_texts` (the story, the ending and the readme) |
| `render/` | `canvas` (drawing into the screen), `art` (the engine's own tiles and sprites, drawn in code), `view` (the camera, the world and its backdrop layers, the score box and the level timer) |
| `audio/` | `sound`: the engine's own sound effects, and playing a game's sounds and music |
| `sample/` | The sample game: `sample_game` (its levels, game.ini, texts and demo) and `music` (its tunes, written as MIDI files) |
| `tools/` | `reluva-tool platformer` commands (`reluva-tool help platformer` lists them) |

## Tests

- `reluva-tests platformer` runs its unit tests and its engine test
  (`tests/engines/platformer/`); a build without the editor runs those
  of the game alone ([TESTING.md](TESTING.md#without-the-editor)).
- A game-files test: none, as there are no files but the engine's own.
- What they cover, and what to check by hand: [TESTING.md](TESTING.md).

## Terms

- **Plane:** a level's layer of tiles: the back plane is scenery, the
  front plane what the player stands on and bumps into ([lvl.md](formats/lvl.md)).
- **Object:** anything in a level that isn't a tile: the start, items,
  enemies, platforms, switches ([objects.md](systems/objects.md)).
- **Tick:** a sixtieth of a second, the step the game moves in
  ([physics.md](systems/physics.md)).
- **Unit:** a sixteenth of a pixel, what positions and speeds are counted
  in ([physics.md](systems/physics.md)).
