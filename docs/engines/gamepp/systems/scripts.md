# Game++: the scripts and their commands

> **Status:** partial · **Code:** `src/engines/gamepp/script/`, `src/engines/gamepp/commands/` · **Checked against:** the scripts, and `focom.exe` running in the emulator · **Confidence:** confirmed unless marked

## Overview

`focom.exe` is Ronin Entertainment's own engine, which its build paths and
class names call Game++ (`GamePP`). The game is written in its scripts:
1,671 of them, 13 MB, for each unit, building, weapon, mission, computer
player, menu and briefing *(confirmed)*. The program runs them and has the
commands they call.

## How it works

### Objects

An object is made from a template, a folder of the archive, and has what
the template's parent has (`inheritID` in its `info.pro`) where it hasn't
its own: a call from the main menu's `GameLoader` can be a line of its
parent's script. Its script has threads and answers events, which the
project's file (`project.gam`) names. The first object is
`Force Commander/Game/GameLoader`, which makes the others.

Its data starts as its parent's, then has its own. An item declared again
under the same name, kind and type is the same item with a first value of
its own. An array has one first value for all it holds; an ObjectID's, in an
array too, says which template it's for, and it starts as no object. In the
game's files 85 of the 91 arrays of ObjectIDs have one, and each is a template
that's there. Lines find items, messages and states by name in the object that
runs them, so a parent's line uses a child's. A message or an event of
the child's replaces its parent's, which its Call Parent line runs
(0x5d4d00). At most 16 templates inherit one from another (0x6c5e90).

### Time

There are 8 frames a second, of 4 steps each (0x526a20):

| When | What runs |
|---|---|
| Before each picture | Pre Camera, Camera, Game (drawing) and Post Camera events; what came of the mouse and the keys |
| A frame's first step | Update, and Move, Collide and Fire |
| Each step | The messages sent, then the threads whose turn it is |

An object's threads all have the same step of a frame, by its number, so
each runs once a frame. Within an event the objects go in the order of
their numbers. A picture between two frames is told how far it is between
them, and the drawing events' lines work out places for it
(*Time Interpolate*, operator `0x79`).

### Contexts, pauses and sleep

An object is in a context: that of the one that made it, unless it's
given a new one (`0x230`/`0x28`), which is then within the old. Stopping a
context (`0x32`) stops every object in it and in those within it; that's
how the front end goes and a mission comes.

The game has two clocks. While it's paused (`0x380`/`0x19`; `0x1a` goes
on), only the objects set to the other clock run (`0x3c`; `0x41` puts one
back), and their steps are counted apart. Pausing counts from the next
step. The drawing events run on whichever clock an object is.

One that sleeps (`0x46`, until `0x4b`) runs no threads, and of its events
only those marked to run while it does (flag `0x10` of the event); its
messages still work.

### Messages

A message called runs at once, with the caller's own variables: what it
writes in an argument is written there. One sent runs at the next step,
with what its arguments were when it was sent; those sent while messages
are given wait for the step after (0x6b8390). Calls go at most 32 deep,
and a run ends after 16,384 lines (0x6bf910).

### Lines

A thread goes on where it waited. Its lines' own rules, from the program's
handlers of each:

| Line | |
|---|---|
| If, ElseIf, While, Wait If, Until | The And and Or lines after it count from the first down: Or ends it if it's true so far, And is passed over if it's false |
| Loop | Counts from 0, for each depth of nesting (0x5d0f80) |
| Loop Var | Counts from 0 in the variable itself, so a script that sets it goes round again or ends the loop (0x5d15d0) |
| For | Goes round once whatever its end, then adds its step until it's past the end |
| Case Range | Both ends are in it, either way round |
| Wait | So many frames; 0 goes on at once |
| Run Thread | Nothing if the thread's been run and not stopped since, even one that has reached its end (0x6c0190) |
| Stop Thread | One that stops itself does no more lines (0x5c5420) |
| Change State | The thread starts at the state's first line, at once if it's its own, and also after its end; nothing if it's been stopped (0x6c0360) |
| Stop Object | Nothing if it's the object whose line it is, which Stop Self is for (0x5c7780) |
| Boot Object Message | The new object's number is stored, then its message called |

### Working things out

- Whole numbers wrap round; a number divided by 0 is 0 (0x64fe80).
- An array read past its end gives 0, and writing there does nothing
  (0x65ba30).
- An argument that a call leaves out, or a name the script doesn't have,
  is 0 (0x506150).
- An Angle's sine comes from a table of 4,096 steps to a turn, to six
  places (0x85b72c), and is in proportion between two; the angle to a
  point comes from a table of tangents (0x649a60).
- A String is made of up to 4 parts, each after a number for what goes
  before it (0x5f9380): 1 nothing, 2 a space, 3 `, `, 4 `.  `, 5 `:  `,
  6 `; `, 7 a new line. A Char joins as itself, a Bool as TRUE or FALSE.
- A Position (`0x1ae`) is a place, three angles and two sizes, each four
  times: as set, at this frame, at the last, and between the two for a
  picture; then the matrix and the place that come of the fourth. Angles
  go the short way round. Each frame moves the first to the second, and
  the second to the third.
- A template's flags lie in two words, each in as many bits as its
  options need, after its parent's; one that would reach a word's end
  goes in the next (0x6ce800). A line gives an option by its number from
  1, and none is the first too (0x6574e0). A TemplateFlag (`0x1ab`) is two
  words of which bits count, then two of what they are. A script finds the
  objects of a template, the first, the next, or by number, or counts them,
  all of them (0x642e20) or those with such flags (0x643300): its side's,
  for one.
