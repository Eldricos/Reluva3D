# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Drives by scripts (reluva-tool testdrive drive-run writes some) in the
original's own code and in Reluva, and compares every number after every
step. Says nothing of what the numbers are, but where they differ.

    python3 -I compare.py [-sound | -pictures | -ega] <reluva-tool> <game folder> <script>...
    python3 -I compare.py [-sound | -pictures | -ega] <reluva-tool> <game folder> -random <how many> [seed]

-sound compares what the speaker is given at every tick too, and -pictures
that and the whole screen after every step; -ega does it on a made-up EGA
instead of in plain memory, which is slower and should be the same.
reluva-tool testdrive drive-picture writes Reluva's side of one.
-random puts both in made-up states instead, ones the scripts seldom reach,
and takes a few steps from each."""

import os
import random
import struct
import subprocess
import sys
import tempfile
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from original import Listener, Original, Screen  # noqa: E402

# Keys as the BIOS gives them: the arrows and the others around the 5, by
# direction from 1, and with the button, the digits that stand for them.
ARROWS = [0, 0x4800, 0x4900, 0x4d00, 0x5100, 0x5000, 0x4f00, 0x4b00, 0x4700]
DIGITS = [0x0635, 0x0938, 0x0a39, 0x0736, 0x0433, 0x0332, 0x0231, 0x0534, 0x0837]
ESCAPE = 0x011b
SOUND = {'sound-on': 0x1f13, 'sound-off': 0x1011}  # Ctrl-S and Ctrl-Q


def key_for(words):
    """The key a script's step stands for."""
    if 'key' in words:
        return int(words[words.index('key') + 1])
    if 'leave' in words:
        return ESCAPE
    if words[-1] in SOUND:
        return SOUND[words[-1]]
    return (DIGITS if 'button' in words else ARROWS)[int(words[1])]


def in_use(numbers, i, part):
    """Whether a thing's into, kind or across is ever looked at."""
    if i < 5:
        return i < numbers['oncomingCars'] and part != 'across'
    if i < 10:
        return i - 5 < numbers['sameWayCars'] and part != 'across'
    # Of the rest, only an obstacle's, unless a car dropped has put another thing there.
    return i == 12 and part != 'into' and numbers['things.12.kind'] < 4


def unlike(ours, theirs):
    """The names of the numbers that differ, but for those that are left over."""
    out = []
    for name, value in ours.items():
        other = theirs[name]
        if value == other:
            continue
        if name.startswith('police') and name != 'police' and ours['police'] in (0, 7) and theirs['police'] in (0, 7):
            continue
        if name.startswith('things.'):
            _, i, part = name.split('.')
            start = 'things.%s.' % i
            if ours[start + 'place'] == 0 == theirs[start + 'place']:
                continue
            if part != 'place' and not in_use(ours, int(i), part):
                continue
        out.append('%s %d, the original %d' % (name, value, other))
    return out


def muddled(numbers, needles):
    """Whether the original draws shapes that aren't meant, and Reluva doesn't: with a car in the obstacle's place,
    which no drive came to, or digits for 200 miles an hour and more."""
    misplaced = numbers['things.12.into'] != 0 or numbers['things.12.kind'] > 3
    return numbers['things.12.place'] != 0 and misplaced or not needles and numbers['speed'] >= 200 * 256


