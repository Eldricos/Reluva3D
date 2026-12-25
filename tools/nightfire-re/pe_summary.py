#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors
"""Sum up the PE modules of a James Bond 007: Nightfire install you own.

    python3 -I pe_summary.py summary FILE...      headers, sections, entropy,
                                                  imports and exports
    python3 -I pe_summary.py imports FILE...      one import a line:
                                                  <module> <dll> <name or #ordinal>
    python3 -I pe_summary.py exports FILE         one export name a line
    python3 -I pe_summary.py strings FILE [-n 4]  ASCII and UTF-16 strings,
                                                  each with its address

Addresses are virtual, at the module's preferred base. Only standard-library
Python 3.8+ is needed.

Bond.exe is wrapped by SafeDisc 2, and only its headers, its import table
and its unencrypted .rdata may be read (docs/engines/nightfire/
REVERSE_ENGINEERING.md). Bond.exe, by its name, and any module with
SafeDisc's sections (their names start with "stxt") are read that far and
no further: entropy and strings of its .rdata only, its import table where
it is (Bond.exe's is in stxt371), and its export table only where it lies
in .rdata. Nothing else, no other section and no overlay, is read from it.
Every module's headers are read up to the end of its section table, and no
further. SafeDisc's own files (DrvMgt.dll, Secdrv.sys, 00000000.016 and
.256, the discs' .TMP files) are known only by name, size and hash, and
are refused.
"""

import argparse
import datetime
import math
import re
import struct
import sys

MACHINES = {0x14C: "i386", 0x8664: "x86-64"}
SAFEDISC_FILES = re.compile(r"^(drvmgt\.dll|secdrv\.sys|00000000\.(016|256)|0000000\d\.tmp)$", re.I)
LAUNCHER = re.compile(r"^bond\.exe$", re.I)
DIRECTORIES = ["export", "import", "resource", "exception", "security", "relocation", "debug",
               "architecture", "global pointer", "TLS", "load config", "bound import", "IAT",
               "delay import", "COM descriptor"]


class Section:
    __slots__ = ("name", "va", "vsize", "raw", "raw_size", "flags")

    def __init__(self, name, va, vsize, raw, raw_size, flags):
        self.name = name
        self.va = va
        self.vsize = vsize
        self.raw = raw
        self.raw_size = raw_size
        self.flags = flags


def read_headers(f, path):
    """The DOS header, PE header, optional header and section table, and not a byte past them."""
    dos = f.read(0x40)
    if len(dos) < 0x40 or dos[:2] != b"MZ":
        raise ValueError("%s: not an MZ program" % path)
    pe = struct.unpack_from("<I", dos, 0x3C)[0]
    f.seek(pe)
    nt = f.read(24)
    if len(nt) < 24 or nt[:4] != b"PE\0\0":
        raise ValueError("%s: no PE header" % path)
    nsections, opt_size = struct.unpack_from("<H", nt, 6)[0], struct.unpack_from("<H", nt, 20)[0]
    f.seek(0)
    head = f.read(pe + 24 + opt_size + 40 * nsections)
    if len(head) < pe + 24 + opt_size + 40 * nsections:
        raise ValueError("%s: headers cut short" % path)
    return head, pe


