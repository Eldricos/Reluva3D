#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Checks that the code takes its maths functions from common/maths.h,
makes what it needs of random numbers with common/random.h, and sorts so
that equals keep their order.

    python3 tools/check-maths.py [--github]

std::sin, std::pow and the like are each system's own, and can differ in
the last bit from one to another, so a game or a test's record would too
(docs/common/maths.md). It lists each use of one in src/ and tests/, by
std::, :: or its bare name, and exits with 1 if there is any. A bare name
is let be in a file that defines a function of that name itself.

So are std::uniform_int_distribution and its like, std::shuffle, std::rand
and such: each library makes other numbers of the same seed
(docs/common/random.md). The generators (std::mt19937...) are the same
everywhere, except std::default_random_engine.

Nor does the standard say what order std::sort leaves equals in: with a
comparison (other than std::greater, of whole values) it has to be
std::stable_sort. std::partial_sort and std::nth_element have no such form.

--github also marks them on the pull request's lines.

A use that has to stay gets // NOLINT(reluva-maths): reason, on its line
or, as NOLINTNEXTLINE, the line before; or NOLINTBEGIN and NOLINTEND
around several.
"""

import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# maths.h has these; the others need adding to it (third_party/musl) first.
OURS = ["acos", "asin", "atan", "atan2", "cos", "cosh", "exp", "exp2", "hypot", "log", "log10", "log1p", "log2", "pow", "sin", "sinh", "tan", "tanh"]
OTHERS = ["acosh", "asinh", "atanh", "cbrt", "erf", "erfc", "expm1", "lgamma", "tgamma"]
NAMES = "|".join(sorted(OURS + OTHERS, key=len, reverse=True))

QUALIFIED = re.compile(rf"(?<!\w)(?:std)?::\s*({NAMES})([fl]?)\b(?=\s*[(,;)}}])")
# `log` and `exp` alone are too common as names of other things.
BARE = re.compile(rf"(?<![\w:.>~])(?!(?:log|exp)\b)({NAMES})([fl]?)\s*\(")
# Its sine and cosine are the system's.
STD_ONLY = re.compile(r"\bstd::(polar)\b")

RANDOM = re.compile(
    r"(\bstd::(?:ranges::)?(?:\w+_distribution|shuffle|sample|random_shuffle|generate_canonical|default_random_engine|s?rand)"
    r"|(?<![\w:>])::s?rand)\b")

SORT = re.compile(r"\bstd::(?:ranges::)?(sort|partial_sort|partial_sort_copy|nth_element)\s*\(")

# Comments and literals, raw strings (the shaders' text) first.
SKIP = re.compile(
    r'R"([^\s()\\]{0,16})\(.*?\)\1"|//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|(?<![0-9a-fA-F])\'(?:\\.|[^\'\\\n])+\'', re.S)


def blanked(text):
    """The text with comments and literals as spaces, its lines kept."""
    return SKIP.sub(lambda m: re.sub(r"[^\n]", " ", m[0]), text)


def allowed_lines(lines):
    """The lines (from 0) that NOLINT comments let be."""
    out = set()
    inside = False
    for i, line in enumerate(lines):
        if "NOLINTBEGIN(reluva-maths)" in line:
            inside = True
        if inside or "NOLINT(reluva-maths)" in line:
            out.add(i)
        if "NOLINTNEXTLINE(reluva-maths)" in line:
            out.add(i + 1)
        if "NOLINTEND(reluva-maths)" in line:
            inside = False
    return out


def arguments(code, start):
    """The arguments of the call whose bracket is at `start`."""
    depth = 0
    out = []
    begin = start + 1
    for i in range(start, len(code)):
        if code[i] in "([{":
            depth += 1
        elif code[i] in ")]}":
            depth -= 1
        if depth == 0 or (depth == 1 and code[i] == ","):
            out.append(code[begin:i].strip())
            begin = i + 1
        if depth == 0:
            break
    return out


def findings(text):
    """(line from 1, the function as written) of each use in a file's text."""
    code = blanked(text)
    allowed = allowed_lines(text.split("\n"))
    found = []
    for rx in (QUALIFIED, BARE, STD_ONLY, RANDOM):
        for m in rx.finditer(code):
            name = m[1]
            if rx is BARE and re.search(rf"^(?!\s*(?:return|else)\b)[\w:<>&* ]+[ &*]{name}\([^;]*?\)[^;]*?\{{", code, re.M):
                continue
            line = code.count("\n", 0, m.start())
            if line not in allowed:
                found.append((line + 1, re.sub(r"[\s(]", "", m[0])))
    for m in SORT.finditer(code):
        given = arguments(code, m.end() - 1)
        if m[1] == "sort" and (len(given) < 3 or given[2].startswith("std::greater<")):
            continue
        line = code.count("\n", 0, m.start())
        if line not in allowed:
            found.append((line + 1, re.sub(r"[\s(]", "", m[0])))
    return sorted(found)


# The rule's own check: a text, and how many uses it holds.
CASES = [
    ("x = std::sin(a);", 1),
    ("x = ::cosf(a) + std::powf(a, b);", 2),
    ("x = sin(a);", 1),
    ("std::transform(a, b, c, std::exp);", 1),
    ("x = maths::sin(a); y = std::sqrt(a); log(line); this->tan(a); p.pow(a);", 0),
    ('// std::sin(a)\nputs("std::sin(a)"); R"msl(std::sin(a))msl";', 0),
    ("x = std::sin(a); // NOLINT(reluva-maths): a test", 0),
    ("std::uniform_int_distribution<int>(0, 5)(g); std::shuffle(a, b, g); std::srand(1); x = ::rand();", 4),
    ("std::mt19937 g(1); std::random_device d; x = random::unit(g); y = rand(); z = Actor::rand();", 0),
    ("std::sort(a, b, [](int x, int y) { return x < y; }); std::nth_element(a, b, c);", 2),
    ("std::sort(a, f(b, c)); std::sort(a, b, std::greater<int>()); std::stable_sort(a, b, less);", 0),
    ("Real sin(Real a) {\n    return a;\n}\nReal b = sin(c);", 0),
]


def main(argv):
    for text, wanted in CASES:
        got = findings(text)
        if len(got) != wanted:
            print(f"check-maths.py's own rule finds {got} in {text!r}, not {wanted}")
            return 1
    names = subprocess.run(["git", "ls-files", "src", "tests"], cwd=ROOT, check=True, capture_output=True, text=True)
    count = 0
    for path in names.stdout.split("\n"):
        full = os.path.join(ROOT, path)
        if path == "src/common/maths.h" or not path.endswith((".cpp", ".h", ".c")) or not os.path.isfile(full):
            continue
        with open(full, encoding="utf-8", errors="replace") as f:
            text = f.read()
        for line, name in findings(text):
            count += 1
            if SORT.match(name + "("):
                message = f"{name}: use std::stable_sort, which keeps equals in the same order on every system"
            else:
                header = "random" if RANDOM.match(name) else "maths"
                message = f"{name}: use common/{header}.h's, the same on every system"
            print(f"{path}:{line}: {message}")
            if "--github" in argv:
                print(f"::error file={path},line={line}::{message}")
    print(f"{count} use{'' if count == 1 else 's'} of the system's maths functions, random numbers and sorting")
    return 1 if count else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
