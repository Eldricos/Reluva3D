# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors
"""Plays an original program from a list of keys and writes down each step.

    record.py <episode> <keys file> <record> [--game <folder>] [--seed <n>] [--twice]

The README beside this folder says what a list of keys and a record hold.
"""

import argparse
import os
import struct
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from compare import compare  # noqa: E402 pylint: disable=wrong-import-position
from original import KEYS, Original, Stuck  # noqa: E402 pylint: disable=wrong-import-position


def read_keys(path):
    """The commands of a list of keys, each with its line's number."""
    commands = []
    with open(path, encoding="utf-8") as f:
        for number, line in enumerate(f, 1):
            words = line.split("#")[0].split()
            if not words:
                continue
            name, arguments = words[0], words[1:]
            counted = {"level": 1, "demo": 1, "ticks": 1, "wait": 1, "place": 2, "finish": 0}
            named = {"press", "release", "tap", "answer"}
            if name in counted and len(arguments) == counted[name] and all(a.isdigit() for a in arguments):
                commands.append((number, name, [int(a) for a in arguments]))
            elif name in named and arguments and all(a in KEYS for a in arguments):
                commands.append((number, name, arguments))
            else:
                sys.exit(f"{path}:{number}: not understood: {line.strip()}")
    return commands


class Recorder:
    """Reads the state at each step and writes what changed."""

    def __init__(self, original, out):
        self._original = original
        self._out = out
        self._last = {}
        self._planes = None
        self._level = None
        self._before = 0
        self.steps = 0

    def _put(self, name, values):
        text = " ".join(values)
        if self._last.get(name) != text:
            self._last[name] = text
            self._out.write(f"  {name} {text}\n")

    def _objects(self):
        """The offsets of the objects in the data segment, in the order the game goes through them."""
        o, p = self._original, self._original.program
        if p.count:
            return [p.objects + i * p.each for i in range(o.number(p.count))]
        found, at = [], o.number(p.objects)
        while at and len(found) < 500:
            found.append(at)
            at = o.number(at + p.link)
        return found

    def _fields(self, at):
        o = self._original
        data = o.data(at, o.program.each)
        values = []
        for name, offset, size in o.program.fields:
            if size == "h":
                values.append(f"{name}={struct.unpack_from('<H', data, offset)[0]:04x}")
            else:
                signed = not (o.program.far and name in ("x", "y", "left", "top", "right", "bottom"))
                values.append(f"{name}={int.from_bytes(data[offset:offset + size], 'little', signed=signed)}")
        return values

    def _map(self):
        """The map's planes, as one row of words each."""
        o, p = self._original, self._original.program
        level = o.number(p.level)
        if p.far:
            header = o.number(p.headers + 2 * level)
            width, height = struct.unpack("<HH", o.at_segment(header, 18, 4))
            places = [(o.number(at), 0) for at in p.planes]
        else:
            width, height = (o.number(at) for at in p.size)
            places = [(o.number(at + 2), o.number(at)) for at in p.planes]
        size = width * height
        return width, [struct.unpack(f"<{size}H", o.at_segment(s, at, size * 2)) for s, at in places]

    def step(self, ticks, keys):
        """Writes the state the game stopped at, after a step of so many ticks with these keys held."""
        o, p = self._original, self._original.program
        level = o.number(p.level)
        if level != self._level:
            # A level waits twice before its first step; a record begins at the second.
            self._level, self._before = level, 2 if self.steps else 1
            self._last, self._planes = {}, None
        # On the map of episodes 1 to 3 the clock goes on from what came before, and
        # the last level's objects are still there; until a level's first step, Keen
        # and the controls are the map's.
        on_map = not p.far and level == p.map_level
        settled = p.far or not self._before
        self._before = max(0, self._before - 1)
        clock = "-" if on_map else o.number(p.last_clock, 4)
        random = int.from_bytes(o.image(p.random, 2), "little")
        held = "+".join(sorted(keys)) or "-"
        self._out.write(f"step {self.steps} ticks {ticks} clock {clock} random {random} keys {held}\n")
        self.steps += 1
        if settled and not on_map:
            self._put("controls", [f"{name}={o.number(at, size, True)}" for name, at, size in p.controls])
        self._put("state", [f"level={level}"] + [f"{name}={o.number(at, size, True)}" for name, at, size in p.numbers
                                                 if not (on_map and name == "leaving")])  # yapf: disable
        if p.sums:
            self._put("sums", [o.data(p.sums, 40).hex()])
        if on_map:
            x, y = struct.unpack("<2i", o.data(p.objects + 4, 8))
            self._put("keen", [f"x={x}", f"y={y}"])
        else:
            self._write_objects(settled)
        width, planes = self._map()
        if self._planes:
            for i, (old, new) in enumerate(zip(self._planes, planes)):
                if old != new:
                    for at in (a for a in range(len(new)) if a >= len(old) or old[a] != new[a]):
                        self._out.write(f"  map {i} {at % width} {at // width} {new[at]}\n")
        self._planes = planes

    def _write_objects(self, settled):
        """The objects, Keen among them once he's `settled`, and the tiles that move."""
        o, p = self._original, self._original.program
        seen = set()
        for order, at in enumerate(self._objects()):
            if order == 0 and not settled:
                continue
            name = f"object {order if p.count else format(at, '04x')}"
            fields = self._fields(at)
            seen.add(name)
            if p.count and fields[0] == "kind=0":
                fields = ["free"]
            self._put(name, fields)
        for name in [n for n in self._last if n.startswith("object ") and n not in seen]:
            del self._last[name]
            self._out.write(f"  {name} gone\n")
        if p.things:
            for i in range(o.number(p.thing_count)):
                self._put(f"thing {i}", [f"{v}" for v in struct.unpack("<4i10h", o.data(p.things + i * 36, 36))])


