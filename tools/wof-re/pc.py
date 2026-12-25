# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Runs MENU.EXE on a stand-in for a PC: a processor emulator (Unicorn)
with just enough DOS, BIOS, CGA, timer and speaker for it.

    python3 -I tools/wof-re/pc.py <out folder> <keys> <seconds>
        [--shots <seconds>] [--gap <seconds>] [--clock <hour:minute>]
        [--speed <instructions a second>] [--font <ttf file>]

<keys>  +SPC,F5,A,-,...  each typed once the game has waited --gap for it;
                         - is nothing typed, for another --gap;
                         !END comes --gap after the last, waited for or not
        3.5:F1,9:RET     each typed at its time
Letters and digits are themselves; the rest are named in KEYS.

The game is run on a copy of its files, in <out folder>/files, as it
writes to them. Beside that go a picture every --shots seconds, log.txt
(files, keys, modes), sound.txt (what the speaker was told, and when) and
screen.bin and data.bin (its screen's and its data segment's memory at the
end). Its letters come from the PC's own ROM, which isn't part of the
game: here they're drawn from --font, so text never matches the original.
"""

import argparse
import collections
import os
import shutil
import struct
import sys

from PIL import Image, ImageDraw, ImageFont
from unicorn import (Uc, UcError, UC_ARCH_X86, UC_HOOK_INSN, UC_HOOK_INTR, UC_MODE_16)
from unicorn.x86_const import (
    UC_X86_INS_IN, UC_X86_INS_OUT, UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CS, UC_X86_REG_CX, UC_X86_REG_DS,
    UC_X86_REG_DX, UC_X86_REG_EFLAGS, UC_X86_REG_ES, UC_X86_REG_IP, UC_X86_REG_SP, UC_X86_REG_SS)

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from program import GAME, Program  # noqa: E402

# A character, and the scan code DOS gives after a 0 for a key without one.
KEYS = {'F1': (0, 0x3b), 'F2': (0, 0x3c), 'F3': (0, 0x3d), 'F5': (0, 0x3f), 'UP': (0, 0x48), 'LEFT': (0, 0x4b),
        'DOWN': (0, 0x50), 'END': (0, 0x4f), 'DEL': (0, 0x53), 'RET': (13, 0), 'SPC': (32, 0), 'BS': (8, 0)}
AX, BX, CX, DX = UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CX, UC_X86_REG_DX
CARRY, ZERO, INTERRUPTS = 0x001, 0x040, 0x200
PSP = 0x1000
LOAD = PSP + 0x10
DATA = LOAD + 0x1ef3
SCREEN = 0xb8000
TICKS = 0x46c
FONT = 0xffa6e
# Every interrupt starts at a return of its own here, so one the program takes over can be told.
STUBS = 0xe000
TIMER = 1193182
# The CGA's palette 0, bright, on black: the one the game sets (0x13c9).
COLOURS = [(0, 0, 0), (85, 255, 85), (255, 85, 85), (255, 255, 85)]


class Pc:
    """The machine, and the program in it."""

    def __init__(self, out, options):
        self.files = os.path.join(out, 'files')
        shutil.rmtree(self.files, ignore_errors=True)
        shutil.copytree(GAME, self.files)
        self.out = out
        self.hour, self.minute = map(int, options.clock.split(':'))
        self.log = open(os.path.join(out, 'log.txt'), 'w', encoding='utf-8')
        self.sound = open(os.path.join(out, 'sound.txt'), 'w', encoding='utf-8')
        self.time = 0.0
        self.keys = collections.deque()
        self.scan_next = False   # the 0 of a key without a character has been read
        self.polls = 0           # times in a row the program found no key
        self.polled = False
        self.ended = None
        self.mode = 3
        self.handles = {}
        self.port61 = 0
        self.timer_bytes = []
        self.speaker_bytes = []
        self.divisor = 0         # 0 is the timer's slowest, 18.2 a second
        self.retrace = 0
        self._load(Program(), options.font)

    def _load(self, program, font):
        uc = self.uc = Uc(UC_ARCH_X86, UC_MODE_16)
        uc.mem_map(0, 0x110000)
        image = program.image
        for at in program.relocations:
            struct.pack_into('<H', image, at, (struct.unpack_from('<H', image, at)[0] + LOAD) & 0xffff)
        uc.mem_write(LOAD * 16, bytes(image))
        psp = bytearray(256)
        struct.pack_into('<H', psp, 2, 0xa000)      # where memory ends
        struct.pack_into('<H', psp, 0x2c, 0x0f00)   # the environment
        psp[0x81] = 13                              # no command line
        uc.mem_write(PSP * 16, bytes(psp))
        uc.mem_write(0xf000, b'PATH=\0\0\x01\0A:\\MENU.EXE\0')
        for n in range(256):
            uc.mem_write(n * 4, struct.pack('<HH', n * 4, STUBS))
            uc.mem_write(STUBS * 16 + n * 4, b'\xcf')
        self._letters(font)
        for register, value in ((UC_X86_REG_DS, PSP), (UC_X86_REG_ES, PSP), (UC_X86_REG_SS, program.ss + LOAD),
                                (UC_X86_REG_SP, program.sp), (UC_X86_REG_CS, program.cs + LOAD),
                                (UC_X86_REG_IP, program.ip)):
            uc.reg_write(register, value)
        uc.hook_add(UC_HOOK_INTR, lambda uc, n, _: self.interrupt(n))
        uc.hook_add(UC_HOOK_INSN, lambda uc, port, size, _: self.port_in(port), None, 1, 0, UC_X86_INS_IN)
        uc.hook_add(UC_HOOK_INSN, lambda uc, port, size, v, _: self.port_out(port, v), None, 1, 0, UC_X86_INS_OUT)

    def _letters(self, font):
        face = ImageFont.truetype(font, 9)
        for c in range(33, 127):
            cell = Image.new('L', (8, 8))
            ImageDraw.Draw(cell).text((1, -2), chr(c), font=face, fill=255)
            rows = bytes(sum(1 << (7 - x) for x in range(8) if cell.getpixel((x, y)) > 110) for y in range(8))
            self.uc.mem_write(FONT + c * 8, rows)

    def note(self, text):
        self.log.write(f'{self.time:.2f} {text}\n')

    def get(self, register):
        return self.uc.reg_read(register)

    def set(self, register, value):
        self.uc.reg_write(register, value & 0xffff)

    def flag(self, bit, on):
        flags = self.get(UC_X86_REG_EFLAGS)
        self.uc.reg_write(UC_X86_REG_EFLAGS, flags | bit if on else flags & ~bit)

    def vector(self, n):
        """Where interrupt n goes, as (offset, segment)."""
        return struct.unpack('<HH', self.uc.mem_read(n * 4, 4))

    def interrupt(self, n):
        if n == 0x10:
            self.bios_video()
        elif n == 0x21:
            self.dos()
        elif self.vector(n)[1] != STUBS:
            self.enter(n)

    def enter(self, n):
        """Goes to the program's own handler for interrupt n."""
        offset, segment = self.vector(n)
        sp = (self.get(UC_X86_REG_SP) - 6) & 0xffff
        frame = struct.pack('<HHH', self.get(UC_X86_REG_IP), self.get(UC_X86_REG_CS),
                            self.get(UC_X86_REG_EFLAGS) & 0xffff)
        self.uc.mem_write(self.get(UC_X86_REG_SS) * 16 + sp, frame)
        self.set(UC_X86_REG_SP, sp)
        self.set(UC_X86_REG_CS, segment)
        self.set(UC_X86_REG_IP, offset)

    def bios_video(self):
        function, al = self.get(AX) >> 8, self.get(AX) & 0xff
        if function == 0:
            self.mode = al
            self.uc.mem_write(SCREEN, bytes(0x4000))
            self.note(f'mode {al}')
        elif function == 0x0b:
            self.note(f'palette {self.get(BX) >> 8} {self.get(BX) & 0xff}')
        elif function == 0x0f:
            self.set(AX, (40 if self.mode == 4 else 80) << 8 | self.mode)
            self.set(BX, self.get(BX) & 0xff)

    def key(self):
        """The next byte DOS would read from the keyboard."""
        character, scan = self.keys[0]
        if character or self.scan_next:
            self.keys.popleft()
            self.scan_next = False
            return character or scan
        self.scan_next = True
        return 0

    def dos(self):
        function, al = self.get(AX) >> 8, self.get(AX) & 0xff
        bx, cx, dx, ds = self.get(BX), self.get(CX), self.get(DX), self.get(UC_X86_REG_DS)
        self.flag(CARRY, False)
        if function == 0x06:
            self.flag(ZERO, not self.keys)
            if self.keys:
                self.polls = 0
                self.set(AX, 0x600 | self.key())
                return
            self.set(AX, 0x600)
            self.polled = True
            self.polls += 1
            # Only waiting for a key: the rest of this tick would do the same.
            if self.polls > 40:
                self.polls = 0
                self.uc.emu_stop()
        elif function == 0x25:
            self.uc.mem_write(al * 4, struct.pack('<HH', dx, ds))
        elif function == 0x35:
            offset, segment = self.vector(al)
            self.set(BX, offset)
            self.set(UC_X86_REG_ES, segment)
        elif function == 0x2c:
            self.set(CX, self.hour << 8 | self.minute)
            self.set(DX, int(self.time) % 60 << 8 | int(self.time * 100) % 100)
        elif function == 0x30:
            self.set(AX, 0x1e03)   # DOS 3.30
        elif function == 0x44:
            self.set(DX, 0x80d3 if bx < 5 else 0)   # the first five handles are devices
        elif function in (0x3c, 0x3d):
            self.open(function == 0x3c, ds * 16 + dx)
        elif function == 0x3e:
            if bx in self.handles:
                self.handles.pop(bx).close()
        elif function == 0x3f:
            data = self.handles[bx].read(cx) if bx in self.handles else b''
            self.uc.mem_write(ds * 16 + dx, data)
            self.set(AX, len(data))
        elif function == 0x40:
            data = bytes(self.uc.mem_read(ds * 16 + dx, cx))
            if bx in self.handles:
                self.note(f'write {os.path.basename(self.handles[bx].name)} at {self.handles[bx].tell()}, {cx}')
                self.handles[bx].write(data)
            self.set(AX, cx)
        elif function == 0x42:
            offset, = struct.unpack('<i', struct.pack('<HH', dx, cx))
            place = self.handles[bx].seek(offset, al)
            self.set(AX, place)
            self.set(DX, place >> 16)
        elif function == 0x4c:
            self.ended = f'left with {al}'
            self.uc.emu_stop()

    def open(self, make, at):
        name = bytes(self.uc.mem_read(at, 80)).split(b'\0')[0].decode('latin1')
        found = next((f for f in os.listdir(self.files) if f.lower() == name.lower()), None)
        self.note(f'{"make" if make else "open"} {name}{"" if found or make else ": not there"}')
        if not found and not make:
            self.set(AX, 2)
            self.flag(CARRY, True)
            return
        handle = 5 + max((h - 4 for h in self.handles), default=0)
        self.handles[handle] = open(os.path.join(self.files, found or name), 'w+b' if make else 'r+b')
        self.set(AX, handle)

    def port_in(self, port):
        if port == 0x3da:
            self.retrace ^= 9   # in and out of the retrace, for code that waits for one
            return self.retrace
        return self.port61 if port == 0x61 else 0xff

    def port_out(self, port, value):
        if port == 0x61:
            if (value ^ self.port61) & 3:
                self.sound.write(f'{self.time:.3f} {"on" if value & 3 == 3 else "off"}\n')
            self.port61 = value
        elif port == 0x43:
            self.timer_bytes, self.speaker_bytes = [], []
        elif port == 0x42:
            self.speaker_bytes.append(value)
            if len(self.speaker_bytes) == 2:
                self.sound.write(f'{self.time:.3f} divisor {self.speaker_bytes[0] | self.speaker_bytes[1] << 8}\n')
                self.speaker_bytes = []
        elif port == 0x40:
            self.timer_bytes.append(value)
            if len(self.timer_bytes) == 2:
                self.divisor = self.timer_bytes[0] | self.timer_bytes[1] << 8
                self.timer_bytes = []

    def tick(self, instructions):
        """Runs up to one timer interrupt, and gives it to the program."""
        length = (self.divisor or 65536) / TIMER
        self.polled = False
        self.polls = 0
        self.uc.emu_start(self.get(UC_X86_REG_CS) * 16 + self.get(UC_X86_REG_IP), 0xffff0,
                          count=int(instructions * length))
        self.time += length
        ticks, = struct.unpack('<I', self.uc.mem_read(TICKS, 4))
        self.uc.mem_write(TICKS, struct.pack('<I', ticks + 1 & 0xffffffff))
        if self.vector(0x1c)[1] != STUBS and self.get(UC_X86_REG_EFLAGS) & INTERRUPTS:
            self.enter(0x1c)
        return length

    def picture(self, name):
        if self.mode != 4:
            return
        memory = self.uc.mem_read(SCREEN, 0x4000)
        image = Image.new('RGB', (320, 200))
        image.putdata([COLOURS[memory[(y & 1) * 0x2000 + (y >> 1) * 80 + (x >> 2)] >> (6 - 2 * (x & 3)) & 3]
                       for y in range(200) for x in range(320)])
        image.save(os.path.join(self.out, name))

    def close(self):
        self.picture('last.png')
        for name, at, size in (('screen.bin', SCREEN, 0x4000), ('data.bin', DATA * 16, 0x10000)):
            open(os.path.join(self.out, name), 'wb').write(bytes(self.uc.mem_read(at, size)))
        for file in [self.log, self.sound, *self.handles.values()]:
            file.close()