def run(tool, game, original, lines, title):
    """Runs one script in both. Returns how many steps, the pictures left out, and whether they were alike."""
    heard = isinstance(original, Screen)
    drawn = heard and not isinstance(original, Listener)
    with tempfile.NamedTemporaryFile('w', suffix='.txt', delete=False) as script:
        script.write('\n'.join(lines) + '\n')
    more = ['pictures'] if drawn else ['sound'] if heard else []
    done = subprocess.run([tool, 'testdrive', 'drive', game, script.name] + more, capture_output=True, text=True,
                          check=False)
    os.unlink(script.name)
    if done.returncode != 0:
        raise SystemExit(done.stderr)
    printed = done.stdout.splitlines()
    names = printed[0].split()
    steps = 0
    left_out = 0
    for number, line in enumerate(lines):
        words = line.split()
        before = []
        if words[0] == 'stage':
            original.start(int(words[1]), int(words[2]), 'demonstration' in words)
        elif words[0] == 'car':
            if heard:
                before = original.wreck()
            original.next_car()
        elif words[0] == 'arrive':
            if heard:
                before = original.arrive()
        elif words[0] == 'set':
            for name, value in zip(words[1::2], words[2::2]):
                original.set(name, int(value))
        else:
            original.step(key_for(words), 'joystick' in words)
            steps += 1
        ours = dict(zip(names, map(int, printed[number + 1].split())))
        picture, sound = ours.pop('picture', None), ours.pop('sound', None)
        wrong = unlike(ours, original.numbers())
        if drawn and muddled(ours, original.has_needles()):
            left_out += 1
        elif drawn and words[0] != 'set':
            checksum = 0
            for pixels in before + [original.picture()]:
                checksum = zlib.crc32(pixels, checksum)
            if checksum != picture:
                wrong.append('the picture')
        if heard:
            notes = struct.pack('<%dH' % len(original.tones), *(tone or 0 for tone in original.tones))
            original.tones = []
            if zlib.crc32(notes) != sound:
                wrong.append('the sound')
        if wrong:
            print('%s: line %d, "%s": %s' % (title, number + 1, line[:60], '; '.join(wrong[:8])))
            return steps, left_out, False
    return steps, left_out, True


def made_up(rnd, stage, roads, ratios, furthest):
    """A state the game could be in, near enough. The wheel is turned `furthest` at most."""
    busy, size = roads[stage - 1]
    # After a wreck past the road's end the original reads on: into the next
    # road, where there's nothing for a while, but after the last one into
    # other tables. Reluva doesn't, so the last road's end is left out.
    if stage == 5:
        size -= 200
    place = rnd.choice([rnd.randrange(45, size - 41), size - 41 - rnd.randrange(4), rnd.choice(busy) - 41,
                        rnd.choice(busy) - 41, rnd.choice(busy) - 41 - rnd.randrange(10)])
    place = min(max(place, 45), size - 41)
    gear = rnd.randrange(len(ratios))
    across = rnd.choice([rnd.randrange(-566, 613), rnd.randrange(-160, -90), rnd.randrange(30, 115)])
    out = {'place': place, 'into': rnd.randrange(90), 'across': across, 'time': rnd.randrange(9000), 'started': 1,
           'gear': gear, 'ratio': ratios[gear], 'speed': rnd.choice([0, rnd.randrange(47000), rnd.randrange(20000)]),
           'revs': rnd.randrange(800, 9000), 'steering': furthest * rnd.randrange(-100, 101) // 100,
           'clutchDown': rnd.randrange(2), 'leverHeld': rnd.randrange(2), 'leverMoving': rnd.randrange(2),
           'curve': rnd.randrange(-20, 21) * 64, 'skidding': rnd.randrange(2), 'wheelspin': rnd.randrange(3),
           'limit': rnd.randrange(3), 'leverByPlace': rnd.randrange(2), 'leverPlace': rnd.randrange(16),
           'police': rnd.choice([0, 0, 1, 2, 3, 5, 6, 7]), 'policeSpeed': rnd.randrange(1, 130),
           'policePlace': place + rnd.randrange(-12, 16), 'policeInto': rnd.randrange(90),
           'policePatience': rnd.randrange(1, 121), 'policeAcross': 0, 'randomPlace': rnd.randrange(256)}
    out['policeTimer'] = {2: rnd.randrange(0, 47, 2), 3: rnd.randrange(47), 5: rnd.choice([0, 0, 30]),
                          6: rnd.choice([0, 0, 30])}.get(out['police'], 0)
    for first, most, name in ((0, 2, 'oncomingCars'), (5, 5, 'sameWayCars')):
        count = rnd.randrange(most + 1)
        out[name] = count
        at = place + rnd.randrange(5, 70)
        for i in range(5):
            start = 'things.%d.' % (first + i)
            out[start + 'place'] = max(at, 1) if i < count else 0
            out[start + 'into'] = rnd.randrange(90)
            out[start + 'kind'] = first + rnd.randrange(5)
            at -= rnd.randrange(6, 30)
    out['carsBetween'] = rnd.randrange(1, 6) if out['police'] == 2 else rnd.randrange(6)
    out['things.11.place'] = rnd.choice([0, place + rnd.randrange(80)])
    out['things.12.place'] = rnd.choice([0, place + rnd.randrange(40)])
    out['things.12.into'] = 0
    out['things.12.kind'] = rnd.randrange(4)
    out['things.12.across'] = rnd.randrange(4)
    return out


