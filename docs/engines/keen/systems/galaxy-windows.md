# Commander Keen: windows and typing, episodes 4 and 5

> **Status:** done · **Code:** `src/engines/keen/galaxy/canvas.cpp`, `status.cpp`, `level_keys.cpp`, `src/engines/keen/galaxy/episode4/messages.cpp`, `src/engines/keen/galaxy/episode5/messages.cpp` · **Checked against:** both episodes running, by their screens · **Confidence:** confirmed unless marked

## Overview

What's put over a level: small windows with words, the status, messages with a
face beside them, and a line being typed. The menus have [their own
page](galaxy-control-panel.md). Addresses are episode 4's; episode 5's program
has the same code elsewhere.

## How it works

### A window

White, in the middle of the screen, sized in glyphs of 8 by 8 pixels, with a
frame of eight masked glyphs around it. Letters turn over the bits of
what's under them, so a colour given is mixed with the white by exclusive or.
Pictures and glyphs start at a whole byte, 8 pixels.

Text that goes on after another on its line counts the pixels before its first
byte twice (`0x1eb23`), which leaves a gap.

### Keys in a level

| Key | What | Then |
|---|---|---|
| Enter | the status | the level goes on |
| P | "PAUSED", until a key; the song stops | it starts from its beginning |
| F1 | [the help](galaxy-title.md#help) | the same |
| Escape, F2 to F7 | [the menus](galaxy-control-panel.md) | the same |

After a window the screen is refreshed twice, and those two steps' time is gone
(`0x17299`).

### The status

A board 192 by 152 pixels comes down on ropes, 8 pixels a tick, with a sound,
and goes up again at a key (`0x07bf1`, `0x080f3`). It has:

- the level's name, the score and the score for the next life;
- in episode 4, who has been rescued;
- how hard the game is;
- the gems, the shots, the lives and the drops of water;
- whether he has the wetsuit, or in episode 5 the keycard.

### Messages

26 glyphs by 8, with a face on the left, or Keen's on the right. Each stays for
at least 30 or 60 of the monitor's pictures, and then until a key. The song of
the council plays while they speak.

### Typing

Arrows, Home, End, Backspace and Delete work, Enter takes the line and Escape
leaves it. The cursor blinks every 35 ticks. A saved game's name is up to 32
letters, a high score's up to 57 within 112 pixels.

### Cheats

A, 2 and Enter together turn them on; then, with F10:

| Key | What |
|---|---|
| E | the level is done |
| G | nothing kills Keen |
| I | 99 shots and gems of each colour, the wetsuit and 3,000 points |
| J | he can jump in the air |
| N | nothing stops him |
| S | slow motion |
| V | up to 8 more refreshes for each step |
| W | another level, 1 to 18 |

A, B and T together, alone, give a life, a gem of each and 99 shots. E, N and D
show the ending.

## In Reluva

As the original, but not all its cheats:
[what's missing](../games/keen4/KNOWN_DIFFERENCES.md#not-yet-as-the-original).

## Sources and checks

- **Where the facts come from:** `KEEN4E.EXE` and `KEEN5E.EXE`, at the
  addresses given.
- **Checked** in DOSBox: the windows of a rescue, the council's words, and of
  episode 5 those of a level's start, a life lost and a fuse; the status, and a
  name typed among the high scores, all match pixel for pixel.
- `keen.engine` plays a made-up game of each, whose windows are held to a
  record.
