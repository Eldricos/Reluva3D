# Game++: the scripts and their commands

> **Status:** not started · **Code:** none yet · **Checked against:** the scripts and `focom.exe`, read, not run · **Confidence:** from the code unless marked

## Overview

`focom.exe` is Ronin Entertainment's own engine, which its build paths and
class names call Game++ (`GamePP`). The game is written in its scripts:
1,671 of them, 13 MB, for each unit, building, weapon, mission, computer
player, menu and briefing *(confirmed)*. The program runs them and has the
commands they call.

## How it works

### Objects

An object takes what its parent has (`inheritID` in its `info.pro`) and
changes what differs, by the files *(inferred)*. Its script has threads
and answers events: the project's file (`project.gam`) names them, among
them Camera, Game, Mouse, Key, Update, Message, Thread, Move, Collide and
Fire *(confirmed)*.

### Commands

The program registers each command with its name and a line of help, some
780 of them:

| Commands for | How many |
|---|---|
| Drawing: stages, cameras, 2D, models, materials, animations, lights | about 340 |
| Multiplayer | about 165 |
| Messages, saves, players, options, time | about 60 |
| Objects, templates and lists | about 60 |
| Heights, slopes, finding a path, line of sight, movies | about 40 |
| Turrets, finding units, movement, radar and collision | about 50 |
| Text, sound, speech and music | 25 |
| Landscape, weather, particles | about 35 |

The scripts' lines call some 250 of them *(inferred, by type and
number)*; those used inside an expression aren't counted yet.

### What it draws and plays with

RE3D, its own renderer, on DirectDraw and Direct3D 7; DirectPlay for
multiplayer; Miles (`mss32.dll`) for sound; LucasArts' `Smush.dll` for
cut scenes; DirectInput.

## In Reluva

Not started: it's the plan's [sixth phase](../PLAN.md).

## Sources and checks

- **Where the facts come from:** the names and help the program registers
  its commands with (from 0x407993 to 0x65dd8b), its class names and
  imports, and the scripts ([code-bin.md](../formats/code-bin.md)).
- **How it was checked:** the commands were listed from the program by a
  sweep for where it registers them; none has been traced.
- **Confidence:** from the code; inferred and confirmed where marked.

## Open questions

- The order threads, events and messages run in.
- What each command does, beyond its name and help.
