# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""TDEGA.EXE unpacked and loaded into Unicorn, to run its driving alone: a
stage set up by its own code, then its timer tick called over and over, with
its keyboard's answers from a script; and, with Screen, its drawing of the
road, on an EGA that's just enough of one, and its sound. Nothing else of the
game runs."""

import os
import struct

from unicorn import UC_ARCH_X86, UC_HOOK_CODE, UC_HOOK_INSN, UC_HOOK_INTR, UC_MODE_16, Uc
from unicorn import x86_const as x86

from speaker import TIMER, Tone

CODE = 0x1000  # the segment the program is put at
STACK = 0x9000
END = 0xfff0  # a return address in the code segment that stops the run
KIND_BYTES = 40  # of a car's kind, in the list of its pictures

# The drawing's divisions that can go wrong, and what each divides by.
DIVISIONS = {0x2407: x86.UC_X86_REG_BX, 0x2446: x86.UC_X86_REG_BX, 0x2458: x86.UC_X86_REG_CX,
             0x2841: x86.UC_X86_REG_BX, 0x2880: x86.UC_X86_REG_BX, 0x2892: x86.UC_X86_REG_CX}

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
HEAP = 0x2d00, 0x8f00  # segments the drawing's pictures and buffers go to
NEAR_HEAP = 0x8400  # in the data segment, past the program's own data
SCREEN = 0xa0000
STRETCH = 0x10000  # of the EGA's memory
SCREEN_BYTES = 40 * 200  # of each plane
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


class Ega:
    """The EGA's memory in mode 0Dh: four planes behind one address, by its registers. Every way of
    writing the game uses is here: modes 0 and 2, the masks, set/reset, and the four functions."""

    def __init__(self, uc):
        self.planes = [bytearray(STRETCH) for _ in range(4)]
        self.latches = [0] * 4
        self.index = {0x3c4: 0, 0x3ce: 0}
        self.sequencer = [0] * 256
        self.graphics = [0] * 256
        self.sequencer[2] = 0xf
        self.graphics[8] = 0xff
        uc.mem_unmap(SCREEN, STRETCH)
        uc.mmio_map(SCREEN, STRETCH, self._read, None, self._write, None)
        uc.hook_add(UC_HOOK_INSN, self._out, None, 1, 0, x86.UC_X86_INS_OUT)
        uc.hook_add(UC_HOOK_INSN, self._in, None, 1, 0, x86.UC_X86_INS_IN)

    def _out(self, uc, port, size, value, _):
        for i in range(size):
            at, byte = port + i, value >> 8 * i & 0xff
            if at in self.index:
                self.index[at] = byte
            elif at == 0x3c5:
                self.sequencer[self.index[0x3c4]] = byte
            elif at == 0x3cf:
                self.graphics[self.index[0x3ce]] = byte

    @staticmethod
    def _in(uc, port, size, _):
        return 0

    def _read(self, uc, offset, size, _):
        out = 0
        for i in range(size):
            self.latches = [plane[offset + i] for plane in self.planes]
            out |= self.latches[self.graphics[4] & 3] << 8 * i
        return out

    def _write(self, uc, offset, size, value, _):
        for i in range(size):
            byte = value >> 8 * i & 0xff
            turn = self.graphics[3] & 7
            byte = (byte >> turn | byte << 8 - turn) & 0xff
            mode = self.graphics[5] & 3
            for number, plane in enumerate(self.planes):
                if not self.sequencer[2] >> number & 1:
                    continue
                latch = self.latches[number]
                if mode == 1:
                    plane[offset + i] = latch
                    continue
                if mode == 2:
                    new = 0xff if value >> 8 * i + number & 1 else 0
                elif self.graphics[1] >> number & 1:
                    new = 0xff if self.graphics[0] >> number & 1 else 0
                else:
                    new = byte
                function = self.graphics[3] >> 3 & 3
                new = [new, new & latch, new | latch, new ^ latch][function]
                mask = self.graphics[8]
                plane[offset + i] = new & mask | latch & ~mask

    def screen(self):
        """What it shows, plane by plane."""
        return [bytes(plane[:SCREEN_BYTES]) for plane in self.planes]


class PlanesInMemory:
    """In place of the EGA: the program can also draw to four planes in plain memory, as it does for the road's
    picture before that goes to the screen. It's many times faster here, so long comparisons use it, with the
    screen's own window (cs:0x5a7c) pointed at them."""

    SEGMENTS = 0xb000, 0xb200, 0xb400, 0xb600

    def __init__(self, uc):
        self.uc = uc
        for i, segment in enumerate(self.SEGMENTS):
            uc.mem_write(CODE * 16 + 0x5a7e + i * 2, struct.pack('<H', segment))

    def screen(self):
        """What it shows, plane by plane."""
        return [bytes(self.uc.mem_read(segment * 16, SCREEN_BYTES)) for segment in self.SEGMENTS]

    def keep(self, at, segment, x, y):
        """For 0x8c00, which keeps a part of the screen as a picture, but reads only the EGA's memory."""
        at += segment * 16
        width, height = struct.unpack('<HH', self.uc.mem_read(at, 4))
        out = b''
        for plane in self.SEGMENTS:
            for row in range(y, y + height):
                out += self.uc.mem_read(plane * 16 + row * 40 + (x >> 3), width)
        self.uc.mem_write(at + 16, out)


