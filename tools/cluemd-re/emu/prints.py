#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""What Print Note (0a11:0055) and Print Game (0a11:0347) send to the printer,
by EGACLUE.EXE's own code, for a saved game: that's the game's memory as it
was (docs/engines/cluemd/formats/saves.md). Or, with the tool, compared with
the text reluva-tool cluemd printed writes, which has no pages. Where nobody
answered, the original puts a space over a letter of some line it wrote
before, so a letter less in a line of its own is counted, but let through.

    python3 -I emu/prints.py EGACLUE.EXE notes|game SAVED-GAME
    python3 -I emu/prints.py EGACLUE.EXE path/to/reluva-tool SAVED-GAME...
"""

import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import unicorn
from original import DATA, LOADED, Original
from unicorn import x86_const as x86

STATE = 0x3702
STATE_SIZE = 3568
HISTORY = 0x36FE  # where the history is
FREE = 0x5000  # an address nothing is at, for it
WHAT = {"notes": 0x0055, "game": 0x0347}
PRINT = (0x0BF8, 0x0A05)  # one character; 0 if the printer took it
PAGE = "\f"


def printed(path, what, saved):
    game = Original(path)
    out = bytearray()

    def take(uc, address, size, data):
        sp = uc.reg_read(x86.UC_X86_REG_SP)
        out.append(uc.mem_read(uc.reg_read(x86.UC_X86_REG_SS) * 16 + sp + 4, 1)[0])

    at = (LOADED + PRINT[0]) * 16 + PRINT[1]
    game.uc.mem_write(at, b"\x31\xc0\xcb")
    game.uc.hook_add(unicorn.UC_HOOK_CODE, take, begin=at, end=at)
    game.write(STATE, saved[:STATE_SIZE])
    game.write(FREE, saved[STATE_SIZE:])
    game.write(HISTORY, FREE.to_bytes(2, "little") + (LOADED + DATA).to_bytes(2, "little"))
    game.call(0x0A11, WHAT[what])
    return out.decode("latin-1").replace("\n\r", "\n").replace("\r\n", "\n")


def without_pages(text):
    """Every page's lines, but for the heading of all after the first."""
    pages = text.split(PAGE)
    heading = 3
    lines = pages[0].splitlines()
    for page in pages[1:]:
        lines += page.splitlines()[heading:]
    return [line.rstrip() for line in lines]


def lost_letters(ours, theirs):
    """How many letters the original's lines are short of; None if they differ otherwise."""
    if len(ours) != len(theirs):
        return None
    lost = 0
    for a, b in zip(ours, theirs):
        wrong = [i for i in range(80) if a.ljust(80)[i] != b.ljust(80)[i]]
        if len(wrong) > 1 or any(b.ljust(80)[i] != " " for i in wrong):
            return None
        lost += len(wrong)
    return lost


def main():
    path = sys.argv[1]
    if sys.argv[2] in WHAT:
        with open(sys.argv[3], "rb") as file:
            print(printed(path, sys.argv[2], file.read()), end="")
        return
    different = 0
    for name in sys.argv[3:]:
        with open(name, "rb") as file:
            saved = file.read()
        for what in WHAT:
            command = [sys.argv[2], "cluemd", "printed", os.path.dirname(path) or ".", what, name]
            ours = subprocess.run(command, capture_output=True, text=True, check=True).stdout.splitlines()
            theirs = without_pages(printed(path, what, saved))
            lost = lost_letters(ours, theirs)
            result = "different" if lost is None else "the same, but for %d letters" % lost if lost else "the same"
            print("%s, %s: %d lines, %s" % (os.path.basename(name), what, len(theirs), result))
            different += lost is None
    sys.exit(1 if different else 0)


if __name__ == "__main__":
    main()
