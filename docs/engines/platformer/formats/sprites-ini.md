# Platformer: the sprites (`sprites.png`, `sprites.ini`)

> **Status:** decoded · **Code:** `src/engines/platformer/formats/tileset.cpp`, `src/engines/platformer/render/view.cpp` · **Checked on:** the engine's own sprites · **Confidence:** Reluva's own

## Overview

Everything drawn that isn't a tile (the player, enemies, items, platforms,
switches, shots) is a frame of a sprite sheet: a picture, `sprites.png`,
and `sprites.ini`, which says where each frame is in it. A game's own
frames are used where it has them, and the engine's for the rest
([art.md](../systems/art.md)), so a game can change only its hero, say.

## Layout

### sprites.png

Any PNG; a pixel whose alpha is under 128 is clear.

### sprites.ini

A `[frames]` section with a line for each frame:
`<name>=<x> <y> <w> <h> <handle x> <handle y>`, the frame's rectangle in
the picture, and its handle: the point of it put at the object's
position, from the frame's top left. Most frames' handle is the middle of
their bottom, where they stand; shots' and darts' is their middle.

```ini
[frames]
player.stand=0 0 16 24 8 24
walker0=0 64 16 14 8 14
```

Frames face right; the game turns them round for left. A frame off the
picture refuses the file.

### The frames

