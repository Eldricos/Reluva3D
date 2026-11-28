# Star Trek: Armada: announcements (`events.odf`)

> **Status:** partial · **Code:** `src/engines/storm3d/formats/events.cpp` · **Checked on:** the install's `events.odf` · **Confidence:** the layout from the file, what's read of it from the code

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
- **`Marker radius r shrink s time t color r g b`**: a ring drawn on the
  map where it happened.
- **`Text "..."`**: written on the screen.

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
priority and `Global`. `MissionView::announce` says an event of a
unit: only the player's own unless it's `Global`, not again within its
interval (and not twice within half a second, a choice of Reluva's
own), not in a cut scene, one of the sounds for the unit's race at
random. Said: construction begun and done, research begun and done,
cancel, too little to start, can't build there, under attack and
engaged, a moon dry, self-destruct begun and called off, and
decommissioning. Not made: the text and markers, the saved locations,
the priorities, and the units' own voices.

## Sources and checks

- The install's `events.odf`, and the program's reader and the places
  it says each event, read in the disassembly at the addresses given.
- The unit tests (`storm3d.unit.odf`) read a block's sounds, text,
  interval and `Global`.

## Open questions

- How `SoundPriority` orders voices said at once, and the cinematic
  view's use of an event.
