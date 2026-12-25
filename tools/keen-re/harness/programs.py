# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors
"""Where the five programs keep what a record needs.

Every number here was read from the player's own programs. Those of code
are offsets in the unpacked image, those of data in the data segment.
"""

from dataclasses import dataclass


@dataclass(frozen=True)
class Program:
    """One program: where it's stopped at a step, and what is read there."""

    file: str
    # Files the program writes, by name without the ending: a run starts without them.
    written: tuple
    # Where the data segment begins in the image.
    data: int

    # The code that waits for the clock, and where the program goes on
    # after it. `found` is what it is known by: an offset, and the words of
    # data named there with the opcodes before them.
    wait: int
    wait_end: int
    found: tuple
    # Room for the code that waits for the harness instead, which is run
    # only when a demo is played (and never in episodes 1 to 3), and the
    # segment it lies in.
    room: int
    segment: int
    # The return address of the step's call, how many calls above the wait
    # it is, and whether those calls are far.
    level_step: int
    map_step: int
    depth: int
    far: bool

    clock: int
    last_clock: int
    ticks: int
    # Additions to the clock in the timer's interrupt, taken out because
    # other code than the wait reads the clock.
    counts: tuple
    # Reads of the time of day that random numbers start from, replaced by a number.
    seeds: tuple
    # The place in the table of random numbers, as an offset in the image.
    random: int
    # The second maker of random numbers: its two places and first number.
    sums: int

    # The keys held, one of `key_size` bytes for each scan code, and the last one pressed.
    keys: int
    key_size: int
    last_key: int
    last_key_flag: int

    # The level being played, and the words that start another: each with
    # its value, None for the level's number.
    level: int
    map_level: int
    enter: tuple
    # Pointers to the map's planes, and its size; episodes 4 and 5 have the
    # size in the map's header, found by this list of segments.
    planes: tuple
    size: tuple
    headers: int

    # What is written each step: name, address, bytes ("h" for an address).
    numbers: tuple
    # What the game made of the keys (or a demo) for the step.
    controls: tuple
    # The objects: a table of so many bytes each with a count, or a list
    # with the place of its link.
    objects: int
    count: int
    each: int
    link: int
    fields: tuple
    # Doors, platforms and other things of episodes 1 to 3 that aren't objects.
    things: int
    thing_count: int
    # The demos of episodes 4 and 5: the word that says one is playing, the
    # word that asks for the short title, and where the title's first demo
    # is given its number.
    demo: int = 0
    short_title: int = 0
    first_demo: int = 0


# An object of episodes 1 to 3. Places are in 1/4096 of a tile.
_VORTICONS_FIELDS = (
    ("kind", 0, 2), ("active", 2, 2), ("x", 4, 4), ("y", 8, 4), ("left", 12, 4), ("top", 16, 4), ("right", 20, 4),
    ("bottom", 24, 4), ("move_x", 28, 2), ("move_y", 30, 2), ("speed_x", 32, 2), ("speed_y", 34, 2), ("w36", 36, 2),
    ("w38", 38, 2), ("picture", 40, 2), ("time", 42, 2), ("w44", 44, 2), ("w46", 46, 2), ("w48", 48, 2),
    ("think", 50, "h"), ("touch", 52, "h"))  # yapf: disable

# An object of episodes 4 and 5. Places are in 1/256 of a tile.
_GALAXY_FIELDS = (
    ("kind", 0, 2), ("active", 2, 2), ("clips", 6, 2), ("x", 10, 2), ("y", 12, 2), ("facing_x", 14, 2),
    ("facing_y", 16, 2), ("move_x", 18, 2), ("move_y", 20, 2), ("speed_x", 22, 2), ("speed_y", 24, 2), ("time", 26, 2),
    ("state", 28, "h"), ("picture", 30, 2), ("left", 34, 2), ("top", 36, 2), ("right", 38, 2), ("bottom", 40, 2),
    ("w54", 54, 2), ("w56", 56, 2), ("w58", 58, 2), ("w60", 60, 2), ("w62", 62, 2), ("w64", 64, 2), ("w66", 66, 2),
    ("w68", 68, 2))  # yapf: disable


