# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Plays the game's screens, all of it but the driving, in the original's own
code and in Reluva, by the same keys, and compares every picture and every
note of the speaker's, the ticks they come at, the drives that are started,
and the scores that are written.

    python3 -I screens.py <reluva-tool> <game folder> -random <how many> [seed]
    python3 -I screens.py <reluva-tool> <game folder> <script>...

-random has a made-up player do it, who types this and that wherever a key's
asked for, over score tables made up too, and says at the end which of the
original's code was never reached. What a script can say is at readScript in
src/engines/testdrive/tools/screens.cpp."""

import os
import random
import subprocess
import sys
import tempfile
from itertools import zip_longest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from whole import C_PART, KEYS, Whole, bios_key  # noqa: E402

CARS = 'counta', 'lotus', 'p911t', 'rossa', 'vette'
LETTERS = 'ABCXYZabcxyz019.,!?-'
STEPS_A_SECOND = 12
PAR = 98, 134, 131, 123, 153  # seconds, by stage


class Player:
    """Types this and that, and drives anyhow. Keeps a script of it."""

    def __init__(self, seed):
        self.random = random.Random(seed)
        self.script = []
        self.last = None  # key typed

    def keys(self, clock, end, is_for_key, is_typing):
        """The keys typed after `clock` and until `end`: (tick, the key as the BIOS gives it)."""
        rnd = self.random
        out = []
        if is_typing:
            name = rnd.choice(list(LETTERS) * 2 + ['left', 'right'] * 4 + ['insert', 'delete', 'backspace'] * 3 +
                              ['up', 'esc', 'enter', '{'])
            if rnd.random() < 0.97:
                out.append((clock + rnd.choice([1, 2, 7, 30, 200]), name))
        elif is_for_key and end - clock > 1000 and rnd.random() < 0.8:
            name = rnd.choice(['enter'] * 5 + ['up', 'down'] * 3 + ['space', 'x', 'left', 'esc', 'y', 'pause'] +
                              ['sound-off', 'sound-on', 'sound-on'])
            # In the original a pause in a pause takes two keys more to end.
            if name == self.last == 'pause':
                name = 'space'
            out.append((rnd.randrange(clock, end if rnd.random() < 0.2 else clock + 300) + 1, name))
        elif end > clock and rnd.random() < 0.004:
            out.append((rnd.randrange(clock, end) + 1, rnd.choice(['space', 'enter', 'esc', 'up'])))
        self.last = out[-1][1] if out else self.last
        self.script += ['key %d %s' % key for key in out]
        return [(tick, bios_key(name)) for tick, name in out]

    def drive(self, stage):
        """How a drive ends: how, the stretches of road and the steps."""
        rnd = self.random
        way = rnd.choice(['end'] * 8 + ['over', 'left'])
        seconds = rnd.choice([PAR[stage] + rnd.randrange(-3, 14), rnd.randrange(0, 200), rnd.randrange(100, 900),
                              rnd.choice([0, 1, 59, 60, 61, 119, 120])])
        steps = seconds * STEPS_A_SECOND + rnd.randrange(STEPS_A_SECOND)
        speed = rnd.choice([rnd.randrange(50, 130), rnd.randrange(0, 60),
                            rnd.choice([49, 50, 51, 65, 66, 95, 96, 105, 106])])
        out = way, speed * steps // 90 + rnd.randrange(2), steps
        self.script.append('drive %s %d %d' % out)
        return out


def checksum(line, place):
    """0x8d8c."""
    out = place
    for byte in (line + '\n').encode('ascii'):
        out ^= byte
        for _ in range(8):
            out = out >> 1 ^ 0xb8 if out & 1 else out >> 1
    return out


def made_up_scores(rnd):
    """A score table's file. The original won't start without one."""
    points = sorted((rnd.choice([rnd.randrange(3000), rnd.randrange(300000), 5000]) for _ in range(8)), reverse=True)
    out = ''
    place = 0
    for i in range(rnd.choice([8, 8, 8, 3, 0])):
        name = ''.join(rnd.choice(LETTERS + ' ') for _ in range(rnd.randrange(1, 16)))
        line = '%-20s%-20s%d' % (name, rnd.choice(CARS), points[i])
        wrong = rnd.random() < 0.05
        out += '%s\r\n%x\r\n' % (line, checksum(line, place) ^ wrong)
        place += not wrong
    return out.encode('ascii')


def read_script(path):
    """The keys, the drives and when to stop."""
    keys, drives, until = [], [], 0
    with open(path, encoding='ascii') as lines:
        for line in lines:
            what, *words = line.split()
            if what == 'key':
                keys.append((int(words[0]), bios_key(words[1])))
            elif what == 'drive':
                drives.append((words[0], int(words[1]), int(words[2])))
            elif what == 'until':
                until = int(words[0])
    return keys, drives, until


def compare(tool, game, original, script, folder, title):
    """Plays the script in Reluva, and says where it's unlike what the original did. True if it isn't."""
    path = os.path.join(folder, 'script.txt')
    with open(path, 'w', encoding='ascii') as out:
        out.write('\n'.join(script) + '\n')
    saves = os.path.join(folder, 'saves')
    done = subprocess.run([tool, 'testdrive', 'screens', game, path, saves], capture_output=True, text=True,
                          check=False)
    if done.returncode != 0:
        raise SystemExit(done.stderr)
    lines = [line.split() for line in done.stdout.splitlines()]
    shown = [(int(words[0]), int(words[1], 16)) for words in lines if words[0].isdigit()]
    notes = [(int(words[1]), None if words[2] == 'off' else int(words[2])) for words in lines if words[0] == 'note']
    driven = [tuple(map(int, words[1:])) for words in lines if words[0] == 'drive']
    left = [int(words[1]) for words in lines if words[0] == 'left']
    wrong = []
    for i, (ours, theirs) in enumerate(zip(shown, original.shown)):
        if ours != theirs:
            wrong.append('picture %d at tick %d, the original at %d%s' %
                         (i, ours[0], theirs[0], '' if ours[1] == theirs[1] else ', and another'))
            break
    if len(shown) != len(original.shown):
        wrong.append('%d pictures, the original %d' % (len(shown), len(original.shown)))
    # Its last wait may go on past the script's end.
    tones = [tone for tone in original.speaker.tones if tone[0] <= original.until]
    for i, (ours, theirs) in enumerate(zip_longest(notes, tones)):
        if ours != theirs:
            wrong.append('note %d is %s, the original\'s %s' % (i, ours, theirs))
            break
    if driven != original.driven:
        wrong.append('other drives: %s, the original %s' % (driven, original.driven))
    if left != ([] if original.left is None else [original.left]):
        wrong.append('left at %s, the original at %s' % (left, original.left))
    ours = None
    if os.path.exists(os.path.join(saves, 'SCORES')):
        with open(os.path.join(saves, 'SCORES'), 'rb') as scores:
            ours = scores.read()
    theirs = bytes(original.written['SCORES']) if original.scores_written else None
    # Closed while a name's typed, Reluva keeps the score.
    if ours != theirs and not original.is_typing:
        wrong.append('other scores written')
    if wrong:
        kept = os.path.join(tempfile.gettempdir(), 'screens-%s.txt' % title)
        os.replace(path, kept)
        wrong.append('see ' + kept)
    print('%s: %d pictures, %d notes, %d drives, to tick %d%s' %
          (title, len(original.shown), len(notes), len(driven), original.clock,
           ''.join('\n    ' + what for what in wrong)),
          flush=True)
    return not wrong


def play_anyhow(tool, game, seed, reached):
    """One made-up player's game, in a copy of the game with other scores."""
    until = 40000
    rnd = random.Random(-seed - 1)
    with tempfile.TemporaryDirectory() as folder:
        copy = os.path.join(folder, 'game')
        os.mkdir(copy)
        for name in os.listdir(game):
            if name.upper() != 'SCORES':
                os.symlink(os.path.join(os.path.abspath(game), name), os.path.join(copy, name))
        with open(os.path.join(copy, 'SCORES'), 'wb') as out:
            out.write(made_up_scores(rnd))
        player = Player(seed)
        original = Whole(copy, [], [], until, player)
        original.run()
        reached |= original.reached
        return compare(tool, copy, original, player.script + ['until %d' % until], folder, 'seed-%d' % seed)


def never_reached(reached):
    """The parts of its C code that no block run covers."""
    covered = set()
    for start, size in reached:
        covered.update(range(start, start + size))
    out = []
    for at in range(*C_PART):
        if at not in covered:
            if out and out[-1][1] == at:
                out[-1][1] = at + 1
            else:
                out.append([at, at + 1])
    return out


def main():
    tool, game, *rest = sys.argv[1:]
    alike = True
    if rest[0] == '-random':
        first = int(rest[2]) if len(rest) > 2 else 0
        reached = set()
        for seed in range(first, first + int(rest[1])):
            alike &= play_anyhow(tool, game, seed, reached)
        print('never reached: ' + ' '.join('%x-%x' % (a, b) for a, b in never_reached(reached)))
    else:
        for path in rest:
            keys, drives, until = read_script(path)
            original = Whole(game, keys, drives, until)
            original.run()
            with open(path, encoding='ascii') as script, tempfile.TemporaryDirectory() as folder:
                alike &= compare(tool, game, original, script.read().splitlines(), folder, os.path.basename(path))
    sys.exit(0 if alike else 1)


if __name__ == '__main__':
    main()
