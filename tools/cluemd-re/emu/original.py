#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""EGACLUE.EXE's own functions, called one at a time in Unicorn, for comparing
Reluva's with. No DOS, BIOS or screen is there, so only functions that need
none of them can be called.

    from original import Original
    game = Original("EGACLUE.EXE")
    game.call(0x0e31, 0x0023, 1234)
"""

import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "py"))
import unicorn
from unicorn import x86_const as x86
from unpack import unpack

LOADED = 0x1000  # the segment the program is put at
DATA = 0x17F4  # its data segment, from its first
STACK = 0x9000
RETURN = 0x8000  # the segment calls return to: nothing is there


class Original:
    def __init__(self, path):
        program = unpack(path)
        image = bytearray(program.image)
        for r in program.relocations:
            (segment,) = struct.unpack_from("<H", image, r)
            struct.pack_into("<H", image, r, segment + LOADED & 0xFFFF)
        self.uc = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_16)
        self.uc.mem_map(0, 0x110000)
        self.uc.mem_write(LOADED * 16, bytes(image))

    def call(self, segment, offset, *words, count=2000000):
        """Calls a far function with 16-bit arguments; what it leaves in AX."""
        stack = struct.pack("<HH", 0, RETURN) + struct.pack("<%dH" % len(words), *words)
        sp = 0xF000 - len(stack)
        self.uc.mem_write(STACK * 16 + sp, stack)
        for register, value in (
            (x86.UC_X86_REG_SS, STACK),
            (x86.UC_X86_REG_SP, sp),
            (x86.UC_X86_REG_DS, LOADED + DATA),
            (x86.UC_X86_REG_ES, LOADED + DATA),
            (x86.UC_X86_REG_CS, LOADED + segment),
        ):
            self.uc.reg_write(register, value)
        self.uc.emu_start((LOADED + segment) * 16 + offset, RETURN * 16, count=count)
        if self.uc.reg_read(x86.UC_X86_REG_CS) != RETURN:
            raise RuntimeError("%04x:%04x didn't return" % (segment, offset))
        return self.uc.reg_read(x86.UC_X86_REG_AX)

    def read(self, offset, size):
        """Bytes of its data segment."""
        return bytes(self.uc.mem_read((LOADED + DATA) * 16 + offset, size))

    def write(self, offset, data):
        self.uc.mem_write((LOADED + DATA) * 16 + offset, data)
