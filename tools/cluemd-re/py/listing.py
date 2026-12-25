#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""One of the game's programs disassembled, following its code from its entry
and from every far call its relocations show.

    python3 -I listing.py PROGRAM                  every function
    python3 -I listing.py PROGRAM SEG:OFF...       only these
    python3 -I listing.py PROGRAM --functions      where each starts, and its size
    python3 -I listing.py PROGRAM --devices        its interrupts and ports, and how often

Code reached only through a table of near offsets isn't found.
"""

import collections
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # the sibling module, also under -I
import capstone
from capstone import x86
from unpack import unpack

ENDS = ("jmp", "ljmp", "ret", "retf", "iret")
LOOPS = ("loop", "loope", "loopne", "jcxz")


def disassemble(program):
    """Every instruction found, by its place in the image, as (segment, offset,
    size, mnemonic, operands), and the places where functions start."""
    image = program.image
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_16)
    md.detail = True
    code, functions = {}, set()
    todo = [(program.cs, program.ip)]
    for r in program.relocations:
        if r >= 3 and image[r - 3] in (0x9A, 0xEA):  # a far call or jump
            offset, segment = struct.unpack_from("<HH", image, r - 2)
            todo.append((segment, offset))
            if image[r - 3] == 0x9A:
                functions.add(segment * 16 + offset)
    while todo:
        segment, offset = todo.pop()
        while segment * 16 + offset not in code:
            at = segment * 16 + offset
            i = next(md.disasm(image[at : at + 16], offset), None)
            if i is None:
                break
            code[at] = (segment, offset, i.size, i.mnemonic, i.op_str)
            near = len(i.operands) == 1 and i.operands[0].type == x86.X86_OP_IMM
            if near and (i.group(capstone.CS_GRP_JUMP) or i.mnemonic in LOOPS or i.mnemonic == "call"):
                target = i.operands[0].imm & 0xFFFF
                todo.append((segment, target))
                if i.mnemonic == "call":
                    functions.add(segment * 16 + target)
            if i.mnemonic in ENDS:
                break
            offset += i.size
    return code, functions


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    code, functions = disassemble(unpack(sys.argv[1]))
    wanted = sys.argv[2:]
    if wanted == ["--devices"]:
        used = collections.Counter((m, ops) for *_, m, ops in code.values() if m in ("int", "in", "out"))
        for (mnemonic, operands), count in used.most_common():
            print("%5d  %s %s" % (count, mnemonic, operands))
        return
    listed = collections.defaultdict(list)
    function = None
    for at in sorted(code):
        segment, offset, *_ = code[at]
        if at in functions or function is None or not function.startswith("%04x:" % segment):
            function = "%04x:%04x" % (segment, offset)
        listed[function].append(at)
    if wanted == ["--functions"]:
        for name, places in listed.items():
            print("%s %6d" % (name, sum(code[at][2] for at in places)))
        print("%d functions, %d bytes" % (len(listed), sum(i[2] for i in code.values())))
        return
    for name in wanted or listed:
        if name.lower() not in listed:
            sys.exit("%s: no function starts there" % name)
        print("\n; %s" % name.lower())
        for at in listed[name.lower()]:
            segment, offset, _, mnemonic, operands = code[at]
            print("%04x:%04x  %s %s" % (segment, offset, mnemonic, operands))


if __name__ == "__main__":
    main()