class Pe:
    """A PE file's headers, read up to the end of its section table; other bytes are read on demand."""

    def __init__(self, path):
        self.path = path
        module = path.replace("\\", "/").rsplit("/", 1)[-1]
        if SAFEDISC_FILES.match(module):
            raise SystemExit("%s: SafeDisc's own files aren't read" % path)
        self.file = open(path, "rb")
        head, pe = read_headers(self.file, path)
        (self.machine, nsections, self.timestamp, _, _, opt_size,
         self.characteristics) = struct.unpack_from("<HHIIIHH", head, pe + 4)
        opt = pe + 24
        magic = struct.unpack_from("<H", head, opt)[0]
        if magic != 0x10B:
            raise ValueError("%s: not a 32-bit PE (optional header magic 0x%x)" % (path, magic))
        self.linker = (head[opt + 2], head[opt + 3])
        self.entry = struct.unpack_from("<I", head, opt + 16)[0]
        self.image_base = struct.unpack_from("<I", head, opt + 28)[0]
        self.image_size = struct.unpack_from("<I", head, opt + 56)[0]
        self.subsystem = struct.unpack_from("<H", head, opt + 68)[0]
        ndirs = struct.unpack_from("<I", head, opt + 92)[0]
        self.directories = [struct.unpack_from("<II", head, opt + 96 + 8 * i) for i in range(min(ndirs, 16))]
        self.sections = []
        at = opt + opt_size
        for i in range(nsections):
            name = head[at:at + 8].rstrip(b"\0").decode("latin-1")
            vsize, va, raw_size, raw = struct.unpack_from("<IIII", head, at + 8)
            flags = struct.unpack_from("<I", head, at + 36)[0]
            self.sections.append(Section(name, va, vsize, raw, raw_size, flags))
            at += 40
        self.protected = bool(LAUNCHER.match(module)) or any(s.name.lower().startswith("stxt") for s in self.sections)

    def close(self):
        self.file.close()

    def readable(self, section):
        """Whether a section's bytes may be read: all of them, unless the module is protected."""
        return not self.protected or section.name == ".rdata"

    def section_of(self, rva):
        for s in self.sections:
            if s.va <= rva < s.va + max(s.vsize, s.raw_size):
                return s
        return None

    def section_bytes(self, s):
        if not self.readable(s):
            raise PermissionError("%s: section %s of a protected module isn't read" % (self.path, s.name))
        self.file.seek(s.raw)
        return self.file.read(s.raw_size)

    def at(self, rva, n, import_table=False):
        """n bytes at an RVA, from a section that may be read, or from the import table.

        In a protected module the import table is read only from the section
        its directory is in, so a thunk or name pointing anywhere else isn't.
        """
        s = self.section_of(rva)
        if s is None:
            raise ValueError("RVA 0x%x is in no section" % rva)
        if import_table and self.protected:
            home = self.section_of(self.directories[1][0]) if len(self.directories) > 1 else None
            if s is not home and not self.readable(s):
                raise PermissionError("RVA 0x%x is in %s, outside the import directory's section" % (rva, s.name))
        elif not self.readable(s):
            raise PermissionError("RVA 0x%x is in %s, which isn't read in a protected module" % (rva, s.name))
        off = rva - s.va
        if off >= s.raw_size:
            return b"\0" * n
        self.file.seek(s.raw + off)
        return self.file.read(min(n, s.raw_size - off)).ljust(n, b"\0")

    def u32(self, rva, import_table=False):
        return struct.unpack("<I", self.at(rva, 4, import_table))[0]

    def cstring(self, rva, limit=512, import_table=False):
        """A NUL-ended string, read a byte at a time so nothing past its end is read."""
        out = bytearray()
        while len(out) < limit:
            b = self.at(rva + len(out), 1, import_table)
            if b == b"\0":
                break
            out += b
        return out.decode("latin-1")

    def imports(self):
        """[(dll, [name or #ordinal, ...])] from the import directory."""
        rva = self.directories[1][0] if len(self.directories) > 1 else 0
        out = []
        if not rva:
            return out
        while True:
            lookup, _, _, name_rva, iat = struct.unpack("<IIIII", self.at(rva, 20, True))
            if not name_rva:
                break
            dll = self.cstring(name_rva, 256, True)
            names = []
            thunk = lookup or iat
            while True:
                t = self.u32(thunk, True)
                if not t:
                    break
                if t & 0x80000000:
                    names.append("#%d" % (t & 0xFFFF))
                else:
                    names.append(self.cstring(t + 2, 256, True))
                thunk += 4
            out.append((dll, names))
            rva += 20
        return out

    def exports(self):
        """(dll name, [(ordinal, rva, name or None)]) from the export directory."""
        rva = self.directories[0][0] if self.directories else 0
        if not rva:
            return None, []
        (_, _, _, _, name_rva, base, nfunctions, nnames,
         functions, names, ordinals) = struct.unpack("<IIHHIIIIIII", self.at(rva, 40))
        named = {}
        for i in range(nnames):
            index = struct.unpack("<H", self.at(ordinals + 2 * i, 2))[0]
            named[index] = self.cstring(self.u32(names + 4 * i))
        out = []
        for i in range(nfunctions):
            f = self.u32(functions + 4 * i)
            if f:
                out.append((base + i, f, named.get(i)))
        return self.cstring(name_rva), out


def entropy(data):
    if not data:
        return 0.0
    counts = [0] * 256
    for b in data:
        counts[b] += 1
    n = len(data)
    return -sum(c / n * math.log2(c / n) for c in counts if c)


