# Dark Forces: a level's machinery

> **Status:** done · **Code:** `src/engines/jedi/world/machinery.cpp`, `machinery_loader.cpp`, `machinery_moves.cpp` · **Checked against:** the original's own code, frame by frame, in all 14 levels of the copy at hand · **Confidence:** confirmed unless marked

## Overview

What moves in a level, and what sets it going: doors, lifts, walls that slide
or turn, floors that carry, lights, switches and chutes. A level's script says
which there are ([inf.md](../formats/inf.md)), and two of a sector's flags make
one without a script ([lev.md](../formats/lev.md#sector-flags)). There are three
kinds: an *elevator* takes something from one *stop* to the next, a *trigger*
tells others that something has happened, and a *chute* leads from one sector's
floor into another sector.

Addresses are `DARK.EXE`'s.

## How it works

### Time

The clock goes 145 times a second ([moving.md](moving.md#time)). In each frame the
player moves first, then the chutes work, and then each elevator that is due has
its turn, in the order the script has them. One set going by another before it in
the same frame moves in that frame already.

A script's times are in seconds, and times 145.65 to the clock's ticks; a stop
that doesn't say waits 4 seconds (`0x246` ticks). Numbers in a script are
read as fractions, and cut off to whole ones where whole ones are kept.

### What happens

A wall or a sector tells its machines of these, by a number in which each has a
bit, and a machine minds those in its `EVENT_MASK:`:

| Bit | What |
|---|---|
| `0x1`, `0x2` | A wall is crossed from its own side, or from behind |
| `0x4`, `0x8` | A sector is entered, or left |
| `0x10`, `0x20` | A wall is used from its own side, or from behind; a sector, by someone in it, or from outside |
| `0x40` | An explosion |
| `0x200` | Someone lands on a sector's floor |

The wall behind an opening is told the same with twice the number. A message
between machines has no event unless it says so, and every machine minds that.

- **Whose doing it is:** a machine minds the player's alone, and those made ready
  below the enemies' too, unless `ENTITY_MASK: *` has it mind everyone's. With an elevator, a number after
  `ENTITY_MASK:` goes to its event mask instead *(from the code)*.
- **Using a wall:** a hand reaches 4 units, through openings as long as the eyes
  can pass between floor and ceiling (`0x2ea9c`). On a wall with a sign, the hand
  has to be on the sign (`0x56b34`).
- **Enemies** can use a sector's machines if its flags `0x4000`, or the
  machine's own, let them, and never with `0x2000` *(from the code)*.

### Messages

| Message | To an elevator (`0x36bf8`) | To a trigger (`0x3776c`) |
|---|---|---|
| None, or what isn't known | Goes on, each kind in its way: below | Tells its clients |
| `NEXT_STOP`, `PREV_STOP` | Goes to the stop after or before | |
| `GOTO_STOP` n | Goes to stop n, unless it's there already | |
| `MASTER_ON`, `MASTER_OFF` | Turned on or off, and stopped | Turned on or off |
| `COMPLETE` n | The mission's goal n is met ([gol.md](../formats/gol.md)); then as `NEXT_STOP` | |
| `DONE` | | A `SWITCH1` can be used again |
| `WAKEUP` | What waits on its path in that sector goes on ([vue.md](../formats/vue.md#behaviour)) | |
| `SET_BITS`, `CLEAR_BITS` w b | Changes bits b of the sector's flags w, or of a wall's; some of the first word's and the third's go for the wall behind too | |
| `LIGHTS`, to nobody in particular | Every sector's light changes places with its third flags word (`0x17eaf`) | |

`MASTER:` turns a machine off at first whatever comes after it. One that's off
minds only `MASTER_ON`.

An elevator with a `KEY:` doesn't go without it: `locked-1.voc` sounds, and
message 6, 7 or 8 says which key it takes.

### Elevators

| Class | What goes from stop to stop | Speed at first | Sounds |
|---|---|---|---|
| `MOVE_FLOOR`, `MOVE_CEILING`, `MOVE_FC` | The floor, the ceiling, or both | 8 units a second | `elev2-1` to `-3`, or for the ceiling `door2-1` to `-3` |
| `MOVE_OFFSET` | The walkway, or the water's bottom | 8 | `elev2-1` to `-3` |
| `MOVE_WALL` | The walls that may move, by `ANGLE:` | 15 | `door2-1` to `-3` |
| `ROTATE_WALL` | The same, about `CENTER:` | 22.5 degrees | `door2-1` to `-3` |
| `SCROLL_WALL`, `SCROLL_FLOOR`, `SCROLL_CEILING` | The textures, by `ANGLE:` | 4 | None |
| `CHANGE_LIGHT`, `CHANGE_WALL_LIGHT` | The light, of the sector or of its walls that may change theirs | 32 | None |

Others are made ready with their stops or masks (`0x34e40`):

| Class | What it is |
|---|---|
| `BASIC`, `INV` | A floor's or a ceiling's, used or entered |
| `DOOR` | The ceiling, from the floor to where it is in the level, 30 units a second, with `door.voc`. It waits 4 seconds |
| `DOOR_INV` | The same with the floor, 15 a second |
| `DOOR_MID` | Two: ceiling and floor, which meet halfway. `ADDON:` 0 or 1 says which one the settings after it are for |
| `MORPH_MOVE1`, `MORPH_MOVE2`, `MORPH_SPIN1`, `MORPH_SPIN2` | Walls that slide or turn, set going by anything; the second of each carries what stands there |

- **The flags' own:** a sector's flag `0x2` makes it a `DOOR`, and `0x40` a wall
  that opens at once when it explodes, for good (`0x35178`).
- **At first** each is at its stop 0, or the one `START:` names, without having
  told anyone of it.
- **Set going** by an event, a door or `MOVE_CEILING` goes to its last stop, a
  light on to its next, and any other starts for its next.
- **Without `STOP:`s** it goes on for ever, as conveyors do.
- **At a stop** it waits, `HOLD`s till it's told, is gone after `TERMINATE`, or
  ends the mission with `COMPLETE`. It sends the stop's messages, opens the
  `ADJOIN:` walls on one another, changes the textures, and plays the `PAGE:`
  sound. The messages of a stop that ends it aren't sent.
- **Speed 0** is at once.
- **Slaves** move as it does. One that turns may be turned further by an angle.

### In the way

- **Floors and ceilings** (`0x365e4`) need room for the tallest who stands there,
  1 unit over its head and a quarter of one more. Without it, items that
  aren't needed are crushed (`0x5cf44`), and otherwise the elevator turns back to
  the stop before; going apart is always allowed. Crushing goes through a list that gets
  shorter meanwhile, so about half of what's there goes at a time. In a sector with flag `0x200`
  it goes on, and crushes the player ([moving.md](moving.md#harm)).
- **Walls** wait for the player: one that would touch them, or pass them, doesn't
  move in that frame.
- **A wall that moves** takes the wall behind it along if that may move too
  (`0x20` in its flags).

### What's carried

A height takes along what stands on it. Walls that slide or turn, and floors that
scroll, take what stands on the floor, on the walkway or at the ceiling, as
`FLAGS:` 1, 2 and 4 say, and things that aren't fixed to their place. The player
is given the speed of it instead ([moving.md](moving.md#carried)), but is turned with a
wall that turns. What stands on a floor goes by as much as the floor went, not to where it is
(`0x5aa7f`), so one that was a little over it stays so. What a wall moves goes along any wall in its way.

A texture on a wall stays where it is as a floor moves, or moves with it, by the
wall's flags `0x10` and `0x1000`.

### Triggers

| Class | What it does |
|---|---|
| `STANDARD`, or none | Tells its clients each time |
| `SWITCH1` | Tells them, shows its sign's second picture, and is off until it's told `DONE` |
| `TOGGLE` | Tells them, and shows the sign's next picture |
| `SINGLE` | Tells them once |

The last three have `switch3.voc`. With a sign of several pictures they
can't be worked by crossing the wall; a `SINGLE` whose sign has only one works
again and again *(from the code)*. Of several on one wall, all are worked, but the sign is the first one's
alone (`0x376ad`). `TEXT:` shows a message once all are told.

Triggers are one task to the program, and the elevators another, which shows in
two ways:

- What a trigger tells an elevator on the elevators' own turn is lost. It goes on
  with what's left to tell once their turn is over, and they have another.
- One trigger can't set off a second while it's telling its own. The program is then lost for
  the rest of the frame: whatever was to have its turn after the triggers has it in the next one.
  A switch in the Fuel Station does so.

The mission is a task too, so `LIGHTS` ends the elevators' turn at once. The other messages of that stop, and what
comes after the elevators, wait for the next frame. The start of Talay has it.

### Chutes

At `0x37b80`. Who comes to the floor of a chute's sector is in its `TARGET:` sector from then
on, at the same place on the map, and as far over the floor there as the two
sectors' heights have it.

### Sounds of the level

`AMB_SOUND:` in a `LEVEL` item is a sound and after how many seconds it's heard
again, unevenly by up to half a second each second (`0x1533d`).

## In Reluva

- `Machinery` (`src/engines/jedi/world/machinery.h`) makes the machines from what
  `parseScript` read, and `Mission` gives it a turn in each frame. The mission's
  sounds and messages go out through `MissionHost`.
- `reluva-tool jedi play <install> <level> --machines` tells which sectors and
  walls have moved, frame by frame.
- What it does otherwise is in
  [KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md).

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the addresses given; the levels'
  scripts; and the
  [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs),
  for what the settings are for.
- **How it was checked:** the original's own code was run in a processor emulator
  from its memory at each mission's start, with the same hands as Reluva's player
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#methods)). In all 14 levels
  the sectors, walls and lights are the same at the start, and stay so to the last
  bit over random walks with the time between frames from 2 to 15 ticks, and on the way to
  every mission's end, but for the two lost frames above
  ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#bugs-fixed)). `jedi.unit.machinery` tries each kind on a level
  of its own.
- **Not seen moving there:** settings no level uses.
