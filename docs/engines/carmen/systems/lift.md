# Carmen Sandiego: Acme's lift

> **Status:** done · **Code:** `src/engines/carmen/game/lift.cpp` · **Checked against:** the original, version 1.1, in DOSBox · **Confidence:** confirmed unless marked

## Overview

The way about Acme's building, and out of it. The player calls the lift in
the hall and rides it to any of six floors, whose rooms are behind its
doors.

## How it works

By 0444:0000. All its pictures are in `CAR4.DAT`:

| Set | Bank | What |
|---|---|---|
| 80 | 5 | The hall, its two doors, six lamps lit and six not, and the button to call the lift, let go and pressed |
| 100 | 7 | The lift, its two doors, then eight lamps lit and eight not: an arrow down, a floor each, and an arrow up |
| 140, 145 to 165 | the first free | What's outside, a set a floor from the basement up; the first two have three more pictures, which move |

### The hall

The lift waits at floor 4 or 5, by chance. Clicked, its button is pressed,
and the lamps over the door go down a floor every 36 ticks, to the lobby,
where a bell rings. Then the button is let go and the doors open.

### The doors

Each pair slides (0444:07ac): eight pixels a step, six ticks each, until
four pixels short of all the way. Then they come back four pixels, where
they stay. The hall's are 80 pixels wide and the lift's 128 (DS:2038,
DS:2040).

### The ride

- The floor's button on the panel lights up, the doors close, and the
  arrow over them for the way it's going lights up.
- The lamp for the floor left stays lit for 36 ticks, then goes out as the
  next floor's comes on, and every floor on the way takes 54.
- Then the bell rings. Once it's over, or a key is pressed, the panel's
  button goes out and the doors open.
- For the floor the lift is at, the button lights for 12 ticks and nothing
  else happens.

The sounds of the bell, the doors and the ride are in
[sound.md](sound.md#what-plays-when).

### The floors

| Floor | What's outside | Ways out |
|---|---|---|
| Basement | The boiler, burning | The records |
| Lobby | The street door, with a light going on and off in the windows across the street | Out of the building |
| 2 | Personnel | The door, and the sign beside it |
| 3 | The lab | The door, and the sign beside it |
| 4 | The lounge | The door, and the sign beside it |
| 5 | The Hall of Fame | The door, and the sign beside it |

- **What moves,** in the lowest two, is one of three pictures after
  another (0444:10bd): the fire every 20 ticks, the lights every 10. It
  goes on while the player chooses, and as the doors slide.
- **Out of the lobby,** the player is asked whether to leave the building.
  Yes ends the game.
- **A floor's door and its sign** lead to
  [different rooms](building.md#how-it-works) (0444:0550, 0444:0511). Back
  from one, the lift comes up with its doors open and the arrow lit for the
  way it last went. Back from a case it's in the lobby.
- **For the arrow keys,** the panel's buttons are one above another, and
  the ways out are at its left. Where they lead to is at DS:3886 for the
  panel and from DS:38f3 for each floor *(confirmed)*. Right from the way
  out beside the panel goes to the button of the floor the lift is at
  (0444:0faa).

## In Reluva

`Lift` has the hall, the ride and the way out, and `Rooms` what's behind
the other doors.

- **A click ends the bell's wait** too, or a controller's button, where
  the original only takes a key.
- **Loading takes no time.** In the original the panel's button can be seen
  still lit after the lamp over the doors has come on, while the floor's
  picture is read from the disk.

## Sources and checks

- **Where the facts come from:** `CARMEN.EXE` at the addresses above, and
  photographs of it in DOSBox: 24 of the building and the hall, 30 of the
  lobby, 69 of the other floors, and 23 of the lobby with its question and
  the messages of the keys.
- **How it was checked:** each was looked for among every screen Reluva
  showed in rides to all the floors, from floor 4 and from floor 5, the
  pointer left out. 138 are there, pixel for pixel and colour for colour.
  The other eight caught the original between two of them: three with only
  part of the screen drawn, three with the fire or the lights at another
  moment, one with the hall's button let go and its doors not yet moving,
  and one with the panel's button still lit, as above.
- **The arrow keys** were each pressed from every button on every floor, 293
  presses in all, and the pointer went where the tables say.
- `carmen.gamedata.play` keeps 12 of its screens, 10 of which are equal to
  a photograph; the other two have the lights across the street at another
  moment ([TESTING.md](../TESTING.md#the-game-files-test)).
