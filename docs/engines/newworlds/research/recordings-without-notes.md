# Star Trek: New Worlds: recordings without notes of their own

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

Recordings the code cites that never had a note of their own. What they
showed, as the code's comments and tables keep it.

## Build times

The training missions, played in a virtual machine (C4-C8, the
Federation): each building's time from its order to finished, four bees to
a site, in seconds: construction yard 45, vehicle yard 65, power generator
30, advanced generator 40, resource processor 25, mining station 60
(`src/engines/newworlds/game/economy.cpp`). The tutorials' notes:
[play-tutorials.md](play-tutorials.md). The C7 training mission's mining:
one mine fed the processor some 1.1 t of its own ore and 0.2 t of each
other a second.

## Let's Plays

Published Let's Play recordings of the Klingon and Romulan campaigns timed the other races' builds: the Klingon and
Romulan construction yards 32 and 70 s, vehicle yards 42 and 62 s, power
generators 23 and 36 s (`src/engines/newworlds/game/economy.cpp`). Each
race's builds were timed again in recordings made in November 2026
([traces-2026-11-13-to-20.md](traces-2026-11-13-to-20.md)).

## The full-screen Tricorder

Two recordings (a mission 14, and a Federation Let's Play) showed the play
screen with the full-screen Tricorder up: its readout takes the strip
along the top, the compass moves to the small Tricorder's line, and the
small Tricorder shows the main camera's view, made small
(`src/engines/newworlds/ui/mission_hud.cpp`).

## C7 in a virtual machine

The training mission C7 ("Defense") played in a virtual machine: its
script's handlers are in the order the recording met them
(`src/engines/newworlds/game/scripts/c7.nws`).
