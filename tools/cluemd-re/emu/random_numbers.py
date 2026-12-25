#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""The game's random numbers, its own code against the rule written down in
docs/engines/cluemd/research/program.md, and how soon they repeat.

    python3 -I random_numbers.py EGACLUE.EXE
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from original import Original

SEED = (0x0E31, 0x0023)
NEXT = (0x0E31, 0x0007)
BYTE = (0x0152, 0x1DBB)  # the only one the game itself calls


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    game = Original(sys.argv[1])
    x = 1234
    game.call(*SEED, x)
    different = 0
    for _ in range(5000):
        x = (x * 3677 + 3) & 0x7FFF
        different += game.call(*NEXT) != x
    print("5000 numbers, %d different from the rule" % different)

    def numbers(seed, count):
        game.call(*SEED, seed)
        return [game.call(*BYTE) for _ in range(count)]

    run = numbers(37, 600)
    print("the game's bytes repeat every %d" % next(p for p in range(1, 301) if run[p:] == run[:-p]))
    print("%d different runs from the clock's 100 starts" % len({tuple(numbers(s, 12)) for s in range(100)}))
    sys.exit(1 if different else 0)


if __name__ == "__main__":
    main()
