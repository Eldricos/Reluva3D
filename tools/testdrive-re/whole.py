# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""TDEGA.EXE run whole in Unicorn, from its own start: its screens, menus and
scores, with just enough of DOS and an EGA under it. Its driving is left out,
a drive's end being given instead; original.py has that. What's written on
the screen, and when, comes back as a list, and so does what the speaker is
given."""

import os
import struct
import zlib

from unicorn import UC_ARCH_X86, UC_HOOK_BLOCK, UC_HOOK_CODE, UC_HOOK_INTR, UC_MODE_16, Uc
from unicorn import x86_const as x86

from original import CODE, Ega, join_planes, read_file, unpack
from speaker import TUNES, Speaker

PROGRAM = CODE - 0x10  # the segment of what DOS puts before a program
MEMORY_END = 0x9f00
DATA = CODE * 16 + 0xc9a0
CARRY = 1
FIRST_FILE = 5  # the numbers below it are DOS's own
# After each step of the dissolves into and at the gas station, and to black after the last car: it sets a wait
# for each, but never waits for it. Reluva does, so here it's made to.
UNWAITED = 0x1a83, 0x1aef, 0x123f
C_PART = 0x10, 0x1db3
TYPING = 0x92a8, 0x94ab  # where a name is typed
KEYS = {'up': 0x4800, 'down': 0x5000, 'left': 0x4b00, 'right': 0x4d00, 'insert': 0x5200, 'delete': 0x5300,
        'enter': 0x1c0d, 'esc': 0x011b, 'backspace': 0x0e08, 'space': 0x3920,
        'pause': 0x1910, 'sound-on': 0x1f13, 'sound-off': 0x1011}  # with Ctrl: P, S and Q
PAUSE = 0x1910
SOUND = {0x1f13: 0x89fc, 0x1011: 0x89f6}  # what each has the sound do, with no tune behind (0x68c5, 0x68d8)
DRIVE_ENDS = {'end': 1, 'over': 0, 'left': 0xffff}


class Finished(Exception):
    """The script has come to its end."""


def bios_key(name):
    """A key as the BIOS gives it: a name of KEYS, or a letter."""
    return KEYS[name] if name in KEYS else ord(name)


class Whole:
    """The program, by a script: keys at their ticks, and how each drive ends. A player can add to it as it goes."""

    def __init__(self, game, keys, drives, until, player=None):
        self.game = game
        self.keys = sorted(keys)  # (tick, the key as the BIOS gives it)
        self.drives = list(drives)  # (how it ended, stretches driven, steps taken)
        self.until = until
        self.player = player
        self.clock = 0
        self.shown = []  # (tick, the picture's CRC-32)
        self.pictures = {}
        self.driven = []  # (car, stage, whether it's a demonstration, cars left)
        self.left = None  # the tick it was left at
        self.scores_written = False
        self.is_typing = False  # whether a name was being typed when it ended
        self.reached = set()  # the code run in its C part
        self.written = {}
        self.files = {}
        self.problem = None
        self.found = PROGRAM * 16 + 0x80  # where DOS tells of a file it was asked for
        uc = self.uc = Uc(UC_ARCH_X86, UC_MODE_16)
        uc.mem_map(0, 0x100000)
        self._load(read_file(game, 'TDEGA.EXE'))
        self.card = Ega(uc)
        uc.hook_add(UC_HOOK_INTR, self._interrupt)
        for at, stand_in in ((0x7864, self._wait_for_key), (0x67dd, self._any_key), (0x6939, self._drop_keys),
                             (0x7881, self._wait_out), (0x6c3b, self._pause), (0x1dc0, self._drive),
                             (0x8dc7, self._disk_check), (0x9a01, self._now),
                             (0x8a3e, self._tune), (0x89f0, self._stop_tune), (0x699e, self._start_timer),
                             (0x694a, self._nothing)):
            uc.hook_add(UC_HOOK_CODE, self._stand_in, stand_in, begin=CODE * 16 + at, end=CODE * 16 + at)
        for at in UNWAITED:
            uc.hook_add(UC_HOOK_CODE, self._wait_out, begin=CODE * 16 + at, end=CODE * 16 + at)
        uc.hook_add(UC_HOOK_BLOCK, self._reach, begin=CODE * 16 + C_PART[0], end=CODE * 16 + C_PART[1])

    def _load(self, program):
        image, places = unpack(program)
        for at in places:
            segment, = struct.unpack_from('<H', image, at)
            struct.pack_into('<H', image, at, segment + CODE)
        uc = self.uc
        uc.mem_write(CODE * 16, bytes(image))
        self.speaker = Speaker(bytes(image), CODE, DATA)
        # What it's started with is in the program itself, as the menu before it gives it.
        word = bytes(image[0xc9a0 + 0xde:]).split(b'\0')[0]
        line = b' ' + word
        uc.mem_write(PROGRAM * 16, b'\xcd\x20' + struct.pack('<H', MEMORY_END))
        uc.mem_write(PROGRAM * 16 + 0x2c, struct.pack('<H', 0x60))
        uc.mem_write(PROGRAM * 16 + 0x80, bytes([len(line)]) + line + b'\r')
        uc.mem_write(0x600, b'A=B\0\0\1\0TDEGA.EXE\0')
        self.free = MEMORY_END  # until it gives back what it doesn't need
        for register, value in ((x86.UC_X86_REG_DS, PROGRAM), (x86.UC_X86_REG_ES, PROGRAM), (x86.UC_X86_REG_CS, CODE),
                                (x86.UC_X86_REG_SS, CODE + 0x14a5), (x86.UC_X86_REG_SP, 0x800)):
            uc.reg_write(register, value)

    def run(self):
        """To the script's end, or the program's own. Returns what it showed."""
        uc = self.uc
        try:
            uc.emu_start(CODE * 16 + 0xa50c, 0xfffff)
        except Exception as error:
            if self.problem is None:
                raise error
        if self.problem is not None and not isinstance(self.problem, Finished):
            raise self.problem
        return self.shown

    def _reach(self, uc, address, size, _):
        self.reached.add((address - CODE * 16, size))

    def _stop(self, why):
        self.problem = why
        self.uc.emu_stop()

    def _read(self, at, form):
        return struct.unpack('<' + form, self.uc.mem_read(DATA + at, struct.calcsize(form)))[0]

    def _write(self, at, form, value):
        self.uc.mem_write(DATA + at, struct.pack('<' + form, value))

    # What it asks of the computer.

    def _interrupt(self, uc, number, _):
        ax = uc.reg_read(x86.UC_X86_REG_AX)
        if number == 0x21:
            self._dos(ax >> 8, ax & 0xff)
        elif number == 0x10:
            if ax >> 8 == 0:
                for plane in self.card.planes:
                    plane[:] = bytes(len(plane))
        elif number not in (0x11, 0x1a, 0x16):
            self._stop(SystemExit('an interrupt nobody answers: %x' % number))

    def _done(self, ax=None, failed=False):
        uc = self.uc
        if ax is not None:
            uc.reg_write(x86.UC_X86_REG_AX, ax)
        flags = uc.reg_read(x86.UC_X86_REG_EFLAGS)
        uc.reg_write(x86.UC_X86_REG_EFLAGS, flags | CARRY if failed else flags & ~CARRY)

    def _dos(self, function, low):
        uc = self.uc
        bx, cx, dx = (uc.reg_read(r) for r in (x86.UC_X86_REG_BX, x86.UC_X86_REG_CX, x86.UC_X86_REG_DX))
        at = uc.reg_read(x86.UC_X86_REG_DS) * 16 + dx
        if function == 0x30:
            self._done(0x1e03)
        elif function in (0x25, 0x35, 0x49, 0x33):
            self._done()
        elif function == 0x1a:
            self.found = at
            self._done()
        elif function == 0x4e:
            name = self._name(at)
            if self._has(name):
                uc.mem_write(self.found, bytes(26) + struct.pack('<I', len(self.written[name])) +
                             name.encode('ascii').ljust(13, b'\0'))
            self._done(0 if self._has(name) else 2, not self._has(name))
        elif function == 0x44:
            uc.reg_write(x86.UC_X86_REG_DX, 0x80 if bx < FIRST_FILE else 0)
            self._done()
        elif function == 0x48:
            if self.free + bx > MEMORY_END:
                uc.reg_write(x86.UC_X86_REG_BX, MEMORY_END - self.free)
                self._done(8, True)
            else:
                self._done(self.free)
                self.free += bx + 1
        elif function == 0x43:
            uc.reg_write(x86.UC_X86_REG_CX, 0x20)
            self._done(None if self._has(self._name(at)) else 2, not self._has(self._name(at)))
        elif function == 0x4a:
            block = uc.reg_read(x86.UC_X86_REG_ES)
            most = MEMORY_END - block
            if bx > most:
                uc.reg_write(x86.UC_X86_REG_BX, most)
            else:
                self.free = block + bx + 1
            self._done(8 if bx > most else None, bx > most)
        elif function in (0x3d, 0x3c):
            self.scores_written |= function == 0x3c
            self._open(self._name(at), function == 0x3c)
        elif function == 0x3e:
            self.files.pop(bx, None)
            self._done()
        elif function == 0x3f:
            file = self.files[bx]
            part = bytes(file[1][file[2]:file[2] + cx])
            file[2] += len(part)
            uc.mem_write(at, part)
            self._done(len(part))
        elif function == 0x40:
            if bx >= FIRST_FILE:
                file = self.files[bx]
                file[1][file[2]:] = uc.mem_read(at, cx)
                file[2] += cx
            self._done(cx)
        elif function == 0x42:
            file = self.files[bx]
            offset = struct.unpack('<i', struct.pack('<HH', dx, cx))[0]
            file[2] = [0, file[2], len(file[1])][low] + offset
            uc.reg_write(x86.UC_X86_REG_DX, file[2] >> 16)
            self._done(file[2] & 0xffff)
        elif function == 0x4c:
            self.left = self.clock
            self._stop(Finished())
        else:
            self._stop(SystemExit("something of DOS's nobody answers: %x" % function))

    def _name(self, at):
        return bytes(self.uc.mem_read(at, 64)).split(b'\0')[0].decode('ascii').upper()

    def _has(self, name):
        """Whether there's such a file. If so it's in `written`, where what's written to it stays."""
        if name not in self.written and name in (found.upper() for found in os.listdir(self.game)):
            self.written[name] = bytearray(read_file(self.game, name))
        return name in self.written

    def _open(self, name, new):
        if new:
            self.written[name] = bytearray()
        elif not self._has(name):
            self._done(2, True)
            return
        number = next(i for i in range(FIRST_FILE, 20) if i not in self.files)
        self.files[number] = [name, self.written[name], 0]
        self._done(number)

    # What stands in for its own routines.

    def _stand_in(self, uc, address, size, what):
        stack = uc.reg_read(x86.UC_X86_REG_SS) * 16 + uc.reg_read(x86.UC_X86_REG_SP)
        back, *given = struct.unpack('<4H', uc.mem_read(stack, 8))
        out = what(*given)
        uc.reg_write(x86.UC_X86_REG_AX, out or 0)
        uc.reg_write(x86.UC_X86_REG_SP, uc.reg_read(x86.UC_X86_REG_SP) + 2)
        uc.reg_write(x86.UC_X86_REG_IP, back)

    def _nothing(self, *_):
        return 0

    _disk_check = _nothing  # which passes

    def _look(self):
        """Keeps what the screen shows, if that's new."""
        picture = join_planes(self.card.screen())
        crc = zlib.crc32(picture)
        if not self.shown or self.shown[-1][1] != crc:
            self.shown.append((self.clock, crc))
            self.pictures.setdefault(crc, picture)

    def _go_to(self, tick):
        self._look()
        self.clock = max(self.clock, tick)
        self.speaker.go_to(self.clock)
        if self.clock >= self.until:
            self._stop(Finished())

    def _now(self, *_):
        return self.clock & 0xffff

    def _end_of_wait(self):
        start, ticks = self._read(0x650c, 'H'), self._read(0x650e, 'H')
        return self.clock - ((self.clock - start) & 0xffff) + ticks

    def _ask(self, end, is_for_key):
        """Has the player type something, or not, before a wait is over."""
        stack = self.uc.reg_read(x86.UC_X86_REG_SS) * 16 + self.uc.reg_read(x86.UC_X86_REG_SP)
        # A name's typed through 0x95b0, whose caller's place is the third word from here.
        caller, = struct.unpack('<H', self.uc.mem_read(stack + 6, 2))
        self.is_typing = is_for_key and TYPING[0] <= caller < TYPING[1]
        if self.player is not None and not self.keys:
            self.keys = self.player.keys(self.clock, end, is_for_key, self.is_typing)

    def _wait_out(self, *_):
        self._ask(self._end_of_wait(), False)
        self._go_to(self._end_of_wait())

    def _pause(self, ticks, *_):
        self._ask(self.clock + ticks, False)
        self._go_to(self.clock + ticks)

    def _drop_keys(self, *_):
        while self.keys and self.keys[0][0] <= self.clock:
            self.keys.pop(0)

    def _take_key(self):
        """The last key typed so far, or 0. Some it acts on itself (0x6852), and they're none."""
        key = 0
        while self.keys and self.keys[0][0] <= self.clock:
            key = self.keys.pop(0)[1]
        if key in SOUND:
            self.speaker.call(SOUND[key])
            return 0
        if key == PAUSE:
            self.speaker.pause(True)
            self._any_key()
            self.speaker.pause(False)
            return 0
        return key & 0xff or key

    def _wait_for_key(self, *_):
        """0x7864: the last key typed so far, or the next before the wait is over."""
        end = self._end_of_wait()
        while self.problem is None:
            self._ask(end, True)
            if key := self._take_key():
                return key
            if self.clock >= end:
                break
            self._go_to(min(end, self.keys[0][0]) if self.keys else end)
        return 0

    def _any_key(self, *_):
        """0x67dd, which waits for as long as it takes."""
        self._look()
        while self.problem is None:
            while not self.keys and self.player is not None:
                self._ask(self.until, True)
            if not self.keys:
                self._stop(Finished())
                break
            self._go_to(self.keys[0][0])
            if key := self._take_key():
                return key
        return 0

    # The sound's own routines, which run in an emulator of their own, as the timer's interrupt has to between.

    def _tune(self, offset, segment, *_):
        self.speaker.play(bytes(self.uc.mem_read(segment * 16 + offset, TUNES)), offset, segment)

    def _stop_tune(self, *_):
        self.speaker.call(0x89f0)

    def _start_timer(self, *_):
        self.speaker.call(0x698c)  # which leaves out the BIOS's own

    def _drive(self, *_):
        """0x1dc0, a drive: how it ended, and what it leaves of itself."""
        self._look()
        self._drop_keys()  # which it takes as its own
        start = [self._read(at, 'h') for at in (0x790a, 0x7b16, 0x84, 0x78e6)]
        self.driven.append(tuple(start))
        if self.player is not None:
            self.drives.append(self.player.drive(start[1]))
        if not self.drives:
            self._stop(Finished())
            return 0
        end, stretches, steps = self.drives.pop(0)
        self._write(0x78ec, 'H', stretches)
        self._write(0x80a4, 'H', steps)
        return DRIVE_ENDS[end]
