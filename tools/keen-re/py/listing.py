# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors
"""Disassembles one of the five programs whole, by following its calls and jumps.

    listing.py <unpacked program> <new listing> [--function <address>]

The program is what `reluva-tool unlzexe` writes. Each function is headed by
its place in the program and who calls it; an address is a place in the
program with its header taken off, as in the docs. With --function, only that
one is written.
"""

import argparse
import bisect
import re
import struct

from capstone import CS_ARCH_X86, CS_MODE_16, Cs

# How Borland's compiler begins a function, and an interrupt's.
_BEGINNINGS = (rb"\x55\x8b\xec", rb"\x50\x53\x51\x52\x06\x1e\x56\x57\x55\xbd")
_NUMBER = re.compile(r"0x[0-9a-f]+")
# Farther than this from its jump, a word after a switch isn't one of its cases.
_SWITCH_REACH = 0x3000
_SWITCH_CASES = 200
# The number of cases is checked within so many bytes before the jump.
_SWITCH_CHECK = 24


class Program:
    """An unpacked program: its image, its segments, and where its data is."""

    def __init__(self, path):
        with open(path, "rb") as f:
            file = f.read()
        header = struct.unpack_from("<14H", file)
        self.image = file[header[4] * 16:]
        self.moved = set()
        for i in range(header[3]):
            offset, segment = struct.unpack_from("<2H", file, header[12] + 4 * i)
            self.moved.add(segment * 16 + offset)
        self.entry = (header[11], header[10])
        # The C library's start loads the data segment first: mov dx, <segment>; mov cs:[...], dx.
        start = self.entry[0] * 16 + self.entry[1]
        self.data = struct.unpack_from("<H", self.image, start + 1)[0]
        used = {self.word(at) for at in self.moved}
        segments = sorted({0, *(s for s in used if s < self.data)})
        limits = [*segments[1:], min([s for s in used if s >= self.data] or [self.data])]
        # A segment's last code may share its last 16 bytes with the next one's start.
        self.code = {s: min(end * 16 + 16, len(self.image)) for s, end in zip(segments, limits)}

    def word(self, at):
        """The word at a place in the image."""
        return struct.unpack_from("<H", self.image, at)[0] if 0 <= at <= len(self.image) - 2 else 0

    def text(self, offset):
        """The text at a place in the data, if that's what's there."""
        at = self.data * 16 + offset
        found = self.image[at:at + 60].split(b"\0")[0]
        printable = all(32 <= c < 127 or c in (9, 10, 13) for c in found)
        return found.decode("ascii") if len(found) > 3 and printable else None


