#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors
"""List, check, sum up and extract James Bond 007: Nightfire's bond/assets.007.

Reads (never writes) the archive of a copy you own. The layout, as worked
out from the file and from Streams.dll's loader
(docs/engines/nightfire/research/archive.md):

    u32 1, u32 3                        header
    folder, recursively from the root:
        u32 name length, name           no NUL on disk; the root's is ROOT
        u32 subfolder count
        u32 name pool                   sum of (file name length + 1)
        files, until a name length of 0:
            u32 name length, name
            u8  compressed              1: one zlib stream; 0: stored
            u32 size                    unpacked
            u32 stored size             in the archive
        the subfolders
    the files' bytes, back to back in directory order
    u32 digest length (16), digest      MD5 of the directory, from byte 8

    python3 -I nf_archive.py list    ARCHIVE [--csv OUT.csv]
    python3 -I nf_archive.py verify  ARCHIVE [--against FOLDER]
    python3 -I nf_archive.py summary ARCHIVE [--content]
    python3 -I nf_archive.py extract ARCHIVE OUT_FOLDER

verify inflates every entry and checks it ends where its size says;
--against also checks the sizes of a folder extract wrote. summary counts
by extension and by folder; --content also groups identical files and the
first bytes of each kind. Only standard-library Python 3.8+ is needed.
"""

import argparse
import collections
import csv
import hashlib
import os
import struct
import sys
import zlib

HEADER = (1, 3)


class Entry:
    """One file of the archive, with where its bytes are."""

    __slots__ = ("path", "compressed", "size", "stored_size", "offset")

    def __init__(self, path, compressed, size, stored_size):
        self.path = path
        self.compressed = compressed
        self.size = size
        self.stored_size = stored_size
        self.offset = 0


class Folder:
    """One folder record, for the summary's checks."""

    __slots__ = ("path", "subfolders", "name_pool", "name_bytes", "files", "file_names", "folder_names")

    def __init__(self, path, subfolders, name_pool):
        self.path = path
        self.subfolders = subfolders
        self.name_pool = name_pool
        self.name_bytes = 0
        self.files = 0
        self.file_names = []
        self.folder_names = []


class Archive:
    """The archive's directory, read from the start of the file; the data is read on demand."""

    def __init__(self, path):
        self.path = path
        self.file = open(path, "rb")
        self.file_size = os.path.getsize(path)
        self.entries = []
        self.folders = []
        self._read_directory()

    def close(self):
        self.file.close()

    def _take(self, n):
        b = self.file.read(n)
        if len(b) != n:
            raise ValueError("the directory runs past the end of the file at byte %d" % self.file.tell())
        self._hash.update(b)
        return b

    def _u32(self):
        return struct.unpack("<I", self._take(4))[0]

    def _folder(self, parent, depth):
        if depth > 64:
            raise ValueError("folders nested deeper than 64")
        name = self._take(self._u32()).decode("latin-1")
        # The root's own name isn't part of any path.
        path = "" if parent is None else (parent + "/" + name if parent else name)
        if parent is None:
            self.root_name = name
        folder = Folder(path, self._u32(), self._u32())
        self.folders.append(folder)
        while True:
            n = self._u32()
            if n == 0:
                break
            fname = self._take(n).decode("latin-1")
            compressed = self._take(1)[0]
            size = self._u32()
            stored = self._u32()
            self.entries.append(Entry((path + "/" if path else "") + fname, compressed, size, stored))
            folder.name_bytes += n + 1
            folder.files += 1
            folder.file_names.append(fname)
        for _ in range(folder.subfolders):
            folder.folder_names.append(self._folder(path, depth + 1))
        return name

    def _read_directory(self):
        self.file.seek(0)
        header = struct.unpack("<II", self.file.read(8))
        if header != HEADER:
            raise ValueError("the header is %r, not %r" % (header, HEADER))
        # The loader hashes from the end of the header, so the digest does too.
        self._hash = hashlib.md5()
        self._folder(None, 0)
        self.directory_end = self.file.tell()
        offset = self.directory_end
        for e in self.entries:
            e.offset = offset
            offset += e.stored_size
        self.data_end = offset
        self.file.seek(offset)
        tail = self.file.read(4)
        if len(tail) != 4:
            raise ValueError("no trailer after the data, which ends at byte %d" % offset)
        self.digest_length = struct.unpack("<I", tail)[0]
        self.digest = self.file.read(self.digest_length)
        self.trailer_end = offset + 4 + self.digest_length
        self.digest_matches = self._hash.digest() == self.digest

    def read(self, e):
        """An entry's bytes, unpacked and checked against the directory."""
        self.file.seek(e.offset)
        raw = self.file.read(e.stored_size)
        if len(raw) != e.stored_size:
            raise ValueError("%s: runs past the end of the file" % e.path)
        if e.compressed == 1:
            z = zlib.decompressobj()
            out = z.decompress(raw) + z.flush()
            if not z.eof:
                raise ValueError("%s: the zlib stream doesn't end" % e.path)
            if z.unused_data:
                raise ValueError("%s: %d bytes after the zlib stream" % (e.path, len(z.unused_data)))
        elif e.compressed == 0:
            out = raw
        else:
            raise ValueError("%s: compressed flag %d" % (e.path, e.compressed))
        if len(out) != e.size:
            raise ValueError("%s: %d bytes, the directory says %d" % (e.path, len(out), e.size))
        return out


