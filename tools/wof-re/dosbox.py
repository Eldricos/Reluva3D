# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Plays in DOSBox what screens.py recorded, with the same keys, and compares
what's seen and heard. It shows whether pc.py's stand-in for a PC is right:

    python3 -I tools/wof-re/dosbox.py --font <font file>
    python3 -I tools/wof-re/screens.py <recording folder> <keys> <seconds> --font <font file>
    python3 -I tools/wof-re/dosbox.py <recording folder> <out folder>

The first saves DOSBox's own letters, for the recording to be made with.
WOF_GAME has to be the same copy for both. It takes as long as the game does,
and an X display (xvfb-run -a -s "-screen 0 320x200x24"). DOSBox 0.74,
xdotool and ffmpeg have to be installed.

A key is typed once the screen it was recorded at is there, after the same
time, but a little late: the clock may be a second on by then. The random
numbers are seeded from how often a loop ran, so only what comes before the
first spin, turn of the computer or second game compares.

In <out folder>: the film, and files/, the copy that was played.
"""

import os
import shutil
import subprocess
import sys
import time

import numpy as np
from PIL import ImageGrab

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from program import GAME, game_file  # noqa: E402

W, H = 320, 200
BOARD_ROWS, BOARD_COLUMNS = slice(28, 88), slice(56, 264)
FPS, RATE = 14980681 / 250000, 44100   # the film's
TICKS, TIMER = 1193182 / 18643, 1193182
HALVES = 8   # of a wave, for it to count as a note
CUT = 2.5    # ticks
FILM = 'F11'
# SDL's numbers for the keys, by DOSBox's names. Those DOSBox takes for itself are left out.
KEYS = {'f1': 282, 'f2': 283, 'f3': 284, 'f5': 286, 'enter': 13, 'space': 32, 'bspace': 8, 'up': 273, 'down': 274,
        'left': 276, 'end': 279, 'delete': 127, 'lshift': 304, 'lctrl': 306, 'lalt': 308,
        **{letter: ord(letter) for letter in 'abcdefghijklmnopqrstuvwxyz'}}
# X's names for the keys, by the codes the program gets.
NAMES = {0x13b: 'F1', 0x13c: 'F2', 0x13d: 'F3', 0x13f: 'F5', 0x148: 'Up', 0x14b: 'Left', 0x150: 'Down',
         0x14f: 'End', 0x153: 'Delete', 13: 'Return', 32: 'space', 8: 'BackSpace'}
# Writes the 1,024 bytes at F000:FA6E, where a PC has its letters, to F.BIN.
SAVE_FONT = bytes.fromhex('b43c31c9ba2001cd2189c3b800f08ed8ba6efab90004b440cd21b8004ccd21') + b'\0F.BIN\0'


def dosbox(folder, *commands):
    """Starts DOSBox with a folder as its C:, and nothing of the user's own settings."""
    mapper, settings = os.path.join(folder, 'mapper.txt'), os.path.join(folder, 'dosbox.conf')
    with open(mapper, 'w', encoding='ascii') as file:
        file.writelines(f'key_{name} "key {number}"\n' for name, number in KEYS.items())
        file.write('hand_video "key 292"\n')
    with open(settings, 'w', encoding='utf-8') as file:
        # Fast, so that drawing takes little time.
        file.write(f'[sdl]\nusescancodes=false\nmapperfile={mapper}\n[dosbox]\nmachine=cga\ncaptures={folder}\n'
                   '[render]\nscaler=none\naspect=false\n[cpu]\ncore=normal\ncycles=fixed 20000\n'
                   '[mixer]\nrate=44100\n[speaker]\npcrate=44100\n[autoexec]\n')
        file.writelines(line + '\n' for line in (f'mount c "{folder}/files"', 'c:', *commands, 'exit'))
    return subprocess.Popen(['dosbox', '-noconsole', '-conf', settings], stdout=subprocess.DEVNULL,
                            stderr=subprocess.DEVNULL, env={**os.environ, 'SDL_VIDEO_WINDOW_POS': '0,0'})


def save_font(target):
    folder = os.path.abspath(target) + '.dosbox'
    os.makedirs(os.path.join(folder, 'files'))
    with open(os.path.join(folder, 'files', 'FONT.COM'), 'wb') as file:
        file.write(SAVE_FONT)
    dosbox(folder, 'font.com').wait(30)
    shutil.move(os.path.join(folder, 'files', 'F.BIN'), target)
    shutil.rmtree(folder)


def without_specks(screens):
    """Clears the green of the board's squares, whose specks are random."""
    board = screens[..., BOARD_ROWS, BOARD_COLUMNS]
    board[board == 1] = 0
    return screens


