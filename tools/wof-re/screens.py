# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

"""Records what MENU.EXE draws, so Reluva can do the same and compare:

    reluva-tool wof font <font file>
    python3 -I tools/wof-re/screens.py <out folder> <keys> <seconds> --font <font file>
    reluva-tool wof screens <game folder> <out folder>
    reluva-tool wof games <game folder> <out folder>

The other options are pc.py's. Reluva's own letters stand in for the
PC's ROM, so that text can be compared too. In <out folder>/calls.txt, each
of the game's drawing functions that ran has

    <name> <arguments>       numbers, and texts between | and |
    < <frame>                the screen as it started
    > <frame> <ticks>        each screen it then showed, and for how long

A frame is the number of a screen in frames.bin, each 16,000 bytes: 320x200
pixels of two bits, row after row. Its ticks are the timer's, until the next
one was drawn; the last has none.

<out folder>/games.txt has what was played, from the title on, each line with
its tick:

    timer <tick> <0 or 1>    stopped or started: it's stopped as the players
                             are asked for and files are read
    screen <tick> <frame>    the screen from then on
    key <tick> <code>        a key taken for an answer
    typed <tick> <code>      one thrown away, and when it was typed
    seed <tick> <seed>       given to the random numbers, just before a key
    sound <tick> |<name>|    or |silence|
    left <tick>              or stopped, if the seconds were over first

The files hold the game's pictures and puzzles, so they don't belong in the
repository.
"""

import collections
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
TUNE_ON, TIMER_ON = 0x273a, 0x273b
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
    SOUNDS = 'playTick', 'playDing', 'playWrong', 'playApplause', 'playTitle', 'silence'

    def __init__(self, out, options):
        super().__init__(out, options)
        self.calls = open(os.path.join(out, 'calls.txt'), 'w', encoding='ascii')
        self.frames = open(os.path.join(out, 'frames.bin'), 'wb')
        self.known = {}       # a screen's memory, to its frame
        self.stack = []       # the drawing functions now running: [how it was called, its stack pointer]
        self.lines = None     # what the last started has shown so far: [first line, first frame, [frame, tick], ...]
        self.count = 0        # the timer's interrupts so far
        self.polled_at = None
        self.games = open(os.path.join(out, 'games.txt'), 'w', encoding='ascii')
        self.noted = None     # the frame last noted there
        self.times = collections.deque()   # when each of the keys was typed
        self.typed_at = 0     # when the last one read was
        starts = self.starts = {name: at for at, name in disasm.names().items()}
        # Where checkLeave and leaveBox read the keys they throw away.
        self.throwing = set()
        for name in ('checkLeave', 'leaveBox'):
            self.throwing.add(next(ip + i.size for segment, ip, i in sorted(disasm.code.values(), key=lambda c: c[:2])
                                   if not segment and ip >= starts[name] and i.mnemonic == 'call'
                                   and i.op_str == hex(starts['readKey'])))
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
        self.watch(starts['timerOn'], lambda _: self.timer(1), None)
        self.watch(starts['timerOff'], lambda _: self.timer(0), None)

    def watch(self, at, do, name):
        self.uc.hook_add(UC_HOOK_CODE, lambda *_: do(name), None, CODE + at, CODE + at)

    def _letters(self, font):
        self.uc.mem_write(machine.FONT, open(font, 'rb').read())

    # What's in the program's data.

    def word(self, at):
        return struct.unpack('<h', self.uc.mem_read(DATA + (at & 0xffff), 2))[0]

    def byte(self, at):
        return self.uc.mem_read(DATA + at, 1)[0]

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

    def returns_to(self):
        """Where the function that starts or ends was called from."""
        return struct.unpack('<H', self.uc.mem_read(self.get(UC_X86_REG_SS) * 16 + self.get(UC_X86_REG_SP), 2))[0]

    def within(self, name):
        """Whether the function that starts was called from this one itself."""
        end = min(at for at in self.starts.values() if at > self.starts[name])
        return self.starts[name] <= self.returns_to() < end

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
        """Notes something of what's played."""
        self.games.write(' '.join((what, str(self.count), *map(written, more))) + '\n')

    def timer(self, on):
        """It's told to start or stop, which it may have already."""
        if self.byte(TIMER_ON) == on:
            return
        if not on and self.byte(TUNE_ON):
            self.event('sound', 'silence')
        self.event('timer', on)

    def key(self):
        typed = len(self.keys)
        byte = super().key()
        if len(self.keys) < typed:
            self.typed_at = self.times.popleft()
        return byte

    def key_read(self, _):
        self.polled_at = None   # what waits next may draw first
        if self.returns_to() in self.throwing:
            self.games.write(f'typed {self.typed_at} {self.get(UC_X86_REG_AX)}\n')
        else:
            self.event('key', self.get(UC_X86_REG_AX))

    def notice(self):
        """Notes the screen if it changed."""
        if self.screen() != self.noted:
            self.noted = self.screen()
            self.event('screen', self.noted)

    def waiting(self, name):
        # That looks for keys to throw away and goes on, as does what finds a key it waits for.
        if self.within('checkLeave') or (name != 'ticks' and self.keys):
            return
        # Each place that waits, once a tick for each time it starts counting: nothing is drawn between.
        at = self.returns_to(), self.count, self.word(COUNT)
        if self.polled_at == at:
            self.uc.emu_stop()
            return
        self.polled_at = at
        self.notice()
        if self.lines:
            self.look()

    def tick(self, instructions):
        self.times += [self.count] * (len(self.keys) - len(self.times))
        length = super().tick(instructions)
        self.count += 1
        return length

    def close(self):
        self.write()
        self.event('left' if (self.ended or '').startswith('left') else 'stopped')
        self.calls.close()
        self.games.close()
        self.frames.close()
        super().close()


if __name__ == '__main__':
    # Fast, so that drawing takes less than a tick: what's left is what the program waits for.
    machine.main(Recorder, __doc__, speed=500000000)
