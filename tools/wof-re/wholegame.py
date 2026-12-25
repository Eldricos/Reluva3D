# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Prints pc.py's keys for a whole game by three people, called A, B and C.

    python3 -I tools/wof-re/pc.py <out> "$(python3 -I tools/wof-re/wholegame.py [<game>])" 400

The first player calls a letter, solves every round and wins the bonus
round, and the champions are shown at the end. The puzzles are read from
the copy's own ANSWERS.DAT; <game> is which four of them the program will
pick (241 where 239 and 240 are used: its first pick is always 239).
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from program import Program, game_file  # noqa: E402

VOWELS = 'AEIOU'
ROWS, COLUMNS, RECORD, FIRST = 4, 13, 52, 200
ROW_KEYS = 0x1ef30 + 0x16c   # in the program's data


def puzzle(answers, number):
    """A puzzle's letters, row after row, its category taken out."""
    row_keys = Program().image[ROW_KEYS:ROW_KEYS + ROWS]
    record = answers[FIRST + RECORD * number:][:RECORD]
    text = ''.join(chr(c ^ row_keys[at // COLUMNS]) for at, c in enumerate(record))
    return ' ' + text[1:]


def letters(text, shown=''):
    """What has to be typed to solve it, with the letters in `shown` on the board."""
    return [c for c in text if c.isalpha() and c not in shown]


def main():
    game = int(sys.argv[1]) if len(sys.argv) > 1 else 241
    answers = open(game_file('ANSWERS.DAT'), 'rb').read()
    first, second, third, bonus = (puzzle(answers, game * 4 + n) for n in range(4))
    consonants = [c for c in letters(first) if c not in VOWELS]
    called = max(consonants, key=consonants.count)
    keys = ['SPC', 'F5', 'F3', 'A', 'RET', 'F3', 'B', 'RET', 'F3', 'C', 'RET']
    keys += ['SPC', 'F1', called, 'F5', *letters(first, called), 'RET']
    keys += ['SPC', 'F5', *letters(second), 'RET', 'SPC', 'F5', *letters(third), 'RET']
    # The bonus round: the second prize, five letters and a vowel, the puzzle's own first.
    five = list(dict.fromkeys(c for c in bonus + 'BCDFGHJ' if c.isalpha() and c not in VOWELS))[:5]
    vowel = next((c for c in bonus if c in VOWELS), 'A')
    keys += ['SPC', 'DOWN', 'RET', *five, 'RET', vowel, 'RET', *letters(bonus, [*five, vowel]), 'RET', 'SPC', 'E']
    print('+' + ','.join(keys))


if __name__ == '__main__':
    main()
