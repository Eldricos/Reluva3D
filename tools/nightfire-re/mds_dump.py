#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors
"""Print the fields of an Alcohol 120% .mds disc descriptor (version 1.x).

    python3 -I mds_dump.py DISC.mds...

Each field is printed with its offset, so it can be checked against the
file's bytes. The layout follows a public description of the format (the
comments in src/mds.rs of the iso9660-forensic crate, version 0.4.0, MIT,
which restate libmirage's image-mds, GPL-2.0-or-later), read in December
2026 only as a guide, and is checked on James Bond 007: Nightfire's two
descriptors: their lead-outs are their sessions' ends, and each disc's
track length times its sector size is its image's size. Only the
descriptor is read; BCA and DPM data, where there is any, are reported by
offset and never read. Only standard-library Python 3.8+ is needed.
"""

import argparse
import struct
import sys

SESSION_SIZE = 24
BLOCK_SIZE = 80


def u16(b, o):
    return struct.unpack_from("<H", b, o)[0]


def u32(b, o):
    return struct.unpack_from("<I", b, o)[0]


def i32(b, o):
    return struct.unpack_from("<i", b, o)[0]


def u64(b, o):
    return struct.unpack_from("<Q", b, o)[0]


def lba(minute, second, frame):
    """A position as minutes, seconds and frames, counted from the first sector (MSF 00:02:00)."""
    return (minute * 60 + second) * 75 + frame - 150


def name_at(b, o, wide):
    if wide:
        end = o
        while end + 1 < len(b) and b[end:end + 2] != b"\0\0":
            end += 2
        return b[o:end].decode("utf-16-le", "replace")
    return b[o:b.index(b"\0", o)].decode("latin-1")


def dump(path):
    with open(path, "rb") as f:
        b = f.read()
    print("== %s: %d bytes" % (path, len(b)))
    if b[:16] != b"MEDIA DESCRIPTOR":
        print("not an .mds descriptor")
        return 1
    print("0x10 version            %d.%d" % (b[0x10], b[0x11]))
    print("0x12 medium type        %d" % u16(b, 0x12))
    print("0x14 sessions           %d" % u16(b, 0x14))
    print("0x1a BCA length         %d" % u16(b, 0x1A))
    print("0x24 BCA offset         0x%x" % u32(b, 0x24))
    print("0x40 disc structures    0x%x" % u32(b, 0x40))
    print("0x50 session blocks at  0x%x" % u32(b, 0x50))
    print("0x54 DPM offset         0x%x%s" % (u32(b, 0x54), " (none)" if u32(b, 0x54) == 0 else " (not read)"))
    at = u32(b, 0x50)
    for s in range(u16(b, 0x14)):
        o = at + s * SESSION_SIZE
        blocks, lead_in = b[o + 10], b[o + 11]
        tracks_at = u32(b, o + 20)
        print("0x%x session %d: sectors %d to %d; %d blocks (%d lead-in); tracks %d to %d; blocks at 0x%x"
              % (o, u16(b, o + 8), i32(b, o), i32(b, o + 4), blocks, lead_in,
                 u16(b, o + 12), u16(b, o + 14), tracks_at))
        for t in range(blocks):
            to = tracks_at + t * BLOCK_SIZE
            mode, subchannel, adr_ctl, _, point = b[to:to + 5]
            pm, ps, pf = b[to + 9:to + 12]
            line = ("  0x%x block: mode 0x%02x, subchannel 0x%02x, ADR/control 0x%02x, point 0x%02x, "
                    "MSF %02d:%02d:%02d, PMSF %02d:%02d:%02d"
                    % (to, mode, subchannel, adr_ctl, point, b[to + 5], b[to + 6], b[to + 7], pm, ps, pf))
            if point == 0xA2:
                line += " (lead-out at sector %d)" % lba(pm, ps, pf)
            print(line)
            if point >= 0xA0:
                continue
            extra, footer = u32(b, to + 12), u32(b, to + 52)
            print("    0x%x sector size %d; 0x%x start sector %d; 0x%x start in the image %d; 0x%x files %d"
                  % (to + 16, u16(b, to + 16), to + 36, u32(b, to + 36), to + 40, u64(b, to + 40),
                     to + 48, u32(b, to + 48)))
            if extra:
                print("    0x%x pregap %d, length %d sectors (%d bytes)"
                      % (extra, u32(b, extra), u32(b, extra + 4), u32(b, extra + 4) * u16(b, to + 16)))
            if footer:
                name_offset, wide = u32(b, footer), u32(b, footer + 4)
                print("    0x%x image file name at 0x%x, %s: %r"
                      % (footer, name_offset, "UTF-16" if wide else "8-bit", name_at(b, name_offset, wide)))
    return 0


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("files", nargs="+")
    args = p.parse_args()
    return max(dump(path) for path in args.files)


if __name__ == "__main__":
    sys.exit(main())
