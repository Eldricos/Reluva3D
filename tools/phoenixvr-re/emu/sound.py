# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""A .4xm's sound as game.exe's own ADPCM code makes it: the table from
0x463040, each channel through 0x462fb0. Writes 16-bit samples
(interleaved if stereo), as the data of `reluva-tool phoenixvr 4xm-sound`'s
WAV after its 44-byte header.

    python3 -I emu/sound.py <movie.4xm> <out.pcm>
"""

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # game.py, beside this
import game as G  # noqa: E402

data, frames = G.chunks(sys.argv[1])
strk = data.find(b'strk')
channels = struct.unpack_from('<I', data, strk + 8 + 28)[0]
obj = G.malloc(0x100)
state = obj + 0x40
G.mu.mem_write(obj + 0x1c, struct.pack('<I', state))
G.call(0x463040, obj)
table = struct.unpack('<I', G.mu.mem_read(state + 0xc, 4))[0]
src = G.malloc(0x100000)
buf = G.malloc(0x100000)
with open(sys.argv[2], 'wb') as out:
    for chunk_list in frames:
        for tag, body in chunk_list:
            if tag != b'snd_':
                continue
            size = struct.unpack_from('<I', body, 4)[0]
            d = body[8:]
            G.mu.mem_write(src, d + bytes(16))
            if channels == 1:
                n = size // 2
                G.mu.mem_write(state, d[0:2])
                G.mu.mem_write(state + 4, struct.pack('<i', struct.unpack_from('<h', d, 2)[0]))
                G.call(0x462fb0, src + 4, state, state + 4, buf, n, table)
                out.write(bytes(G.mu.mem_read(buf, n * 2)))
                continue
            n = size // 4
            G.mu.mem_write(state, d[0:4])
            G.mu.mem_write(state + 4, struct.pack('<ii', *struct.unpack_from('<hh', d, 4)))
            G.call(0x462fb0, src + 8, state, state + 4, buf, n, table)
            right = src + 8 + (((n + 7) >> 1) & ~3)
            G.call(0x462fb0, right, state + 2, state + 8, buf + 0x80000, n, table)
            left = struct.unpack('<%dh' % n, G.mu.mem_read(buf, n * 2))
            rights = struct.unpack('<%dh' % n, G.mu.mem_read(buf + 0x80000, n * 2))
            out.write(struct.pack('<%dh' % (2 * n), *[v for pair in zip(left, rights) for v in pair]))
