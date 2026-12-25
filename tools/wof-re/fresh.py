# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Copies the game's folder, to be WOF_GAME for the other tools, with the
puzzles used and the champions that are wanted:

    python3 -I tools/wof-re/fresh.py <new folder> [--used] [<name>:<visits>:<winnings> ...]

No puzzle has been used, or all have with --used. The champions are those
given, up to ten, the most winnings first; without any the list is empty.
"""

import os
import shutil
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from program import GAME, game_file  # noqa: E402

PLACES, MARKS, GAMES = 10, 2, 252


def main():
    given = sys.argv[1:]
    used = '--used' in given
    if used:
        given.remove('--used')
    champions = [champion.split(':') for champion in given[1:]]
    if not given or os.path.exists(given[0]) or len(champions) > PLACES or any(len(c) != 3 for c in champions):
        sys.exit(__doc__ if not given or not os.path.exists(given[0]) else f'{given[0]} is there already')
    folder = given[0]
    shutil.copytree(GAME, folder)
    answers = os.path.join(folder, os.path.basename(game_file('ANSWERS.DAT')))
    with open(answers, 'r+b') as file:
        file.seek(MARKS)
        file.write(((1 << GAMES) - 1 if used else 0).to_bytes(32, 'little'))
    places = [struct.pack('<10sHi', name.encode('ascii'), int(visits), int(winnings))
              for name, visits, winnings in champions]
    places += [bytes(16)] * (PLACES - len(places))
    with open(os.path.join(folder, os.path.basename(game_file('CLIST.DAT'))), 'wb') as file:
        file.write(struct.pack('<H', len(champions)) + b''.join(places))


if __name__ == '__main__':
    main()
