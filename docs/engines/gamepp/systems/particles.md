# Game++: particles

> **Status:** done · **Code:** `src/engines/gamepp/world/emitter.cpp`, `src/engines/gamepp/commands/particles.cpp` · **Checked against:** Force Commander 1.0 (US), its own functions run in the emulator · **Confidence:** from the code

Smoke, dust, sparks, flames and explosions are particles: small pictures
that face the camera, each of which moves, grows, turns and changes colour
by itself.

## Overview

A script's variable of the type Focom Emitter (`0x1ca`) is a source of
them. One object of the game keeps the emitter for each kind, such as the
smoke or the dust under feet, and others send it messages with places.
Every number that follows is for a frame, of which there are 8 a second.

An emitter has:

- pictures, each a texture and a part of it, in thousandths of its width
  and height (`0xa`);
- a rate, set when it's made (operator `0x10a`);
- stages by number, which a script makes (`0x32`) and then describes. A
  particle is always in one.

| A stage's | Command |
|---|---|
| Next stage, its length in frames, and how many go on into it | `0x32` |
| Speed, its change, and the change of that | `0x3c`, the fastest `0x41` |
| Size, growth, its change, and the fastest | `0x46`, `0x4b`, `0x4c` |
| Angle and how it turns | `0x50` |
| Stage of those it leaves behind it, and how many | `0x55` |
| Colours at its start and its end, first and last picture | `0x5a` |

Most come with a range, for chance to add up to so much either way. A bit
beside the speed, the size, the growth, the angle and the turning says
whether a particle adds the stage's to what it has from the stage before,
or takes the stage's alone.

## How it works

**Coming.** A script asks for particles at a place, in a stage (`0x64`,
`0x69`). The rate is for a second: an eighth of it come each time, and the
part of one that's left is kept in the stage for the next time. With `0x64`
they're spread evenly along the way from the place before, so that
something fast leaves a trail without gaps; with `0x69` they're all at the
place; with `0x6e` each comes anywhere between two places (0x583c00). There are at most 256 in an emitter, with room for 64 more made at a
time; for what there's no room, none comes (0x583690, 0x583990).

**Starting a stage** (0x581a50). Speed, acceleration, size, growth, angle
and turning are drawn in that order, then the length of its life. One
that's new is a step on from its place already, and is seen on the way
there.

**A frame** (operator `0x114`, 0x5814f0). Each ages by one. At the end of
its stage it starts the next, if there is one, and as many copies of it
start that too as the next stage says, less one. Then it accelerates,
moves, grows and turns. If its stage leaves others behind, copies of it
start in theirs. Those at the end of their lives go.

**Chance.** Every emitter draws from the same two rows of numbers, which
nothing else uses: one for whole numbers and one for the others, each
Visual C++'s `rand` from 0xabbadaba. A range of 0 draws nothing.

**Drawing** (0x580210). Between frames, the place, the size and the
angle are as far on as the picture is. So is its age, as a share of its
life, which mixes the two colours, each rounded down by itself, and
picks the picture between the first and the last. It's a sprite, twice
its size across ([scene.md](scene.md)), blended, or added if the
picture's name starts with `ad_`, and without light. The operator for
drawing (`0x11e`), which scripts use in each picture, does nothing in
the program: it draws them by itself.

**Which picture that is.** An emitter keeps a picture's offset among its
template's data (0x581252), and the flakes below do too (0x5ee498). The
list is then asked for the picture at that place in it (0x6cb520), though
most of the game asks by the offset (0x6cd720). They're the same picture
in all but five of the game's: the blown sand, the two of blown snow, the
smoke column and the rain. The blown sand asks for a black picture that
would be laid down solid, and shows a soft white one *(confirmed)*.

**Snow, ash and rain** are a Global Weather (`0x1be`, 32 words): up to
1,024 pictures that fall through a box round the camera.

- A script sets half the length of the box's sides (`0x1e`), then how many
  there are (`0x28`). New ones come anywhere in it, by the scripts' own
  chance (0x5eeb10).
- Each frame (operator `0x114`, 0x5ee1d0) all of them move by the speed
  (`0x32`) and turn by what's given with it. One that leaves the box comes
  in again on the other side.
- In a picture each is moved by whole boxes until it's in the one with the
  camera in its middle (0x5ed850). It's a sprite as wide and high as `0x3c`
  gives, of one colour (`0x46`).
- What `0x50` and the second value of `0x1e` set isn't used.

The mission selector has the player's choice of weather or none, and tells
the object that has it (`0x19`).

## In Reluva

`Emitter` has the stages and the particles, and puts them on the stage as
one batch for each picture. `ParticleCommands` gives the scripts the
commands, and keeps an emitter for as long as a variable has its number.

`Weather` is the snow and the rain, which `ParticleCommands` keeps likewise.

The command that puts particles in a box (`0x73`), which no script uses,
isn't done. Those that save and load an emitter (`0x10f`, `0x110`) have
nothing to do: a saved game has it as it is
([saved-games.md](saved-games.md)).

## Sources and checks

- The program's own code, at the addresses above.
- The program's functions that start, move and draw particles were called in
  the emulator with 60 made-up sets of six stages, 60 frames each, next to
  Reluva's. Every whole number was the same: counts, ages, lives, stages,
  angles, the pictures, the colours' bytes, and both rows of chance after
  each frame. The places, speeds and sizes were within a thousandth. That's
  5.4 million numbers, with 164,306 particles drawn.
- The blown sand of the third tutorial, beside the original in the host: 79
  or 80 clouds at a time in both, of the same size. Over the dark hills,
  which are black without it, nine pictures of each are as light on
  average: 6.6, 4.3 and 1.9 of 255 in Reluva, 5.5, 3.9 and 0.3 in the
  original, which draws with 16-bit colours.
- How many come, and how they're spread along the way, is from the code
  alone.
- The weather is from the code alone.
- `gamepp.unit.particles` has the coming, the moving, the stages, the looks,
  the weather and the commands.

## Open questions

- **How the others look beside the original's.** Only the blown sand has
  been compared. Smoke, explosions, snow and rain haven't.
