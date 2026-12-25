# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Records what MENU.EXE draws, so Reluva can do the same and compare:

    reluva-tool wof font <font file>
    python3 -I tools/wof-re/screens.py <out folder> <keys> <seconds> --font <font file>
    reluva-tool wof screens <game folder> <out folder>
    reluva-tool wof rounds <game folder> <out folder>

The other options are pc.py's. Reluva's own letters stand in for the
PC's ROM, so that text can be compared too. In <out folder>/calls.txt, each
of the game's drawing functions that ran has

    <name> <arguments>       numbers, and texts between | and |
    < <frame>                the screen as it started
    > <frame> <ticks>        each screen it then showed, and for how long

A frame is the number of a screen in frames.bin, each 16,000 bytes: 320x200
pixels of two bits, row after row. Its ticks are the timer's, until the next
one was drawn; the last has none.

<out folder>/rounds.txt has the three rounds of each game as they were
played, each line with its tick:

    round <tick> <number> <random numbers' seed> <wheel> |board| |category| <players>
    screen <tick> <frame>    the screen from then on
    key <tick> <code>        a key taken for an answer
    seed <tick> <seed>       given to the random numbers, just before a key
    sound <tick> |<name>|    or |silence|
    over <tick>

The files hold the game's pictures and puzzles, so they don't belong in the
repository.
"""

import os
import struct
import sys

from unicorn import UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_AX, UC_X86_REG_SP, UC_X86_REG_SS

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import disasm  # noqa: E402
import pc as machine  # noqa: E402

CODE = machine.LOAD * 16
DATA = machine.DATA * 16
BOARD, STATE, CATEGORY, CALLED = 0x7b7a, 0x7bba, 0x6a18, 0x7baf
NAMES, LAST_PERSON, CURRENT = 0x7cc4, 0x4804, 0x7ce6
SCORES, TOTALS, FREE_SPINS = 0x77e6, 0x28b0, 0x7bb4
ON_TITLE, ROUND, MARKED = 0x28bc, 0x4808, 0x7bae
BONUS, VOWEL, FIVE = 0x480c, 0x9c42, 0x7b72
SEED, COUNT, WHEEL = 0x259c, 0x2754, 0x68e
ALPHABET = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ'


def written(argument):
    return f'|{argument}|' if isinstance(argument, str) else str(argument)


class Recorder(machine.Pc):
    """The machine, noting what's drawn."""

    # The drawing functions, by functions.txt's names: what's written of each as it starts.
    DRAWING = {
        'drawBoard': lambda s, a: ('board', s.board(), s.string(CATEGORY),
                                   -1 if s.word(ON_TITLE) else s.word(ROUND), s.long(SEED)),
        'drawAlphabet': lambda s, a: ('alphabet',) if not s.word(ON_TITLE) else None,
        'drawScores': lambda s, a: ('scores', *s.players()),
        'drawRoundScore': lambda s, a: ('score', s.word(CURRENT), *s.players()),
        'showTurn': lambda s, a: ('turn', s.word(CURRENT), *s.players()),
        'message': lambda s, a: ('message', s.string(a[0])),
        'messageTwoLines': lambda s, a: ('messages', s.string(a[0]), s.string(a[1])),
        'bottomLines': lambda s, a: ('bottom', s.string(a[0]), s.string(a[1])),
        'startClock': lambda s, a: ('clock', a[0]),
        'showClock': lambda s, a: ('second', max(0, a[0] - (s.word(COUNT) >> 6))),
        'markChoice': lambda s, a: ('mark', a[0], s.word(MARKED)),
        'patternRect': lambda s, a: ('checks',),
        'wheelScreen': lambda s, a: ('wheel', s.word(ROUND)),
        'drawSolveBoxes': lambda s, a: ('answer', s.board(), s.shown()),
        'typeSolveLetter': lambda s, a: ('type', a[0], a[1], chr(a[2])),
        'moveSolveCursor': lambda s, a: ('cursor', a[2], s.word(a[0]), s.word(a[1])),
        'revealLetter': lambda s, a: ('call', s.board(), chr(a[0]).upper() if s.uncalled(a[0]) else ''),
        'revealAll': lambda s, a: ('chosen' if s.word(BONUS) else 'rest', s.board(), s.unseen()),
        'spinWheel': lambda s, a: ('spin', s.word(ROUND), s.long(SEED), s.word(WHEEL)),
        'clearRect': lambda s, a: ('no-clock',) if a[:2] == (0x73, 0x79) and not s.stack else None,
        'drawChar': lambda s, a: ('entered', chr(a[1]), int(s.within('callConsonant')))
                                  if s.within('buyVowel') or s.within('callConsonant') else None,
        'fillRect': lambda s, a: ('free', s.word(CURRENT), *s.players()) if a[0] == 0x129 and not s.stack else None,
    }
    # What only begins a picture, which then lasts until the next is drawn.
    BEGINS = 'fillRect',
    # What's added as it ends.
    RESULT = {'moveSolveCursor': lambda s, a: (s.word(a[0]), s.word(a[1]))}
    WAITS = 'ticks', 'waitKey', 'keyWaiting'
    SOUNDS = 'playTick', 'playDing', 'playWrong', 'playApplause', 'silence'

    def __init__(self, out, options):
        super().__init__(out, options)
        self.calls = open(os.path.join(out, 'calls.txt'), 'w', encoding='ascii')
        self.frames = open(os.path.join(out, 'frames.bin'), 'wb')
        self.known = {}       # a screen's memory, to its frame
        self.stack = []       # the drawing functions now running: [how it was called, its stack pointer]
        self.lines = None     # what the last started has shown so far: [first line, first frame, [frame, tick], ...]
        self.count = 0        # the timer's interrupts so far
        self.polled_at = None
        self.rounds = open(os.path.join(out, 'rounds.txt'), 'w', encoding='ascii')
        self.in_round = False
        self.noted = None     # the frame last noted in it
        starts = self.starts = {name: at for at, name in disasm.names().items()}
        returns = sorted(ip for segment, ip, i in disasm.code.values() if not segment and i.mnemonic == 'ret')
        for name in self.DRAWING:
            end = next(ip for ip in returns if ip >= starts[name])
            self.watch(starts[name], self.started, name)
            self.watch(end, self.ended_call, name)
        for name in self.WAITS:
            self.watch(starts[name], self.waiting, name)
        for name in self.SOUNDS:
            self.watch(starts[name], lambda name: self.event('sound', name), name)
        self.watch(starts['srand'], lambda _: self.event('seed', self.arguments()[0] & 0xffff), None)
        self.watch(next(ip for ip in returns if ip >= starts['readKey']), self.key_read, None)
        self.watch(next(ip for ip in returns if ip >= starts['round']), self.round_over, None)

    def watch(self, at, do, name):
        self.uc.hook_add(UC_HOOK_CODE, lambda *_: do(name), None, CODE + at, CODE + at)

    def _letters(self, font):
        self.uc.mem_write(machine.FONT, open(font, 'rb').read())

    # What's in the program's data.

    def word(self, at):
        return struct.unpack('<h', self.uc.mem_read(DATA + (at & 0xffff), 2))[0]

    def long(self, at):
        return struct.unpack('<i', self.uc.mem_read(DATA + at, 4))[0]

    def string(self, at):
        return bytes(self.uc.mem_read(DATA + (at & 0xffff), 80)).split(b'\0')[0].decode('ascii')

    def board(self):
        return bytes(self.uc.mem_read(DATA + BOARD, 52)).decode('ascii')

    def shown(self):
        return bytes(self.uc.mem_read(DATA + STATE, 52)).replace(b'\0', b' ').decode('ascii')

    def uncalled(self, letter):
        letter = letter - 32 if letter > 96 else letter
        return self.uc.mem_read(DATA + CALLED + letter, 1)[0] == letter

    def unseen(self):
        """The letters revealAll shows."""
        if self.word(BONUS):
            return ''.join(sorted({chr(c) for c in self.uc.mem_read(DATA + FIVE, 5)} | {chr(self.word(VOWEL) & 255)}))
        return ''.join(c for c in ALPHABET if self.uncalled(ord(c)))

    def players(self):
        """Each player's name, whether the computer plays it, its scores and its free spins."""
        for i in range(3):
            yield self.string(NAMES + 11 * i)
            yield int(i > self.word(LAST_PERSON))
            yield self.long(SCORES + 4 * i)
            yield self.long(TOTALS + 4 * i)
            yield self.word(FREE_SPINS + 2 * i)

    # What it's doing.

    def within(self, name):
        """Whether the function that starts was called from this one itself."""
        at = self.get(UC_X86_REG_SS) * 16 + self.get(UC_X86_REG_SP)
        by, = struct.unpack('<H', self.uc.mem_read(at, 2))
        return self.starts[name] <= by < min(at for at in self.starts.values() if at > self.starts[name])

    def arguments(self):
        at = self.get(UC_X86_REG_SS) * 16 + self.get(UC_X86_REG_SP)
        return struct.unpack('<7h', self.uc.mem_read(at + 2, 14))

    def screen(self):
        """The screen's frame, kept if it's new."""
        memory = bytes(self.uc.mem_read(machine.SCREEN, 0x4000))
        if memory not in self.known:
            self.known[memory] = len(self.known)
            # The even rows are in the first half of it, and the odd ones in the second.
            self.frames.write(b''.join(memory[(y & 1) * 0x2000 + (y >> 1) * 80:][:80] for y in range(200)))
        return self.known[memory]

    def look(self):
        """Notes the screen if it changed."""
        frame = self.screen()
        if frame != (self.lines[-1][0] if len(self.lines) > 2 else self.lines[1]):
            self.lines.append([frame, self.count])

    def write(self):
        """What's noted of a call, once it's over or draws through another."""
        if not self.lines:
            return
        self.look()
        first, start, *shown = self.lines
        self.lines = None
        # A clock that's looked at but hasn't moved draws nothing, thousands of times.
        if not shown and first[0] in ('second', 'mark', 'cursor'):
            return
        self.calls.write(' '.join((first[0], *map(written, first[1:]))) + '\n')
        self.calls.write(f'< {start}\n')
        for (frame, at), (_, after) in zip(shown, [*shown[1:], (0, None)]):
            if after != at:   # or it was gone within the tick
                self.calls.write(f'> {frame} {after - at if after else 0}\n')

    def started(self, name):
        line = self.DRAWING[name](self, self.arguments())
        if not line:
            return
        if name == 'drawBoard' and 0 <= line[3] < 3:
            self.in_round = True
            self.event('round', line[3], line[4], self.word(WHEEL), *line[1:3], *self.players())
        self.write()
        self.lines = [line, self.screen()]
        if name not in self.BEGINS:
            self.stack.append((name, self.get(UC_X86_REG_SP)))

    def ended_call(self, name):
        if self.stack and self.stack[-1] == (name, self.get(UC_X86_REG_SP)):
            self.stack.pop()
            if name in self.RESULT and self.lines:
                self.lines[0] += self.RESULT[name](self, self.arguments())
            self.write()

    def event(self, what, *more):
        """Notes something of a round that's being played."""
        if self.in_round:
            self.rounds.write(' '.join((what, str(self.count), *map(written, more))) + '\n')

    def key_read(self, _):
        self.polled_at = None   # what waits next may draw first
        if not self.within('checkLeave'):   # which throws them away
            self.event('key', self.get(UC_X86_REG_AX))

    def round_over(self, _):
        self.notice()
        self.event('over')
        self.in_round = False

    def notice(self):
        """Notes the screen of a round if it changed."""
        if self.in_round and self.screen() != self.noted:
            self.noted = self.screen()
            self.event('screen', self.noted)

    def waiting(self, name):
        # That looks for keys to throw away and goes on, as does what finds a key it waits for.
        if self.within('checkLeave') or (name != 'ticks' and self.keys):
            return
        # Each place that waits, once a tick for each time it starts counting: nothing is drawn between.
        by, = struct.unpack('<H', self.uc.mem_read(self.get(UC_X86_REG_SS) * 16 + self.get(UC_X86_REG_SP), 2))
        at = by, self.count, self.word(COUNT)
        if self.polled_at == at:
            self.uc.emu_stop()
            return
        self.polled_at = at
        self.notice()
        if self.lines:
            self.look()

    def tick(self, instructions):
        length = super().tick(instructions)
        self.count += 1
        return length

    def close(self):
        self.write()
        self.calls.close()
        self.rounds.close()
        self.frames.close()
        super().close()


if __name__ == '__main__':
    # Fast, so that drawing takes less than a tick: what's left is what the program waits for.
    machine.main(Recorder, __doc__, speed=500000000)
