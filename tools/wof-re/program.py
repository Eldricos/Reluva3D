# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""MENU.EXE from WOF_GAME's folder, unpacked: what the other tools work on.

    python3 -I tools/wof-re/program.py <image file>

saves the unpacked image. Its first segment's offsets are the addresses
the docs give, and its data segment (loaded at 0x97ae) is at 0x1ef30.
Nothing of the game belongs in the repository.
"""

import os
import struct
import sys

GAME = os.environ.get('WOF_GAME', 'game')


def game_file(name):
    """The path of one of the game's files, in any case."""
    for found in os.listdir(GAME):
        if found.lower() == name.lower():
            return os.path.join(GAME, found)
    raise SystemExit(f'{name} is not in {GAME}: set WOF_GAME to the game\'s folder')


class Program:
    """The unpacked image, the places in it that hold segments, and where it starts."""

    def __init__(self):
        exe = open(game_file('MENU.EXE'), 'rb').read()
        head = struct.unpack('<14H', exe[:28])
        packed = exe[head[4] * 16:]
        stub = head[11] * 16
        # The unpacker's own table, at its segment's start: the real entry and
        # stack, its own size, and the unpacked size in paragraphs.
        self.ip, self.cs, _, _, self.sp, self.ss, paragraphs = struct.unpack_from('<7H', packed, stub)
        self.image = self._unpack(packed, stub, paragraphs * 16)
        self.relocations = self._relocations(packed, stub)

    @staticmethod
    def _unpack(packed, stub, size):
        # Packed from the end down: each block's command byte is last, its
        # length before that, then what it repeats or copies.
        out = bytearray(size)
        out[:stub] = packed[:stub]
        src, dst = stub, size
        while packed[src - 1] == 0xff:
            src -= 1
        while True:
            command = packed[src - 1]
            count = packed[src - 2] << 8 | packed[src - 3]
            src -= 3
            if command & 0xfe == 0xb0:
                src -= 1
                out[dst - count:dst] = packed[src:src + 1] * count
            elif command & 0xfe == 0xb2:
                src -= count
                out[dst - count:dst] = packed[src:src + count]
            else:
                raise SystemExit(f'not EXEPACK: command {command:#x}')
            dst -= count
            if command & 1:
                return out

    @staticmethod
    def _relocations(packed, stub):
        # Sixteen lists, one for each 64 KB, after the unpacker's one message.
        message = b'Packed file is corrupt'
        at = packed.index(message, stub) + len(message)
        found = []
        for part in range(16):
            count, = struct.unpack_from('<H', packed, at)
            found += [part * 0x10000 + o for o in struct.unpack_from(f'<{count}H', packed, at + 2)]
            at += 2 + count * 2
        return found


if __name__ == '__main__':
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    program = Program()
    open(sys.argv[1], 'wb').write(program.image)
    print(f'{len(program.image):#x} bytes, {len(program.relocations)} relocations, '
          f'starts at {program.cs:x}:{program.ip:x}, stack {program.ss:x}:{program.sp:x}')
