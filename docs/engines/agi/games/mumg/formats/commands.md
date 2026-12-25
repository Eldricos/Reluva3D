# Mixed-Up Mother Goose: the scripts' commands

> **Status:** decoded · **Code:** `src/engines/agi/formats/commands.cpp` · **Checked on:** the English DOS release, all 73 scripts · **Confidence:** confirmed unless marked

## Overview

The scripts are written in a language of the interpreter's own. An action
does something; a test, inside an `if`, asks something. Each is a byte in a
script's code, followed by its arguments, a byte each
([logic.md](logic.md#the-code)). The interpreter has 174 actions and 19
tests. The game uses the 117 and 11 listed here.

The interpreter knows them only by number. The names are AGI Studio's
*(published)*.

## Layout

### The interpreter's tables

`agidata.ovl` has a table of the actions (`0x61d`) and one of the tests
(`0x8f5`), an entry of 4 bytes for each number, from 0.

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Where the command's code is, in `agi` |
| 2 | 1 | How many arguments it takes |
| 3 | 1 | Which of them are variables: the first is the highest bit |

The kinds of arguments besides variables aren't in the tables. They are what
the command's code does with each.

### Actions

An address here is where the action's code is, in `agi`.

| Number | Name | Arguments | At |
|---|---|---|---|
| 0 | `return` | none | `0x4f88` |
| 1 | `increment` | variable | `0x727a` |
| 2 | `decrement` | variable | `0x728d` |
| 3 | `assignn` | variable, number | `0x72a0` |
| 4 | `assignv` | variable, variable | `0x72ad` |
| 5 | `addn` | variable, number | `0x72c0` |
| 6 | `addv` | variable, variable | `0x72cd` |
| 7 | `subn` | variable, number | `0x72e0` |
| 8 | `subv` | variable, variable | `0x72ed` |
| 9 | `lindirectv` | variable, variable | `0x7300` |
| 10 | `rindirect` | variable, variable | `0x732a` |
| 11 | `lindirectn` | variable, number | `0x7319` |
| 12 | `set` | flag | `0x73a9` |
| 13 | `reset` | flag | `0x73b0` |
| 14 | `toggle` | flag | `0x73b7` |
| 16 | `reset.v` | variable | `0x73cd` |
| 18 | `new.room` | number | `0x175c` |
| 20 | `load.logics` | number | `0x113d` |
| 22 | `call` | number | `0x125a` |
| 23 | `call.v` | variable | `0x1280` |
| 24 | `load.pic` | variable | `0x4a14` |
| 25 | `draw.pic` | variable | `0x4aa8` |
| 26 | `show.pic` | none | `0x4b80` |
| 27 | `discard.pic` | variable | `0x4ba8` |
| 30 | `load.view` | number | `0x39af` |
| 31 | `load.view.v` | variable | `0x39ce` |
| 32 | `discard.view` | number | `0x3ecb` |
| 33 | `animate.obj` | object | `0x4d9` |
| 34 | `unanimate.all` | none | `0x53d` |
| 35 | `draw` | object | `0x9ea` |
| 36 | `erase` | object | `0xa8f` |
| 37 | `position` | object, number, number | `0x7b3f` |
| 38 | `position.v` | object, variable, variable | `0x7b7c` |
| 39 | `get.posn` | object, variable, variable | `0x7bc9` |
| 41 | `set.view` | object, number | `0x3a75` |
| 42 | `set.view.v` | object, variable | `0x3aa9` |
| 43 | `set.loop` | object, number | `0x3b45` |
| 45 | `fix.loop` | object | `0x4979` |
| 46 | `release.loop` | object | `0x49a1` |
| 47 | `set.cel` | object, number | `0x3c53` |
| 48 | `set.cel.v` | object, variable | `0x3c8a` |
| 50 | `current.cel` | object, variable | `0x3deb` |
| 51 | `current.loop` | object, variable | `0x3e23` |
| 54 | `set.priority` | object, number | `0x79a5` |
| 55 | `set.priority.v` | object, variable | `0x7a2d` |
| 56 | `release.priority` | object | `0x79d5` |
| 57 | `get.priority` | object, variable | `0x79fa` |
| 58 | `stop.update` | object | `0x69ed` |
| 59 | `start.update` | object | `0x6a15` |
| 60 | `force.update` | object | `0x6a3d` |
| 61 | `ignore.horizon` | object | `0x7db9` |
| 62 | `observe.horizon` | object | `0x7dde` |
| 63 | `set.horizon` | number | `0x7da1` |
| 67 | `ignore.objs` | object | `0x479d` |
| 68 | `observe.objs` | object | `0x47c5` |
| 69 | `distance` | object, object, variable | `0x47ed` |
| 70 | `stop.cycling` | object | `0x6bbc` |
| 71 | `start.cycling` | object | `0x6be1` |
| 73 | `end.of.loop` | object, flag | `0x6ad3` |
| 75 | `reverse.loop` | object, flag | `0x6b3c` |
| 76 | `cycle.time` | object, variable | `0x6b79` |
| 77 | `stop.motion` | object | `0x6ded` |
| 78 | `start.motion` | object | `0x6e2a` |
| 80 | `step.time` | object, variable | `0x6ea1` |
| 81 | `move.obj` | object, number, number, number, flag | `0x6c09` |
| 82 | `move.obj.v` | object, variable, variable, variable, flag | `0x6c86` |
| 83 | `follow.ego` | object, number, flag | `0x6d27` |
| 84 | `wander` | object | `0x6d8d` |
| 85 | `normal.motion` | object | `0x6dc6` |
| 87 | `get.dir` | object, variable | `0x6f21` |
| 88 | `ignore.blocks` | object | `0x7ac1` |
| 89 | `observe.blocks` | object | `0x7ae6` |
| 90 | `block` | number, number, number, number | `0x7a73` |
| 91 | `unblock` | none | `0x7aaf` |
| 98 | `load.sound` | number | `0x5040` |
| 99 | `sound` | number, flag | `0x5109` |
| 100 | `stop.sound` | none | `0x515b` |
| 101 | `print` | message | `0x1c04` |
| 103 | `display` | number, number, message | `0x224e` |
| 104 | `display.v` | variable, variable, variable | `0x22a5` |
| 105 | `clear.lines` | number, number, number | `0x7639` |
| 106 | `text.screen` | none | `0x75ef` |
| 107 | `graphics` | none | `0x7627` |
| 108 | `set.cursor.char` | message | `0x38b2` |
| 109 | `set.text.attribute` | number, number | `0x76d4` |
| 111 | `configure.screen` | number, number, number | `0x7815` |
| 112 | `status.line.on` | none | `0x3545` |
| 113 | `status.line.off` | none | `0x355a` |
| 114 | `set.string` | string, message | `0xd37` |
| 115 | `get.string` | string, message, number, number, number | `0xc44` |
| 117 | `parse` | string | `0x1956` |
| 119 | `prevent.input` | none | `0x386d` |
| 121 | `set.key` | number, number, controller | `0x4c3b` |
| 122 | `add.to.pic` | number, number, number, number, number, number, number | `0x2c78` |
| 125 | `save.game` | none | `0x2751` |
| 126 | `restore.game` | none | `0x2510` |
| 130 | `random` | number, number, variable | `0x4f40` |
| 131 | `program.control` | none | `0x6f54` |
| 132 | `player.control` | none | `0x6f66` |
| 134 | `quit` | number | `0x27f` |
| 139 | `init.joy` | none | `0x6061` |
| 140 | `toggle.monitor` | none | `0x7871` |
| 142 | `script.size` | number | `0x708f` |
| 143 | `set.game.id` | message | `0xe7e` |
| 147 | `reposition.to` | object, number, number | `0x7c9c` |
| 148 | `reposition.to.v` | object, variable, variable | `0x7cdf` |
| 151 | `print.at` | message, number, number, number | `0x1c52` |
| 154 | `clear.text.rect` | number, number, number, number, number | `0x7678` |
| 156 | `set.menu` | message | `0x9042` |
| 157 | `set.menu.item` | message, controller | `0x90f4` |
| 158 | `submit.menu` | none | `0x91df` |
| 159 | `enable.item` | controller | `0x9213` |
| 160 | `disable.item` | controller | `0x9265` |
| 161 | `menu.input` | none | `0x92d6` |
| 169 | `close.window` | none | `0x1f29` |
| 170 | `set.simple` | string | `0x2724` |
| 173 | `hold.key` | none | `0x5f53` |

### Tests

| Number | Name | Arguments | At |
|---|---|---|---|
| 1 | `equaln` | variable, number | `0x823` |
| 2 | `equalv` | variable, variable | `0x834` |
| 3 | `lessn` | variable, number | `0x84b` |
| 4 | `lessv` | variable, variable | `0x85c` |
| 5 | `greatern` | variable, number | `0x873` |
| 6 | `greaterv` | variable, variable | `0x884` |
| 7 | `isset` | flag | `0x89b` |
| 11 | `posn` | object, number, number, number, number | `0x8c6` |
| 12 | `controller` | controller | `0x931` |
| 13 | `have.key` | none | `0x9be` |
| 14 | `said` | a count, then as many words | `0x95c` |

The table gives `said` no arguments of its own; its code reads the count
(`0x95c`). The word 9999 there stands for the rest of what was typed
*(from the code)*.

## In Reluva

`findAction` and `findTest` give a command's name and arguments by its
number. A script with a command that isn't listed here is refused, and the
command's number given.

What each does is in `src/engines/agi/game/actions.cpp`, by its name. These
do nothing:

| Action | Why |
|---|---|
| `save.game`, `restore.game`, `set.simple` | Saving and loading come in phase 6 of [the plan](../PLAN.md#phases) |
| `script.size` | It says how much memory to keep for what is loaded |
| `set.game.id` | It's for the names of saved games, and for refusing another game's data |
| `toggle.monitor` | There's one display |
| `prevent.input` | Letting the player type between cycles, which it ends, is an action this game doesn't use |

## Sources and checks

- **Where the facts come from:** the interpreter's tables, and the code of
  every command listed; AGI Studio 1.2.2's help for the names.
- **How it was checked:** the arguments listed agree with the tables, in
  number and in which are variables. They agree with the help too, but for
  `move.obj.v`: the help has its fourth argument as a number, and both the
  table and the code take it as a variable. With them every script decodes
  to its last byte.
