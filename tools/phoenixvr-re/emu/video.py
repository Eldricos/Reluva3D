# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Every frame of a .4xm as game.exe's own decoders show it: ifrm through
0x461d40, pfrm (and whole cfrm) through 0x461e40 and the predicted frames'
code, copied from 0x48637c and patched as 0x4612b0 does. Writes the frames'
5-6-5 pixels one after another, as `reluva-tool phoenixvr 4xm-decode
<file> <out.raw>` does, to compare.

    python3 -I emu/video.py <movie.4xm> <out.raw>
"""

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # game.py, beside this
import game as G  # noqa: E402

data, frames = G.chunks(sys.argv[1])
vtrk = data.find(b'vtrk')
W, H = struct.unpack_from('<II', data, vtrk + 8 + 28)

# The predicted frames' code, patched for this size (0x461397..0x4615a9).
BLOB = 0x20000000
G.mu.mem_map(BLOB, 0x10000)
blob = bytearray(G.EXE[0x8637c:0x8637c + 0x2cd0]) + bytes(16)
table_at = BLOB + 0x1000
G.mu.mem_write(BLOB, bytes(blob))
# The move table, by the game's own code (0x461406..0x4614ba), _ftol as
# an SSE3 truncation.
FTOL = G.STUB + 0x100
G.mu.mem_write(FTOL, bytes.fromhex('83ec08dd0c248b04248b54240483c408c3'))
G.mu.mem_write(0x45fa10, b'\xe9' + struct.pack('<i', FTOL - 0x45fa15))
track = G.malloc(0x100)
G.mu.mem_write(track + 0x34, struct.pack('<II', W, H))
esp = G.STACK - 0x8000
G.mu.mem_write(esp + 0x14, struct.pack('<I', BLOB))
from unicorn.x86_const import UC_X86_REG_ESP, UC_X86_REG_EBX, UC_X86_REG_EBP
G.mu.reg_write(UC_X86_REG_ESP, esp)
G.mu.reg_write(UC_X86_REG_EBX, track)
G.mu.reg_write(UC_X86_REG_EBP, 0)
G.mu.emu_start(0x461406, 0x4614ba)
blob[:0x400] = G.mu.mem_read(BLOB, 0x400)
for e in range(0x28b0):
    a = 0x420 + e
    v = struct.unpack_from('<I', blob, a)[0]
    if v == 0x12345678:
        v = H
    if v & 0xffff0000 == 0xabcd0000:
        v = BLOB + (v & 0xffff)
    for c in range(0, 16, 4):
        for m in range(1, 8):
            if v == (0x11111111 * m + c) & 0xffffffff:
                v = c + 2 * m * W
    struct.pack_into('<I', blob, a, v)
G.mu.mem_write(BLOB, bytes(blob))

# The track's state: the code's entry, its copy, the two frames.
ctx = G.malloc(0x20)
fb = G.malloc(W * H * 4)
G.mu.mem_write(track + 0x5c, struct.pack('<I', ctx))
G.mu.mem_write(ctx, struct.pack('<IIIIIII', BLOB + 0x420, 0, BLOB, fb, fb, fb + W * H * 2, 0))
mark = G._heap[0]


def run(fn, body):
    p = G.malloc(len(body) + 64)
    G.mu.mem_write(p, body)
    G.call(fn, p, track)
    G._heap[0] = mark


pieces = {}
with open(sys.argv[2], 'wb') as out:
    for index, chunk_list in enumerate(frames):
        for tag, body in chunk_list:
            if tag == b'ifrm':
                run(0x461d40, body[4:])
            elif tag == b'pfrm':
                run(0x461e40, body[4:])
            elif tag == b'cfrm':
                frame = struct.unpack_from('<I', body, 4)[0]
                pieces.setdefault(frame, bytearray()).extend(body[12:])
                if frame == index:
                    run(0x461e40, bytes(pieces.pop(frame)))
        shown = struct.unpack('<I', G.mu.mem_read(ctx + 0x10, 4))[0]
        out.write(bytes(G.mu.mem_read(shown, W * H * 2)))
