#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""The deal by EGACLUE.EXE's own code (0392:029c), who begins, and their
throw: for one seed and set of players as reluva-tool cluemd deal prints it,
or, with only the tool, compared with it for every seed and many sets.

    python3 -I emu/deal.py EGACLUE.EXE SEED SUSPECT...
    python3 -I emu/deal.py EGACLUE.EXE path/to/reluva-tool
"""

import os
import random
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from original import Original

PLAYERS = 0x371E
PLAYER_SIZE = 0x162
OUT = 0x200
SOLUTION = 0x3706


def deal(game, seed, playing):
    game.call(0x0E31, 0x0023, seed)
    for who in range(10):
        flags = 0 if who in playing else OUT
        game.write(PLAYERS + who * PLAYER_SIZE, flags.to_bytes(2, "little") + bytes(PLAYER_SIZE - 2))
    game.call(0x0392, 0x029C)
    lines = ["solution: %d %d %d" % tuple(game.read(SOLUTION, 3))]
    for who in range(10):
        player = game.read(PLAYERS + who * PLAYER_SIZE, 6 + 9 * 4)
        cards = player[6 : 6 + player[4]]
        lines.append(" ".join(["%d:" % who] + ["%d" % card for card in cards]))
    # As 04b9:0793 chooses who begins, and 05fb:000f throws.
    who = (game.call(0x0152, 0x1DBB) % 10 + 1) % 10
    while who not in playing:
        who = (who + 1) % 10
    drawn = game.call(0x0152, 0x1DBB)
    lines.append("begins: %d, throwing %d and %d" % (who, (drawn >> 3) % 6 + 1, drawn % 6 + 1))
    return "\n".join(lines) + "\n"


def main():
    game = Original(sys.argv[1])
    if len(sys.argv) > 3:
        sys.stdout.write(deal(game, int(sys.argv[2]), [int(a) for a in sys.argv[3:]]))
        return
    choose = random.Random(1)
    for seed in range(100):
        for count in (3, choose.randint(4, 10)):
            playing = sorted(choose.sample(range(10), count))
            words = [sys.argv[2], "cluemd", "deal", str(seed)] + [str(who) for who in playing]
            ours = subprocess.run(words, capture_output=True, text=True, check=True).stdout
            if ours != deal(game, seed, playing):
                sys.exit("seed %d, players %s: not the same" % (seed, playing))
    print("200 deals, all the same")


main()
