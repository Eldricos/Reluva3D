#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""The game's programs without their EXEPACK packing, by what the unpacking
code at each one's entry does (EGACLUE.EXE as sold, 11da:0010).

    python3 -I unpack.py OUT PROGRAM...

writes each program's image, as DOS would have it in memory at segment 0,
to OUT/<name>.img, and prints where it starts and how much was relocated.
"""

import collections
import os
import struct
import sys

Program = collections.namedtuple("Program", "image relocations cs ip ss sp")


def unpack(path):
    """The Program in the file at `path`: its image, the places in it holding
    a segment, and its first registers, all from segment 0."""
    with open(path, "rb") as f:
        data = f.read()
    header = struct.unpack_from("<14H", data)
    if header[0] != 0x5A4D:
        raise ValueError("%s: isn't a DOS program" % path)
    image = data[header[4] * 16 : header[2] * 512 - (-header[1] % 512)]
    stub = header[11] * 16
    ip, cs, _, stub_size, sp, ss, paragraphs, signature = struct.unpack_from("<8H", image, stub)
    if signature != 0x4252:  # "RB"
        raise ValueError("%s: isn't packed" % path)

    # Read and written from the end down, in one buffer: 0xb0 fills with a
    # byte, 0xb2 copies, and 1 more in either marks the last.
    out = bytearray(max(paragraphs * 16, stub))
    out[:stub] = image[:stub]
    src, dst = stub, paragraphs * 16
    for _ in range(16):
        if out[src - 1] == 0xFF:
            src -= 1
    while True:
        op = out[src - 1]
        count = out[src - 2] << 8 | out[src - 3]
        src -= 3
        if op & 0xFE == 0xB0:
            src -= 1
            out[dst - count : dst] = bytes([out[src]]) * count
            dst -= count
        elif op & 0xFE == 0xB2:
            for _ in range(count):
                src -= 1
                dst -= 1
                out[dst] = out[src]
        else:
            raise ValueError("%s: bad packing at %#x" % (path, src))
        if op & 1:
            break

    # The relocations follow the unpacking code: for each 64 KB, how many,
    # then their offsets.
    relocations = []
    at = stub + 0x112
    for section in range(16):
        (count,) = struct.unpack_from("<H", image, at)
        offsets = struct.unpack_from("<%dH" % count, image, at + 2)
        relocations += [section * 0x10000 + o for o in offsets]
        at += 2 + count * 2
    if at != stub + stub_size:
        raise ValueError("%s: %d bytes left after its relocations" % (path, stub + stub_size - at))
    return Program(bytes(out[: paragraphs * 16]), sorted(relocations), cs, ip, ss, sp)


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    for path in sys.argv[2:]:
        p = unpack(path)
        name = os.path.basename(path)
        with open(os.path.join(sys.argv[1], name + ".img"), "wb") as f:
            f.write(p.image)
        print(
            "%s: %d bytes, %d relocations, starts at %04x:%04x, stack %04x:%04x"
            % (name, len(p.image), len(p.relocations), p.cs, p.ip, p.ss, p.sp)
        )


if __name__ == "__main__":
    main()
