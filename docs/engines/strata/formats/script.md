# Strata: a map's script (`.script`)

> **Status:** decoded · **Code:** `src/engines/strata/game/script.cpp`, `src/engines/strata/game/world_script.cpp` · **Checked on:** scripts written for the tests, and scripts of random words · **Confidence:** from the code unless marked

## Overview

A map can have a script: a text file beside its `.smap`, with the same
name, such as `maps/map01.script` beside `maps/map01.smap`. It says what
happens when something happens on the map: when play starts, when a
wall's **Run Script** special is set off, when a tagged sector is
entered, when a tag's monsters are all dead, or every so many seconds.
What it can do is what a map's specials can, and a little more: show a
message, run a sector special on a tag, keep numbers, wait, make a
sound, bring in a monster, give the players things, change a tag's
light, and end the map.

The language is Strata's own design. The idea, a map's events running
small scripts, is from the games of the time that came after Doom, such
as Hexen's; nothing of their languages or their compiled forms is used.
It's written on the editor's script page (F4), which colours it,
shows its mistakes as it's typed and offers what a word could be
([editor.md](../systems/editor.md#the-script-page)), or in any text
editor: the editor reads the file again as the page opens with no
changes of its own, and checks and plays what the page holds.

```text
# The armoury: its door opens when the guards are dead, and the alarm
# sounds the second time the switch is pressed.
on killed 3
  message "The armoury's door is open."
  special door_open 12
end

on trigger 5
  add pressed 1
  if pressed = 2
    sound secret
    light 7 255
    wait 1.5
    light 7 96
  else
    message "Nothing happens. Try again?"
  end
end
```

## Layout

UTF-8 text, a command to a line. Lines end with `\n`, or `\r\n`. A `#`
starts a comment to the end of the line, except inside quotes. Words are
split by spaces and tabs; a word starting with `"` runs to the next `"`,
spaces and all, and has no way to put a `"` inside it.

### Blocks

The script is `on` blocks, one after another, each ended by `end`. No
command is outside one.

| Block | Runs |
|---|---|
| `on start` | when the map starts, before the first tick |
| `on trigger <tag>` | when a wall whose special is **Run Script**, with this tag, is set off: walked over, used or shot, as its trigger says |
| `on enter <tag>` | when a player walks into a sector with this tag |
| `on killed <tag>` | when the last monster with this tag is dead |
| `on every <seconds>` | every so many seconds of play, from 0.017 to 3600 |

Several blocks may be for the same event: each runs, in the order
written. Inside a block, `if` … `end` runs the lines between when its
test holds, and `if` … `else` … `end` runs the lines after `else` when it
doesn't; they nest.

| Test | Holds when |
|---|---|
| `if <variable>` | the variable isn't 0 |
| `if not <variable>` | the variable is 0 |
| `if <variable> <comparison> <value>` | the comparison holds: `=`, `!=`, `<`, `>`, `<=` or `>=` |

### Commands

| Command | Does |
|---|---|
| `message "<text>"` | shows the text to every player, as a map's message special does |
| `special <action> <tag>` | runs a sector action on the sectors with the tag, as a wall's special with that tag would: `door`, `door_open`, `door_close`, `lift`, `floor_raise`, `floor_lower`, `ceiling_raise`, `ceiling_lower`, `crusher`, `crusher_stop`, `stairs`, `lift_endless`, `lift_stop`, `elevator`, `lights_on` or `lights_off` |
| `set <variable> <value>` | sets the variable |
| `add <variable> <value>` | adds to it; a negative value takes away |
| `wait <seconds>` | waits, from 0 to 3600 seconds, with up to three decimals; 0 doesn't wait |
| `sound <name>` | plays one of the built-in sounds to every player, by its name in [content.md](../systems/content.md#sounds), such as `secret` or `door_open` |
| `spawn <type> <tag>` | brings a thing of that type in at each Teleport Destination with the tag, facing its way, with the teleport's fog and sound |
| `give <type>` | gives each living player something to pick up, as walking over it would; a carried item goes in the pack |
| `light <tag> <0-255>` | sets the light of the sectors with the tag |
| `exit`, `secret_exit` | ends the map by its exit, or its secret exit |
| `stop` | ends this run of the block |

A variable's name is small letters, digits and `_`, not starting with a
digit; each starts at 0, and is the same in every block. A value is a
whole number, at most a billion either way, or a variable's name. A tag
is a whole number from 1 to 1048576. A sum past a billion stays at a
billion.

### Limits

A script is at most 1 MiB of text, 256 blocks, 256 variables and 65536
steps in all. A script over them doesn't compile.

## Behaviour

### Compiling it

The world compiles the script when the map starts. A script with a
mistake isn't run at all: the map plays without it, and the players are
told *"This map's script is off. Line N: …"*. The editor's checks list
the mistake by its line ([editor.md](../systems/editor.md#checks)).
Each mistake is found on its line, with what's wrong: a command outside
a block, a block with no `end`, a word that isn't a command, an event,
an action a script can run, a built-in sound, a kind of thing, something
to pick up or a comparison; a number out of range; and a command with
too many words or too few.

### Running it

An event begins a *run* of each block for it, unless a run of that block
is going already: a trigger walked over again while its block waits
doesn't begin it twice. Runs go on after the tick's players, monsters,
movers and deaths, in the order they began, each until it waits, stops
or reaches its `end`; one begun by another's step goes on in the same
tick. As there are no loops, every run ends within its steps: a script
can't hold up the world. An `on every` block's time is counted from the
map's start, in ticks of a 60th of a second, so `on every 0.5` runs on
the 30th tick, the 60th and so on.

The script's variables and runs are part of a saved game
([saves.md](saves.md)), from save version 14, and of the world's
checksum, so a network game's players run the same script the same way
([lockstep.md](lockstep.md)). A saved game holds a hash of the script's
text: a save of a map whose script has changed since isn't loaded, as
the runs' places in it wouldn't mean the same.

A monster brought in by `spawn` isn't counted in the map's kills, as the
tally counts the monsters the map starts with, and isn't tagged: its
death sets off no `on killed`.

### Not supported

- **Loops:** there's no `while` or going back. For something done over
  and over, use `on every`, with a variable to say when to do it.
- **Sounds of the project's own:** `sound` plays only the built-in
  sounds, by their names; a project's `sounds/` can replace them.
- **Specials other than sectors':** `special` runs only the sector
  actions above. Teleports and pushed walls need a wall and a player,
  and `exit`, `secret_exit` and `message` are commands of their own.
- **A script edited since a save:** the save isn't loaded, with the
  message for a damaged save. Edit a map's script before handing the
  game out, not after.
- **The launcher's Verify:** it reads each map, but not its script, as
  it doesn't read the project's things; the editor's checks and
  `reluva-tool strata check` do.
- **Players by name:** `message`, `sound` and `give` are for every
  player; there's no telling one player from another in a script.

## In Reluva

`compileScript` (`src/engines/strata/game/script.cpp`) makes a `Script`
of blocks and steps, an `if` a jump past its lines. `World::fireScript`,
`tickScripts` and `stepScript` (`src/engines/strata/game/world_script.cpp`)
run them; `World::workSectors` (`world_specials.cpp`) is the sector
actions that walls and scripts share. `loadMap` reads the file
(`readScript`, `src/engines/strata/formats/map_file.cpp`), and the
editor's `checkScript` (`src/engines/strata/editor/checks.cpp`) checks it
against the map. Renaming or deleting a map in the editor renames or
deletes its script.

## Sources and checks

- **Where the facts come from:** Strata's own design and code; nothing
  of another game's script is used.
- **How it was checked:** `strata.unit.scripts` compiles a mistake of
  each kind and checks its line and words; plays each event, a wait, a
  trigger walked over twice while its block waits, comparisons, `else`,
  a door opened and a light set on a tag, a monster brought in and not
  counted, things given and the exit; saves in the middle of a wait and
  checks the loaded game goes on the same, refuses the save once the
  script is changed, and plays a map whose script is off; reads the
  file beside its map; checks the editor's warnings; and compiles 200
  scripts of random words and commands, playing each that compiles for
  three seconds ([TESTING.md](../TESTING.md#automated-checks)).