def indexed(rgb):
    """Pictures' pixels as the game's colours, 0 to 3; anything for any other."""
    # Of its four, red is that of red and yellow, and green that of green and yellow.
    return without_specks((rgb[..., 0] > 200) * np.uint8(2) + (rgb[..., 1] > 200) * np.uint8(1))


class Recorded:
    """What screens.py wrote: the screens in order, and the keys."""

    def __init__(self, folder):
        packed = np.fromfile(os.path.join(folder, 'frames.bin'), np.uint8).reshape(-1, H, W // 4)
        self.frames = without_specks(np.stack([packed >> 6 & 3, packed >> 4 & 3, packed >> 2 & 3, packed & 3],
                                              axis=3).reshape(-1, H, W))
        self.screens = []   # [part, whether it's timed, tick, frame]
        self.keys = []      # [the screen it comes after, ticks since, code]
        part, timed = 0, False
        for line in open(os.path.join(folder, 'games.txt'), encoding='ascii'):
            kind, tick, *more = line.split()
            tick = int(tick)
            if kind == 'timer':
                part, timed = part + 1, more[0] == '1'
            elif kind == 'screen':
                if timed and self.screens and self.screens[-1][:3] == [part, True, tick]:
                    self.screens.pop()
                self.screens.append([part, timed, tick, int(more[0])])
            elif kind in ('key', 'typed'):
                after = len(self.screens) - 1
                while timed and after > 0 and self.screens[after][0] == part and self.screens[after][2] > tick:
                    after -= 1
                since = tick - self.screens[after][2] if self.screens[after][0] == part else 0
                self.keys.append((after, since if timed else 10, int(more[0])))


def grab():
    return indexed(np.asarray(ImageGrab.grab((0, 0, W, H)))[:, :, :3])


def press(name):
    subprocess.run(['xdotool', 'keydown', name], check=True)
    time.sleep(0.04)
    subprocess.run(['xdotool', 'keyup', name], check=True)


def play(recorded, out):
    """Plays the recording's keys, each once its screen is there."""
    shutil.copytree(GAME, os.path.join(out, 'files'))
    running = dosbox(out, os.path.basename(game_file('MENU.EXE')))
    try:
        while (grab() == 3).sum() < 2000:   # its first screen
            time.sleep(0.02)
        while not film(out):
            press(FILM)
            time.sleep(0.2)
        at, seen = 0, time.monotonic()
        for number, (after, ticks, code) in enumerate(recorded.keys):
            limit = time.monotonic() + 45
            while at < after:
                now = grab()
                ahead = next((i for i in range(at, after + 1)
                              if (recorded.frames[recorded.screens[i][3]] == now).all()), at)
                if ahead != at:
                    at, seen = ahead, time.monotonic()
                elif time.monotonic() > limit:
                    print(f'key {number} not typed: screen {after} never came; the last was {at}')
                    return
                else:
                    time.sleep(0.004)
            time.sleep(max(0, ticks / TICKS - (time.monotonic() - seen)))
            press(NAMES.get(code) or chr(code).lower())
        print(f'{len(recorded.keys)} keys typed')
        time.sleep(4)
    finally:
        press(FILM)
        time.sleep(0.5)
        running.terminate()
        running.wait(10)


def film(folder):
    return next((os.path.join(folder, name) for name in os.listdir(folder) if name.endswith('.avi')), None)


class Film:
    """What DOSBox showed and played."""

    def __init__(self, path):
        self.pictures = []   # each different one
        self.shown = []      # [which of them, the film's frame it's there from]
        known = {}
        reading = subprocess.Popen(['ffmpeg', '-v', 'error', '-i', path, '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'],
                                   stdout=subprocess.PIPE)
        self.length = 0
        while data := reading.stdout.read(W * H * 3):
            picture = indexed(np.frombuffer(data, np.uint8).reshape(H, W, 3))
            number = known.setdefault(picture.tobytes(), len(known))
            if number == len(self.pictures):
                self.pictures.append(picture)
            if not self.shown or self.shown[-1][0] != number:
                self.shown.append((number, self.length))
            self.length += 1
        raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', path, '-f', 's16le', '-ac', '1', '-ar', str(RATE), '-'],
                             stdout=subprocess.PIPE, check=True).stdout
        self.sound = np.frombuffer(raw, np.int16).astype(np.int32)

    def tones(self):
        """The square waves heard: when each began, its divisor and its seconds."""
        high = self.sound > (int(self.sound.max()) + int(self.sound.min())) // 2
        edges = np.flatnonzero(np.diff(high.astype(np.int8)))
        halves = np.diff(edges)
        tones, first = [], 0
        for i in range(1, len(halves) + 1):
            if i < len(halves) and abs(halves[i] - np.mean(halves[first:i])) <= 1.5:
                continue
            if i - first >= HALVES:
                seconds = (edges[i] - edges[first]) / RATE
                tones.append((edges[first] / RATE, seconds / (i - first) * 2 * TIMER, seconds))
            first = i
        return joined(tones)


