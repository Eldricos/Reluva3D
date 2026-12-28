# Star Trek: New Worlds: the fog of war

> **Status:** done · **Code:** `src/engines/newworlds/game/fog.cpp` · **Checked against:** the exe's code · **Confidence:** from the code unless marked

## Overview

Each side sees only what its objects cover now: other sides' objects show
only on blocks the viewer sees, and the Tricorder names the ores only
where the side has surveyed. The scripts read the same marks ("cell
seen", "cell scanned").

## How it works

### Fog of war

- **The cells:** one a block, each with six channels of a bit per side
  (slots 0-5).
- **Marking:** every object marks the cells round it for its own side, by
  its type's fog class: a disc 7 or 5 blocks across, a 3 × 3 square, and
  so on, centred on the object's block. The marks mean "covered now": each
  tick one cell in 64 (one of the 8 × 8 residues) is cleared and marked
  again (0x52d2c4 → 0x4f96b0; the sensors 0x5c466b → 0x4f9760), so the
  whole map every 64 ticks.
- **Channels:** 0 seen (the scripts' "cell seen"; other sides' objects are
  shown only on cells their viewer sees), 1 scanned (science vehicles and
  most buildings, the 3 × 3 round them: the scripts' "cell scanned"), 2
  surveyed (minerals: the Tricorder's ore names), 3 and 4 two more science
  channels, 5 inside a shield generator's field (its shape by its
  efficiency, [combat.md](combat.md#shields)).

## In Reluva

`src/engines/newworlds/game/fog.cpp` keeps the channels and marks them as
the game does.

## Sources and checks

- **Where the facts come from:** STNW.exe at the addresses given.
- **How it was checked:** the briefing relief's ore colours against F1's
  recording (2026-11-18,
  [research/traces-2026-11-13-to-20.md](../research/traces-2026-11-13-to-20.md)).
