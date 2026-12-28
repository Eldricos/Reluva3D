# The Crystal Key: move tables

> **Status:** decoded · **Code:** none, the game's scripts read them · **Checked on:** version 1.1 · **Confidence:** confirmed unless marked

## Overview

How the player goes from one node of a [scene](scenes.md) to another is in
text files in `Content/Media/`, which the worlds' documents search: two for
each of `out`, `gate`, `platnew` (and `plath`), `jung`, `city` and `ship`.
`out` and `gate` share a scene.

## Layout

A line each, ending in a carriage return, its fields apart by tabs.

### Moves (`out.txt`)

| Field | What it is |
|---|---|
| 1 | The move: the area, the node it's from, `to`, and the node it's to (`out293to127`) |
| 2 to 4 | Pan, tilt and field of view the film begins with |
| 5 to 7 | The same at its end |
| 8 | 1 to turn to the first view before |
| 9 | 1 to dissolve to the film |
| 10 | 1 to play it |
| 11 | 1 to dissolve from it |
| 12 | 1 to have the second view after |
| 13 | The film, in `Content/`; `void` for none |
| 14 | An object the move picks up, or 0 |
| 15 | What happened, to remember, or 0 |

One line of `out.txt` has a field too many (`out290to291`), but another
line for the same move comes first, and is the one found. One of
`platnew.txt` is two run together (`plat442to249` and `plat246to247`),
which does no harm: a move is looked for anywhere in the text.

### Hot spots that depend (`outh.txt`)

| Field | What it is |
|---|---|
| 1 | The hot spot: the area, the node, `h`, and its number (`out301h142`) |
| 2 | What must have happened |
| 3, 4 | The node it leads to if it hasn't, and if it has |

## In Reluva

The documents' own scripts read them, with the text file commands
([commands.md](../systems/commands.md)). A move not in its table
dissolves straight to the node, as the scripts have it.

## Sources and checks

- **Where the facts come from:** the scripts of `102_World1.k`, which name
  each field as they read it.
- **How it was checked:** `reluva-tool ishell play` clicked every hot spot
  of every scene; each led to the node its name or table gives, or opened a
  close-up.

## Open questions

None.
