# Dark Forces: what's over the picture

> **Status:** done · **Code:** `src/engines/jedi/game/mission_view.cpp`, `status_display.cpp`, `automap.cpp` · **Checked against:** the original's own code, pixel by pixel · **Confidence:** confirmed unless marked

## Overview

What a mission shows besides the level: the weapon in hand, the mask, the flashes, the
map and the status display. The words are in [moving.md](moving.md#words).

Addresses are `DARK.EXE`'s. The screen is 320 by 200.

## How it works

### One over the other

At `0x10bd8`, each over the one before: the level, the weapon, the mask, the map, the
status display and the words.

### How large and how bright

*Screen size* has the level drawn on a part of the screen, black around it. Alt+`=` makes it larger
(`0x12795`), and Alt+`-` smaller (`0x1276b`). Its middle is at 160, 95, but for the largest's at 160, 100:

| Size | Pixels | Size | Pixels |
|---|---|---|---|
| 0 | 320 by 198 | 5 | 288 by 140 |
| 1 | 320 by 172 | 6 | 256 by 130 |
| 2 | 320 by 160 | 7 | 240 by 120 |
| 3 | 320 by 120 | 8 | 224 by 110 |
| 4, at first | 304 by 144 | 9 | 192 by 100 |

What's seen from side to side is always the same. The weapon and the mask are as much smaller as the picture is
narrower than 320, and the map and the words aren't.

*Gamma correction* raises each channel of the palette, as a part of its most, to 10/13, 2/3, 5/9 or 10/21
(`0x18060`), before the goggles' green and the flashes.

### The weapon and the mask

At `0x8dcd0`. Each picture of a weapon has its own place (`0xfe618`), and sways with
the player's steps, but not while it's fired. It leans a little with a turn. Its light is
that of the player's sector at 6 units from the eyes, so it's darker in the dark,
and lit by its own fire.

The mask is `GMASK.BM`, at 105, 141 and as if 2 units away.

### The status display

At `0x1a815`, which reads it, and `0x1ad7b`. Two pictures, `STATUSLF.BM` at the lower
left and `STATUSRT.BM` at the lower right, from row 160 on. F7 has them slide away, by
way of the rows 170, 185 and 200, one a frame, and back.

| What | In | At | Font |
|---|---|---|---|
| Shields, three digits | The left | 15, 26 | `ARMNUM.FNT` |
| Health, three digits | The left | 33, 26 | `HELNUM.FNT` |
| Lives | The left | 52, 26 | `HELNUM.FNT` |
| What the weapon has left, three digits | The right | 12, 21 | `AMONUM.FNT`, or `SUPERWEP.FNT` with a super charge |
| The assault cannon's missiles, two digits | The right | 25, 12 | `ARMNUM.FNT` |
| The headlight | The right | 19, 0 | `LIGHTON.BM`, `LIGHTOFF.BM` |

A weapon that uses nothing has colons there, for which the fonts have an empty place.

The lamps are colours of the palette, from the 24th on, which change:

| Colour | What |
|---|---|
| 24, 25 | The shields over 100, and those up to it: greener the more there are, and yellow while nothing harms |
| 26 | The health, from dark to orange |
| 27 to 31 | The battery, a fifth of it each |

### Flashes

At `0x5d070`, on the whole palette. Red for harm, green for harm the shields take,
and blue for something found; one at a time, in that order. Red is up to all of it,
green a half and blue a quarter, by 16 steps, and fades with time. With the goggles on
the colours are all greens, of r / 4 + g / 2 + b / 4.

### The map

At `0x127c2` and `0x1bfbf`. Tab opens and closes it, over the picture.

It has the walls the player has seen so far, those drawn in some picture. What a wall is
goes by the first of its flags words (`0x1c943`), or else by what's there:

| Flag | Colour | Otherwise |
|---|---|---|
| `0x400` | None | |
| `0x4000` | 12: a ledge | A step of a quarter of a unit or more between two floors |
| `0x8000` | 19: a door | One of its sectors can be moved by an elevator |
| `0x800` | 10: a wall | There's nothing behind it |

A cheat shows it all, and what stands there ([cheats.md](cheats.md)): enemies and what else is a sprite as
triangles that point where they look, other things as circles.

The player is a circle as wide as they are, where that's at least 1.5 pixels, with a line of 4
units ahead.

| Key | What |
|---|---|
| `+`, `-` | Larger and smaller, twice as much or half in a second |
| `` ` `` held, and the arrows | Moves it by 60 pixels' worth a second; it's back at the player once they move |
| `[`, `]` | A layer down or up; its name is said, messages 609 to 618 |
| Alt+Tab | All layers at once, and one again |

Speed mode and slow mode change the pace. The layer is a sector's own, from its
`LAYER` ([lev.md](../formats/lev.md)), and the map goes to the player's as that changes.

## In Reluva

- On a larger screen the weapon, the map, the displays and the words are as much larger. On a wider one the status display
  is in the corners, and the weapon and the mask are where they were from the middle. The assault cannon is
  at the right edge, as its picture ends there.
- `MissionView` (`src/engines/jedi/game/mission_view.h`) puts it all together, with
  `StatusDisplay` and `Automap`.
- `reluva-tool jedi play` and `menus` take pictures of it with `--shots`.
- What's missing is in
  [KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#not-yet-as-the-original).

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the addresses given, and the pictures.
- **How it was checked:** the original's own code drew its picture from its memory in a
  processor emulator, while playing with each weapon, the map and the gear, and
  every pixel was compared with Reluva's of the same moment. All were the same.
- **By the tests:** `jedi.unit.missions`.