class Listing:
    """A program's instructions, functions and callers."""

    def __init__(self, program):
        self.program = program
        self.code = {}
        self.functions = {}
        self.callers = {}
        self._waiting = []
        self._disassembler = Cs(CS_ARCH_X86, CS_MODE_16)
        self._find_functions()
        while self._waiting:
            self._follow(*self._waiting.pop())
        self._starts = sorted(self.functions)
        self._places = sorted(self.code)

    def _function(self, segment, offset):
        self.functions[segment * 16 + offset] = (segment, offset)
        self._waiting.append((segment, offset))

    def _find_functions(self):
        p = self.program
        self._function(*p.entry)
        for at in p.moved:
            segment, offset = p.word(at), p.word(at - 2)
            place = segment * 16 + offset
            if segment in p.code and place < p.code[segment]:
                # A far call's address, or a table's address of a function.
                if p.image[at - 3] == 0x9A or p.image[place:place + 3] == _BEGINNINGS[0]:
                    self._function(segment, offset)
        for segment, end in p.code.items():
            for beginning in _BEGINNINGS:
                for found in re.finditer(beginning, p.image[segment * 16:end], re.DOTALL):
                    self._function(segment, found.start())

    def _follow(self, segment, offset):
        """Reads instructions from a place until the code goes elsewhere."""
        p = self.program
        while True:
            at = segment * 16 + offset
            if at in self.code or at >= p.code[segment]:
                return
            found = next(self._disassembler.disasm(p.image[at:at + 16], offset, 1), None)
            if found is None:
                return
            # Where a call or a jump goes wraps round in the segment.
            name, operands = found.mnemonic, re.sub(r"^0x(?:ffff|1)([0-9a-f]{4})$", r"0x\1", found.op_str)
            self.code[at] = (segment, name, operands)
            near = int(operands, 16) if _NUMBER.fullmatch(operands) else None
            if name == "lcall" and "," in operands:
                to, into = (int(x, 16) for x in re.split("[:,]", operands))
                if to in p.code:
                    self._call(at, to, into)
            elif name == "call" and near is not None:
                self._call(at, segment, near)
            elif near is not None and (name[0] == "j" or name.startswith("loop")):
                self._waiting.append((segment, near))
            if name in ("jmp", "ljmp", "ret", "retf", "iret"):
                self._switch(segment, offset, operands)
                return
            offset += found.size

    def _call(self, at, segment, offset):
        self.callers.setdefault(segment * 16 + offset, set()).add(at)
        self._function(segment, offset)

    def _switch(self, segment, offset, operands):
        """Follows each case, when a jump goes through a table of them."""
        table = re.fullmatch(r"word ptr cs:\[bx \+ (0x[0-9a-f]+)\]", operands)
        if not table:
            return
        for i in range(self._cases(segment * 16 + offset)):
            case = self.program.word(segment * 16 + int(table.group(1), 16) + 2 * i)
            if abs(case - offset) > _SWITCH_REACH or segment * 16 + case >= self.program.code[segment]:
                return
            self._waiting.append((segment, case))

    def _cases(self, jump):
        """How many cases the switch at a jump has at most, by the check before it."""
        for at in range(jump - 1, jump - _SWITCH_CHECK, -1):
            _, name, operands = self.code.get(at, (0, "", ""))
            if name == "cmp" and operands.startswith("bx, "):
                return int(operands[4:], 0) + 1
        return _SWITCH_CASES

    def body(self, function):
        """A function's instructions in order: each one's place, name and operands."""
        first = bisect.bisect_left(self._places, function)
        after = bisect.bisect_right(self._starts, function)
        last = bisect.bisect_left(self._places, self._starts[after]) if after < len(self._starts) else None
        return [(at, *self.code[at][1:]) for at in self._places[first:last]]

    def function_of(self, at):
        """The start of the function a place is in."""
        return self._starts[max(0, bisect.bisect_right(self._starts, at) - 1)]

    def _note(self, segment, name, operands):
        """What an instruction's number is: a function, a place or a text."""
        if name == "lcall" and "," in operands:
            to, into = (int(x, 16) for x in re.split("[:,]", operands))
            return f"{to * 16 + into:05x}"
        if _NUMBER.fullmatch(operands) and (name == "call" or name[0] == "j"):
            return f"{segment * 16 + int(operands, 16):05x}" if segment else ""
        last = operands.split(",")[-1].strip()
        # Under 0x100 it's nearly always a count or a flag, and the C library's own messages are there.
        if name in ("mov", "push") and _NUMBER.fullmatch(last) and int(last, 16) >= 0x100:
            text = self.program.text(int(last, 16))
            return repr(text) if text else ""
        return ""

    def write(self, out, only=None):
        """Writes the listing, or one function of it."""
        for at in self._places if only is None else [line[0] for line in self.body(only)]:
            segment, name, operands = self.code[at]
            if at in self.functions:
                callers = sorted({self.function_of(c) for c in self.callers.get(at, ())})
                called = ", called by " + " ".join(f"{c:05x}" for c in callers) if callers else ""
                out.write(f"\n; {at:05x} ({segment:04x}:{at - segment * 16:04x}){called}\n")
            note = self._note(segment, name, operands)
            out.write(f"{at:05x} {name} {operands}".rstrip() + (f"   ; {note}" if note else "") + "\n")


def main():
    """Reads the command line and writes the listing."""
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("program")
    parser.add_argument("listing")
    parser.add_argument("--function", type=lambda x: int(x, 16), help="its address, in hexadecimal")
    options = parser.parse_args()
    listing = Listing(Program(options.program))
    if options.function is not None and options.function not in listing.functions:
        parser.error(f"no function starts at {options.function:x}")
    with open(options.listing, "w", encoding="ascii") as out:
        listing.write(out, options.function)
    print(f"{len(listing.functions)} functions, {len(listing.code)} instructions")


if __name__ == "__main__":
    main()
