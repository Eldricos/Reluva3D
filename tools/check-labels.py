#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Checks that the launcher's and the data viewer's labels are in Title Case.

    python3 tools/check-labels.py [--github] [--fix]

A label names something: a button, menu, tab, header, column, checkbox, a
field in the details panel, a viewer's page. It is written in Title Case:
every word starts with a capital but the small words below, which stay
lowercase unless they come first or last ("Add to Collection", "Backup
and Restore"). Sentences (tooltips, messages, notes, errors, key help, a
game's description) are left as they are written, and aren't checked.

What it reads:
  - src/gui/ and src/devtools/ (the launcher, and the viewer's Tests
    window): the first argument of the ImGui calls that take a label
    (LABEL_CALLS) and of the launcher's own helpers that do (HELPERS);
  - src/engines/: each page's name (Page::name), and in the viewers'
    pages/ folders the fixed start of each window title;
  - the Import Game window's buttons an engine names (ImportPlan's
    addFolderLabel and addPatchLabel), there and in src/common/detection.h.
A label that's a variable isn't checked here; the labels the engines give
the launcher (settings, their choices, game actions) are checked by the
gui.unit.labels test, by the same rule (src/gui/title_case.h, which must
stay alike). It prints each label that breaks the rule, with what it
should be, and exits with 1 if there is any.

