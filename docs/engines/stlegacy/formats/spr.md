# Star Trek: Legacy: sprite tables (`.spr`)

> **Status:** decoded · **Code:** `src/engines/stlegacy/formats/sprite_table.cpp` · **Checked on:** 1.0, 1.1 and 1.2, all 49 `.spr` files · **Confidence:** from the code; the files' contents confirmed unless marked

## Overview

Text files, in `Sprites/`, that cut sprites out of textures and give them
animations; they also define the lights a model's sprite nodes show, the
particle emitters, and the damage decals' materials. Mad3D's text file
parser reads them, a file by its bare name through the file system's
search ([where files are found](../systems/game-files.md#where-the-program-finds-a-file),
0x590370). The program loads `sprites.spr` (0x479cee) and
`gui_global.spr` (0x4d2ef6), the files the interface's configurations
and objects name as `interfaceSprites = "gui_*.spr"`, and the fonts'
`Font<name><size>.spr` (0x4681fa). Each file can include others.

## Layout

Lines end at an LF; a CR before it is the line's. A line's leading
blanks are passed over, and a line whose first other character is `#` is
a comment (0x590100). Words are read from a line by 0x590050: blanks
passed over, then up to a blank, a NUL or `=`, the character that ended
the word passed too; so `key=value` and `key value` read alike.

- **The first line** that isn't a comment must start `sprite_table`, in
  any case (`_strnicmp` of 12, 0x590474); else the file is refused
  ("Invalid text file"). An empty file reads as an empty table.
- **`@include <file>`** (any case, 0x590511): the second word by
  `strtok` on blanks and LF names a table read there and then, with its
  own includes, before the next line.
- **A directive** is a line whose first word starts with one of these,
  by `_strnicmp` of its length (0x58dd80):

| Directive | What follows | Address |
|---|---|---|
| `@animation` | an animation: below | 0x58d770 |
| `@decalmaterial` | `key value` lines to `@end` | 0x58bae0 |
| `@sprite_node` | `name sprite animation (w,h) (r,g,b) billboard\|light` | 0x58c600 |
| `@emitter` | `key value` lines to `@end_emitter` | 0x58c090 |
| `@referenceWidth`, `@referenceHeight`, `@reference` | an integer: the size, in pixels, of the texture the coordinates after it are in; `@reference` both. `weapon.spr` spells one `@references`, the same by the prefix | 0x58dd80 |
| `@tmaterial` | a word: the material of the sprites after it (`default` until one; 6 characters compared, 0x58deee) | |
| `@skip` | `off` or `(r,g,b)`: a colour key, nothing a sprite keeps | |

- **Any other line is a sprite** (0x58c760): `name texture u v width
  height`, each number by `atoi` (a missing one 0), then options:
  `@cursor`, `@tile_u`, `@tile_v`, `@snap_to_pixel` and `@overbright`
  exactly; `@anim<...> name`, `@effect<...> shader` and `@origin<...>
  (x,y)` by their prefix; any other word passed over. A sprite whose
  texture isn't found is dropped, with a warning ("Sprite '%s' missing
  texture '%s'", 0x58cc3c). The texture is found as the models' are
  ([textures](#textures)).

### Animations

`@animation name`, then a line of `channel keys length interpolation`:

- **Fewer than two keys** drops the animation ("must have at least two
  keyframes").
- **The channel** and the kind of its keys' values (0x550b40):
  `draw` (an integer, on when not 0), `intensity`, `u_offset`,
  `v_offset` and `width` (a number), `color` and `sprite_color`
  (`(r,g,b)`), `offset` (two integers, in the reference's pixels), and
  `texture`, which has no key lines: its keys are made from the texture
  as by `@auto` (0x58da7f). Any other drops the animation ("Invalid
  animation destination", 0x58dd47).
- **The interpolation**: `step`, `linear`, `tiled_linear`, `blend`, or
  `exponential` with a rate after it; any other drops the animation.
- **Option lines** until one starting `@keyframes`: `@auto square|row|
  column|scalar`, `@origin`, `@size`, `@noloop`, `@realtime`,
  `@textureaddress clamp|wrap|mirror`; an `@auto` pattern that isn't one
  drops the animation.
- **The keys** (0x58d4e0, its kinds by the jump table at 0x58d758): one
  line each, comment lines passed over: a time first when the length
  isn't 0, then the value. A blank line is read as a key, all 0: one
  `intensity` animation in the game's files has four keys and three key
  lines, its fourth read from the blank line after.

### Emitters and decal materials

An emitter's keys (0x58c090): `type` (`spray`, `cloud`, `beam` or
`dust`), `sprite` (a sprite node: "Couldn't find particle sprite node
definition"), `pixel`, `expansion_rate`, `firing_period`, `velocity`,
`lifespan`, `cloud_radius`, `particle_count`, `spread_angle`,
`min_start_distance`, `max_start_distance`, `max_particles`; any other
key is warned of ("Unknown particle emitter parameter"). A decal
material's (0x58bae0): `textureaddress`, `sparkanimation`,
`fireanimation1`, `fireanimation2`, `firetexture1`, `firetexture2`,
`basetexture`; a second of one is an error ("multiple ..."), any other
key passed over.

### Textures

A texture's name has no extension. The program looks for it with each
of `.dds`, `.mip`, `.tga`, `.bmp`, `.jpg`, `.png` and `.dib` in turn,
by bare name (0x591330, through 0x5912b0); the loader (0x591530) tries
them in the same order but passes over a `.mip` whatever it finds. The
install has no `.mip`.

## In Reluva

- `stlegacy::parseSpriteTable` (`src/engines/stlegacy/formats/sprite_table.h`)
  reads a file as above: its includes, sprites (with the references and
  material in force), animations and their keys, sprite nodes, emitters
  and decal materials, in the file's order, and the problems the
  program would warn of, by line. It reads one file; following the
  includes is its caller's.
- `stlegacy::GameFiles::findTexture` finds a texture as 0x591330 does
  ([game-files.md](../systems/game-files.md#reading-the-games-data)).
- `reluva-tool stlegacy spr <game folder>` reads every `.spr`, a line
  each with its counts and a checksum; then the program's loads of them
  in order (`sprites.spr`, `gui_global.spr`, the interface's
  `interfaceSprites`, the fonts), each include where it comes, checking
  each sprite's and decal's texture, and each animation, sprite and
  sprite node a sprite, node, emitter or decal uses: defined before its
  use, only after, or nowhere loaded. `reluva-tool stlegacy spr <game
  folder> <file>` shows one table.
- The data viewer's Sprites and Fonts pages show each sprite on its
  texture, and each font's characters
  ([viewer.md](../systems/viewer.md#fonts)).
- What Reluva doesn't do yet: run an animation, or draw a sprite in the
  game.

## Sources and checks

- **Where the facts come from:** `Legacy.exe` 1.0's text file parser
  and sprite table reader (`Mad3D_TextFileParser.cpp`), by a linear
  disassembly, at the addresses above; the files themselves, every one
  read.
- **How it was checked:** `reluva-tool stlegacy spr` on 1.0, 1.1 and 1.2
  (the same files in each), in the game-files test's `assets` step: 49
  tables, 836 sprites, 181 animations (10,253 keys), 230 sprite nodes,
  32 emitters, 5 decal materials, 18 includes, no problems. Every table
  is reached by the program's loads. 843 textures found (799 `.dds`, 44
  `.tga`) and 2 not: those sprites the program drops. Of the names used,
  582 are defined before, 8 only after (a sprite `damage.spr` uses before
  it defines it), 18 nowhere loaded; 102 are defined a second time.
  `stlegacy.unit.assets` reads a table made for it: every directive, a
  short sprite line, a blank key line, the animations the program drops
  and the problems it warns of.
- **The load order** of the interface's and the fonts' tables against
  `sprites.spr` and `gui_global.spr` isn't traced: Reluva takes the
  order above *(inferred)*, so "defined only after" may differ in the
  game ([UNCONFIRMED.md](../UNCONFIRMED.md#inferred)). Which of a name
  defined twice wins isn't traced either.
