# Commander Keen reverse-engineering tools

The working tools used to find out how episodes 1 to 5 of Commander Keen
work, kept so the findings in
[docs/engines/keen/](../../docs/engines/keen/README.md) can be checked and
extended. How they were used:
[REVERSE_ENGINEERING.md](../../docs/engines/keen/games/keen1/REVERSE_ENGINEERING.md).

They are research scripts, not part of Reluva: not built by CMake, not
tested by CI. They read a copy of the games you own; nothing of the games
is in this folder, and nothing they write (listings, records) belongs in
the repository.

They know the releases Reluva does: 1.31 of episodes 1 to 3, and Apogee's
EGA 1.4 of 4 and 5.

## Setting up

- Linux, with Python 3.10 or later. `harness/` needs `dosbox` (0.74 was
  used) on the path, and reads and stops it through `/proc`; `py/` needs
  `capstone` (`pip install capstone`).
- `RELUVA_KEEN1` to `RELUVA_KEEN5`: the folder with each game, as for the
  [game-files tests](../../docs/engines/keen/games/keen1/TESTING.md). The
  harness plays a copy, so nothing is written there.
- Run the Python with `-I` (`python3 -I harness/record.py ...`).

## An original, step by step (`harness/`)

| Tool | What it does |
|---|---|
| `record.py` | Plays a list of keys in an original, and writes down its state at each step |
| `compare.py` | Shows where two records first part |
| `original.py` | Runs a program in DOSBox and stops it at every step |
| `programs.py` | Where each program keeps its clock, keys, objects and the rest |

    python3 -I harness/record.py 1 keys/walk.keys /tmp/walk --twice

plays `walk.keys` in episode 1, writes the record, then plays it again and
compares the two. `--seed` starts the random numbers somewhere else,
`--cycles` sets DOSBox's speed, and `--show` opens its window.

**How it's stopped.** The step function, which waits for the clock, is
changed in the running program's memory to wait for the harness instead.
The harness then says how much time has gone by, and the keys are put where
the keyboard's interrupt puts them, so both land on the same step every
time, whatever the computer's speed. The time of day, which random numbers
start from, is replaced too. The program is otherwise the original's; it
was checked against ones left alone, in
[episodes 1 to 3](../../docs/engines/keen/systems/vorticons-steps.md#sources-and-checks)
and in
[4 and 5](../../docs/engines/keen/systems/galaxy-steps.md#sources-and-checks).

### A list of keys

A command to a line; `#` starts a comment. `keys/` has a few.

| Command | What it does |
|---|---|
| `level <n>` | Starts in a level. Only first in the list; without it, or `demo`, the list starts on the map of a new game, and goes on into the levels |
| `demo <n>` | Starts one of the title's demos, 0 to 3, in episodes 4 and 5. Only first in the list |
| `ticks <n>` | Ticks of the clock in each step from here on; 6 in episodes 1 to 3 and 3 in 4 and 5 if it isn't said |
| `wait <n>` | Goes on for so many steps with the keys as they are |
| `press <key>...`, `release <key>...` | Holds keys down, and lets them go |
| `tap <key>...` | Holds keys for one step |
| `answer <key>...` | Finishes a step that stops to ask or tell something, with a key for each |
| `place <column> <row>` | Puts Keen on another tile of the level, with the view around him; in episodes 4 and 5 the view follows by itself |
| `finish` | Goes on to the end of the demo |

The keys are named in `original.py` (`KEYS`): `ctrl` jumps and `alt` is the
pogo stick, and both together shoot in episodes 1 to 3, where `space` does
in 4 and 5.

### The same keys in Reluva

`reluva-tool keen record <game's folder> <game id> <keys> <record> <seed>` plays
the list in Reluva, for `keen1` to `keen5`, and writes the record that
`record.py` does. Give both the same `--seed`, then see where they part:

    python3 -I harness/compare.py /tmp/original /tmp/reluva

The lists that were tried so are in
[tests/engines/keen/data/keys/](../../tests/engines/keen/data/keys/), a folder to
a game, at seed 11: one to a level, but in episodes 2 and 3 only for some, one
for the map, and `game.keys`, a whole game.

### A record

A line for each step (its number, ticks, clock, place in the random
numbers, and keys held), then under it only what changed since the last:

| Line | What it holds |
|---|---|
| `controls` | What the game made of the keys, or a demo |
| `state` | The level, view, score, lives and the like |
| `sums` | The second maker of random numbers, episodes 1 to 3 |
| `object <n>` | One object: its number in the table, or its address in 4 and 5 |
| `thing <n>` | A door, platform or tile that moves, episodes 1 to 3 |
| `map <plane> <x> <y> <tile>` | A tile that changed |

On the map of episodes 1 to 3 there are no objects, only where Keen is
(`keen`), and no clock, which goes on from what came before. What the original
still has in memory from the last level isn't written, and neither are Keen and
the controls until a level's first step, when they're still the map's.

What an object's values are:
[episodes 1 to 3](../../docs/engines/keen/systems/vorticons-steps.md#objects),
[4 and 5](../../docs/engines/keen/systems/galaxy-steps.md#objects).

## The programs (`py/`)

They read a program as `reluva-tool unlzexe <program> <output>` unpacks it.

| Tool | What it does |
|---|---|
| `listing.py` | Disassembles a program, following its calls, switches and tables: each function, who calls it, and the texts it names; `--function <address>` for one |
| `carry.py` | Finds one program's functions and data in another built from much the same code: 1's in 2's or 3's, 4's in 5's |
