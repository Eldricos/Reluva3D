# Test Drive reverse-engineering tools

The working tools that compare Reluva's driving with the original's, kept
so that [driving.md](../../docs/engines/testdrive/systems/driving.md) can be
checked again. How they were used:
[REVERSE_ENGINEERING.md](../../docs/engines/testdrive/REVERSE_ENGINEERING.md#the-driving-compared).

They are research scripts, not part of Reluva: not built by CMake, not
tested. They run `TDEGA.EXE`'s own code from a copy of the game you own;
nothing of the game is in this folder, and nothing they write belongs in
the repository.

## Setting up

- Python 3 with `unicorn` (`pip install unicorn`).
- The game's folder, `TDEGA.EXE`, `CARS.TXT` and the cars' `.BIN` files in
  it.
- `reluva-tool`, built.
- Run the Python with `-I`.

## The tools

| Tool | What it does |
|---|---|
| `original.py` | `TDEGA.EXE` unpacked and loaded into Unicorn: a stage set up by its own code, then its driving's tick (`0x3b1f`) called over and over, its keyboard answered for. `compare.py` builds on it. |
| `compare.py <reluva-tool> <game folder> <script>...` | Drives by scripts in both, and compares every number after every step. |
| `compare.py <reluva-tool> <game folder> -random <how many> [seed]` | Puts both in made-up states instead, and takes a few steps from each. |

For example, from the repository's root, every car over every stage:

```sh
build/reluva-tool testdrive drive-run /path/to/testdrive /tmp/drives
python3 -I tools/testdrive-re/compare.py build/reluva-tool /path/to/testdrive /tmp/drives/*
```

It takes about 2 minutes, and 1,000 made-up states about 5 seconds. Neither
says what the numbers are, only which differ, and at which line of the
script. `reluva-tool testdrive drive` prints Reluva's at every line. What a
script can say is at `follow` in `src/engines/testdrive/tools/driving.cpp`.
