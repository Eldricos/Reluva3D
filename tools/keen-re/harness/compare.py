# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors
"""Compares two records step by step and shows where they first part.

    compare.py <record> <record>

Ends with 0 when they're the same, and 1 when they aren't.
"""

import sys


def _steps(path):
    """The record's steps, each a list of its lines, the heading line first."""
    steps = [[]]
    with open(path, encoding="ascii") as f:
        for line in f:
            if line.startswith("step "):
                steps.append([])
            steps[-1].append(line.rstrip("\n"))
    return steps


# How many words name what a line is about, where it isn't one.
_NAMES = {"object": 2, "thing": 2, "map": 4}


def _split(line):
    """A line's name, which stays from step to step, and its values."""
    words = line.split(" ")
    count = _NAMES.get(words[0], 1)
    return " ".join(words[:count]), words[count:]


def _difference(a, b):
    """What two lines differ in, in words."""
    name, values = _split(a.strip())
    other, others = _split(b.strip())
    if name != other or len(values) != len(others):
        return [f"- {a.strip()}", f"+ {b.strip()}"]
    return [f"{name}: " + ", ".join(f"{x} against {y}" for x, y in zip(values, others) if x != y)]


def compare(first, second):
    """A description of the first step that differs, or None."""
    a, b = _steps(first), _steps(second)
    for x, y in zip(a, b):
        if x == y:
            continue
        found = [f"{x[0]}" if x[0] == y[0] else f"{x[0]}\n  against {y[0]}"]
        old = {_split(line.strip())[0]: line for line in x[1:]}
        new = {_split(line.strip())[0]: line for line in y[1:]}
        for name in dict.fromkeys([*old, *new]):
            if old.get(name) == new.get(name):
                continue
            if name in old and name in new:
                found += ["  " + line for line in _difference(old[name], new[name])]
            else:
                found.append(f"  only in the {'first' if name in old else 'second'}: {(old.get(name) or new[name]).strip()}")
        return "\n".join(found)
    if len(a) != len(b):
        return f"the same for {min(len(a), len(b)) - 1} steps, then one ends"
    return None


def main():
    """Compares the two records named on the command line."""
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    found = compare(sys.argv[1], sys.argv[2])
    print(found or "the same")
    sys.exit(1 if found else 0)


if __name__ == "__main__":
    main()