def guarded(what, f):
    try:
        return f()
    except PermissionError as e:
        print("  %s: not read (%s)" % (what, e))
    except (ValueError, struct.error) as e:
        print("  %s: unreadable (%s)" % (what, e))
    return None


def cmd_summary(args):
    for path in args.files:
        pe = Pe(path)
        when = datetime.datetime.fromtimestamp(pe.timestamp, datetime.timezone.utc)
        print("=" * 72)
        print(path)
        print("  %s, linker %d.%d, linked %s UTC, subsystem %d, characteristics 0x%04x"
              % (MACHINES.get(pe.machine, hex(pe.machine)), pe.linker[0], pe.linker[1],
                 when.strftime("%Y-%m-%d %H:%M:%S"), pe.subsystem, pe.characteristics))
        print("  image base 0x%08x, image 0x%x bytes (to 0x%08x), entry 0x%08x"
              % (pe.image_base, pe.image_size, pe.image_base + pe.image_size,
                 pe.image_base + pe.entry if pe.entry else 0))
        if pe.protected:
            print("  SafeDisc's sections are here: only headers, imports and .rdata are read")
        print("  sections: name, address, virtual size, file offset, file size, flags, entropy")
        for s in pe.sections:
            e = "%.2f" % entropy(pe.section_bytes(s)) if pe.readable(s) else "not read"
            print("    %-8s 0x%08x 0x%07x 0x%07x 0x%07x 0x%08x %s"
                  % (s.name, pe.image_base + s.va, s.vsize, s.raw, s.raw_size, s.flags, e))
        for i, (rva, size) in enumerate(pe.directories):
            if rva:
                s = pe.section_of(rva)
                print("  %s directory: 0x%08x, 0x%x bytes, in %s"
                      % (DIRECTORIES[i], pe.image_base + rva, size, s.name if s else "no section"))
        imports = guarded("imports", pe.imports)
        if imports is not None:
            for dll, names in imports:
                print("  imports %s (%d): %s" % (dll, len(names), ", ".join(names)))
        exports = guarded("exports", pe.exports)
        if exports and exports[1]:
            dll, items = exports
            print("  exports %d (as %s):" % (len(items), dll))
            for ordinal, rva, name in items:
                print("    %4d 0x%08x %s" % (ordinal, pe.image_base + rva, name or ""))
        pe.close()
    return 0


def cmd_imports(args):
    for path in args.files:
        pe = Pe(path)
        module = path.replace("\\", "/").rsplit("/", 1)[-1]
        try:
            for dll, names in pe.imports():
                for name in names:
                    print(module, dll, name)
        except PermissionError as e:
            print("%s: %s" % (module, e), file=sys.stderr)
        pe.close()
    return 0


def cmd_exports(args):
    pe = Pe(args.file)
    _, items = pe.exports()
    for _, _, name in items:
        if name:
            print(name)
    pe.close()
    return 0


def cmd_strings(args):
    pe = Pe(args.file)
    ascii_run = re.compile(rb"[\x20-\x7e\t]{%d,}" % args.n)
    wide_run = re.compile(rb"(?:[\x20-\x7e]\x00){%d,}" % args.n)
    for s in pe.sections:
        if not pe.readable(s):
            continue
        data = pe.section_bytes(s)
        base = pe.image_base + s.va
        found = [(m.start(), "a", m.group().decode("latin-1")) for m in ascii_run.finditer(data)]
        found += [(m.start(), "w", m.group().decode("utf-16-le")) for m in wide_run.finditer(data)]
        for off, kind, text in sorted(found):
            print("0x%08x %s %-8s %s" % (base + off, kind, s.name, text))
    pe.close()
    return 0


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = p.add_subparsers(dest="command", required=True)
    s = sub.add_parser("summary", help="headers, sections, entropy, imports and exports")
    s.add_argument("files", nargs="+")
    s = sub.add_parser("imports", help="one import a line")
    s.add_argument("files", nargs="+")
    s = sub.add_parser("exports", help="one export name a line")
    s.add_argument("file")
    s = sub.add_parser("strings", help="strings with their addresses")
    s.add_argument("file")
    s.add_argument("-n", type=int, default=4, help="the shortest string (4)")
    args = p.parse_args()
    return {"summary": cmd_summary, "imports": cmd_imports, "exports": cmd_exports,
            "strings": cmd_strings}[args.command](args)


if __name__ == "__main__":
    sys.exit(main())
