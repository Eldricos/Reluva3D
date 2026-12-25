# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors
"""An original program run in DOSBox and stopped at each of its steps.

DOSBox isn't changed. Its memory is read and written from outside, through
/proc, so this works on Linux only. In the game's memory the code that
waits for the clock is replaced by code that waits for this program, which
sets the clock, the keys and the random numbers: the same keys then always
give the same play, however fast the computer is.
"""

import os
import re
import shutil
import signal
import struct
import subprocess
import time

from programs import PROGRAMS

# Scan codes, by the names used in a list of keys.
KEYS = {
    "esc": 0x01, "enter": 0x1C, "ctrl": 0x1D, "alt": 0x38, "space": 0x39, "home": 0x47, "up": 0x48, "pageup": 0x49,
    "left": 0x4B, "right": 0x4D, "end": 0x4F, "down": 0x50, "pagedown": 0x51, "y": 0x15, "n": 0x31, "c": 0x2E,
    "d": 0x20, "g": 0x22, "o": 0x18, "t": 0x14}  # yapf: disable

_CONFIGURATION = """[sdl]
output=surface
[dosbox]
machine=svga_s3
[cpu]
core=normal
cycles={cycles}
[mixer]
nosound=true
[sblaster]
sbtype=none
oplmode=none
[joystick]
joysticktype=none
[autoexec]
mount c "{folder}"
c:
{program}
exit
"""


class Stuck(RuntimeError):
    """The game didn't reach its next step."""


