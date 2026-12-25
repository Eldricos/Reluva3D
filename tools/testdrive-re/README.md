# Test Drive reverse-engineering tools

The working tools that compare Reluva's driving and its pictures with the
original's, kept so that
[driving.md](../../docs/engines/testdrive/systems/driving.md) and
[road-drawing.md](../../docs/engines/testdrive/systems/road-drawing.md) can be
checked again. How they were used:
[REVERSE_ENGINEERING.md](../../docs/engines/testdrive/REVERSE_ENGINEERING.md#the-driving-compared).

They are research scripts, not part of Reluva: not built by CMake, not
tested. They run `TDEGA.EXE`'s own code from a copy of the game you own;
nothing of the game is in this folder, and nothing they write belongs in
the repository.

## Setting up

- Python 3 with `unicorn` (`pip install unicorn`).
- The game's folder, `TDEGA.EXE`, `CARS.TXT` and the cars' `.BIN` files in
  it, and for the pictures the cars' and the road's `.PES`.
- `reluva-tool`, built.
- Run the Python with `-I`.

## The tools

| Tool | What it does |
|---|---|
| `original.py` | `TDEGA.EXE` unpacked and loaded into Unicorn: a stage set up by its own code, then its driving's tick (`0x3b1f`) called over and over, its keyboard answered for; and with `Screen`, its drawing once after each step, on plain memory or on a made-up EGA. `compare.py` builds on it. |
| `compare.py <reluva-tool> <game folder> <script>...` | Drives by scripts in both, and compares every number after every step. |
| `compare.py <reluva-tool> <game folder> -random <how many> [seed]` | Puts both in made-up states instead, and takes a few steps from each. |
| `compare.py -pictures ...` | Either, and compares the whole screen after every step too; `-ega` in its place does it on the made-up EGA. |

For example, from the repository's root, every car over every stage:

```sh
build/reluva-tool testdrive drive-run /path/to/testdrive /tmp/drives
python3 -I tools/testdrive-re/compare.py build/reluva-tool /path/to/testdrive /tmp/drives/*
```

It takes about 2 minutes, and 1,000 made-up states about 5 seconds. With
the pictures each drive takes a minute or two, so run several at once. It
says only which numbers differ, or that the picture does, and at which line
of the script. `reluva-tool testdrive drive` prints Reluva's numbers at every
line, and `drive-picture` writes its screen at one. What a
script can say is at `follow` in `src/engines/testdrive/tools/driving.cpp`.