def safe_join(root, rel):
    """rel under root, with '..' and empty parts dropped so nothing lands outside it."""
    parts = [p for p in rel.replace("\\", "/").split("/") if p not in ("", ".", "..")]
    out = os.path.join(root, *parts)
    if not os.path.abspath(out).startswith(os.path.abspath(root) + os.sep):
        raise ValueError("unsafe path %r" % rel)
    return out


def extension(path):
    base = path.rsplit("/", 1)[-1]
    return base.rsplit(".", 1)[-1].lower() if "." in base else "(none)"


def print_layout(a):
    print("file: %d bytes; header %r; root folder named %r" % (a.file_size, HEADER, a.root_name))
    print("directory: bytes 8 to %d (%d bytes); %d folders, %d files"
          % (a.directory_end, a.directory_end - 8, len(a.folders), len(a.entries)))
    print("data: bytes %d to %d (%d bytes)" % (a.directory_end, a.data_end, a.data_end - a.directory_end))
    print("trailer: digest of %d bytes, %s; directory's MD5 %s; ends at %d, file ends at %d"
          % (a.digest_length, a.digest.hex(), "matches" if a.digest_matches else "DIFFERS",
             a.trailer_end, a.file_size))


def cmd_list(a, args):
    print_layout(a)
    rows = [(e.path, e.offset, e.size, e.stored_size, e.compressed) for e in a.entries]
    if args.csv:
        with open(args.csv, "w", newline="", encoding="utf-8") as f:
            w = csv.writer(f)
            w.writerow(["path", "offset", "size", "stored_size", "compressed"])
            w.writerows(rows)
        print("%d entries written to %s" % (len(rows), args.csv))
    else:
        for r in rows:
            print("%-70s %10d %10d %10d %d" % r)
    return 0


def cmd_verify(a, args):
    print_layout(a)
    problems = 0
    if not a.digest_matches:
        problems += 1
    if a.trailer_end != a.file_size:
        print("the trailer ends at %d, the file at %d" % (a.trailer_end, a.file_size))
        problems += 1
    flags = collections.Counter(e.compressed for e in a.entries)
    pools = sum(1 for f in a.folders if f.name_pool != f.name_bytes)
    print("compressed flags: %s; folders whose name pool isn't sum(length + 1): %d"
          % (dict(sorted(flags.items())), pools))
    problems += pools
    zlib_heads = collections.Counter()
    for e in a.entries:
        try:
            a.read(e)
        except ValueError as err:
            print(err)
            problems += 1
            continue
        if e.compressed == 1:
            a.file.seek(e.offset)
            zlib_heads[a.file.read(2).hex()] += 1
    print("every entry unpacked: %d; zlib stream headers: %s"
          % (len(a.entries), dict(zlib_heads.most_common())))
    if args.against:
        mismatches = 0
        for e in a.entries:
            dst = safe_join(args.against, e.path)
            if not os.path.isfile(dst) or os.path.getsize(dst) != e.size:
                print("not as listed:", e.path)
                mismatches += 1
        print("%s: %d files checked, %d not as listed" % (args.against, len(a.entries), mismatches))
        problems += mismatches
    print("%d problems" % problems)
    return 1 if problems else 0


