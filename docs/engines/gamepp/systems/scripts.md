# Game++: the scripts and their commands

> **Status:** partial · **Code:** `src/engines/gamepp/formats/script.cpp` · **Checked against:** the scripts, and `focom.exe` running in the emulator · **Confidence:** confirmed unless marked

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
parent's script. Its script has threads and answers events: the project's
file (`project.gam`) names them, among them Camera, Game, Mouse, Key,
Update, Message, Thread, Move, Collide and Fire.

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
Checking* and *Logging*: it does nothing for them (0x5962f0).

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

They're read and listed as text ([code-bin.md](../formats/code-bin.md)).
Running them isn't started: it's the plan's [sixth phase](../PLAN.md).

## Sources and checks

- **Where the facts come from:** what the program registers and calls as
  it runs ([hosting.md](hosting.md#the-script-commands-told-of)), its code
  at the addresses given, and the scripts
  ([code-bin.md](../formats/code-bin.md)).
- **How it was checked:** the commands' numbers against every line of
  every script: 646 of 162,970 lines have one that isn't registered.
- **Confidence:** confirmed; no command has been traced.

## Open questions

- The order threads, events and messages run in.
- What each command does, beyond its name and help.
- What the 119 operators without a name are, and the 8 with a name and no
  function (`Limit\\is not absolute below`, of 8 types).