# For each plane, the eight pixels of each byte of it.
PIXELS = [[bytes((byte >> 7 - bit & 1) << plane for bit in range(8)) for byte in range(256)] for plane in range(4)]


def join_planes(planes):
    """Four planes as a picture, a byte a pixel, 0 to 15."""
    whole = 0
    for pixels, plane in zip(PIXELS, planes):
        whole |= int.from_bytes(b''.join(map(pixels.__getitem__, plane)), 'big')
    return whole.to_bytes(len(planes[0]) * 8, 'big')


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

    def has_needles(self):
        """Whether the car being driven shows its speed by a needle, and not digits."""
        return self.read(0x27fb, 'H') == 1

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
        """The part of drawing that the driving can tell: its copy of the state, and a random number (0x1e50)."""
        self._call(0x2013)

    def _tick(self):
        self._call(0x3b1f, True)

    def step(self, key, joystick):
        """Ticks until the driving takes a step, with a key as the BIOS gives it, or 0."""
        self.write(0x66e8, 'B', int(joystick))
        while self.read(0x929, 'B') != 3:
            self.key = key
            self._tick()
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
            self._call(0x2013)  # the drawing's copy, but not the drawing, which comes with the next step
            return
        at, form = NUMBERS[name]
        if name in PLACES:
            value += self.base
        elif name == 'limit':
            value *= 2
        elif name == 'noise':
            value = {v: k for k, v in NOISES.items()}[value]
        self.write(at, form, value)


