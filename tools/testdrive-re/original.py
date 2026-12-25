# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""TDEGA.EXE unpacked and loaded into Unicorn, to run its driving alone: a
stage set up by its own code, then its timer tick called over and over, with
its keyboard's answers from a script. Nothing else of the game runs."""

import os
import struct

from unicorn import UC_ARCH_X86, UC_HOOK_CODE, UC_HOOK_INTR, UC_MODE_16, Uc
from unicorn import x86_const as x86

CODE = 0x1000  # the segment the program is put at
STACK = 0x9000
END = 0xfff0  # a return address in the code segment that stops the run
KIND_BYTES = 40  # of a car's kind, in the list of its pictures

# The tick's own numbers: where each is in the data segment, and how it's kept.
NUMBERS = {
    'outcome': (0x929, 'B'), 'carsLeft': (0x78e6, 'h'), 'time': (0x80a4, 'h'), 'started': (0x93c, 'B'),
    'speed': (0x927, 'H'), 'speedChange': (0x925, 'h'), 'revs': (0x91b, 'H'), 'noteRevs': (0x91d, 'H'),
    'gear': (0xa78, 'B'), 'ratio': (0x916, 'H'), 'clutchDown': (0xa77, 'B'), 'leverHeld': (0xa7c, 'B'),
    'leverMoving': (0xa7b, 'B'), 'lever.x': (0xa7d, 'h'), 'lever.y': (0xa7f, 'h'), 'leverTo.x': (0xa81, 'h'),
    'leverTo.y': (0xa83, 'h'), 'leverByPlace': (0x921, 'B'), 'leverPlace': (0x920, 'B'), 'place': (0x906, 'h'),
    'into': (0x912, 'h'), 'across': (0x910, 'h'), 'steering': (0x914, 'h'), 'curve': (0x919, 'h'),
    'heading': (0x90a, 'h'), 'view': (0x90c, 'h'), 'skidding': (0x924, 'B'), 'wheelspin': (0x8f4, 'B'),
    'noise': (0x64fe, 'H'), 'limit': (0xa21, 'H'), 'stretchCount': (0x1433, 'B'), 'oncomingCars': (0x941, 'B'),
    'sameWayCars': (0x942, 'B'), 'police': (0xa23, 'B'), 'policeSpeed': (0xa25, 'h'), 'policePlace': (0xa2d, 'h'),
    'policeInto': (0xa2b, 'h'), 'policeTimer': (0xa27, 'b'), 'policePatience': (0xa28, 'B'),
    'policeAcross': (0xa29, 'h'), 'carsBetween': (0xa2f, 'B'), 'randomPlace': (0x6520, 'B'),
}
THINGS = 0x945  # 13 of 8 bytes: place, into, one that isn't used, and which pictures
NOISES = {0xffff: 0, 0x474: 1, 0x8e8: 2}
PLACES = ('place', 'policePlace')


def unpack(program):
    """A DOS program packed by EXEPACK, as an image and the places in it to relocate."""
    (_, _, _, _, header, _, _, _, _, _, ip, cs) = struct.unpack_from('<12H', program)
    image = program[header * 16:]
    start = cs * 16
    if ip != 16 or image[start + 14:start + 16] != b'RB':
        raise SystemExit("this isn't the EGA disk's TDEGA.EXE")
    size = struct.unpack_from('<H', image, start + 12)[0] * 16
    end = size
    out = bytearray(max(size, start))
    out[:start] = image[:start]
    source = start
    while out[source - 1] == 0xff:
        source -= 1
    while True:
        source -= 3
        length, command = struct.unpack_from('<HB', out, source)
        end -= length
        if command & 0xfe == 0xb0:
            source -= 1
            out[end:end + length] = bytes([out[source]]) * length
        else:
            source -= length
            out[end:end + length] = bytes(out[source:source + length])
        if command & 1:
            break
    table = image.index(b'Packed file is corrupt', start) + 22
    places = []
    for part in range(16):
        count, = struct.unpack_from('<H', image, table)
        places += [part * 0x10000 + at for at in struct.unpack_from('<%dH' % count, image, table + 2)]
        table += 2 + count * 2
    return out[:size], places


def read_file(folder, name):
    """A file's bytes, whatever the case of its name."""
    for found in os.listdir(folder):
        if found.upper() == name.upper():
            with open(os.path.join(folder, found), 'rb') as f:
                return f.read()
    raise SystemExit("%s isn't in %s" % (name, folder))


