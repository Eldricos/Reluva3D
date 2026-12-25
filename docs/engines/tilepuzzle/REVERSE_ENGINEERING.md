# Tile Puzzle: how it was worked out

Nothing here was worked out from another program. This page says where the
engine's ideas came from.

## Ground rules

- **All of it is new:** the code, the rules, the pictures, the sounds and
  the levels; and the starter game's tunes, stories and pictures, which were
  made for it.
- **Nothing of another game's is in it,** and nothing should be added: no
  levels, pictures, music or sounds taken or traced from one.
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The kind of game:** pushing boulders, keys and doors, sliding on ice,
  gates with switches, and creatures with simple habits are ideas found in
  very many puzzle games. Paganitzu and Chip's Challenge were named as
  models for its look and for the size of its levels. No copy of either was
  opened, run or measured for it.
- **The palette:** the 16 colours are the EGA's standard ones.
- **The pictures:** drawn for the engine as text, in
  `src/engines/tilepuzzle/render/pictures.h`; those of the starter game's
  stories by a small program, from shapes and patterns of dots.
- **The starter game's tunes:** composed for it, and written out as notes.

## Methods

The rules were chosen so that a level always goes the same way for the same
moves ([rules.md](systems/rules.md)), and each has a test.

## The tools

`reluva-tool help tilepuzzle` lists the engine's commands
(`src/engines/tilepuzzle/tools/`). What each is for:
[editor.md](systems/editor.md#in-reluva).

## Working files not included

None.
