# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Lists MENU.EXE's functions, by following its code from the entry.

    python3 -I tools/wof-re/disasm.py [<from> <to>]

prints the functions between two offsets in the first segment (all of it
by default), each with what calls it, its instructions run together up to
each jump or call. Names come from docs/engines/wof/research/functions.txt.
"""

import collections
import os
import struct
import sys

from capstone import Cs, CS_ARCH_X86, CS_MODE_16

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from program import Program  # noqa: E402

NAMES = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../docs/engines/wof/research/functions.txt')
# The game and its libraries end here; what follows is data and overlays of the C runtime.
CODE_END = 0xb380

program = Program()
image = bytes(program.image)
decoder = Cs(CS_ARCH_X86, CS_MODE_16)
code = {}  # by place in the image
starts = set()
callers = collections.defaultdict(set)
waiting = [(program.cs, program.ip)]


def target(instruction):
    """Where a near jump or call goes, or None if a register or memory says."""
    if instruction.mnemonic[0] not in 'jcl' or not instruction.op_str.startswith('0x') or ',' in instruction.op_str:
        return None
    return int(instruction.op_str, 16) & 0xffff


def follow():
    """Decodes everything reached from what's waiting."""
    while waiting:
        segment, ip = waiting.pop()
        while segment * 16 + ip not in code:
            place = segment * 16 + ip
            i = next(decoder.disasm(image[place:place + 15], ip), None)
            if i is None:
                break
            code[place] = (segment, ip, i)
            after = (ip + i.size) & 0xffff
            to = target(i)
            if i.mnemonic == 'call' and to is not None:
                callers[to].add(ip)
                starts.add(to)
                waiting.append((segment, to))
            elif i.bytes[0] == 0x9a:
                offset, far = struct.unpack('<HH', i.bytes[1:5])
                waiting.append((far, offset))
            elif i.mnemonic == 'jmp':
                if to is None:
                    break
                after = to
            elif to is not None:
                waiting.append((segment, to))
            elif i.mnemonic in ('ret', 'retf', 'iret', 'hlt'):
                break
            ip = after


def names():
    found = {}
    for line in open(NAMES, encoding='utf-8'):
        if line.strip() and line[0] != '#':
            address, name = line.split()
            found[int(address, 16)] = name
    return found


def listing(first, last):
    name = names()
    targets = {target(i) for segment, _, i in code.values() if segment == 0 and i.mnemonic != 'call'} - {None}
    line = ''
    for place in sorted(code):
        segment, ip, i = code[place]
        if segment or not first <= ip < last:
            continue
        if ip in starts or ip in targets:
            if line.strip():
                print(line)
            line = '      '
        if ip in starts:
            print(f'\n## {ip:04x} {name.get(ip, "")}  <- ' + ' '.join(f'{c:x}' for c in sorted(callers[ip])))
        if ip in targets:
            line = f'{ip:04x}: '
        to = target(i)
        line += f'{i.mnemonic} {i.op_str if to is None else name.get(to, f"{to:04x}")}; '
        if i.mnemonic[0] == 'j' or i.mnemonic in ('call', 'ret'):
            print(line)
            line = '      '


starts.add(program.ip)
follow()
# Functions only reached through a pointer still start as the compiler's do.
for at in range(CODE_END):
    if image[at:at + 3] == b'\x55\x8b\xec' and at not in code:
        starts.add(at)
        waiting.append((0, at))
        follow()

if __name__ == '__main__':
    bounds = [int(a, 16) for a in sys.argv[1:]] or [0, CODE_END]
    if len(bounds) != 2:
        raise SystemExit(__doc__)
    listing(*bounds)
