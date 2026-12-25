#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors
"""Survey the RIFF WAVE sounds of James Bond 007: Nightfire's extracted archive.

    python3 -I wav_survey.py ASSETS_FOLDER [--ext .wav]

Every file with the extension (.wav, or .lwv for the lip-sync sounds)
under the folder: its format tag, channels, rate and sample size, its
chunks, its cue points and sampler loops, and any chunk past the RIFF
size the header gives (where .lwv files keep their marks: lwv_survey.py).
Only standard-library Python 3.8+ is needed.
"""

import argparse
import collections
import os
import struct
import sys


def chunks(d, pos, end):
    """(id, offset of the body, size) for each chunk from pos to end."""
    out = []
    while pos + 8 <= end:
        cid, size = struct.unpack_from("<4sI", d, pos)
        out.append((cid, pos + 8, size))
        pos += 8 + size + (size & 1)
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("assets")
    p.add_argument("--ext", default=".wav")
    args = p.parse_args()
    formats, with_chunk, fmt_sizes = collections.Counter(), collections.Counter(), collections.Counter()
    loops, issues, past_riff = collections.Counter(), [], collections.Counter()
    n = total = 0
    seconds = 0.0
    for top, dirs, files in os.walk(args.assets):
        dirs.sort()
        for name in sorted(files):
            if not name.lower().endswith(args.ext.lower()):
                continue
            path = os.path.join(top, name)
            rel = os.path.relpath(path, args.assets).replace(os.sep, "/")
            with open(path, "rb") as f:
                d = f.read()
            n += 1
            total += len(d)
            if d[:4] != b"RIFF" or d[8:12] != b"WAVE":
                issues.append("%s: not RIFF WAVE" % rel)
                continue
            riff_end = min(8 + struct.unpack_from("<I", d, 4)[0], len(d))
            found = chunks(d, 12, riff_end)
            if riff_end < len(d):
                past_riff[tuple(c[0].decode("latin-1") for c in chunks(d, riff_end, len(d)))] += 1
            ids = set()
            cue_points, sampler_loops, rate_bytes = 0, 0, 0
            for cid, at, size in found:
                ids.add(cid.decode("latin-1"))
                if cid == b"fmt ":
                    tag, channels, rate, rate_bytes, _, bits = struct.unpack_from("<HHIIHH", d, at)
                    formats[(tag, channels, rate, bits)] += 1
                    fmt_sizes[size] += 1
                elif cid == b"data" and rate_bytes:
                    seconds += size / rate_bytes
                elif cid == b"cue " and size >= 4:
                    cue_points = struct.unpack_from("<I", d, at)[0]
                elif cid == b"smpl" and size >= 36:
                    sampler_loops = struct.unpack_from("<I", d, at + 28)[0]
                elif cid == b"\0\0\0\0":
                    issues.append("%s: a chunk with a zero id, %d bytes" % (rel, size))
            for c in ids:
                with_chunk[c] += 1
            loops[("cue points %d" % cue_points, "smpl loops %d" % sampler_loops, "smpl" in ids)] += 1
    print("%d %s files, %d bytes, %.0f seconds" % (n, args.ext, total, seconds))
    print("format tag, channels, rate, bits: %s" % dict(formats.most_common()))
    print("fmt chunk sizes: %s" % dict(fmt_sizes))
    print("files with each chunk: %s" % dict(with_chunk.most_common()))
    print("cue points and sampler loops (cue, loops, has smpl): %s" % dict(loops.most_common()))
    print("chunks after the RIFF's end (files): %s" % dict(past_riff.most_common(6)))
    print("issues (%d):" % len(issues))
    for x in issues:
        print("  " + x)
    return 0


if __name__ == "__main__":
    sys.exit(main())