def _vorticons(number, data, shift, wait_end, room, level_step, map_step, count, level, score, lives, things, thing_count,
               pogo, controls):
    """Episodes 1 to 3: the first part of their data is the same but for where it lies."""
    ticks = 0x5B14 + shift
    return Program(
        file=f"KEEN{number}.EXE", written=("CTLPANEL", "SCORES", "SAVED"), data=data, wait=0x25F, wait_end=wait_end,
        found=(0x25F, (b"\xa1", 0x5135 + shift), (b"\x2b\x06", 0x563E + shift), (b"\xa3", ticks)), room=room,
        segment=0, level_step=level_step, map_step=map_step, depth=0, far=False, clock=0x5135 + shift, last_clock=0x563E + shift, ticks=ticks,
        counts=(count, ), seeds=(), random=data + 0x5157 + shift, sums=0x5259 + shift, keys=0x502C + shift, key_size=1,
        last_key=0x50AC + shift, last_key_flag=0x80, level=level, map_level=80, enter=((0x6EC0 + shift, None), ),
        planes=(0x6C48 + shift, 0x6C4C + shift), size=(0x6C08 + shift, 0x6C58 + shift), headers=0,
        numbers=(("view_x", 0x6ED0 + shift, 4), ("view_y", 0x6ED4 + shift, 4), ("score", score, 4),
                 ("lives", lives, 2), ("shots", lives + 2, 2), ("pogo", pogo, 2), ("leaving", 0x6C60 + shift, 2)),
        controls=(("direction", controls, 2), ("jump", controls + 2, 2), ("pogo", controls + 4, 2)),
        objects=0x6EDA + shift, count=0x5DB4 + shift, each=54, link=0, fields=_VORTICONS_FIELDS, things=things,
        thing_count=thing_count)


def _galaxy(number, data, start, segment, step, clock, ticks, seed, random, keys, last_key, score, start_level, level,
            objects, view, controls, headers, demo, short_title, first_demo):
    """Episodes 4 and 5: the same engine, with its data in another order."""
    last = clock + 11
    return Program(
        file=f"KEEN{number}E.EXE", written=("CONFIG", "SAVEGAM"), data=data, wait=start + 0x29,
        wait_end=start + 0xC8, found=(start + 6, (b"\xa1", last + 2), (b"\x8b\x16", last), (b"\x3b\x06", clock + 2)),
        room=start + 0x30, segment=segment, level_step=step, map_step=step, depth=1, far=True, clock=clock, last_clock=last, ticks=ticks, counts=(), seeds=(seed, ), random=random, sums=0,
        keys=keys, key_size=2, last_key=last_key, last_key_flag=0, level=level, map_level=0,
        enter=((start_level, None), (start_level + 8, 4)), planes=(level - 6, level - 4, level - 2), size=(), headers=headers,
        numbers=(("view_x", view + 2, 2), ("view_y", view, 2), ("score", score, 4), ("lives", start_level + 2, 2),
                 ("shots", score + 8, 2), ("drops", score + 10, 2), ("leaving", start_level + 8, 2)),
        controls=(("x", controls + 8, 2), ("y", controls + 10, 2), ("jump", controls, 2), ("pogo", controls + 2, 2)),
        objects=objects, count=0, each=76, link=72, fields=_GALAXY_FIELDS, things=0, thing_count=0, demo=demo,
        short_title=short_title, first_demo=first_demo)


PROGRAMS = {
    1: _vorticons(1, data=0x13050, shift=0, wait_end=0x279, room=0x5B54, level_step=0x4CC5, map_step=0x7F3C, count=0xBFAB,
                  level=0x8304, score=0xAACA, lives=0xAAC6, things=0x7FD6, thing_count=0x8216, pogo=0xAA9A, controls=0x7FCA),
    2: _vorticons(2, data=0x17780, shift=-0x24, wait_end=0x279, room=0x2127, level_step=0x7A29, map_step=0x833B, count=0xB6C3,
                  level=0x803C, score=0x9AE0, lives=0x9ADC, things=0x9476, thing_count=0x96B6, pogo=0x9AB0, controls=0x946A),
    3: _vorticons(3, data=0x19820, shift=0x22C, wait_end=0x27D, room=0x20DC, level_step=0x82CD, map_step=0x8CDE, count=0xCA21,
                  level=0x828C, score=0x9D4A, lives=0x9D46, things=0x96C6, thing_count=0x9906, pogo=0x9D1A, controls=0x96BA),
    4: _galaxy(4, data=0x2EE70, start=0x17760, segment=0x1654, step=0x9093, clock=0xA53D, ticks=0xA54C, seed=0x1D039,
               random=0x1ED30, keys=0xC647, last_key=0xA545, score=0x7A50, start_level=0x7A68, level=0xA7ED, objects=0xA7D6, view=0xC751,
               controls=0xA7C6, headers=0xCBB1, demo=0x3BD6, short_title=0x7ADE, first_demo=0x3C2F),
    5: _galaxy(5, data=0x30340, start=0x186FD, segment=0x174E, step=0x8FFE, clock=0x9BA5, ticks=0x9BB4, seed=0x1DFD5,
               random=0x1FCD0, keys=0xBCAF, last_key=0x9BAD, score=0x6F4E, start_level=0x6F68, level=0x9E55, objects=0x9E3E, view=0xBDB9,
               controls=0x9E2E, headers=0xC2DF, demo=0x332C, short_title=0x6FDE, first_demo=0x3C29),
}