| Names | What |
|---|---|
| `player.stand`, `walk0`-`walk3`, `jump`, `fall`, `shoot`, `shootup`, `shootdown`, `lookup`, `lookdown`, `back`, `die0`-`die1`, `hang`, `climb0`-`climb1`, `pole0`-`pole1`, `poleshoot`, `pogo0`-`pogo1` | The player in a level (after `player.`) |
| `player.map.down0`-`1`, `player.map.up0`-`1`, `player.map.side0`-`1` | The player on the world map |
| `player2.<frame>` for any of the player's (`player2.stand`, `player2.walk0` ...) | The second player in a two-player game ([front-end.md](../systems/front-end.md#two-players)) |
| `walker0`-`1`, `hopper0`-`1`, `flyer0`-`1`, `charger0`-`1`, `charger.run0`-`1`, `dropper0`-`1`, `guard0`-`1`, `shooter`, `shooter.up`, `shooter.down` | Enemies; `<enemy>.stun` stunned, for all but the guard and the shooter |
| `dart0`-`1`, `dart.v0`-`1`, `shot0`-`1`, `zap0`-`1`, `stars0`-`2` | Darts across and up or down, the player's shots and their hits, a stunned enemy's stars |
| `item.100` ... `item.5000`, `item.drop0`-`1`, `item.life`, `item.ammo`, `item.key.<colour>`, `item.goal0`-`1`, `item.ability.swim`, `item.ability.pogo`, `item.ability.shoot` | Items (the last three the power-ups) |
| `item.health`, `item.health_up`, `item.weapon.blaster`, `item.weapon.pellet`, `item.weapon.bolt`, `shot.pellet`, `shot.bolt` | In a game with health or weapons ([objects.md](../systems/objects.md#health-weapons-and-boosts)): their pickups, by a weapon's `looks`, and its shots |
| `item.carry.bomb`, `item.carry.card`, `item.carry.heal`, `item.carry.boost`, `bomb0`-`1` | In a game with items ([objects.md](../systems/objects.md#items-to-carry)): an Item to Carry, and the status bar's box, by its item's `use`; a bomb put down, its fuse burning (`bomb1` its flash) |
| `box`, `box.empty`, `item.letter` | In a game with them ([objects.md](../systems/objects.md#boxes-devices-and-letters)): an item box shut (its four quarters fly when it breaks) and one opened that stays; a bonus letter's plate, its letter drawn on it by the engine |
| `player.ladder0`-`1`, `player.cling`, `crate` | In a game with them ([physics.md](../systems/physics.md#ladders-and-vines)): the player climbing a ladder or vine, in two steps (shooting, `poleshoot`); clinging to a wall, facing it; a crate. On a rope the player is drawn as on a pole; a rope is drawn by the engine, a line from where it hangs |
| `device`, `word` | The editor's icons for a device and a bonus word; in play a device is drawn by the engine to its area's size, and a word isn't seen |
| `platform`, `fallplat`, `switch.off`/`on`, `plate.up`/`down`, `holder.empty`, `holder.empty.<colour>`, `holder.<colour>`, `checkpoint.off`/`on`, `sign`, `exit`, `teleport0`-`1`, `entrance`, `entrance.done`, `wanderer0`-`1` (a wanderer that sends the player back), `wanderer.level0`-`1` (one that plays a level), `blocker`, `light`, `darkness` and `counter` (the editor's marks for a light, a darkness and a collection, which play doesn't draw) | Everything else |

`<colour>` is `red`, `blue`, `green` or `yellow`. An empty holder is
`holder.empty.<colour>`, the gem's outline in the engine's own; a game
with only `holder.empty` has it for every colour. The editor's object
list shows `holder.empty`. Over a game's own `item.key.<colour>`,
`holder.empty.<colour>` (or `holder.empty`) and `holder.<colour>`, the
colour's symbol is drawn, unless Key Symbols is off
([art.md](../systems/art.md#key-colours)).

A handle can be outside its frame, from -1,024 to 1,024 pixels from the
frame's top left each way; but the farther any frame's handle is from its
pixels, the farther outside the view each thing is looked at to see
whether it's drawn
([art.md](../systems/art.md#whats-drawn)).

A game's own enemy type ([game-ini.md](game-ini.md#enemy-types)) is
drawn with the frames of its `sprite` (its name if it names none) and
`0` and `1`, in turn, and `.stun` stunned: `[enemy puffer]`'s are
`puffer0`, `puffer1` and `puffer.stun`. Without `0` it's drawn as the
engine's enemy its `looks` names; without `1`, as `0` throughout; without
`.stun`, stunned as `0`.

The second player is drawn with the game's `player2.` frame where it has
one, frame by frame; for each it hasn't, with the first player's frame
(the game's or the engine's) in other colours: each colour whose green
and blue are both above its red has its red and green swapped, so the
engine's cyan jacket is magenta and skin, hair, boots and trousers stay.
A game whose player has no blue-green in it shows the second the same
as the first unless it gives `player2.` frames. The world map's walker
is always the first's.

A frame with a name the engine never draws is read, but never shown;
Check names it, with the name meant when one is a letter or two from it
([objects.md](../systems/objects.md#checking-a-game)), and the editor's
Art panel shows each frame, the game's and the engine's
([editor.md](../systems/editor.md#the-art-panel)).

`reluva-tool platformer export-art` writes the engine's own sheet and its
sprites.ini, with every frame's place.

## In Reluva

`parseSpriteFrames` and `writeSpriteFrames` (`src/engines/platformer/formats/tileset.cpp`);
`Art::frame` (`src/engines/platformer/render/view.cpp`) looks a frame up,
the game's then the engine's. The editor's Pixels panel draws a frame, the
game's or the engine's, and saves `sprites.png` with the game's frames,
and `sprites.ini` when a frame is new to it, moved, made another size or
its handle moved; a frame of the engine's drawn on goes into the game's
sheet alone, where there's room
([editor.md](../systems/editor.md#the-pixels-panel)). Written again, it
keeps its comments with the frame's line they come before, by the
frame's name ([editor.md](../systems/editor.md#comments)); a section other than
`[frames]` isn't read, and isn't written back.

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** `platformer.unit.formats` writes the engine's
  frames and reads them back, refuses frames off the picture, and checks
  that every object type's icon is a frame. `platformer.unit.twoplayers`
  draws the second player in other colours and with a game's own
  `player2.stand`, and finds `player2.stand` known to Check and
  `player3.stand` not.
  `platformer.unit.items` finds each item frame on the engine's sheet,
  no bigger than an item, and the frames before them where they were.