def joined(tones):
    """The same, with one that goes on after a gap too short to be a note as one."""
    out = []
    for start, divisor, seconds in tones:
        if out and abs(divisor / out[-1][1] - 1) < 0.02 and start - out[-1][0] - out[-1][2] < 0.01:
            out[-1] = (out[-1][0], out[-1][1], start + seconds - out[-1][0])
        else:
            out.append((start, divisor, seconds))
    return out


def told(folder):
    """The tones pc.py's speaker was told to play."""
    tones, on, divisor, since = [], False, 0, 0.0
    for line in open(os.path.join(folder, 'sound.txt'), encoding='utf-8'):
        at, what, *more = line.split()
        # The wheel's ticks have too few waves to tell their pitch by.
        if on and divisor > 1 and (float(at) - since) * TIMER / divisor * 2 > HALVES + 1:
            tones.append((since, divisor, float(at) - since))
        since = float(at)
        on = what == 'on' or (what == 'divisor' and on)
        divisor = int(more[0]) if more else divisor
    return joined(tones)


def compare_screens(recorded, film):
    """Looks for each recorded screen in the film, in order, and compares how long they were there."""
    known = {picture.tobytes(): number for number, picture in enumerate(film.pictures)}
    keyed = {after for after, _, _ in recorded.keys}
    at, missing, found = 0, [], []
    for i, (part, timed, tick, frame) in enumerate(recorded.screens):
        number = known.get(recorded.frames[frame].tobytes())
        ahead = at
        while number is not None and ahead < len(film.shown) and film.shown[ahead][0] != number:
            ahead += 1
        if number is None or ahead == len(film.shown) or film.shown[ahead][1] > film.shown[at][1] + 5 * FPS:
            after = recorded.screens[i + 1] if i + 1 < len(recorded.screens) else None
            ticks = after[2] - tick if timed and after and after[0] == part else 0
            missing.append((i, ticks))
            continue
        found.append((i, ahead))
        at = ahead
    print(f'{len(found)} of {len(recorded.screens)} screens seen in order; not seen: '
          + (', '.join(f'{i} (there for {ticks} ticks)' for i, ticks in missing[:12]) or 'none'))
    # From one to the next, but for those a key brought or ended: it's typed a little late.
    apart = []
    for (i, a), (j, b) in zip(found, found[1:]):
        one, other = recorded.screens[i], recorded.screens[j]
        if one[0] == other[0] and one[1] and not keyed & set(range(i - 1, j)):
            apart.append((film.shown[b][1] - film.shown[a][1]) / FPS - (other[2] - one[2]) / TICKS)
    apart = np.array(apart) * 1000
    print(f'{len(apart)} times between them: {apart.mean():.1f} ms longer on average, '
          f'from {apart.min():.0f} to {apart.max():.0f}')
    used = {b for _, b in found}
    others = [film.shown[k + 1][1] - film.shown[k][1] for k in range(found[-1][1]) if k not in used]
    print(f'{len(others)} more in the film, each for {max(others, default=0)} of its frames at most')


def compare_sounds(theirs, ours):
    """Compares the notes heard with those the stand-in's speaker was told to play."""
    same, wrong, i, j = 0, [], 0, 0
    while i < len(theirs) and j < len(ours):
        (_, heard, lasted), (_, divisor, seconds) = theirs[i], ours[j]
        lasted, ticks = lasted * TICKS, seconds * TICKS
        if abs(heard / divisor - 1) > 0.01 and min(lasted, ticks) < CUT:
            # A key cut it so short in one that it isn't in the other.
            i, j = (i + 1, j) if lasted < ticks else (i, j + 1)
            continue
        # To a tick, as keys come a little late, and half a wave, which can't be told from what follows.
        if abs(heard / divisor - 1) > 0.01 or abs(lasted - ticks) > 1.1 + divisor / 2 / TIMER * TICKS:
            wrong.append(f'{j} is {heard:.0f} for {lasted:.1f} ticks, not {divisor} for {ticks:.1f}')
        else:
            same += 1
        i, j = i + 1, j + 1
    print(f'{same} notes the same of {len(theirs)} heard and {len(ours)} recorded; {len(wrong)} differ'
          + ''.join('\n  ' + line for line in wrong[:12]))


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    if sys.argv[1] == '--font':
        return save_font(sys.argv[2])
    out = os.path.abspath(sys.argv[2])
    os.makedirs(out)
    recorded = Recorded(sys.argv[1])
    play(recorded, out)
    seen = Film(film(out))
    compare_screens(recorded, seen)
    compare_sounds(seen.tones(), told(sys.argv[1]))


if __name__ == '__main__':
    main()
