#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors
"""List the ISO 9660 and Joliet trees of a disc image of 2048-byte sectors.

    python3 -I iso_list.py IMAGE [--sector-size 2048] [--data-offset 0]

An .iso, or an .mdf whose .mds gives one Mode 1 track of 2048-byte
sectors from byte 0 (mds_dump.py says), as both of James Bond 007:
Nightfire's discs are. Other sector sizes are read by giving the size and
where each sector's 2048 bytes of data start (2352 and 16 for raw Mode
1). It prints the volume descriptors, then every file of each tree with
its size and first sector. Only standard-library Python 3.8+ is needed.
"""

import argparse
import struct
import sys

DATA = 2048
MAX_DEPTH = 16


class Image:
    def __init__(self, path, sector_size, data_offset):
        self.file = open(path, "rb")
        self.sector_size = sector_size
        self.data_offset = data_offset

    def read(self, sector, size=DATA):
        out = b""
        while len(out) < size:
            self.file.seek(sector * self.sector_size + self.data_offset)
            out += self.file.read(DATA)
            sector += 1
        return out[:size]


def walk(image, sector, size, prefix, joliet, out, depth):
    data = image.read(sector, size)
    p = 0
    while p < len(data):
        length = data[p]
        if length == 0:
            # Records don't cross a sector; the rest of this one is padding.
            p = (p // DATA + 1) * DATA
            continue
        r = data[p:p + length]
        p += length
        name_length = r[32]
        raw = r[33:33 + name_length]
        if name_length == 1 and raw[0] in (0, 1):
            continue
        start = struct.unpack_from("<I", r, 2)[0] + r[1]
        size_ = struct.unpack_from("<I", r, 10)[0]
        name = raw.decode("utf-16-be", "replace") if joliet else raw.decode("latin-1")
        if r[25] & 2:
            out.append((prefix + name + "/", None, start))
            if depth < MAX_DEPTH:
                walk(image, start, size_, prefix + name + "/", joliet, out, depth + 1)
        else:
            out.append((prefix + name, size_, start))


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("image")
    p.add_argument("--sector-size", type=int, default=DATA)
    p.add_argument("--data-offset", type=int, default=0)
    args = p.parse_args()
    image = Image(args.image, args.sector_size, args.data_offset)
    for sector in range(16, 64):
        d = image.read(sector)
        if d[1:6] != b"CD001":
            print("sector %d: not a volume descriptor" % sector)
            return 1
        kind = d[0]
        print("sector %d: volume descriptor type %d" % (sector, kind))
        if kind == 255:
            return 0
        if kind not in (1, 2):
            continue
        joliet = kind == 2 and d[88:91] in (b"%/@", b"%/C", b"%/E")
        enc = "utf-16-be" if joliet else "latin-1"
        print("  %s; volume %r; %d blocks of %d bytes"
              % ("Joliet" if joliet else "primary", d[40:72].decode(enc, "replace").strip(),
                 struct.unpack_from("<I", d, 80)[0], struct.unpack_from("<H", d, 128)[0]))
        root = d[156:190]
        out = []
        walk(image, struct.unpack_from("<I", root, 2)[0], struct.unpack_from("<I", root, 10)[0],
             "", joliet, out, 0)
        files = [x for x in out if x[1] is not None]
        print("  %d folders, %d files, %d bytes" % (len(out) - len(files), len(files), sum(x[1] for x in files)))
        for name, size, start in out:
            print("    %10s @%-7d %s" % ("" if size is None else size, start, name))
    return 0


if __name__ == "__main__":
    sys.exit(main())
