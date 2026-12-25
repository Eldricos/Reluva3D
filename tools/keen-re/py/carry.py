# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors
"""Finds the functions and data of one program in another built from much the same code.

    carry.py <unpacked program> <unpacked program> <new list>

What was read in episode 1's program is found this way in 2's and 3's, and 4's
in 5's. Functions are matched by their instructions with the addresses left
out; then the addresses of matched instructions are paired. A line to each:

    function <address> <address> <how alike, 0 to 1> <instructions>
    data <address> <address> <how many places agree> <how many don't>

A match is a place to look, not a fact: read the code there.
"""

import collections
import difflib
import os
import re
import sys

# With -I, Python doesn't look for modules beside the script.
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from listing import Listing, Program  # noqa: E402 pylint: disable=wrong-import-position

_NUMBER = re.compile(r"0x[0-9a-f]+")
# Smaller numbers are places in a frame or structure, or constants, which stay the same from program to program.
_FIRST_ADDRESS = 0x200
# Functions less alike than this were found, by eye, to be different ones.
_ALIKE = 0.75


def _shape(name, operands):
    """An instruction with its addresses left out."""
    if name[0] == "j" or name in ("call", "lcall"):
        return name
    return name + " " + _NUMBER.sub(lambda m: m[0] if int(m[0], 16) < _FIRST_ADDRESS else "#", operands)


def _shapes(listing):
    """Each function's shape, and how many of each instruction are in it."""
    found = {}
    for function in sorted(listing.functions):
        shape = [_shape(name, operands) for _, name, operands in listing.body(function)]
        if shape:
            found[function] = (shape, collections.Counter(shape))
    return found


def _match(shape, count, others):
    """The other program's function most like this one, how alike they are, and what they share."""
    def roughly(other):
        return 2 * (count & other[1]).total() / (len(shape) + len(other[0]))

    likely = max(others, key=lambda f: roughly(others[f]))
    if roughly(others[likely]) < _ALIKE:
        return None
    matcher = difflib.SequenceMatcher(None, shape, others[likely][0], autojunk=False)
    return (likely, matcher.ratio(), matcher.get_matching_blocks()) if matcher.ratio() >= _ALIKE else None


def carry(first, second):
    """The functions of the first found in the second, and the data they use."""
    others = _shapes(second)
    functions = {}
    data = collections.defaultdict(collections.Counter)
    for function, (shape, count) in _shapes(first).items():
        found = _match(shape, count, others)
        if not found:
            continue
        other, alike, blocks = found
        functions[function] = (other, alike, len(shape))
        a, b = first.body(function), second.body(other)
        for i, j, length in blocks:
            for x, y in zip(a[i:i + length], b[j:j + length]):
                if x[1][0] == "j" or x[1] in ("call", "lcall"):
                    continue
                for old, new in zip(_NUMBER.findall(x[2]), _NUMBER.findall(y[2])):
                    if int(old, 16) >= _FIRST_ADDRESS:
                        data[int(old, 16)][int(new, 16)] += 1
    return functions, data


def main():
    """Compares the two programs named on the command line."""
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    first, second = (Listing(Program(path)) for path in sys.argv[1:3])
    functions, data = carry(first, second)
    with open(sys.argv[3], "w", encoding="ascii") as out:
        for old, (new, alike, size) in functions.items():
            out.write(f"function {old:05x} {new:05x} {alike:.2f} {size}\n")
        for old, found in sorted(data.items()):
            new, times = found.most_common(1)[0]
            out.write(f"data {old:04x} {new:04x} {times} {found.total() - times}\n")
    print(f"{len(functions)} of {len(first.functions)} functions found, and {len(data)} addresses")


if __name__ == "__main__":
    main()
