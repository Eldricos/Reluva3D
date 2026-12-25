#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Whole games between computer players, by EGACLUE.EXE's own code (04b9:0793)
with nothing drawn and nobody waited for: what its alerts say, and what the
game was like then. As reluva-tool cluemd game prints them, or, with the
tool, compared with it for several games of each seed from FIRST to LAST.

    python3 -I emu/computers.py EGACLUE.EXE SEED KINDS [fast] [quiet] [levels]
    python3 -I emu/computers.py EGACLUE.EXE path/to/reluva-tool FIRST LAST

KINDS is who plays each suspect, in order: 0 for nobody, 1 to 3 for a
computer of that level, as "1230000000". "fast" is Fast Game, and "quiet" is
without Comments. "levels" sets the bits that say which level a computer is,
as the original never does (docs/engines/cluemd/systems/computers.md).
"""

import os
import random
import subprocess
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import unicorn
from original import LOADED, Original
from unicorn import x86_const as x86

SETTINGS = 0x3702
PLAYERS = 0x371E
PLAYER_SIZE = 0x162
CURRENT = 0x3704
DICE = 0x3709
OUT = 0x200
COMPUTER = 0x400
KIND_SHIFT = 13
LEVEL_SHIFT = 11
COMMENTS = 0x8000
FAST = 0x4000
CLOAK_ROOM = 187
SOLVED = 5
MOST_LINES = 2000  # some games never end
ALERT = (0x0B90, 0x016E)
# What draws, waits, makes a sound or looks at the mouse, for which 0 will do.
NOT_NEEDED = (
    (0x0152, 0x0009),  # the pointer
    (0x0152, 0x0025),
    (0x0152, 0x1FDD),  # colours
    (0x0152, 0x2044),
    (0x0152, 0x213A),  # the board's small pictures
    (0x0152, 0x2305),
    (0x0152, 0x23AB),  # a room from near
    (0x0B31, 0x024B),
    (0x0B90, 0x0000),  # the menus
    (0x0B90, 0x0046),
    (0x0B90, 0x0085),
    (0x00A4, 0x0008),  # the whole screen
    (0x00A4, 0x0162),  # what the player does
    (0x0119, 0x000F),  # sounds
    (0x0119, 0x0032),
    (0x0BF8, 0x00A0),  # time
    (0x0152, 0x1DD0),
    (0x0649, 0x000A),  # the history
)


class Games:
    def __init__(self, path):
        self.game = Original(path)
        for segment, offset in NOT_NEEDED + (ALERT,):
            answer = int((segment, offset) == ALERT)
            self.game.uc.mem_write(at(segment, offset), b"\xb8" + answer.to_bytes(2, "little") + b"\xcb")
        self.game.uc.hook_add(unicorn.UC_HOOK_CODE, self.alert, begin=at(*ALERT), end=at(*ALERT))
        self.untouched = self.game.read(0, 0x5000)

    def alert(self, uc, address, size, data):
        sp = uc.reg_read(x86.UC_X86_REG_SP)
        stack = uc.reg_read(x86.UC_X86_REG_SS) * 16 + sp
        offset, segment = (int.from_bytes(uc.mem_read(stack + at, 2), "little") for at in (6, 8))
        text = bytes(uc.mem_read(segment * 16 + offset, 400)).split(b"\0")[0].decode("latin-1")
        players = [self.game.read(PLAYERS + who * PLAYER_SIZE, PLAYER_SIZE) for who in range(10)]
        known = b"".join(player[15 : 15 + 11 * 30] for player in players if player[1] & COMPUTER >> 8)
        self.lines.append(
            "%s | %d, %d %d, %s, %08x"
            % (
                text,
                self.game.read(CURRENT, 1)[0],
                *self.game.read(DICE, 2),
                " ".join(str(player[2]) for player in players),
                zlib.crc32(known),
            )
        )
        if len(self.lines) == MOST_LINES:
            uc.emu_stop()

    def play(self, seed, kinds, options):
        """The lines of one game, dealt as the set-up screen does (0452:00a0)."""
        self.lines = []
        self.game.write(0, self.untouched)
        self.game.call(0x0E31, 0x0023, seed)
        flags = COMMENTS * ("quiet" not in options) | FAST * ("fast" in options)
        self.game.write(SETTINGS, flags.to_bytes(2, "little"))
        for who, kind in enumerate(kinds):
            flags = (kind + 1 << KIND_SHIFT | COMPUTER) if kind else OUT
            if kind and "levels" in options:
                flags |= kind - 1 << LEVEL_SHIFT
            player = flags.to_bytes(2, "little") + CLOAK_ROOM.to_bytes(2, "little")
            self.game.write(PLAYERS + who * PLAYER_SIZE, player.ljust(PLAYER_SIZE, b"\0"))
        self.game.call(0x0392, 0x029C)
        try:
            solved = self.game.call(0x04B9, 0x0793, 0, count=0) == SOLVED
        except RuntimeError:
            if len(self.lines) < MOST_LINES:
                raise
            solved = False
        self.lines.append("solved" if solved else "not solved")
        return "\n".join(self.lines) + "\n"


def at(segment, offset):
    return (LOADED + segment) * 16 + offset


def main():
    games = Games(sys.argv[1])
    if sys.argv[2].isdigit():
        kinds = [int(kind) for kind in sys.argv[3]]
        sys.stdout.write(games.play(int(sys.argv[2]), kinds, sys.argv[4:]))
        return
    first, last = int(sys.argv[3]), int(sys.argv[4])
    solved = compared = 0
    for seed in range(first, last + 1):
        choose = random.Random(seed)
        for count in (3, 6, 10, choose.randint(3, 10)):
            playing = choose.sample(range(10), count)
            kinds = [choose.randint(1, 3) * (who in playing) for who in range(10)]
            options = [word for word in ("fast", "quiet", "levels") if choose.randint(0, 1)]
            words = ["".join(str(kind) for kind in kinds)] + options
            command = [sys.argv[2], "cluemd", "game", os.path.dirname(sys.argv[1]), str(seed)] + words + ["original"]
            ours = subprocess.run(command, capture_output=True, text=True, check=True).stdout
            theirs = games.play(seed, kinds, options)
            if ours != theirs:
                sys.exit("seed %d, %s: not the same" % (seed, " ".join(words)))
            compared += 1
            solved += theirs.endswith("\nsolved\n")
    print("%d games, all the same; %d solved" % (compared, solved))


main()
