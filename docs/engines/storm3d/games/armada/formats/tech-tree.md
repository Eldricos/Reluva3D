# Star Trek: Armada: tech trees (`*.tt`)

> **Status:** decoded · **Code:** `src/engines/storm3d/formats/tech_tree.cpp` · **Checked on:** the English retail 1.0 install's 27 tech trees, in `assets.zfs` · **Confidence:** layout confirmed; meaning inferred from the original's build menus

## Overview

A tech tree says what a player must have before building each unit. A
map names its own in its header ([bzn.md](bzn.md)): the 20 maps in the
install's `bzn` folder all name `tech1.tt`; the campaign's missions name
their own (`fed1.tt`, `kling3.tt`...). A skirmish doesn't use the map's:
the Game Setup's tech level chooses one of seven from `techlvl.odf`
(below).

## Layout

Text, a line a unit:

```text
fyard.odf    1 fbase.odf
ffreight.odf 2 fbase.odf fmining.odf
fyard2.odf   2 fyard.odf fresear.odf
```

- The unit's definition, then how many it needs, then those, spaces
  between. All 4,333 lines of the 27 files have this form; a count of 0
  needs nothing.
- Blank lines part the races and the special weapons, which need their
  research pod (`gamine.odf 1 fedpod4.odf`).

## Behaviour

At a skirmish's launch (0x43ea06) the program reads `techlvl.odf`'s
`techfile<level>`, the level the Game Setup's tech list holds (its
setup's +0x64), `tech1.tt` if there's no such key, and gives that tree
to every player *(from the code)*:

| Level | The list says | `techlvl.odf` |
|---|---|---|
| 0 | Standard Tech | `tech1.tt` |
| 1 | No Super Weapons | `nosuper.tt` |
| 2 | No Science ships | `nosci.tt` |
| 3 | No Special Weapons | `nospweap.tt` |
| 4 | John's Special | `scionly.tt` |
| 5 | Free Tech | `freetech.tt` |
| 6 | Super Side Tech | `supersid.tt` |

A unit is built only once its player has every unit its line names
*(inferred)*. Against the original's menus with a skirmish's starting
units (a starbase and two construction ships, [building.md](../systems/building.md)):
the starbase's Dilithium Freighter was dark, and `tech1.tt` has it need a
mining station; the construction ship's first six items were lit and its
last four dark, and `tech1.tt` has the six need at most a starbase, the
last four a shipyard and a research facility (Advanced Shipyard,
Science Station), a shipyard (Torpedo Turret) or the advanced shipyard
and science station (Temporal Research). A research pod for a ship of
the Advanced Starship Yard was dark with no shipyard: `fedpod1.odf`
needs that yard.

## In Reluva

`TechTree` reads one; a skirmish reads the one its tech level names in
`techlvl.odf` (`MissionView::startSkirmish`), and its build menus light
an item only when the player has all it needs, its living units
counted, and leave out an item the tree doesn't list
(`MissionView::buildMenuOf`).

*(from the code)*: each side keeps a count of each unit it has, one
more as a unit joins it (at the start, loaded, built or taken) and one
less as it leaves, by its definition's name; an item is lit when all it
needs have a count above nothing, so losing the last of one darkens
what needs it at once (0x447db0, 0x446fe0, 0x4470b0); an item the tree
doesn't list has no button (0x4594d5). A station being built is a
placeholder (`mconstph`) till it's done, so it doesn't count
*(inferred)*.

## Sources and checks

- **Where the facts come from:** the 27 files themselves; the original's
  build menus in a skirmish's first minutes; its launch's code for the
  tech level (0x43ea06, the setup's level at 0x4ba8e0).
- **How it was checked:** the unit tests (`storm3d.unit.play`) give it
  `tech1.tt`'s Federation lines and check the construction ship's menu
  as the original had it.

## Open questions

- Whether anything but the placeholder stands for a station being built.