class Screen(Original):
    """The driving with its picture and its sound. After each step the drawing goes round once."""

    LOOP = 0x1e22, 0x1e50  # the drawing's loop, but for its random number
    INSIDE = 0x1e4a, 0x1e50  # the part of it for the dashboard and the lever
    WRECK = 0x1ec0, 0x1ed4  # what follows a wreck: the windscreen breaking,
    CAR = 0x1ed4, 0x1eb7    # another car,
    OVER = 0x1ed4, 0x1ef9   # or Game Over
    ARRIVAL = 0x38eb, 0x3920  # where the last stage ends, up to its wait for a key
    SET_UP = 0x1dd0, 0x1e22

    def __init__(self, game, ega=False):
        super().__init__(game)
        self.card = Ega(self.uc) if ega else PlanesInMemory(self.uc)
        self.files = []
        self.rows = bytes(self.uc.mem_read(CODE * 16 + 0x528e, 2))  # where it keeps its buffers' rows
        self.lent, self.freed = {}, set()
        # C's own open, read, close, malloc and free, for the program's reading of its pictures.
        for at, stand_in in ((0xa776, self._open), (0xa93a, self._read_on), (0xa4f8, self._nothing),
                             (0xa730, self._malloc), (0xa722, self._free),
                             # Its waiting for a key.
                             (0x1f7b, self._nothing)):
            self._stand_in(at, stand_in)
        if not ega:
            self._stand_in(0x8c00, self.card.keep)
        for at, register in DIVISIONS.items():
            self.uc.hook_add(UC_HOOK_CODE, self._divide, register, begin=CODE * 16 + at, end=CODE * 16 + at)
        # Where a run ends: Unicorn doesn't always see one it has gone past before.
        self.end = END
        for at in {part[1] for part in (self.LOOP, self.WRECK, self.CAR, self.OVER, self.ARRIVAL, self.SET_UP)}:
            self.uc.hook_add(UC_HOOK_CODE, self._stop, begin=CODE * 16 + at, end=CODE * 16 + at)
        self.moments = []
        # Where another of a wreck's pictures is on the screen, or the first of an arrival's.
        for at in (0x3986, 0x39d9, 0x390f):
            self.uc.hook_add(UC_HOOK_CODE, lambda *_: self.moments.append(self.picture()),
                             begin=CODE * 16 + at, end=CODE * 16 + at)
        self.ready = False
        self.whole = {}  # each file of pictures, as it was read
        self.tone = Tone(self.uc)
        self.tones = []  # at each tick
        self.uc.mem_write(CODE * 16 + 0x3b18, struct.pack('<HH', TIMER, CODE))

    def _tick(self):
        super()._tick()
        self.tones.append(self.tone.now())

    def _wait(self):
        """A step's time without the driving, for the sound to come to its end."""
        for _ in range(8):
            self._call(TIMER, True)
            self.tones.append(self.tone.now())

    def _bios(self, uc, number, data):
        if number == 0x21 and uc.reg_read(x86.UC_X86_REG_AX) >> 8 in (0x25, 0x35):
            return  # DOS's setting and reading of interrupts, which are here already
        super()._bios(uc, number, data)

    def _stop(self, uc, address, size, _):
        if address == CODE * 16 + self.end:
            uc.emu_stop()

    @staticmethod
    def _divide(uc, address, size, register):
        """A division by 0, or whose answer is too big, gives 0xffff, by the program's handler for it (DS:0x1423).
        Unicorn can't go on after two of the interrupts it answers, so they're seen beforehand."""
        if uc.reg_read(x86.UC_X86_REG_DX) >= uc.reg_read(register):
            uc.reg_write(x86.UC_X86_REG_AX, 0xffff)
            uc.reg_write(x86.UC_X86_REG_IP, address - CODE * 16 + size)

    def _stand_in(self, at, what):
        def hook(uc, address, size, _):
            stack = uc.reg_read(x86.UC_X86_REG_SS) * 16 + uc.reg_read(x86.UC_X86_REG_SP)
            back, *given = struct.unpack('<5H', uc.mem_read(stack, 10))
            uc.reg_write(x86.UC_X86_REG_AX, what(*given) or 0)
            uc.reg_write(x86.UC_X86_REG_SP, uc.reg_read(x86.UC_X86_REG_SP) + 2)
            uc.reg_write(x86.UC_X86_REG_IP, back)
        self.uc.hook_add(UC_HOOK_CODE, hook, begin=CODE * 16 + at, end=CODE * 16 + at)

    def picture(self):
        """The screen, a byte a pixel, 0 to 15."""
        return join_planes(self.card.screen())

    def _nothing(self, *_):
        return 0

    def _malloc(self, size, *_):
        """Memory between the program's data and its stack, given back all at once when the last is freed."""
        at = NEAR_HEAP + sum(self.lent.values())
        self.lent[at] = size + 1 & ~1
        if at + size > 0xe800:
            raise SystemExit('no room for %d more bytes' % size)
        return at

    def _free(self, at, *_):
        self.freed.add(at)
        if self.freed >= set(self.lent):
            self.lent, self.freed = {}, set()

    def _open(self, name, *_):
        at = self.data + name
        text = bytes(self.uc.mem_read(at, 16)).split(b'\0')[0].decode('ascii')
        self.files.append(read_file(self.game, text))
        return len(self.files)

    def _read_on(self, file, to, size, *_):
        part = self.files[file - 1][:size]
        self.files[file - 1] = self.files[file - 1][size:]
        self.uc.mem_write(self.data + to, part)
        return len(part)

    def _run(self, start, end, given=()):
        """Runs from one address to another, on the program's own stack."""
        uc = self.uc
        for register in (x86.UC_X86_REG_DS, x86.UC_X86_REG_ES, x86.UC_X86_REG_SS):
            uc.reg_write(register, self.data >> 4)
        uc.reg_write(x86.UC_X86_REG_CS, CODE)
        stack = 0xfe00
        uc.reg_write(x86.UC_X86_REG_SP, stack)
        uc.mem_write(self.data + stack, struct.pack('<%dH' % (1 + len(given)), END, *given))
        self.end = end
        uc.emu_start(CODE * 16 + start, CODE * 16 + end, count=20000000)
        if uc.reg_read(x86.UC_X86_REG_IP) != end:
            raise SystemExit('the code at %x never came to %x, but to %x' % (start, end, uc.reg_read(x86.UC_X86_REG_IP)))

    def _pictures(self, name, where):
        """Reads a file of pictures by the program's own code (0x8a5b)."""
        self.uc.mem_write(self.data + 0xe800, name.encode('ascii') + b'\0')
        self._run(0x8a5b, END, (0xe800, 100))
        self.write(where, 'H', self.uc.reg_read(x86.UC_X86_REG_AX))
        self.write(where + 2, 'H', self.uc.reg_read(x86.UC_X86_REG_DX))

    def _mend(self, name, where):
        """A shape that isn't meant may have been drawn over the pictures, and the program reads each file only once."""
        at = self.read(where + 2, 'H') * 16 + self.read(where, 'H')
        if name in self.whole:
            self.uc.mem_write(at, self.whole[name])
        else:
            size, = struct.unpack('<I', self.uc.mem_read(at, 4))
            self.whole[name] = bytes(self.uc.mem_read(at, size))

    def start(self, car, stage, demonstration):
        # The memory for pictures is as it was at first, or they'd fill it.
        self.write(0x7b24, 'H', HEAP[0])
        self.write(0x7f18, 'H', HEAP[1])
        self.uc.mem_write(self.data + 0x7f1e, bytes(32))  # its list of what's lent (0xa383)
        self.uc.mem_write(CODE * 16 + 0x528e, self.rows)
        self.lent, self.freed = {}, set()
        for name, where in (('XROADA.PES', 0x7b1c), ('XROADB.PES', 0x7b20), ('XROADC.PES', 0x7b26),
                            (self.cars[car - 1] + '.PES', 0x7b32)):
            self._pictures(name, where)
            self._mend(name, where)
        self.write(0x790a, 'H', car - 1)
        self.ready = False
        super().start(car, stage, demonstration)
        # Its set-up keeps the timer interrupt's old address in the code (0x4918), to go on to; here that's nowhere.
        old_timer = bytes(self.uc.mem_read(CODE * 16 + 0x3b18, 4))
        self._run(*self.SET_UP)
        self.uc.mem_write(CODE * 16 + 0x3b18, old_timer)
        self.ready = True
        self._draw()

    def _draw(self):
        if self.ready:
            # The driving's steps come by the timer, while this goes round: the one that ends it nearly always
            # once the road has been looked at, and there's no more of that after it (0x1e69).
            if self.read(0x929, 'B') in (1, 3):
                super()._draw()
                self._run(*self.INSIDE)
            else:
                self._run(*self.LOOP)
        else:
            super()._draw()

    def wreck(self):
        """The windscreen breaks. Returns the picture at each moment of it."""
        self.moments = []
        self._run(*self.WRECK)
        self._wait()
        return self.moments

    def arrive(self):
        """The dealership, and the note there. Returns the picture of the first."""
        self.moments = []
        self._call(0x8a08)  # by 0x1e80
        self._run(*self.ARRIVAL)
        self._wait()
        return self.moments

    def next_car(self):
        """After that, another car, or Game Over."""
        if self.read(0x78e6, 'H') == 1:
            self._run(*self.OVER)
        else:
            self._run(*self.CAR)
            self._draw()


class Listener(Screen):
    """The driving with its sound, and of its picture only the radar detector, which beeps as it's drawn."""

    RADAR = 0x1e4a, 0x1e4d

    def __init__(self, game):
        super().__init__(game)
        at = CODE * 16 + self.RADAR[1]
        self.uc.hook_add(UC_HOOK_CODE, self._stop, begin=at, end=at)

    def _draw(self):
        Original._draw(self)
        if self.ready:
            self._run(*self.RADAR)