def random_lines(rnd, roads, ratios, drawn):
    """A script of one made-up state and a few steps from it."""
    stage = rnd.randrange(1, 6)
    car = rnd.randrange(len(ratios))
    lines = ['stage %d %d%s' % (car + 1, stage, rnd.choice(['', '', '', ' demonstration']))]
    # As far as a drive steers, and the wheel's picture goes, or as the sines do.
    furthest = 3776 if drawn else rnd.choice([3776, 3776, 17900])
    state = made_up(rnd, stage, roads, ratios[car], furthest)
    lines.append('set ' + ' '.join('%s %d' % item for item in state.items()))
    # A key ends a demonstration.
    quiet = lines[0].endswith('demonstration')
    for _ in range(rnd.randrange(1, 12) if rnd.randrange(8) else 60):
        line = 'step %d' % (0 if quiet and rnd.randrange(8) else rnd.randrange(9))
        if not quiet:
            line += rnd.choice(['', '', '', ' button', ' button', ' button joystick', ' joystick'])
        if rnd.randrange(12) == 0:
            line = rnd.choice(['step 0 leave', 'step 0 key 4209', 'step 0 key 7181', 'step 0 lever key 6255',
                               'step 0 show key 8292', 'step 0 sound-off', 'step 0 sound-on'])
        lines.append(line)
        if 'leave' in line or (quiet and line != 'step 0'):
            break  # the game takes no more steps
    return lines


def main():
    given = sys.argv[1:]
    way = given.pop(0) if given and given[0] in ('-sound', '-pictures', '-ega') else ''
    if len(given) < 3 or (given[2] == '-random' and len(given) < 4):
        raise SystemExit(__doc__)
    tool, game = given[:2]

    def another():
        if way == '-sound':
            return Listener(game)
        return Screen(game, way == '-ega') if way else Original(game)

    results = []
    if given[2] == '-random':
        seed = int(given[4]) if len(given) > 4 else 1
        rnd = random.Random(seed)
        original = Original(game)
        roads = [original.busy(stage) for stage in range(1, 6)]
        ratios = [original.ratios(car + 1) for car in range(len(original.cars))]
        # Many to a script, each a stage of its own.
        many = 100
        for part in range(0, int(given[3]), many):
            lines = []
            for _ in range(many):
                lines += random_lines(rnd, roads, ratios, bool(way))
            results.append(run(tool, game, another(), lines, 'seed %d, part %d' % (seed, part // many + 1)))
    else:
        for path in given[2:]:
            with open(path, encoding='ascii') as f:
                lines = f.read().splitlines()
            results.append(run(tool, game, another(), lines, os.path.basename(path)))
    steps, left_out, alike = zip(*results)
    differ = alike.count(False)
    print('%d steps compared%s, %d differences' %
          (sum(steps), ', but for %d pictures' % sum(left_out) if any(left_out) else '', differ))
    return 1 if differ else 0


if __name__ == '__main__':
    sys.exit(main())