class Original:
    """One run of a program, from its start to `close`."""

    def __init__(self, episode, folder, work, seed=0, cycles="max", show=False):
        self.program = PROGRAMS[episode]
        self.episode = episode
        self.seed = seed
        self._process = None
        game = os.path.join(work, "game")
        os.makedirs(game)
        for name in sorted(os.listdir(folder)):
            path = os.path.join(folder, name)
            if os.path.isfile(path) and not name.upper().startswith(self.program.written):
                shutil.copy(path, os.path.join(game, name.upper()))
        configuration = os.path.join(work, "dosbox.conf")
        with open(configuration, "w", encoding="ascii") as f:
            f.write(_CONFIGURATION.format(folder=game, program=self.program.file, cycles=cycles))
        environment = dict(os.environ)
        if not show:
            environment.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        self._process = subprocess.Popen(["dosbox", "-conf", configuration], env=environment, cwd=work,
                                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            self._attach()
        except BaseException:
            self.close()
            raise

    def close(self):
        """Ends the run."""
        if self._process and self._process.poll() is None:
            self._process.kill()
        if self._process:
            self._process.wait()

    # The game's memory

    def _read(self, at, size):
        return os.pread(self._memory, size, self._image + at)

    def _write(self, at, value):
        os.pwrite(self._memory, value, self._image + at)

    def image(self, at, size):
        """Bytes at an offset of the program's image."""
        return self._read(at, size)

    def data(self, at, size):
        """Bytes of the data segment."""
        return self._read(self.program.data + (at & 0xFFFF), size)

    def set_data(self, at, value):
        """Writes to the data segment."""
        self._write(self.program.data + (at & 0xFFFF), value)

    def place(self, column, row):
        """Puts Keen at a tile of a level, and in episodes 1 to 3 the view around him: later ones follow by themselves."""
        p = self.program
        if p.far:
            self._shift(self.number(p.objects), column, row)
            return
        tile = 4096
        width, height = (self.number(at) for at in p.size)
        self.set_data(p.objects + 4, struct.pack("<2i", column * tile, row * tile))
        # As a level starts, in episode 1.
        view_x = max(2 * tile, min(column - 10, width - 22) * tile)
        view_y = max(2 * tile, min((row - 5) * tile, (height - 15) * tile + tile // 2))
        for (_, at, size), value in zip(p.numbers, (view_x, view_y)):
            self.set_data(at, value.to_bytes(size, "little", signed=True))

    def _shift(self, at, column, row):
        """Moves an object of episodes 4 and 5 by whole tiles, its boxes with it."""
        place, box, tiles = 10, 34, 44
        x, y = struct.unpack("<2H", self.data(at + place, 4))
        columns, rows = column - (x >> 8), row - (y >> 8)
        self.set_data(at + place, struct.pack("<2H", x + columns * 256, y + rows * 256))
        for start, unit in ((box, 256), (tiles, 1)):
            left, top, right, bottom, middle = struct.unpack("<5H", self.data(at + start, 10))
            moved = (left + columns * unit, top + rows * unit, right + columns * unit, bottom + rows * unit,
                     middle + columns * unit)
            self.set_data(at + start, struct.pack("<5H", *moved))

    def number(self, at, size=2, signed=False):
        """A number of the data segment."""
        return int.from_bytes(self.data(at, size), "little", signed=signed)

    def at_segment(self, segment, offset, size):
        """Bytes at an address the game keeps, such as a plane of its map."""
        return self._read((segment - self._segment) * 16 + offset, size)

    def _find(self, wanted):
        """Where the image lies in DOSBox's own memory, by the bytes at an offset of it."""
        offset, key = wanted
        with open(f"/proc/{self._process.pid}/maps", encoding="ascii") as f:
            regions = [re.match(r"([0-9a-f]+)-([0-9a-f]+) rw", line) for line in f]
        for region in filter(None, regions):
            start, end = (int(v, 16) for v in region.groups())
            # The game's memory is 16 MiB; the C library may put it in a larger region.
            if not 1 << 20 <= end - start <= 1 << 28:
                continue
            try:
                found = os.pread(self._memory, end - start, start).find(key)
            except OSError:
                continue
            if found >= 0:
                return start + found - offset
        return None

    def _attach(self):
        """Finds the running game and puts the stop in it."""
        p = self.program
        self._memory = os.open(f"/proc/{self._process.pid}/mem", os.O_RDWR)
        offset, *words = p.found
        key = b"".join(code + struct.pack("<H", at) for code, at in words)
        end = time.monotonic() + 30
        self._image = None
        while self._image is None:
            if time.monotonic() > end or self._process.poll() is not None:
                raise Stuck(f"{p.file} wasn't found in DOSBox's memory: is it the CD's version?")
            time.sleep(0.05)
            self._image = self._find((offset, key))
        # The program still unpacks itself at first; when its clock counts it's whole.
        steady = 0
        while steady < 3:
            if time.monotonic() > end or self._process.poll() is not None:
                raise Stuck(f"{p.file}'s clock doesn't run")
            before = self.number(p.clock, 4)
            time.sleep(0.05)
            steady = steady + 1 if 0 < self.number(p.clock, 4) - before < 100 else 0
        # A program begins with `mov dx, <data segment>`.
        self._segment = int.from_bytes(self._read(1, 2), "little") - p.data // 16

        self._process.send_signal(signal.SIGSTOP)
        for at in p.counts:
            count = b"\x83\x06" + struct.pack("<HB", p.clock, 1) + b"\x83\x16" + struct.pack("<HB", p.clock + 2, 0)
            self._replace(at, count, b"\x90" * len(count))
        for at in p.seeds:
            # mov ah, 2ch; int 21h becomes mov dx, <seed>.
            self._replace(at, b"\xb4\x2c\xcd\x21", b"\xba" + struct.pack("<H", self.seed) + b"\x90")
        # mov cs:[flag], bp; again: cmp word cs:[flag], 0; jne again; jmp wait_end
        self._flag = p.room + 16
        flag = struct.pack("<H", self._flag - p.segment * 16)
        self._write(p.room, b"\x2e\x89\x2e" + flag + b"\x2e\x83\x3e" + flag + b"\x00\x75\xf8\xe9" +
                    struct.pack("<H", (p.wait_end - self._flag) & 0xFFFF) + b"\0\0")  # yapf: disable
        self._write(p.wait, b"\xe9" + struct.pack("<H", p.room - p.wait - 3))
        self._process.send_signal(signal.SIGCONT)

    def _replace(self, at, expected, value):
        if self._read(at, len(expected)) != expected:
            raise Stuck(f"{self.program.file} isn't the version this knows (at {at:#x})")
        self._write(at, value)

    # Steps

    def waiting(self):
        """The return address of the call that waits for a step now, as an offset in the image, or None."""
        frame = int.from_bytes(self._read(self._flag, 2), "little")
        if not frame:
            return None
        for _ in range(self.program.depth):
            frame = self.number(frame)
        offset, segment = struct.unpack("<HH", self.data(frame + 2, 4))
        return offset + ((segment - self._segment) * 16 if self.program.far else 0)

    def wait(self, seconds=3.0):
        """Waits until the game waits for its next step, and returns `waiting`."""
        end = time.monotonic() + seconds
        while True:
            caller = self.waiting()
            if caller is not None:
                return caller
            if time.monotonic() > end:
                return None
            time.sleep(0.0001)

    def go(self, ticks):
        """Lets the game make its next step, which takes so many ticks of its clock."""
        p = self.program
        clock = (self.number(p.last_clock, 4) + ticks) & 0xFFFFFFFF
        self.set_data(p.clock, struct.pack("<I", clock))
        self.set_data(p.ticks, struct.pack("<H", ticks))
        if p.far:
            self.set_data(p.last_clock, struct.pack("<I", clock))
        self._write(self._flag, b"\0\0")

    def least_ticks(self):
        """The least a step can take."""
        return 2 if self.program.far else 6

    def in_demo(self):
        """Whether a demo is playing (episodes 4 and 5)."""
        return bool(self.program.demo) and self.number(self.program.demo) != 0

    # Keys

    def key(self, name, down):
        """Presses or lets go of a key, as the keyboard's interrupt does."""
        p = self.program
        code = KEYS[name]
        self.set_data(p.keys + code * p.key_size, int(down).to_bytes(p.key_size, "little"))
        if down:
            self.set_data(p.last_key, bytes([code | p.last_key_flag]))

    def tap(self, name, seconds=0.12):
        """Presses a key and lets it go, for the parts of the game that don't step."""
        self.key(name, True)
        time.sleep(seconds)
        self.key(name, False)

    # Where to start

    def new_game(self):
        """From the program's start to the first step of the map."""
        end = time.monotonic() + 60
        while time.monotonic() < end:
            caller = self.wait(0.5)
            if caller == self.program.map_step and self.number(self.program.level) == self.program.map_level \
                    and not self.in_demo():
                self._start_random()
                return
            if caller is None:
                self.tap("enter")
            elif not self.program.far:
                # The title moves by steps too: any key ends it.
                self.tap("space", 0.02)
                self.go(self.least_ticks())
            else:
                self.go(self.least_ticks())
                self.tap("enter", 0.02)
        raise Stuck("a new game didn't start")

    def _start_random(self):
        """Starts the random numbers of episodes 1 to 3, which the program does only once, before it can be stopped."""
        p = self.program
        if p.far:
            return
        self._write(p.random, struct.pack("<H", self.seed))
        first = list(struct.unpack("<17H", self.data(p.sums + 40, 34)))
        # One number is drawn before any is used, which adds the 17th word and the 5th.
        first[16] = (first[16] + first[4] + 1) & 0xFFFF
        self.set_data(p.sums, struct.pack("<20H", 0x20, 0x08, first[16], *first))

    def enter_level(self, level):
        """From a step of the map to the first step of a level."""
        for at, value in self.program.enter:
            self.set_data(at, struct.pack("<H", level if value is None else value))
        end = time.monotonic() + 30
        while time.monotonic() < end:
            self.go(self.least_ticks())
            caller = self.wait(5)
            if caller == self.program.level_step and self.number(self.program.level) == level:
                return
        raise Stuck(f"level {level} didn't start")

    def play_demo(self, number):
        """From the program's start to the first step of one of the demos of episodes 4 and 5."""
        p = self.program
        if not p.demo:
            raise Stuck("episodes 1 to 3 have no demos")
        leaving = p.enter[1][0]
        # xor ax, ax; push ax becomes push <number>; nop.
        self._replace(p.first_demo, b"\x33\xc0\x50", b"\x6a" + bytes([number]) + b"\x90")
        self.set_data(p.short_title, b"\1\0")
        # The title clears this word when it begins, after the start screen has waited for a key.
        self.set_data(leaving, b"\xff\xff")
        end = time.monotonic() + 30
        while self.number(leaving) != 0:
            if time.monotonic() > end:
                raise Stuck("the title didn't come")
            self.tap("enter", 0.05)
        self.set_data(p.short_title, b"\0\0")
        while time.monotonic() < end:
            caller = self.wait(0.02)
            if caller == p.level_step and self.in_demo():
                return
            if caller is None:
                # The title waits for some seconds of its clock.
                self.set_data(p.clock, struct.pack("<I", self.number(p.clock, 4) + 100))
            else:
                self.go(3)
        raise Stuck(f"demo {number} didn't start")