class Original:
    """The driving, with the state it's in."""

    def __init__(self, game):
        self.game = game
        image, places = unpack(read_file(game, 'TDEGA.EXE'))
        for at in places:
            segment, = struct.unpack_from('<H', image, at)
            struct.pack_into('<H', image, at, segment + CODE)
        self.cars = read_file(game, 'CARS.TXT').split(b'\x1a')[0].decode('ascii').split()
        self.data = CODE * 16 + 0xc9a0
        self.key = 0
        uc = self.uc = Uc(UC_ARCH_X86, UC_MODE_16)
        uc.mem_map(0, 0x100000)
        uc.mem_write(CODE * 16, bytes(image))
        # The timer's old interrupt, which the tick goes on to: nothing.
        uc.mem_write(0x500, b'\xcf')
        uc.mem_write(CODE * 16 + 0x3b18, struct.pack('<HH', 0x500, 0))
        uc.hook_add(UC_HOOK_INTR, self._bios)
        # The joystick (0xa12f): one that's let go.
        uc.hook_add(UC_HOOK_CODE, self._joystick, begin=CODE * 16 + 0xa12f, end=CODE * 16 + 0xa12f)
        self.base = 0
        self.write(0x78e6, 'H', 5)  # by 0x1037, as a game starts

    def _bios(self, uc, number, _):
        if number != 0x16:
            raise SystemExit('an interrupt nobody answers: %x' % number)
        flags = uc.reg_read(x86.UC_X86_REG_EFLAGS)
        if uc.reg_read(x86.UC_X86_REG_AX) >> 8 == 1:
            uc.reg_write(x86.UC_X86_REG_EFLAGS, flags & ~0x40 if self.key else flags | 0x40)
        else:
            uc.reg_write(x86.UC_X86_REG_AX, self.key)
            self.key = 0

    @staticmethod
    def _joystick(uc, address, size, _):
        uc.reg_write(x86.UC_X86_REG_AX, 0)
        uc.reg_write(x86.UC_X86_REG_IP, 0xa138)  # its return

    def _call(self, at, interrupt=False):
        uc = self.uc
        uc.reg_write(x86.UC_X86_REG_CS, CODE)
        uc.reg_write(x86.UC_X86_REG_DS, self.data >> 4)
        uc.reg_write(x86.UC_X86_REG_ES, self.data >> 4)
        uc.reg_write(x86.UC_X86_REG_SS, STACK)
        uc.reg_write(x86.UC_X86_REG_SP, 0xf000)
        uc.mem_write(STACK * 16 + 0xf000, struct.pack('<HHH', END, CODE, 2) if interrupt else struct.pack('<H', END))
        uc.emu_start(CODE * 16 + at, CODE * 16 + END, count=100000)
        if uc.reg_read(x86.UC_X86_REG_IP) != END:
            raise SystemExit('the code at %x never came back' % at)

    def read(self, at, form):
        """A number in the data segment."""
        return struct.unpack('<' + form, self.uc.mem_read(self.data + at, struct.calcsize(form)))[0]

    def write(self, at, form, value):
        """Changes one, keeping as much of it as fits."""
        size = struct.calcsize(form)
        self.uc.mem_write(self.data + at, (value & ((1 << size * 8) - 1)).to_bytes(size, 'little'))

    def busy(self, stage):
        """The stretches of a stage where something may stand, lie or drive, and how many it has."""
        start = self.read(0x6361 + (stage - 1) * 2, 'H')
        out = []
        size = 0
        while (kind := self.read(start + size, 'B')) != 0xff:
            if self.read(0x2b73 + kind * 4, 'B') != 0:
                out.append(size)
            size += 1
        return out, size

    def ratios(self, car):
        """A car's gear ratios, neutral first, as many as it has."""
        figures = read_file(self.game, self.cars[car - 1] + '.BIN')
        return struct.unpack_from('<%dH' % (figures[0] + 1), figures, 18)

    def start(self, car, stage, demonstration):
        """Puts a car at the start of a stage, both from 1."""
        self.uc.mem_write(self.data + 0x268f, read_file(self.game, self.cars[car - 1] + '.BIN'))
        self.write(0x7b16, 'H', stage - 1)
        self.write(0x84, 'H', int(demonstration))
        self.base = self.read(0x6361 + (stage - 1) * 2, 'H')
        self._call(0x1f4e)
        self._call(0x1f93)
        self._draw()

    def next_car(self):
        """After a wreck, what the program does but for its pictures (0x1ec0)."""
        self.write(0x93c, 'B', 0)
        self.write(0x80a4, 'H', self.read(0x80a4, 'H') + 240)
        self._call(0x2013)
        self.write(0x78e6, 'H', self.read(0x78e6, 'H') - 1)
        if self.read(0x78e6, 'H') != 0:
            self._call(0x1f93)
        self._call(0x2013)

    def _draw(self):
        """The part of drawing that the driving can tell: its copy of the state."""
        self._call(0x2013)

    def step(self, key, joystick):
        """Ticks until the driving takes a step, with a key as the BIOS gives it, or 0."""
        self.write(0x66e8, 'B', int(joystick))
        while self.read(0x929, 'B') != 3:
            self.key = key
            self._call(0x3b1f, True)
            if self.read(0x93a, 'H') % 8 == 0:
                self._draw()
                self._call(0x8baf)  # and a random number, taken at 0x1e50
                break

    def numbers(self):
        """Its state, by the names Reluva's has."""
        out = {name: self.read(*where) for name, where in NUMBERS.items()}
        for name in PLACES:
            out[name] -= self.base
        out['noise'] = NOISES[out['noise']]
        out['limit'] //= 2
        for i in range(13):
            place, into, _, pictures = struct.unpack('<4h', self.uc.mem_read(self.data + THINGS + i * 8, 8))
            start = 'things.%d.' % i
            out[start + 'place'] = place and place - self.base
            out[start + 'into'] = into
            obstacle = pictures & ~0x330 == 0 and i == 12
            out[start + 'kind'] = pictures >> 4 & 3 if obstacle else pictures // KIND_BYTES
            out[start + 'across'] = pictures >> 8 if obstacle else 0
        return out

    def set(self, name, value):
        """Changes one of numbers()."""
        if name.startswith('things.'):
            _, i, part = name.split('.')
            at = THINGS + int(i) * 8
            if part == 'place':
                self.write(at, 'h', value and value + self.base)
            elif part == 'into':
                self.write(at + 2, 'h', value)
            elif part == 'kind':
                self.write(at + 6, 'h', value << 4 if int(i) == 12 else value * KIND_BYTES)
            else:
                self.write(at + 6, 'h', self.read(at + 6, 'h') & 0xff | value << 8)
            self._draw()
            return
        at, form = NUMBERS[name]
        if name in PLACES:
            value += self.base
        elif name == 'limit':
            value *= 2
        elif name == 'noise':
            value = {v: k for k, v in NOISES.items()}[value]
        self.write(at, form, value)
