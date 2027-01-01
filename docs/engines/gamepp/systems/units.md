# Game++: units, whose they are and what they see

> **Status:** partial · **Code:** `src/engines/gamepp/world/unit_register.cpp`, `src/engines/gamepp/commands/units.cpp` · **Checked against:** the hosted game's first tutorial · **Confidence:** confirmed unless marked

## Overview

A unit is a script object. What moves it is in
[movement.md](movement.md); this page is about the register they're all
in, which the scripts find the others by: who's near, who's in the way,
and who sees whom.

## How it works

### The register

The scripts' Spatial List (`0x3b1`) covers an area of the land in cells,
33 by 33 in the first tutorial (`0xa`). On every frame each unit puts
itself in it, and the first to do so clears the last frame's (`0xf`,
0x6a2530):

| Value | What it is |
|---|---|
| Place, object, team | A team of −1 isn't found |
| Radius | Distances are to its edge |
| Girth | How near others come before they go round it; the scripts give 1.5 radii |
| Speed, yaw, wanted yaw | For others' way round it |

`0x10` adds what it gives way by: its priority, its kind (1 may pass over
those of kind 2, 3 stays where it is *(inferred)*), whether the ground
stops it, and what it's at.

### Finding

A search goes over the cells round a place, ring by ring (0x6a2d40), and
takes what's within a range of it on the level. It can ask for

- the nearest, or a list of all;
- only those marked as one or either of two TemplateFlags say;
- none nearer than so much;
- only some teams', by a number in the line: 0 its own, 1 its allies, 2
  its allies but not its own, 3 the neutral, 4 enemies, 5 all but allies;
  6 to 8 are 3 to 5 again but only those the team sees, and 9 to 11 those
  it sees or senses (0x6a6ab0).

Without flags or teams, the nearest is looked for only as far as one ring
past the first with anything in it.

Both an ally and a neutral are so for one team as seen from another, and
needn't be so the other way (`0x55`, `0x64`). Starting the register again
leaves them (0x6ab650): a loaded game's scripts do that, and set no sides.

### What's seen

Each that sees tells the register so on every frame (`0x11`), in one of
two ways or both. What they see together is worked out at the next
frame's first (0x6abdc0), for its own team, and for its allies where its
team shares and both count the other an ally (`0x61`):

1. Every cell within so many cells of it is **sensed**, as by a scanner.
2. A jammer takes from the other teams what they sense round it.
3. Some sense only after that, so jamming doesn't hide it.
4. What the land's own map ([maps.md](../formats/maps.md)) says can be
   seen from its cell is **seen**.

A team always sees its own, and what has been seen or sensed stays known.

### How a unit fades

A unit asks at its place, and at a radius from it along *x* and *z* each
way, whether the player's team sees or senses it there (0x576a80). When
the answer changes it fades in or out, a tenth a frame.

### Marks

A TemplateFlag (`0x1ab`) is what to look for in an object's flags:
`0x5` and `0x28` set it to one option, `0xa` and `0x2d` add another, of an
object's flags or of a template's; `0x50` and `0x55` ask whether an object
has one, or either of two. The template is the one a TemplateID names, or
the one an ObjectID is for. A bolt asks so whether what fired it is made
to fight armour: three in four of its shots at a trooper then miss.

### Lists

An ObjectID List (`0x1a7`) and a UnitList (`0x1cb`) are four words, with
the count in the last. Their `0x64` finds the first that fits and the next
command goes on from there, `0x69` and `0x6e`; the index is −1 when
there's no more. A UnitList's are found by their radius touching a place's.

## In Reluva

`UnitRegister` is all of it but the lists, which `UnitCommands` keeps,
numbered in the script's first word, as long as their object is there.
Each search works its answer out from the program's rules, in the same
order, as the first of two as near is the one found.

## Sources and checks

- **Where the facts come from:** the scripts, which name what they ask
  for; the addresses above, in `focom.exe` 1.0; and the hosted game.
- **How it was checked:** the hosted program was made to note what units
  put in the register and what it answered, for 120 seconds with the
  first tutorial in the last 80. Put through `UnitRegister`, all 19,454
  entries got the same number, and 3,244 questions whether a place is
  open, 807 for the nearest of some teams and 650 whether a place is seen
  all had the same answer. That was with one side seeing and no jammers.
- **Automated tests:** `gamepp.unit.units`, on made-up units.

## Open questions

- Whether a mission with jammers, or more than one team that shares what
  it sees, agrees as well.
