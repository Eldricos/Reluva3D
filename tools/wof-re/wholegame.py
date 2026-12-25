# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Prints the keys of a whole game, for pc.py and screens.py:

    python3 -I tools/wof-re/pc.py <out> "$(python3 -I tools/wof-re/wholegame.py [<kind>])" 400

Three people play, called A, B and C, but where it says otherwise. <kind> is

    won        A solves each round and wins the bonus round, then leaves (this
               is what's played without a kind)
    lost       A's bonus answer is wrong; another game begins, and is left
    late       A gives none in time
    tie        each solves a round; another game begins, and is left
    computer   A and B solve a round each, and the computer the third
    spins      they spin often, so that a free spin may go into the next game:
               it's chance, and changes with --gap (it takes up to 900 seconds)
    names      names are typed in every way there is
    champions  two people pick themselves from the list, which has to have two
               or more; the first wins, and is there for the next game
    leave      End is pressed again and again, while things are shown and while
               they're asked, then twice to leave; leave2 is for the bonus round

The puzzles are read from the copy's own ANSWERS.DAT, in which some must be
unused: the program's first pick is game 239, or the first unused one from
there.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from program import Program, game_file  # noqa: E402

VOWELS = 'AEIOU'
ROWS, COLUMNS, RECORD, MARKS, FIRST = 4, 13, 52, 2, 200
ROW_KEYS = 0x1ef30 + 0x16c   # in the program's data
GAMES, FIRST_PICK = 252, 239
WRONG = ['F5', 'Q', 'RET']
LEAVE, LEAVE_NOT = ['!END', 'END'], ['!END', 'Z']


def first_game():
    """The puzzles of the first game played, as lines of letters."""
    row_keys = Program().image[ROW_KEYS:ROW_KEYS + ROWS]
    answers = open(game_file('ANSWERS.DAT'), 'rb').read()
    unused = [game for game in [*range(FIRST_PICK, GAMES), *range(FIRST_PICK)]
              if not answers[MARKS + game // 8] >> game % 8 & 1]
    if not unused:
        sys.exit('its puzzles are all used')
    puzzles = []
    for number in range(unused[0] * 4, unused[0] * 4 + 4):
        record = answers[FIRST + RECORD * number:][:RECORD]
        text = ''.join(chr(c ^ row_keys[at // COLUMNS]) for at, c in enumerate(record))
        puzzles.append(' ' + text[1:])   # without its category
    return puzzles


def letters(text, shown=''):
    """What has to be typed to solve it, with the letters in `shown` on the board."""
    return [c for c in text if c.isalpha() and c not in shown]


def solve(text, shown=''):
    return ['F5', *letters(text, shown), 'RET']


def people(names):
    """How many, and their names; nobody has been there before."""
    keys = [('F1', 'F3', 'F5')[len(names) - 1]]
    for name in names:
        keys += ['F3', name, 'RET']
    return keys


def rounds(puzzles, solvers=(0, 0, 0)):
    """Each of them solved at once by a seat; those before it give a wrong answer."""
    keys = []
    for number, (text, solver) in enumerate(zip(puzzles, solvers)):
        keys += ['SPC', *WRONG * ((solver - number) % 3), *solve(text)]
    return keys


def six_letters(text):
    """Five consonants and a vowel for the bonus round, the puzzle's own first."""
    five = list(dict.fromkeys(c for c in text + 'BCDFGHJ' if c.isalpha() and c not in VOWELS))[:5]
    return five, next((c for c in text if c in VOWELS), 'A')


def bonus(text, prize=('DOWN',), given=None):
    five, vowel = given or six_letters(text)
    return ['SPC', *prize, 'RET', *five, 'RET', vowel, 'RET']


def bonus_answer(text):
    five, vowel = six_letters(text)
    return [*letters(text, [*five, vowel]), 'RET']


def won(first, second, third, last):
    consonants = letters(first, VOWELS)
    called = max(consonants, key=consonants.count)
    return ['SPC', *people('ABC'), 'SPC', 'F1', called, *solve(first, called), 'SPC', *WRONG, *WRONG, *solve(second),
            'SPC', *WRONG, *solve(third), *bonus(last), *bonus_answer(last), 'SPC', 'E']


def lost(first, second, third, last):
    return ['SPC', *people('ABC'), *rounds([first, second, third]),
            *bonus(last, ['UP', 'UP', 'DOWN'], ('ZXQJK', 'U')), 'Q', 'BS', 'Q', 'RET', 'SPC', 'A', *people('D'), 'SPC', *LEAVE]


def late(first, second, third, last):
    # Letters given twice, taken back in each way, and one too many.
    (one, *four), vowel = six_letters(last)
    five = [one, 'BS', one, one, 'DEL', one, *four, 'X', 'LEFT', four[-1]]
    given = five, f'E,BS,RET,{vowel}'
    return ['SPC', *people('ABC'), *rounds([first, second, third]), *bonus(last, ['DOWN', 'DOWN'], given), 'Q',
            *['-'] * 90, 'Z', 'SPC', 'Z', 'E']


def tie(first, second, third, _):
    return ['SPC', *people('ABC'), *rounds([first, second, third], (0, 1, 2)), 'SPC', 'SPC', *people('DEF'),
            'SPC', 'F1', *LEAVE]


def computer(first, second, *_):
    return ['SPC', *people('AB'), *rounds([first, second], (0, 1)), 'SPC', *WRONG * 25, 'SPC', 'E']


def spins(first, second, third, last):
    # Q is in no puzzle here, so nobody wins anything by it, and A's two rounds are the most.
    # Whoever has a free spin keeps it: N does nothing in a turn.
    kept = [*WRONG, 'N']
    return ['SPC', *people('ABC'), 'SPC', *['F1', 'Q', 'N'] * 40, *solve(first),
            'SPC', *kept, *kept, *solve(second), 'SPC', *kept, *solve(third),
            *bonus(last, [], ('ZXQJK', 'U')), 'Q', 'RET', 'A', *people('DEF'),
            'SPC', *[*['-'] * 27, 'Y'] * 3, 'F1', *LEAVE]


def names(first, second, third, last):
    typed = ['F2', 'SPC', 'F5', 'F3', 'SPC', 'RET', 'BS', *'AB', 'SPC', *'CDEFGH', 'SPC', 'SPC', *'IJ', 'BS', 'LEFT',
             'DEL', 'X', 'RET', 'F3', 'BS', 'RET', 'Q', 'BS', 'BS', 'SPC', 'RET', 'F3', *'CARL', 'RET']
    return ['SPC', *typed, *rounds([first, second, third]), *bonus(last), *bonus_answer(last),
            'SPC', 'A', 'F3', 'F3', 'Z', 'RET', 'F1', 'UP', 'DOWN', 'RET', 'SPC', *LEAVE]


def champions(first, second, third, last):
    picked = ['F1', 'UP', 'DOWN', 'DOWN', 'RET', 'F1', 'DOWN', 'F1', 'M', 'RET', 'F1', 'UP', 'RET']
    return ['SPC', 'F5', *picked, *rounds([first, second, third]), *bonus(last), *bonus_answer(last),
            'SPC', 'A', 'F1', 'F1', 'RET', 'SPC', *LEAVE]


def leave(first, second, *_):
    return ['!END', 'Q', 'F5', 'F3', 'A', 'RET', 'F3', 'END', 'B', 'RET', 'F3', 'C', 'RET',
            'SPC', *LEAVE_NOT, 'F1', *LEAVE_NOT, 'T', *LEAVE_NOT, 'F5', *LEAVE_NOT, 'Q', 'RET', *LEAVE_NOT,
            'F5', '!END', 'SPC', *letters(first), 'RET', *LEAVE_NOT, 'SPC', *solve(second), *LEAVE]


def leave2(first, second, third, last):
    return ['SPC', *people('ABC'), *rounds([first, second, third]), *bonus(last, []), *LEAVE_NOT, *bonus_answer(last),
            *LEAVE_NOT, *LEAVE_NOT, 'END', 'SPC', 'END', 'A', *people('FGH'), 'SPC', *LEAVE_NOT, *['-'] * 26,
            *LEAVE_NOT, 'F1', *LEAVE]


KINDS = {kind.__name__: kind for kind in
         (won, lost, late, tie, computer, spins, names, champions, leave, leave2)}


def main():
    kind = sys.argv[1] if len(sys.argv) > 1 else 'won'
    if kind not in KINDS or len(sys.argv) > 2:
        sys.exit(__doc__)
    print('+' + ','.join(KINDS[kind](*first_game())))


if __name__ == '__main__':
    main()
