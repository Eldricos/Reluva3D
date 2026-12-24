# Star Wars: Starfighter: missions and pilots (`.wrl`, `.ai`)

> **Status:** partial · **Code:** `src/engines/starfighter/formats/block_text.cpp` · **Checked on:** English (US) 1.0, 56 `.wrl` and 83 `.ai` files · **Confidence:** confirmed on the files unless marked

## Overview

Text files in one grammar. A `.wrl` is a mission: its scene, what's in it and
where, and what happens when. An `.ai` is how a computer pilot flies.

## Layout

A file is blocks, each a type and its fields in braces:

```text
Type {
    field value
    field [ 1 2 3 ]
    field "a" "b"
    field Type { ... }
    field { ... }
    field [ Type { ... } Type { ... } ]
}
```

- A value is a word, a text in quotes (`\"` for a quote), a list in brackets,
  or another block. More texts and lists straight after it belong to it too.
- `#` and `//` start a comment.

### A mission's blocks

| Block | Count | What it is |
|---|---|---|
| `LoadScene` | | The scene ([text.md](text.md)), its `filename` |
| `CreateInstance` | 4,996 | An object: its `class` ([c3po.md](c3po.md)), `name`, `position` (x, y, z) and `orientation` (nine numbers) |
| `On...` | | Something that can happen, and `actions` with the scripts it runs |

Nearly half the objects are waypoints. `affiliation` is `unknownaffiliation`
in nearly every one.

## In Reluva

`readBlocks()`. The viewer's Missions page has a map of each mission's
objects from above, and a list; the Texts page has the files as they are.
The blocks' own meaning isn't gone into further: the game's program runs
them.

## Sources and checks

- **Where the facts come from:** the files' text.
- **How it was checked:** `reluva-tool starfighter read` reads all of them,
  with no exceptions to the grammar. The map of `r01` has the shape of the
  canyon it's flown in.

## Open questions

- What each event and action does.
