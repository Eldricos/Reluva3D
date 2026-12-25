#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors
"""Detection signatures of James Bond 007: Nightfire's files, as Reluva makes them.

Reluva recognises a release by the lower-case hex MD5 of a file's first
5000 bytes and its exact size (src/common/detection.h). This prints that
signature for each file named, as a line for a kVariants table, with the
file's whole MD5 after it:

    python3 -I signatures.py INSTALL_FOLDER engine.dll bond/dlls/game.dll ...
    python3 -I signatures.py INSTALL_FOLDER --all

--all takes every file in the folder and those inside it. Bond.exe, and
any other program with SafeDisc's sections, gets its size alone, and no
hash at all: its encrypted .text starts right after its headers (at file
offset 0x1000 in Bond.exe), so even the first 5000 bytes would reach into
it. Of such a file only the headers are read, to find the sections.
SafeDisc's own files, known by the names pe_summary.py refuses, are
hashed with nothing in them parsed, and printed as a comment: detection
never uses them. Only standard-library Python 3.8+ is needed.
"""

import argparse
import hashlib
import os
import re
import struct
import sys

HEAD_BYTES = 5000
# pe_summary.py's pattern, so that both scripts know the same files as SafeDisc's.
SAFEDISC_FILES = re.compile(r"^(drvmgt\.dll|secdrv\.sys|00000000\.(016|256)|0000000\d\.tmp)$", re.I)


def safedisc_wrapped(path):
    """Whether a program's section table has SafeDisc's stxt sections.

    Reads the DOS header, the PE header and the section table, and nothing
    past them.
    """
    with open(path, "rb") as f:
        dos = f.read(0x40)
        if len(dos) < 0x40 or dos[:2] != b"MZ":
            return False
        pe = struct.unpack_from("<I", dos, 0x3C)[0]
        f.seek(pe)
        header = f.read(24)
        if len(header) < 24 or header[:4] != b"PE\0\0":
            return False
        nsections, = struct.unpack_from("<H", header, 6)
        opt_size, = struct.unpack_from("<H", header, 20)
        f.seek(pe + 24 + opt_size)
        table = f.read(40 * nsections)
    return any(table[40 * i:40 * i + 4].lower() == b"stxt" for i in range(nsections))


def protected(path):
    """Bond.exe, by its name, or any program with SafeDisc's sections: never hashed."""
    return os.path.basename(path).lower() == "bond.exe" or safedisc_wrapped(path)


def safedisc_file(path):
    """Whether this is one of SafeDisc's own files, by its name alone."""
    return SAFEDISC_FILES.match(os.path.basename(path)) is not None


def signature(path):
    """(MD5 of the first 5000 bytes, size, whole MD5); None for both hashes of a protected program."""
    size = os.path.getsize(path)
    if not safedisc_file(path) and protected(path):
        return None, size, None
    with open(path, "rb") as f:
        head = f.read(HEAD_BYTES)
    h = hashlib.md5()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return hashlib.md5(head).hexdigest(), size, h.hexdigest()


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("folder", help="the install (or disc) folder the names are relative to")
    p.add_argument("files", nargs="*", help="files, relative to the folder, '/' between folders")
    p.add_argument("--all", action="store_true", help="every file in the folder")
    args = p.parse_args()
    names = list(args.files)
    if args.all:
        for top, dirs, files in os.walk(args.folder):
            dirs.sort()
            for name in sorted(files):
                names.append(os.path.relpath(os.path.join(top, name), args.folder).replace(os.sep, "/"))
    if not names:
        p.error("name some files, or give --all")
    for rel in names:
        head, size, whole = signature(os.path.join(args.folder, rel))
        if head is None:
            print("// %s: %d bytes, protected by SafeDisc: not hashed" % (rel, size))
        elif safedisc_file(rel):
            print("// %s: %d bytes, SafeDisc's own file: MD5 of the first 5000 bytes %s, whole MD5 %s"
                  % (rel, size, head, whole))
        else:
            print('{"%s", "%s", %d},  // whole MD5 %s' % (rel, head, size, whole))
    return 0


if __name__ == "__main__":
    sys.exit(main())
