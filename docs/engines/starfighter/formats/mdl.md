# Star Wars: Starfighter: models' parts (`.mdl`)

> **Status:** partial · **Code:** `src/engines/starfighter/formats/model.cpp`, `src/engines/starfighter/game/model_set.cpp` · **Checked on:** English (US) 1.0, the 924 models' `.mdl` files, and one beside them · **Confidence:** confirmed on the files unless marked

## Overview

A model's tree of parts, in text: what each is, where it is in its parent,
and the meshes it's drawn with. Each `.pmdl` has one for the model, and one
more for each piece the model uses several times.

## Layout

`MODEL`, then the version, 1.1 to 1.6 (most are 1.6), then one node, with
its children after it, each followed by its own.

### Nodes

Every node starts with its kind, its name, its place (x, y, z) and its turn
(three angles, in degrees), and then:

| Kind | What follows | Lines after it |
|---|---|---|
| `Group` | children | |
| `Model` | children, levels of detail, and from 1.6 a 0 | Each level: a mesh ([msh.md](msh.md)) or `null`, the nearest and farthest distance it's for; 0 as the farthest is no end |
| `File` | another `.mdl` in the packfile, a 0 | |
| `Camera` | children, field of view *(inferred)* | |
| `Light` | children, `directional` or `spotlight`, red, green, blue, and up to three more numbers | |

`USERDATA` and a number come after a node, and then that many lines of the
artist's notes: `class=cactor`, `animated=true`, `detach=true`,
`nodetype=overlay`, `collision=false`.

- 24 files have fewer nodes than their parents say.
- `aatcom.mdl` has one node's `USERDATA` seven times.
- 5 of the meshes named aren't in their packfile.

### Turns

The turn is about x by the first angle, then about y by the second, then
about z by the third (`LEC3DEngine.dll`, 0x1001bda5) *(from the code)*.

### `File` nodes

What the file holds hangs under the node, and its first node's own place is
left out: `base.mdl`'s tiles, placed so, join edge to edge *(inferred)*.

## In Reluva

`readModel()` reads one; `ModelSet` a whole `.pmdl`, with what the `File`
nodes stand for in their places. The viewer's Models page shows it, a level
of detail at a time. Cameras and lights are read, not shown.

## Sources and checks

- **Where the facts come from:** the files' text, and `LEC3DEngine.dll`'s
  code for the turns.
- **How it was checked:** `reluva-tool starfighter read` reads all of them;
  models drawn whole, in the right shape.

## Open questions

- The 0 at the end of `Model` and `File` lines, and a light's last numbers.