def code(key):
    return KEYS[key] if key in KEYS else (ord(key), 0)


def main(make=Pc, description=__doc__, **defaults):
    """Runs the program on `make`'s machine, with what the command line says."""
    parser = argparse.ArgumentParser(description=description, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('out')
    parser.add_argument('keys')
    parser.add_argument('seconds', type=float)
    parser.add_argument('--shots', type=float, default=1)
    parser.add_argument('--gap', type=float, default=0.4)
    parser.add_argument('--clock', default='12:34')
    # About what the 4.77 MHz 8088 of the first PCs runs.
    parser.add_argument('--speed', type=int, default=330000)
    parser.add_argument('--font', default='/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf')
    parser.set_defaults(**defaults)
    options = parser.parse_args()
    os.makedirs(options.out, exist_ok=True)

    turns = collections.deque(options.keys[1:].split(',') if options.keys[:1] == '+' else [])
    timed = [] if turns else [k.split(':') for k in options.keys.split(',') if k]
    timed = collections.deque((float(at), key) for at, key in timed)
    pc = make(options.out, options)
    waited, since, shots = 0.0, 0.0, 0
    while pc.time < options.seconds and not pc.ended:
        typed = None
        if timed and timed[0][0] <= pc.time:
            typed = timed.popleft()[1]
        elif turns and (since if turns[0].startswith('!') else waited) > options.gap and not pc.keys:
            typed = turns.popleft().lstrip('!')
            waited = since = 0.0
        if typed and typed != '-':
            pc.keys.append(code(typed))
            pc.note(f'key {typed}')
        try:
            length = pc.tick(options.speed)
        except UcError as error:
            pc.ended = f'{error} at {pc.get(UC_X86_REG_CS) - LOAD:x}:{pc.get(UC_X86_REG_IP):04x}'
            break
        waited = waited + length if pc.polled else 0.0
        since += length
        if pc.time >= shots * options.shots:
            pc.picture(f'{shots:04d}.png')
            shots += 1
    pc.close()
    print(f'{pc.ended or "stopped"} at {pc.time:.1f} seconds; {len(turns) + len(timed)} keys not typed')


if __name__ == '__main__':
    main()
