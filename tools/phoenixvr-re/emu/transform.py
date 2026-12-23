# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Runs game.exe's intra frames' transform (0x464d70) on one block and
prints its output: the expected values of common.unit.fourxm's transform
case came from it.

    python3 -I emu/transform.py <64 coefficients, row order, comma-separated>
"""

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # game.py, beside this
import game as G  # noqa: E402

coefficients = [int(v) for v in sys.argv[1].split(',')]
a = G.malloc(256)
b = G.malloc(256)
G.mu.mem_write(a, struct.pack('<64i', *coefficients))
G.call(0x464d70, a, b)
print(list(struct.unpack('<64i', G.mu.mem_read(b, 256))))
