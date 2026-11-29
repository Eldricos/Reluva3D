# Star Trek: Armada: announcements (`events.odf`)

> **Status:** partial · **Code:** `src/engines/storm3d/formats/events.cpp` · **Checked on:** the install's `events.odf` · **Confidence:** the layout from the file, what's read of it and what it does from the code

## Overview

`events.odf`, in the install's folder, holds what the game says and
shows when something happens in play: a ship built, a base under
attack, too little dilithium. Each event is a block of its own, named as
the program names it; the computer's voice is picked by the player's
race.

## Layout

From the file, and its reader (0x43b490) *(from the code)*:

- **A block** is `Name{`, lines, and `}`. `#` starts a comment to the
  line's end: the shipped file comments out its cinematic lines so.
- **`Table`** opens a list of `Sound <race> "file.wav"` lines, one or
  more for each race (`borg`, `federation`, `klingon`, `romulan`); one
  of the player's race is picked at random (0x4fa950). A `Sound
  "file.wav"` without a race is the same for every race.
- **`SoundPriority n`**, **`CinematicPriority n`** and
  **`CinematicTime n`**: how it's played against other voices, and the
  cinematic view's interest in it.
- **`TriggerInterval n`**: seconds before it's said again; 30 for
  `BaseUnderAttack`, 60 for `EnemyEngaged`, none for the rest.
- **`Global`**: said of every player's units, not only the player's own.
- **`SaveLocation`**: where it happened is kept, three deep, to jump to.
- **`Marker radius r shrink s time t color r g b`**: a ring on the
  minimap where it happened, each value its default (10, 0.2, 0, white)
  unless given (0x4831d0).
- **`Text "..."`**: written on the screen.

## Behaviour

### What firing one does

*(from the code)*, from the program's fire (0x43a1f0) and the code it
calls:

- **The gates.** Not `Global` and of another player's unit: nothing.
  Within its `TriggerInterval`: nothing. The sound settings' Alert
  Audio (the preferences' byte +0x2a) off, or a cut scene on: nothing
  at all of a computer's event, no voice, text, ring or place
  (0x5a11b0). Which switch is Alert Audio is *(inferred)* from the
  order of the settings' buttons.
- **In order:** the place kept, the sound, the ring, the text.
- **The place:** three kept, newest first; a new one puts the jump back
  on the newest. Space (`Input.map`'s `switch_camera_shot`, with no
  Ctrl, Shift or Alt) jumps the camera's look-at to the next, keeping
  its distance and angles, a cut (0x4755a0). All are forgotten, and
  every event's last time, when a mission starts (0x43a090).
- **The ring** is the minimap's (0x448020, 0x481c90), only for a place
  inside the map: its radius drops a pixel every `shrink` seconds; at
  nothing it's gone if `time` is spent, else starts again; it's drawn
  a pixel wider. `BaseUnderAttack`'s is red, from 128 at 0.025 a pixel,
  twice over.
- **The text** joins the message lines at the screen's top left
  (0x4a65c0, 0x4a6680): at most six, a seventh pushing out the oldest;
  each 15 below the last from (10, 10), green; the top one goes every
  `SCROLL_INTERVAL` (300) frames drawn, not seconds, the count started
  on the first line and on an overflow. Chat and transfers share them.
  "Can not build at specified location." is `CantBuildThere`'s text.

### The units' own voices

*(from the code)*: a unit's definition names a block for each of 14
slots (0x5a0fd0), said for an order (0x425710):

| Slot | Key | Said for |
|---|---|---|
| 0 | `eventSelect` | being selected |
| 1 | `eventAttack` | an attack |
| 2-4 | `eventRedAlert`, `eventYellowAlert`, `eventGreenAlert` | the alerts |
| 5 | `eventStop` | stop |
| 6 | `eventMove` | a move, and through a wormhole or transwarp |
| 7 | `eventRepair` | going to be repaired |
| 8 | `eventTransport` | a transport |
| 9, 10 | `eventCloakEngage`, `eventCloakDisengage` | the cloak on, off (ships only) |
| 11 | `eventStandDown` | never |
| 12 | `eventAcknowledge` | mining, search and destroy, exploring, building |
| 13 | `eventCancelBuild` | never |

- Only orders a person gave are said, not a script's or a computer's;
  only of the local player's units, not derelict; not with Unit Speech
  (+0x29) off, nor in a cut scene.
- The same slot isn't said again within a second, by any unit, and one
  not said doesn't renew the second (0x5a1050): a group's orders go to
  each unit, so the first speaks.
- A name not in the file finds its first block, `InvalidEvent`, which
  is empty: nothing is said. `eventDecommission` and
  `eventSelfDestruct`, in many definitions, are never read.

The events the program says (its computer-voice table, 0x61620c), and
where: `ShipConstructionBegin` and `Complete` (0x45bed0, 0x45bf20),
`FacilityConstructionBegin` and `Complete` (0x454f60, 0x455200),
`ResearchBegin` and `Complete` (0x45abbd, 0x45acdb),
`ConstructionCancelled` (0x458e20), `BaseUnderAttack` for a station hit
by an enemy and `EnemyEngaged` for any other unit (0x46a482),
`InsufficientDilithium`, `Crew` and `Officers` as an item can't start
(0x458c70), `CantBuildThere` (0x429dea), `ShipDecommission` and
`StationDecommission` (0x42667d), `MoonDepleted` (0x4d9be0),
`SelfDestructBegun` and `Cancel` (0x502110), and more: the alerts,
transfers, transporters, recrewing, repair, and the special weapons'
warnings. The units' own voices (`eventSelect` and the like in their
definitions) are blocks here too, the same voice not said again within
a second.

## In Reluva

`Events` reads the blocks, their sounds by race, text, interval,
priority, `Global`, `SaveLocation` and `Marker`.
`MissionView::announce` fires an event of a unit as above: the gates,
the place kept, one of the sounds for the unit's race at random, the
ring and the text. Fired: construction begun and done, research begun
and done, cancel, too little to start, can't build there, under attack
and engaged, a moon dry, self-destruct begun and called off, and
decommissioning. `MissionView::voice` says the units' own for the
player's selection, attacks, moves, alerts, repair, transport and
building, by the one-second rule. Space jumps to the places kept.
Not made: the priorities, the cloak's voices, and the events the
program fires that Reluva doesn't yet (transfers, transporters,
recrewing, the special weapons' warnings).

## Sources and checks

- The install's `events.odf`, and the program's reader and the places
  it says each event, read in the disassembly at the addresses given.
- The unit tests (`storm3d.unit.odf`) read a block's sounds, text,
  interval, `Global`, `SaveLocation` and `Marker`.

## Open questions

- How `SoundPriority` orders voices said at once, and the cinematic
  view's use of an event.