--fix rewrites them in place, every literal of the same text in the files
it reads: an ImGui window or popup's title is also its id, so OpenPopup's
changes with it. Look at the diff.
"""

import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FOLDERS = [os.path.join(ROOT, "src", "gui"), os.path.join(ROOT, "src", "devtools")]

# Kept lowercase inside a label. Particles that are also adverbs
# (up, off, on, in, out, over) may be either: "Back Up Saves", "Turn off".
SMALL = {
    "a", "an", "the", "and", "but", "or", "nor", "for", "so", "yet", "as", "at", "by", "of", "to", "via", "vs",
    "per", "from", "into", "onto", "with",
}
EITHER = {"up", "off", "on", "in", "out", "over"}
# Names that start in lowercase, kept as they are.
NAMES = {"ctest", "ctest's", "id", "ishell"}
# Prefixes after which a hyphenated word goes on in lowercase ("Re-arm").
PREFIXES = {"re", "pre", "non", "co", "anti", "multi", "sub", "un", "self"}

LABEL_CALLS = (
    "Button SmallButton MenuItem BeginMenu Checkbox RadioButton SeparatorText CollapsingHeader BeginTabItem "
    "TreeNode TreeNodeEx TableSetupColumn BeginCombo Combo SliderInt SliderFloat InputText InputTextWithHint "
    "InputInt InputFloat DragInt DragFloat ColorEdit3 ColorEdit4 BeginPopupModal Begin Selectable"
).split()
# The launcher's helpers that show their first argument as a label.
HELPERS = ["heading", "field", "percent", "toggle", "axis", "meter", "report"]

# In the engines (their data viewers' pages, and the pages a game shows
# before it starts): a page's name, and the fixed start of a window title,
# which goes on with what's shown ("Images 3/120: ...").
NAME = re.compile(r"\bname\(\)\s*const(?:\s+override)?\s*\{\s*return\s*")
TITLE = re.compile(r"\bsetWindowTitle\s*\(")
# The buttons an engine gives the Import Game window (ImportPlan).
IMPORT_BUTTON = re.compile(r"\b(?:addFolderLabel|addPatchLabel)\s*=\s*")
CALL = re.compile(r"(?:ImGui::(%s)|\b(%s))\s*\(" % ("|".join(LABEL_CALLS), "|".join(HELPERS)))
LITERAL = re.compile(r'"((?:[^"\\\n]|\\.)*)"')


def first_argument(text, start):
    """The text of the call's first argument, from just after its '('."""
    depth = 0
    i = start
    while i < len(text):
        c = text[i]
        if c == '"':
            m = LITERAL.match(text, i)
            i = m.end() if m else i + 1
            continue
        if c == "'":
            i = text.index("'", i + 2 if text[i + 1] == "\\" else i + 1) + 1
            continue
        if c in "([{":
            depth += 1
        elif c in ")]}":
            if depth == 0:
                return start, i
            depth -= 1
        elif c == "," and depth == 0:
            return start, i
        i += 1
    return start, i


def shown(label):
    """What ImGui shows of `label`: the part before its "##" id."""
    return label.split("##", 1)[0]


def checked_word(word):
    """Whether `word` is a word the rule is about, not a name, a number or code."""
    core = word.strip("()[]\"'.,:;!?")
    if not core or not core[0].isascii() or not core[0].isalpha():
        return False
    return all((c.isascii() and c.isalpha()) or c in "'-" for c in core)


def title_case(label):
    """`label` in Title Case, as the launcher writes its labels."""
    words = label.split(" ")
    real = [i for i, w in enumerate(words) if checked_word(w)]
    out = list(words)
    for n, i in enumerate(real):
        word = words[i]
        lead = len(word) - len(word.lstrip("(\"'"))
        core = word[lead:]
        bare = core.rstrip(")]\"'.,:;!?").lower()
        # After a colon or an opening bracket a new phrase starts.
        starts = i == 0 or words[i - 1].endswith(":") or lead > 0
        ends = n == len(real) - 1
        if bare in NAMES:
            continue
        if bare in SMALL and not starts and not ends:
            out[i] = word[:lead] + core[0].lower() + core[1:]
        elif bare in EITHER and not starts and not ends:
            continue
        else:
            out[i] = word[:lead] + hyphenated(core[0].upper() + core[1:])
    return " ".join(out)


def hyphenated(word):
    """`word` with each part after a hyphen capitalised, but after a prefix."""
    parts = word.split("-")
    for i in range(1, len(parts)):
        if parts[i] and parts[i][0].isalpha() and parts[i - 1].lower() not in PREFIXES:
            parts[i] = parts[i][0].upper() + parts[i][1:]
    return "-".join(parts)


# The same cases as tests/gui/labels.cpp's, so the two rules stay alike.
CASES = [
    ("Backup and restore", "Backup and Restore"),
    ("add to favourites", "Add to Favourites"),
    ("Sort by", "Sort By"),
    ("Back up saves", "Back up Saves"),
    ("Back Up Saves", "Back Up Saves"),
    ("Live force-feedback recovery", "Live Force-Feedback Recovery"),
    ("Re-arm physical capture", "Re-arm Physical Capture"),
    ("Window title: language", "Window Title: Language"),
    ("Native controls (experimental)", "Native Controls (Experimental)"),
    ("High Color (16-bit)", "High Color (16-bit)"),
    ("2x where it fits, else 1x", "2x Where It Fits, Else 1x"),
    ("Open reluva.ini", "Open reluva.ini"),
    ("Delete profile...", "Delete Profile..."),
    ("The game's own controls", "The Game's Own Controls"),
    ("Stop the music of the island", "Stop the Music of the Island"),
    ("60 a second", "60 a Second"),
    ("Show ctest's output", "Show ctest's Output"),
    ("", ""),
]


def unescaped(literal):
    return literal.replace('\\"', '"')


def sources():
    """Each file the labels are checked in, with what to look for in it."""
    for folder in FOLDERS:
        for name in sorted(os.listdir(folder)):
            if name.endswith((".cpp", ".h")):
                yield os.path.join(folder, name), [(CALL, False)]
    yield os.path.join(ROOT, "src", "common", "detection.h"), [(IMPORT_BUTTON, True)]
    engines = os.path.join(ROOT, "src", "engines")
    for top, _, names in sorted(os.walk(engines)):
        for name in sorted(names):
            if not name.endswith((".cpp", ".h")):
                continue
            path = os.path.join(top, name)
            looks = [(NAME, False), (IMPORT_BUTTON, True)]
            if os.path.basename(top) == "pages":
                looks.append((TITLE, True))
            yield path, looks


def main():
    for label, wanted in CASES:
        if title_case(label) != wanted:
            print(f"check-labels.py's own rule gives \"{title_case(label)}\" for \"{label}\", not \"{wanted}\"")
            return 2
    github = "--github" in sys.argv
    fix = "--fix" in sys.argv
    problems = []
    renames = {}
    for path, looks in sources():
        with open(path, encoding="utf-8") as f:
            text = f.read()
        for pattern, first_only in looks:
            for call in pattern.finditer(text):
                begin, end = first_argument(text, call.end())
                for literal in list(LITERAL.finditer(text, begin, end))[:1 if first_only else None]:
                    label = shown(unescaped(literal.group(1)))
                    if not label.strip() or "%" in label:
                        continue
                    wanted = title_case(label)
                    if wanted != label:
                        line = text.count("\n", 0, literal.start()) + 1
                        rel = os.path.relpath(path, ROOT)
                        problems.append((rel, line, label, wanted))
                        renames[literal.group(1)] = literal.group(1).replace(label.replace('"', '\\"'),
                                                                             wanted.replace('"', '\\"'), 1)
    for rel, line, label, wanted in problems:
        if github:
            print(f"::error file={rel},line={line}::Label not in Title Case: \"{label}\" (\"{wanted}\")")
        else:
            print(f"{rel}:{line}: \"{label}\" should be \"{wanted}\"")
    if fix and renames:
        for path, _ in sources():
            with open(path, encoding="utf-8") as f:
                text = f.read()
            new = LITERAL.sub(lambda m: '"%s"' % renames.get(m.group(1), m.group(1)), text)
            if new != text:
                with open(path, "w", encoding="utf-8") as f:
                    f.write(new)
    print(f"{len(problems)} labels not in Title Case")
    return 1 if problems and not fix else 0


if __name__ == "__main__":
    sys.exit(main())
