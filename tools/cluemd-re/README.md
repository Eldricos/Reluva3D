# Clue: Master Detective reverse-engineering tools

The working tools used to find out how the DOS game of 1989 works, kept so
the findings in [docs/engines/cluemd/](../../docs/engines/cluemd/) can be
checked and extended. How they were used:
[REVERSE_ENGINEERING.md](../../docs/engines/cluemd/REVERSE_ENGINEERING.md).

They are research scripts, not part of Reluva: not built by CMake, not
tested. They read a copy of the game you own; nothing of the game is in this
folder, and nothing they write (unpacked programs, listings) belongs in the
repository.

## Setting up

- Python 3 with `capstone`, and `unicorn` for `emu/`
  (`pip install capstone unicorn`).
- Run them with `-I` (`python3 -I py/listing.py ...`). The scripts that use
  another one find it by their own folder.

## The programs (`py/`)

| Tool | What it does |
|---|---|
| `unpack.py OUT PROGRAM...` | Takes the EXEPACK packing off `EGACLUE.EXE`, `CGACLUE.EXE` and `TDYCLUE.EXE`, and writes each as it would be in memory. |
| `listing.py PROGRAM [SEG:OFF...]` | Its disassembly, by function: all of it, or only those named. `--functions` lists where each starts and its size, `--devices` the interrupts and ports it uses. |

## Running the code (`emu/`)

| Tool | What it does |
|---|---|
| `original.py` | `EGACLUE.EXE` loaded into Unicorn, its functions called one at a time with arguments; the others build on it. |
| `random_numbers.py EGACLUE.EXE` | The game's random numbers against the rule in [program.md](../../docs/engines/cluemd/research/program.md#the-random-numbers), and how soon they repeat. |
| `deal.py EGACLUE.EXE SEED SUSPECT...` | The deal by the game's own code, for a seed and the suspects who play. With `path/to/reluva-tool` instead of those, 200 deals compared with Reluva's. |
| `computers.py EGACLUE.EXE SEED KINDS [OPTION...]` | A whole game between computer players by the game's own code: every alert, with the state of the game. With `path/to/reluva-tool FIRST LAST` instead of those, four games for each seed from FIRST to LAST compared with Reluva's. |
| `prints.py EGACLUE.EXE notes\|game SAVED-GAME` | What *Print Note* or *Print Game* sends to the printer, for a saved game. With `path/to/reluva-tool SAVED-GAME...` instead of those, both compared with what Reluva writes. |

Addresses are `segment:offset` in the unpacked program, from its first byte.