def play(original, commands, out):
    """Plays the commands from the start of the level they name."""
    recorder = Recorder(original, out)
    ticks = 3 if original.program.far else 6
    held = set()

    def steps(count):
        for _ in range(count):
            original.go(ticks)
            if original.wait() is None:
                raise Stuck(f"no step came after step {recorder.steps}: the game waits for an answer")
            recorder.step(ticks, held)

    recorder.step(0, held)
    for number, name, arguments in commands:
        try:
            if name == "ticks":
                ticks = arguments[0]
            elif name == "wait":
                steps(arguments[0])
            elif name == "place":
                original.place(*arguments)
            elif name == "finish":
                while original.wait() == original.program.level_step and original.in_demo():
                    original.go(3)
                    if original.wait() != original.program.level_step or not original.in_demo():
                        break
                    recorder.step(3, held)
            elif name in ("press", "release", "tap"):
                for key in arguments:
                    original.key(key, name != "release")
                    (held.discard if name == "release" else held.add)(key)
                if name == "tap":
                    steps(1)
                    for key in arguments:
                        original.key(key, False)
                        held.discard(key)
            elif name == "answer":
                original.go(ticks)
                for key in arguments:
                    if original.wait(0.5) is None:
                        original.tap(key)
                if original.wait() is None:
                    raise Stuck("the game still waits")
                recorder.step(ticks, held)
        except Stuck as problem:
            raise Stuck(f"line {number}: {problem}") from problem
    return recorder.steps


def _record(options, folder, commands, path):
    """Plays the commands in a new run of the program."""
    with tempfile.TemporaryDirectory(prefix="keen-re-") as work:
        original = Original(options.episode, folder, work, options.seed, options.cycles, options.show)
        try:
            start, arguments = (commands[0][1], commands[0][2]) if commands else ("", [])
            if start == "demo":
                original.play_demo(arguments[0])
            else:
                original.new_game()
                if start == "level":
                    original.enter_level(arguments[0])
            with open(path, "w", encoding="ascii") as out:
                out.write(f"keen{options.episode} seed {options.seed}\n")
                return play(original, commands[start in ("demo", "level"):], out)
        finally:
            original.close()


def main():
    """Reads the command line and makes one record."""
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("episode", type=int, choices=range(1, 6))
    parser.add_argument("keys", help="the list of keys")
    parser.add_argument("record", help="the file to write")
    parser.add_argument("--game", help="the game's folder (RELUVA_KEEN<episode> if left out)")
    parser.add_argument("--seed", type=int, default=0, help="where random numbers start, 0 to 255")
    parser.add_argument("--cycles", default="max", help="DOSBox's speed, as its settings file has it")
    parser.add_argument("--twice", action="store_true", help="play it again and compare the two records")
    parser.add_argument("--show", action="store_true", help="show DOSBox's window")
    options = parser.parse_args()
    folder = options.game or os.environ.get(f"RELUVA_KEEN{options.episode}")
    if not folder:
        parser.error(f"--game or RELUVA_KEEN{options.episode} has to name the game's folder")
    commands = read_keys(options.keys)
    try:
        steps = _record(options, folder, commands, options.record)
        print(f"{steps} steps written to {options.record}")
        if options.twice:
            with tempfile.TemporaryDirectory(prefix="keen-re-") as work:
                again = os.path.join(work, "again")
                _record(options, folder, commands, again)
                found = compare(options.record, again)
            if found:
                sys.exit(f"the second time it went differently:\n{found}")
            print("the same the second time")
    except Stuck as problem:
        sys.exit(f"{problem}")


if __name__ == "__main__":
    main()
