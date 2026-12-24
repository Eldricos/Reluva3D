# Star Trek: Starfleet Academy: ships, objects and screens as text (`.SHP`, `.OBJ`, `.SDF`)

> **Status:** partial · **Code:** `src/engines/stacademy/formats/definitions.h` · **Checked on:** English 1.00, all 156 files · **Confidence:** inferred unless marked

## Overview

Much of the game is defined in text files in `data.dat`. A `#` starts a
comment, to the line's end, which the makers used to explain them.

## Layout

### Ships and objects (`.SHP`, `.OBJ`)

A line is a word and its values, with `:` between them.

| Word | Values |
|---|---|
| `Name`, `Class` | What it's called. A [star system](sys.md) names an object by its `Name` |
| `Type` | `sun`, `asteroid`, `background` and so on |
| `Animation` | What it's for (`default`), and the [scene](lws.md), without `.lws` |
| `range` | A folder of scenes (`high`, `low`), and from how far off it's used |
| `Texture` | The folder its pictures are in |
| `Scale` | Its size |
| `maxVelocity`, `maxAcceleration`, ... | How it flies |
| `Generator` | A name, its power, its strength *(guessed)*, what's called when it's hit |
| `Resource` | A system: its name, what's called to use, damage and repair it, and numbers |
| `Primary`, `Secondary` | Its phasers, its torpedoes |
| `Screen`, `radarSection`, `System` | How it's shown on the bridge's displays |

`.DMG` files, a ship's damage display, are text of another form, not
read yet.

### Screens (`.SDF`)

A line is words with spaces between them: `background` and a picture;
`region`, a name, the corners `x,y,x,y,...`, where it leads and its pointer;
`anim` and `bridgeanim`, which play on it; `interface`, `radar` and `alert`,
its displays.

## In Reluva

`readObjectDefinition` and `readScreenDefinition` split the lines. What the
words mean isn't used yet. The viewer's Text page shows the files.

## Sources and checks

- **Where the facts come from:** the files, and their own comments.
- **How it was checked:** every file read; the meanings weren't followed in
  the program.

## Open questions

- Most values' meanings and units.
- Files with no reader: a ship's `.ATK`, `.LRN` and `.SLD` (binary: how
  the computer flies and fights it, what it has learnt, and its shield,
  going by the names) and `MOVIES.LST`.
