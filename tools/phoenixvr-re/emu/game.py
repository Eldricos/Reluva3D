# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""game.exe loaded into Unicorn, with malloc and free stood in for, and
call() to run one of its functions. The other scripts build on it.

SHMUMMY_GAME names the game's folder (game.exe in it); default 'game'.
"""

import os
import struct

from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_ESP, UC_X86_REG_EIP

GAME = os.environ.get('SHMUMMY_GAME', 'game')
EXE = open(os.path.join(GAME, 'game.exe'), 'rb').read()

mu = Uc(UC_ARCH_X86, UC_MODE_32)
# The image: its sections' file offsets are their addresses less 0x400000.
mu.mem_map(0x400000, 0x600000)
mu.mem_write(0x400000, EXE[:0x8c000])
HEAP = 0x30000000
mu.mem_map(HEAP, 0x4000000)
STACK = 0x0f000000
mu.mem_map(STACK - 0x100000, 0x200000)
END = 0x0e000000  # a return address that stops the run
mu.mem_map(END, 0x1000)
STUB = 0x0d000000  # imports land here
mu.mem_map(STUB, 0x1000)
mu.mem_write(STUB, b'\xc3')
_heap = [HEAP]


def malloc(n):
    """n bytes from a heap that is never freed."""
    p = _heap[0]
    _heap[0] += (n + 15) & ~15
    return p


def _thunks(uc, addr, size, data):
    # 0x45fa16 jumps to operator new, 0x45f5a0 calls free: both cdecl.
    esp = uc.reg_read(UC_X86_REG_ESP)
    ret, arg = struct.unpack('<II', uc.mem_read(esp, 8))
    if addr == 0x45fa16:
        uc.reg_write(UC_X86_REG_EAX, malloc(arg))
    uc.reg_write(UC_X86_REG_ESP, esp + 4)
    uc.reg_write(UC_X86_REG_EIP, ret)


def _malloc_import(uc, addr, size, data):
    esp = uc.reg_read(UC_X86_REG_ESP)
    uc.reg_write(UC_X86_REG_EAX, malloc(struct.unpack('<I', uc.mem_read(esp + 4, 4))[0]))


mu.hook_add(UC_HOOK_CODE, _thunks, begin=0x45f5a0, end=0x45f5a0)
mu.hook_add(UC_HOOK_CODE, _thunks, begin=0x45fa16, end=0x45fa16)
mu.mem_write(0x977914, struct.pack('<I', STUB))  # msvcrt's malloc, called through the import table
mu.hook_add(UC_HOOK_CODE, _malloc_import, begin=STUB, end=STUB)


def call(fn, *args, ecx=0):
    """Runs the function at fn with these stack arguments (and this ecx)."""
    esp = STACK - 4 * (len(args) + 1)
    mu.mem_write(esp, struct.pack('<%dI' % (len(args) + 1), END, *args))
    mu.reg_write(UC_X86_REG_ESP, esp)
    from unicorn.x86_const import UC_X86_REG_ECX
    mu.reg_write(UC_X86_REG_ECX, ecx)
    mu.emu_start(fn, END)


def chunks(path):
    """A .4xm's frames: for each LIST FRAM, its chunks as (tag, data)."""
    d = open(path, 'rb').read()
    frames = []

    def walk(o, end, in_frame):
        while o + 8 <= end:
            tag = d[o:o + 4]
            size = struct.unpack_from('<I', d, o + 4)[0]
            if tag == b'LIST' and d[o + 8:o + 12] == b'FRAM':
                frames.append([])
                walk(o + 12, o + 8 + size, True)
            elif tag in (b'LIST', b'RIFF'):
                walk(o + 12, o + 8 + size, False)
            elif in_frame:
                frames[-1].append((tag, d[o + 8:o + 8 + size]))
            o += 8 + size + (size & 1)

    walk(0, len(d), False)
    return d, frames
