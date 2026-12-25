# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Prints the keys of turns chosen at random, for screens.py to record what
comes of them. As much as fits in its seconds is played, not whole games:

    python3 -I tools/wof-re/randomgame.py <people> <seed>

<people> is 1 to 3; the computer has the other seats. The first puzzle's
letters are called more often than others.
"""

import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from wholegame import VOWELS, first_game, letters, people  # noqa: E402

LETTERS = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ'
TURNS = 150


def turn(chance, there):
    """One turn's keys. What's not asked for when they come does nothing."""
    kind = chance.random()
    if kind < 0.6:
        letter = chance.choice(there if chance.random() < 0.7 else LETTERS)
        # Used on a free spin, if it's asked about one.
        return ['F1', letter, chance.choice('YN')]
    if kind < 0.75:
        return ['F3', chance.choice(VOWELS)]
    if kind < 0.9:
        typed = chance.choices(LETTERS, k=chance.randint(0, 6))
        return ['F5', *typed, *chance.choices(['BS', 'LEFT', 'DEL'], k=chance.randint(0, 5)), 'RET']
    # Too late, now and then.
    return [chance.choice(['F1', 'F3', 'F5', 'SPC']), *['-'] * chance.randint(1, 40)]


def main():
    if len(sys.argv) != 3 or sys.argv[1] not in ('1', '2', '3'):
        sys.exit(__doc__)
    chance = random.Random(int(sys.argv[2]))
    there = letters(first_game()[0], VOWELS)
    keys = ['SPC', *people('ABC'[:int(sys.argv[1])]), 'SPC']
    for _ in range(TURNS):
        keys += turn(chance, there)
    print('+' + ','.join(keys))


if __name__ == '__main__':
    main()