def cmd_summary(a, args):
    print_layout(a)
    by_ext = collections.defaultdict(lambda: [0, 0, 0, 0])
    for e in a.entries:
        x = by_ext[extension(e.path)]
        x[0] += 1
        x[1] += e.size
        x[2] += e.stored_size
        x[3] += e.compressed == 1
    print("\nby extension: files, bytes, stored bytes, compressed files")
    for ext, (n, size, stored, packed) in sorted(by_ext.items(), key=lambda kv: -kv[1][1]):
        print("  %-8s %6d %12d %12d %6d" % (ext, n, size, stored, packed))
    print("  %-8s %6d %12d %12d %6d" % ("all", len(a.entries), sum(e.size for e in a.entries),
                                         sum(e.stored_size for e in a.entries),
                                         sum(e.compressed == 1 for e in a.entries)))

    tree = collections.defaultdict(lambda: [0, 0])
    for e in a.entries:
        parts = e.path.split("/")
        key = "/".join(parts[:2]) if len(parts) > 2 else (parts[0] + "/" if len(parts) == 2 else "(root)")
        tree[key][0] += 1
        tree[key][1] += e.size
    print("\nfiles and bytes, two folders deep")
    for k, (n, size) in sorted(tree.items()):
        print("  %-45s %6d %12d" % (k, n, size))

    depth = max(f.path.count("/") + (1 if f.path else 0) for f in a.folders)
    empty = [f.path for f in a.folders if f.files == 0 and f.subfolders == 0]
    lower = collections.defaultdict(list)
    for e in a.entries:
        lower[e.path.lower()].append(e.path)
    clashes = [v for v in lower.values() if len(v) > 1]
    capitals = sum(1 for e in a.entries if e.path != e.path.lower())
    # The loader compares names without case, so the order on disk is
    # checked both ways: a folder's files, and its subfolders.
    def unordered(key):
        return sum(1 for f in a.folders for names in (f.file_names, f.folder_names)
                   if names != sorted(names, key=key))
    unordered_bytes = unordered(None)
    unordered_nocase = unordered(str.lower)
    print("\nfolders %d, deepest %d below the root; empty folders: %s" % (len(a.folders), depth, empty))
    print("paths with capitals %d; paths equal but for case %d; longest name %d, longest path %d"
          % (capitals, len(clashes), max(len(e.path.rsplit("/", 1)[-1]) for e in a.entries),
             max(len(e.path) for e in a.entries)))
    print("file or folder lists not in byte order %d; not in case-blind order %d"
          % (unordered_bytes, unordered_nocase))
    print("empty files %d" % sum(1 for e in a.entries if e.size == 0))

    if args.content:
        groups = collections.defaultdict(list)
        heads = collections.defaultdict(collections.Counter)
        for e in a.entries:
            data = a.read(e)
            groups[hashlib.md5(data).hexdigest()].append(e)
            heads[extension(e.path)][data[:4]] += 1
        same = [g for g in groups.values() if len(g) > 1]
        print("\ngroups of identical files %d, files in them %d, bytes repeated %d"
              % (len(same), sum(len(g) for g in same), sum((len(g) - 1) * g[0].size for g in same)))
        print("first four bytes, by extension")
        for ext, c in sorted(heads.items()):
            print("  %-8s %s" % (ext, ", ".join("%s:%d" % (k.hex(), v) for k, v in c.most_common(4))))
    return 0


def cmd_extract(a, args):
    os.makedirs(args.out, exist_ok=True)
    for e in a.entries:
        dst = safe_join(args.out, e.path)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        with open(dst, "wb") as f:
            f.write(a.read(e))
    print("%d files written to %s" % (len(a.entries), args.out))
    return 0


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = p.add_subparsers(dest="command", required=True)
    s = sub.add_parser("list", help="the layout and every entry")
    s.add_argument("archive")
    s.add_argument("--csv", help="write the entries to a CSV file instead")
    s = sub.add_parser("verify", help="unpack every entry and check it")
    s.add_argument("archive")
    s.add_argument("--against", help="a folder extract wrote, whose sizes to check")
    s = sub.add_parser("summary", help="counts by extension and folder")
    s.add_argument("archive")
    s.add_argument("--content", action="store_true", help="also identical files and first bytes")
    s = sub.add_parser("extract", help="write every file")
    s.add_argument("archive")
    s.add_argument("out")
    args = p.parse_args()
    a = Archive(args.archive)
    try:
        return {"list": cmd_list, "verify": cmd_verify, "summary": cmd_summary,
                "extract": cmd_extract}[args.command](a, args)
    finally:
        a.close()


if __name__ == "__main__":
    sys.exit(main())
