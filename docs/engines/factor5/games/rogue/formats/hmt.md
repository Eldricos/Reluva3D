# Rogue Squadron 3D: models' materials (`_HMT`)

> **Status:** decoded · **Code:** `src/engines/factor5/formats/materials.cpp` · **Checked on:** English 1.3, all 186 files · **Confidence:** confirmed unless marked

## Overview

One beside each [file of models](hob.md), of the same name: the materials
its faces are numbered by, and their textures.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | How many materials |
| 4 | 4 | Where the textures' list is: straight after the materials |
| 8 | 36 each | The materials |
| | 4 | How many textures |
| | 52 each | The textures' [records](sprites.md#the-record-52-bytes), their places counted from the file's start |

Then the textures' pixels, palettes and names.

### A material (36 bytes)

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | 1 with a texture, 2 without |
| 2 | 2 | The texture's number |
| 4 | 12 | Three floats: 0 to 1, then 1, then 0 in all. How it takes light *(guessed)* |
| 16 | 4 | 10 in all |
| 20 | 16 | Its name |

## In Reluva

`factor5::parseMaterials`. The data viewer's *Textures* page shows the
textures, and its *Models* page draws with them.

## Sources and checks

- **Where the facts come from:** the files' bytes.
- **How it was checked:** every texture decodes inside its file, every
  material's texture is in its list, and the models drawn with them look
  right to the eye. `factor5.unit.formats` reads a file built in the test.

## Open questions

- The three floats and the number after them.
- The lowest two bits of a texture's flags.
