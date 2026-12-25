#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors
"""Survey the PNG files of James Bond 007: Nightfire's extracted archive.

    python3 -I png_survey.py ASSETS_FOLDER [--odd]

Every file named .png (any case) under the folder: its signature, its
header (size, colour type, bit depth, interlacing) and its chunks, each
chunk's CRC checked. --odd also inflates each file's image data and lists
every file that isn't a whole, sound PNG: not a PNG at all, a chunk past
the end, a bad CRC, no IEND, bytes after IEND, or image data that doesn't
inflate to its rows. Only standard-library Python 3.8+ is needed.
"""

import argparse
import collections
import os
import struct
import sys
import zlib

SIGNATURE = b"\x89PNG\r\n\x1a\n"
# Bytes a pixel, by colour type, at 8 bits a sample.
CHANNELS = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}


def survey(path, inflate):
    with open(path, "rb") as f:
        d = f.read()
    if d[:8] != SIGNATURE:
        return None, ["not a PNG: starts %r" % d[:16]], set()
    pos, header, issues, seen, idat, ended = 8, None, [], set(), [], False
    while pos + 8 <= len(d):
        length, kind = struct.unpack_from(">I4s", d, pos)
        if pos + 12 + length > len(d):
            issues.append("chunk %r runs past the end" % kind)
            break
        body = d[pos + 8:pos + 8 + length]
        if zlib.crc32(kind + body) & 0xFFFFFFFF != struct.unpack_from(">I", d, pos + 8 + length)[0]:
            issues.append("bad CRC in %r at %d" % (kind, pos))
        seen.add(kind.decode("latin-1"))
        if kind == b"IHDR":
            header = struct.unpack(">IIBBBBB", body[:13])
        elif kind == b"IDAT":
            idat.append(body)
        pos += 12 + length
        if kind == b"IEND":
            ended = True
            break
    if not ended:
        issues.append("no IEND")
    elif pos < len(d):
        issues.append("%d bytes after IEND" % (len(d) - pos))
    if inflate and header:
        w, h, depth, colour = header[:4]
        try:
            raw = zlib.decompressobj().decompress(b"".join(idat))
            want = h * ((w * CHANNELS.get(colour, 4) * depth + 7) // 8 + 1)
            if header[6] == 0 and len(raw) != want:
                issues.append("image data inflates to %d bytes, not %d" % (len(raw), want))
        except zlib.error as e:
            issues.append("image data doesn't inflate: %s" % e)
    return header, issues, seen


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("assets")
    p.add_argument("--odd", action="store_true", help="inflate each file and list the odd ones")
    args = p.parse_args()
    n = total = 0
    kinds, sizes, chunks, folders = collections.Counter(), collections.Counter(), collections.Counter(), collections.Counter()
    upper, interlaced, npot, largest, odd = 0, 0, [], 0, []
    for top, dirs, files in os.walk(args.assets):
        dirs.sort()
        for name in sorted(files):
            if not name.lower().endswith(".png"):
                continue
            path = os.path.join(top, name)
            rel = os.path.relpath(path, args.assets).replace(os.sep, "/")
            n += 1
            total += os.path.getsize(path)
            upper += name.endswith(".PNG")
            folders[rel.split("/")[0] if "/" in rel else "(root)"] += 1
            header, issues, seen = survey(path, args.odd)
            for c in seen:
                chunks[c] += 1
            if header:
                w, h, depth, colour, _, _, lace = header
                kinds[(colour, depth)] += 1
                sizes[(w, h)] += 1
                interlaced += lace != 0
                largest = max(largest, w, h)
                if w & (w - 1) or h & (h - 1):
                    npot.append("%s %dx%d" % (rel, w, h))
            if issues:
                odd.append((rel, issues))
    print("%d files named .png (%d as .PNG), %d bytes" % (n, upper, total))
    print("by top folder: %s" % dict(sorted(folders.items())))
    print("colour type and bit depth: %s" % dict(kinds.most_common()))
    print("interlaced %d; largest side %d; commonest sizes %s" % (interlaced, largest, sizes.most_common(8)))
    print("files with each chunk: %s" % dict(chunks.most_common()))
    print("sides not a power of two (%d):" % len(npot))
    for x in npot:
        print("  " + x)
    print("odd files (%d):" % len(odd))
    for rel, issues in odd:
        print("  %s: %s" % (rel, "; ".join(issues)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
