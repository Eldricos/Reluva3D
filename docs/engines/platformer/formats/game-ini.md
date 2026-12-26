# Platformer: the game's settings (`game.ini`)

> **Status:** decoded · **Code:** `src/engines/platformer/formats/project.cpp` · **Checked on:** the sample game, and the unit tests' · **Confidence:** Reluva's own

## Overview

`game.ini`, at the top of a game's folder, is what makes the folder a
game of this engine's: the launcher finds a game by it, in any case of
its name, and lists it by its title. The rest of the game is beside it:
`levels/`, and where it has them, `music/`, `sounds/`, `tiles.png`,
`sprites.png`, `story.txt`, `ending.txt`, `readme.txt`, `title.png` and
`icon.png`.

## Layout

The same text as levels' ([lvl.md](lvl.md#layout)). A file whose `[game]`
has no `engine=platformer` isn't one of this engine's. Keys of `[game]`,
`[player]`, `[view]` and the difficulties' sections other than those below, and other sections, whatever
lines they hold, are kept, unused: the editor writes them back as they
were, the keys after those it knows and the sections at the end.
Comments and blank lines are not kept: a game.ini the editor saves has
no comment but its own first line.

### [game]

| Key | Value | If it isn't there |
|---|---|---|
| `engine` | `platformer` | Needed |
| `title` | The game's name | Untitled Game |
| `author` | Who made it, shown on the title screen | None |
| `start` | The level or map a new game begins in, in `levels/` (not empty) | `world.lvl` |
| `lives` | At the start of a game, 0 to 99 (0 plays as 1) | 3 |
| `extra_life` | A life each time the score passes a multiple of this, up to 100000000; 0 for none | 20000 |
| `drops_for_life` | A life for collecting this many drops, up to 10000; 0 for none | 100 |
| `ammo` | Shots at the start, 0 to 99 | 5 |
| `goal_count` | Goal items that win the game, up to 1000: a level left by its exit with all of them collected wins it; 0: the levels win it | 0 |
| `goal_name` | What the goal items are called in the status window | goal items |
| `title_music`, `map_music` | Files in `music/` for the title screen and the world map: MIDI, a tracker module or a recording ([sound.md](../systems/sound.md#music)) | None |
| `editor` | `0` keeps the Level Editor out of the main menu | `1` |
| `time_bonus` | Points at a level's exit for each second left of its `par` ([lvl.md](lvl.md#level)), up to 10000 | 10 |
| `secret_bonus` | Points at a level's exit for each secret area found in it, up to 1000000 | 1000 |
| `items_bonus` | Points at a level's exit for every item in it collected, up to 1000000; 0 for none | 0 |
| `demo_wait` | Seconds on the title screen before a demo plays ([front-end.md](../systems/front-end.md#demos)), up to 3600; 0 for never. Written only when it isn't 20 | 20 |

`start`, `title_music` and `map_music` are file names as the game takes
them ([lvl.md](lvl.md#overview)). A value out of its range, a file named
otherwise, or a line that isn't `key=value` refuses the file, with its
line.

### [player]

The player's numbers ([physics.md](../systems/physics.md#the-numbers)),
in units (a sixteenth of a pixel) and ticks (a sixtieth of a second):

| Key | What | Default | Range |
|---|---|---|---|
| `walk` | Speed walking, a tick | 24 | 1-256 |
| `air` | How quickly the speed changes in the air | 2 | 1-256 |
| `jump` | Speed up, jumping | 56 | 1-512 |
| `jump_hold` | The longest a held jump keeps that speed, in ticks | 10 | 0-120 |
| `coyote` | Ticks after walking off an edge in which jump still jumps; 0 for none | 6 | 0-60 |
| `jump_buffer` | Ticks before landing in which a jump pressed in the air jumps on landing; 0 for none | 6 | 0-60 |
| `gravity` | Added to the speed down each tick | 4 | 1-64 |
| `max_fall` | The fastest fall | 72 | 1-256 |
| `pogo` | A bounce on the pogo stick | 52 | 1-512 |
| `pogo_high` | A bounce with jump held | 62 | 1-512 |
| `pogo_hold` | The longest a high bounce keeps its speed, in ticks | 14 | 0-120 |
| `climb` | Up a pole | 16 | 1-256 |
| `slide` | Down a pole | 40 | 1-256 |
| `shot` | A shot's speed | 80 | 1-512 |
| `shot_ticks` | The longest a shot flies | 90 | 1-600 |
| `conveyor` | The speed a conveyor tile carries what stands on it | 12 | 0-256 |
| `spring` | The speed up off a spring tile | 80 | 1-512 |
| `swim` | The speed up of a stroke, jump pressed in water | 20 | 1-256 |
| `water_walk` | Walking in water, and the most steered to in it | 12 | 1-256 |
| `water_gravity` | Added to the speed down each tick in water | 1 | 0-64 |
| `water_fall` | The fastest sinking in water | 16 | 1-256 |

A value out of its range, or not a number, refuses the file, with its line.
The editor writes only those whose value isn't the default, and no
`[player]` when none is.

### [view]

How the view follows the player ([physics.md](../systems/physics.md#the-view)):
distances in pixels, unless the table says otherwise, times in ticks,
and places in the view in percent of its width or height (320 by 200
pixels):

| Key | What | Default | Range |
|---|---|---|---|
| `lead` | How far ahead of the player, the way they face, the view keeps in its middle | 48 | 0-160 |
| `lead_turn` | Ticks facing the other way before the view looks that way | 24 | 0-240 |
| `lead_speed` | The most a tick the lead, and the falling lead, move | 3 | 1-32 |
| `zone` | The width of the view's middle, where the point ahead is kept, in percent | 20 | 0-100 |
| `stand_at` | Where the feet settle, standing, from the view's top, in percent | 60 | 0-100 |
| `settle` | Standing, the view moves this share of the way there each tick: 6 is a sixth | 6 | 1-60 |
| `top` | The least between the head and the view's top, in percent | 20 | 0-50 |
| `bottom` | The least between the feet and the view's bottom, in percent | 15 | 0-50 |
| `fast_fall` | Falling at least this fast, in units a tick, the view leads down | 32 | 1-256 |
| `fall_shows` | Until this much shows below the feet | 64 | 0-200 |
| `look_after` | Ticks up or down is held before the view looks that way | 20 | 1-240 |
| `look_up`, `look_down` | How far the view looks up and down | 64, 72 | 0-200 |
| `look_speed` | Pixels a tick looking moves the view | 3 | 1-32 |

As for `[player]`, a value out of its range refuses the file; only those
that aren't the default are written, and no `[view]` when none is.

### [easy], [normal], [hard]

What each difficulty changes ([objects.md](../systems/objects.md#every-object)),
each section the same keys:

| Key | What | Easy | Normal | Hard | Range |
|---|---|---|---|---|---|
| `extra_lives` | Added to `lives` at a new game's start (at least 1 is left, at most 99) | 2 | 0 | 0 | -98 to 98 |
| `extra_ammo` | Added to `ammo` at a new game's start (at least 0, at most 99) | 5 | 0 | 0 | -99 to 99 |
| `enemy_speed` | The enemies' speeds across, in percent | 75 | 100 | 125 | 25-400 |
| `extra_shots` | Added to each enemy's shots to stun (at least 1 is left) | 0 | 0 | 0 | -49 to 49 |
| `dart_interval` | Each shooter's `interval`, in percent | 150 | 100 | 75 | 25-400 |

The defaults are the table's. As for `[player]`, a value out of its
range refuses the file; only those that aren't the default are written,
and a section only when one is, or it holds a key the engine doesn't
know.

### Story and ending

`story.txt` (the main menu's Story) and `ending.txt` (shown when the
game is won) are plain text, beside game.ini, in UTF-8. A file of text
alone is shown as one page, its lines wrapped to the window. Two kinds of
line, each alone on its line, make it pages
([front-end.md](../systems/front-end.md#the-story-and-the-ending)):

| Line | What |
|---|---|
| `[page]` | The next lines are a new page |
| `[picture <file>]`, `[picture <file> <place>]` | A new page with a picture: a PNG in the game's folder, named as the game takes names ([lvl.md](lvl.md#overview)), drawn `above` the text (the default), to its `left` or `right`, or `full` behind it. It's the page's own, not a new page's, when nothing is on the page yet |

```text
[picture valley.png]
The valley was green once.

[picture seed.png left]
Then the sky seeds were lost, one by one,
and the flowers closed.

[page]
Only you can find them.
```

Blank lines at a page's start and end are left out. A page with neither
text nor a picture isn't one. A `[picture]` line that isn't as above (no
file, one named otherwise, a place that isn't one of the four) is left
out; Check names its line, and a picture that isn't there or can't be
read ([objects.md](../systems/objects.md#checking-a-game)). Any other
line, one in brackets too, is text. The level editor edits both, and
`readme.txt`, beside a preview drawn as the game draws them
([editor.md](../systems/editor.md#the-games-texts)).

## In Reluva

`parseProject` and `writeProject` (`src/engines/platformer/formats/project.cpp`);
`parseStory` (`src/engines/platformer/formats/story.cpp`) for the story
and the ending.
The launcher's detection and Verify Game Files read it
(`src/engines/platformer/platformer.cpp`); Verify Game Files also reads
`start`'s level. The editor's Game panel sets every key
([editor.md](../systems/editor.md#the-panels)).

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** `platformer.unit.formats` writes it and reads
  it back the same, the difficulties' sections, `[view]` and the bonuses
  among it, and refuses values out of range; its `story` case reads a plain story as
  one page, and one with every kind of line, the wrong ones named;
  `platformer.unit.detection` finds games by it.
