# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""What TDEGA.EXE has the PC's speaker do: Tone tells it from the ports an
emulated program writes, and Speaker runs the program's timer interrupt alone,
tick by tick, with its sound routines called in between."""

import struct

from unicorn import UC_ARCH_X86, UC_HOOK_INSN, UC_MODE_16, Uc
from unicorn import x86_const as x86

TIMER = 0x6a1f  # the interrupt, which plays the notes
TUNES = 3000  # bytes enough for all of them


class Tone:
    """The speaker's note, by the timer chip's divisor, or None while it's off."""

    def __init__(self, uc):
        self.divisor = 0
        self.low = None  # of the next divisor, whose bytes come one after the other
        self.on = False
        uc.hook_add(UC_HOOK_INSN, self._out, None, 1, 0, x86.UC_X86_INS_OUT)

    def _out(self, uc, port, size, value, _):
        value &= 0xff
        if port == 0x42 and self.low is None:
            self.low = value
        elif port == 0x42:
            self.divisor = self.low | value << 8
            self.low = None
        elif port == 0x43:
            self.low = None
        elif port == 0x61:
            self.on = value & 3 == 3

    def now(self):
        """The divisor, or None."""
        return self.divisor if self.on else None


class Speaker:
    """The program's sound by itself. `image` is the program in memory, from `code`, a segment."""

    END = 0x500, 0  # where what's run returns to: an offset and a segment outside the program

    def __init__(self, image, code, data):
        self.code, self.data = code, data
        self.clock = 0
        self.tones = []  # (tick, the note), where that changes
        uc = self.uc = Uc(UC_ARCH_X86, UC_MODE_16)
        uc.mem_map(0, 0x100000)
        uc.mem_write(code * 16, image)
        self.tone = Tone(uc)

    def _run(self, start, stack):
        uc = self.uc
        for register, value in ((x86.UC_X86_REG_CS, self.code), (x86.UC_X86_REG_DS, self.data >> 4),
                                (x86.UC_X86_REG_SS, 0x9000), (x86.UC_X86_REG_SP, 0xf000)):
            uc.reg_write(register, value)
        uc.mem_write(0x9f000, struct.pack('<%dH' % len(stack), *stack))
        offset, segment = self.END
        near = self.code * 16 + offset
        uc.emu_start(self.code * 16 + start, segment * 16 + offset if start == TIMER else near, count=100000)

    def go_to(self, tick):
        """Lets time pass."""
        while self.clock < tick:
            self.clock += 1
            self._run(TIMER, [*self.END, 2])
            if self.tone.now() != (self.tones[-1][1] if self.tones else None):
                self.tones.append((self.clock, self.tone.now()))

    def call(self, routine, *given):
        """One of the program's routines."""
        self._run(routine, [self.END[0], *given])

    def play(self, tune, offset, segment):
        """0x8a3e, with the tune's bytes."""
        self.uc.mem_write(segment * 16 + offset, tune)
        self.call(0x8a3e, offset, segment)

    def pause(self, is_paused):
        """What the program's own pauses do."""
        self.uc.mem_write(self.data + 0x6424, bytes([is_paused]))
