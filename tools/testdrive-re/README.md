# Test Drive reverse-engineering tools

The working tools that compare Reluva's driving, its pictures, the screens
around it and the sound with the original's, kept so that
[driving.md](../../docs/engines/testdrive/systems/driving.md),
[road-drawing.md](../../docs/engines/testdrive/systems/road-drawing.md),
[screens.md](../../docs/engines/testdrive/systems/screens.md) and
[sound.md](../../docs/engines/testdrive/systems/sound.md) can be checked
again. How they were used:
[REVERSE_ENGINEERING.md](../../docs/engines/testdrive/REVERSE_ENGINEERING.md#the-driving-compared).

They are research scripts, not part of Reluva: not built by CMake, not
tested. They run `TDEGA.EXE`'s own code from a copy of the game you own;
nothing of the game is in this folder, and nothing they write belongs in
the repository.

## Setting up

- Python 3 with `unicorn` (`pip install unicorn`).
- The game's folder, `TDEGA.EXE`, `CARS.TXT` and the cars' `.BIN` files in
  it; for the pictures the cars' and the road's `.PES`, and for the screens
  all of it.
- `reluva-tool`, built.
- Run the Python with `-I`.

## The tools

| Tool | What it does |
|---|---|
| `original.py` | `TDEGA.EXE` unpacked and loaded into Unicorn: a stage set up by its own code, then its driving's tick (`0x3b1f`) called over and over, its keyboard answered for; and with `Screen`, its drawing once after each step, on plain memory or on a made-up EGA. `compare.py` builds on it. |
| `compare.py <reluva-tool> <game folder> <script>...` | Drives by scripts in both, and compares every number after every step. |
| `compare.py <reluva-tool> <game folder> -random <how many> [seed]` | Puts both in made-up states instead, and takes a few steps from each. |
| `whole.py` | The whole program run from its own start but for its driving, with a little of DOS, the keys and the made-up EGA under it. `screens.py` builds on it. |
| `screens.py <reluva-tool> <game folder> -random <how many> [seed]` | Has a made-up player go through the screens in both, for 400 seconds each time, and compares every picture and the tick it comes at, every note of the speaker, the drives that are started and the scores that are written. |
| `screens.py <reluva-tool> <game folder> <script>...` | The same by scripts. |
| `compare.py -sound ...` | Either, and compares what the speaker is given at every tick too. |
| `compare.py -pictures ...` | The same, and compares the whole screen after every step too; `-ega` in its place does it on the made-up EGA. |
| `speaker.py` | The original's timer interrupt and its sound, run a tick at a time, and what they send to the speaker's ports. The others build on it. |

For example, from the repository's root, every car over every stage:

```sh
build/reluva-tool testdrive drive-run /path/to/testdrive /tmp/drives
python3 -I tools/testdrive-re/compare.py build/reluva-tool /path/to/testdrive /tmp/drives/*
```

It takes about 2 minutes, and 1,000 made-up states about 5 seconds; with
the sound a few times as long. With the pictures each drive takes a minute or
two, so run several at once. It says only which numbers differ, or that the
picture or the sound does, and at which line of the script. `reluva-tool
testdrive drive` prints Reluva's numbers at every line, and `drive-picture`
writes its screen at one. What a script can say is at `follow` in
`src/engines/testdrive/tools/driving.cpp`.

One of `screens.py`'s runs takes about 10 seconds. It says which picture
differs first and at which tick, leaves that run's script in the system's
temporary folder, and names at the end the original's code that was never
reached. `reluva-tool testdrive screens` follows such a script, and writes
its pictures.
