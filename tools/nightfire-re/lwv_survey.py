#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors
"""Survey the lip-sync marks of James Bond 007: Nightfire's .lwv sounds.

    python3 -I lwv_survey.py ASSETS_FOLDER

A .lwv is a RIFF WAVE whose RIFF size covers only its sound; after it
comes a LIST of mark lists, the layout of Microsoft Agent's Linguistic
Information Sound Editing Tool. For every .lwv under the folder this
prints the shape of what follows the sound (the nested LIST types and
chunk ids), the language ids, and for the word and phoneme lists the
number of marks and whether each mark lies inside the sound. The marks'
words and phonemes themselves aren't printed. Only standard-library
Python 3.8+ is needed.
"""

import argparse
import collections
import os
import struct
import sys


# LISTs whose body is data, not more chunks.
DATA_LISTS = ("LCID", "WMRK", "PMRK")


def walk(d, pos, end, shape, lists):
    while pos + 8 <= end:
        cid, size = struct.unpack_from("<4sI", d, pos)
        if cid == b"LIST":
            kind = d[pos + 8:pos + 12].decode("latin-1")
            shape.append("LIST " + kind)
            lists.append((kind, pos + 12, pos + 8 + size))
            if kind not in DATA_LISTS:
                walk(d, pos + 12, pos + 8 + size, shape, lists)
        else:
            shape.append(cid.decode("latin-1"))
        pos += 8 + size + (size & 1)


def marks(d, start, end):
    """(start, end) of each mark: u32 start, u32 0, u32 end, u32 0, u32 text length, the text padded to 4."""
    out = []
    pos = start
    while pos + 20 <= end:
        first, _, last, _, length = struct.unpack_from("<5I", d, pos)
        out.append((first, last))
        pos += 20 + (length + 3) // 4 * 4
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("assets")
    args = p.parse_args()
    shapes, languages, counts = collections.Counter(), collections.Counter(), collections.Counter()
    unmarked = 0
    for top, dirs, files in os.walk(args.assets):
        dirs.sort()
        for name in sorted(files):
            if not name.lower().endswith(".lwv"):
                continue
            with open(os.path.join(top, name), "rb") as f:
                d = f.read()
            riff_end = 8 + struct.unpack_from("<I", d, 4)[0]
            frames = 0
            pos = 12
            while pos + 8 <= riff_end:
                cid, size = struct.unpack_from("<4sI", d, pos)
                if cid == b"data":
                    frames = size
                pos += 8 + size + (size & 1)
            shape, lists = [], []
            walk(d, riff_end, len(d), shape, lists)
            shapes[tuple(shape)] += 1
            if not lists:
                unmarked += 1
            for kind, start, end in lists:
                if kind == "LCID" and start + 4 <= end:
                    languages[hex(struct.unpack_from("<I", d, start)[0])] += 1
                elif kind in ("WMRK", "PMRK"):
                    found = marks(d, start, end)
                    counts[kind + " marks"] += len(found)
                    counts[kind + " marks inside the sound"] += sum(1 for a, b in found if 0 <= a <= b <= frames)
    print("files without marks: %d" % unmarked)
    print("what follows the sound (files):")
    for shape, n in shapes.most_common(6):
        print("  %d: %s" % (n, " / ".join(shape)))
    print("language ids: %s" % dict(languages))
    print("%s" % dict(counts))
    return 0


if __name__ == "__main__":
    sys.exit(main())