- A smooth approach goes no more than half of what's left (0x6033b0).
- A command or an operator without a function does nothing (0x596250,
  0x6c6d30).

### What an event is given

Lines ask for its values by number:

| Event | Number | Values |
|---|---|---|
| Mouse | 3 | 20 its place, a Point of the flat stages, and what else is in [controls.md](controls.md) |
| Key | 4 | 10 Windows' number for the key; 15 whether it's down; 20, 30, 40 Shift, Ctrl, Alt |
| Key, as a character | 28 | 10 the character, a Char |
| From the network | 16 to 32 | 10 the player; 20 a text; 30 a number |

### Games between players

A skirmish against the computer is a game between players too, with one
player, over a connection of the program's own that goes nowhere (library
`0x3a8`, command `0xa000d`). What such games share, and their events, are
in [multiplayer.md](multiplayer.md).
Event 33, for the makers' test keys, never comes: the program sends it only
with a switch on that nothing in it turns on (0x665b0e).

### Libraries

Whatever a script uses belongs to a library, by number. The program
registers 116 as it starts (from 0x573150), each with its name and a line
of help:

| Libraries | What they are |
|---|---|
| `0x20` to `0x2d` | What a part of an expression is: Value, Const, Variable, Structure, Resource, Array, StructureArray, EventFunction, Template Flag Type, SubsystemVars, Enum |
| `0x39`, `0x3b` | Message, and what sends one or starts and stops an object, a thread or a state; `0x3b` has no name |
| `0x80` to `0xba` | The language's own lines ([code-bin.md](../formats/code-bin.md#a-line)) |
| `0x180` to `0x29e` | Types: String, Vector, Matrix, Point, Rect, Color, Bool, Int, Float, Angle, ObjectID and others |
| `0x300` to `0x348` | Resources: Text, Sound effect, Voice, 3D Model, 3D Anim, Font, Texture File, Height Map, Grade Map, Visible Map, Smush, Focom Landscape Resource |
| `0x380` to `0x3c8` | The engine's parts: System, Save Game, Player, Screen, 3D Render, 2D Render, Sound, Sound Environment, Music, Keyboard, Mouse, Network, Options, RE3D, Spatial List, Focom System |

A library has commands, which a line calls, some of them in named groups,
and operators, used in an expression (`Float: Arithmetic\/`):

| | How many | Most of them |
|---|---|---|
| Commands | 792 | Network 134; RE3D and its objects 243; 3D and 2D Render 53; Spatial List 55 |
| Operators | 860, 119 without a name | Int 90, Float 77, Angle 76, Rect 65 |

Of the commands, the scripts' lines use 487. Another 646 lines call ones
the retail program doesn't register, all in two of Network's groups, *Sync
Checking* and *Logging*: it does nothing for them (0x596250). Four of
Network's commands have a text in the line itself: two in *Logging*, the
makers' notes, one that copies it to a String (0x472e50), and one that
looks it up on the program's command line (0x473c00).

### A call

A line's command gets its library, the engine, the script's context, the
line's arguments and their size in 4-byte words (0x596328). An operator
gets the context, its arguments, their size and where its result goes
(0x61050c). The context has the object (+0x14), the template it's made
from (+8), the section of the script (+0x20) and the line in it (+0x2c).

### What it draws and plays with

RE3D, its own renderer, on DirectDraw and Direct3D 7; DirectPlay for
multiplayer; Miles (`mss32.dll`) for sound; LucasArts' `Smush.dll` for
cut scenes; DirectInput.

## In Reluva

- `script/templates.cpp`: a template joined with those it inherits from.
- `script/machine.cpp`: the objects, their threads and messages, and the
  lines; `script/operators.cpp`, `script/members.cpp` and
  `script/angles.cpp`: what expressions work out.
- `commands/`: what the front end's commands do: text, options, players
  and settings (`settings.cpp`), games between players (`session.cpp`,
  [multiplayer.md](multiplayer.md)), and pictures ([scene.md](scene.md)).
- `native_game.cpp` puts them together, and `play_page.cpp` gives it the
  mouse, the keys, the time and the screen.

What isn't done is counted and passed over: `reluva-tool gamepp run` lists
it, and [mission-commands.md](mission-commands.md) has what's left, none
of it the game's. Where an operator gives chance, Reluva's own numbers are
used, the same on every system ([random.md](../../../common/random.md)),
not the program's.

## Sources and checks

- **Where the facts come from:** what the program registers and calls as
  it runs ([hosting.md](hosting.md#the-script-commands-told-of)), its code
  at the addresses given, and the scripts
  ([code-bin.md](../formats/code-bin.md)).
- **How it was checked:** the commands' numbers against every line of
  every script: 646 of 162,970 lines have one that isn't registered. The
  front end runs from its scripts, from the first object to a skirmish's
  settings, and shows what the hosted game does ([scene.md](scene.md));
  the player it saves is the same byte for byte
  ([sfe.md](../formats/sfe.md)). `gamepp.unit.machine` and
  `gamepp.unit.commands` try each rule on made-up scripts, and
  `gamepp.gamedata.menus` goes through the game's own menus.
- **Confidence:** confirmed for what the front end uses; the rest as the
  program's code reads, not seen running.

## Open questions

- What each command does, beyond its name and help, but for the front
  end's.
- What the 119 operators without a name are, and the 8 with a name and no
  function (`Limit\\is not absolute below`, of 8 types).
