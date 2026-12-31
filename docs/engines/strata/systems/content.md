# Strata: textures, sprites, sounds and music

> **Status:** done · **Code:** `src/engines/strata/content/` · **Checked against:** pictures drawn by the tools; the sounds and music not yet listened to · **Confidence:** from the code unless marked

## Overview

Strata needs no files to look and sound like a game: everything is made
by its own code as it starts. A project replaces any of it, or adds to
it, with files of its own ([project.md](../formats/project.md)): a
picture in `textures/` or `sprites/`, or a sound in `sounds/`, named as
the built-in one it replaces, or by a new name for a new one.

## How it works

### The palette

256 colours: 15 ramps of 16 shades from dark to light (grey, brown, tan,
red, orange, yellow, green, olive, teal, blue, navy, purple, pink, flesh,
rust) and 16 glowing colours, which the view never darkens. Index 0 is
see-through. A project's pictures are turned to the nearest colours as
they're loaded. Tints for damage, pickups and powerups blend the whole
palette towards a colour.

### Textures

Built-in textures are painted by rules: bricks, stone blocks, metal
plates with rivets, tiles, computer panels, doors, switches (off and on),
signs, grates and bars, liquids that move (`WATER`, `SLIME`, `LAVA`, a
frame a few ticks), and three skies. Their names are what maps use:

`BARS`, `BLUE_PANEL`, `BRICK`, `BRICK_BROWN`, `BRICK_GRAY`,
`CARPET_BLUE`, `CARPET_RED`, `CEIL_LIGHT`, `CEIL_METAL`, `CEIL_TILE`,
`COMPUTER`, `CONCRETE`, `CRACKED` (stone blocks split by cracks), `CRATE`, `DIRT`, `DOOR`, `DOOR_BLUE`,
`DOOR_RED`, `DOOR_TRACK`, `DOOR_YELLOW`, `EXIT_SIGN`, `FLESH`,
`FLOOR_CONCRETE`, `FLOOR_GRATE`, `FLOOR_PLATE`, `FLOOR_TILE`,
`FLOOR_WOOD`, `GLASS` (a pane in a frame), `GLASS_BROKEN` (shards left
in the frame), `GRASS`, `GRATE`, `HAZARD`, `LAB_STRIPE`, `LAB_TILE`,
`LAVA`, `LIGHT_PANEL`, `MARBLE`, `METAL`, `METAL_RUST`, `PIPES`,
`SANDSTONE`, `SKY` (makes a ceiling the sky), `SKY1`, `SKY2`, `SKY3`,
`SLIME`, `STEP`, `STONE`, `SUPPORT`, `SWITCH_OFF`, `SWITCH_ON`, `TECH`,
`TELEPORT`, `WATER`, `WOOD`. `reluva-tool strata textures <out.png>`
draws them all on one sheet, by name, and with a project folder given,
the project's own as well.

A project's PNG, TGA or BMP in `textures/` is a texture by its file's
name, in capitals. Its sides are made powers of two, as the renderer
wraps textures by masks, and a picture 512 or more wide and more than 64
high is a sky. Pixels less than half opaque are see-through, for grates.
Up to 4096 pixels a side. A picture in place of a built-in texture keeps
its number, so maps naming it show the picture; one picture in place of
a moving one (`WATER`, `SLIME`, `LAVA`) stands still. One that can't be
read, or is over 4096 pixels a side, is left out with a warning, and the
built-in stays.

Pictures named `NAME_1`, `NAME_2` and on are the frames of one moving
texture, `NAME`, when there are two at least: from 1, up to the first
number missing, 64 at most, each a frame of 8 ticks unless `textures.ini`
says otherwise. Every frame is brought to the first's size. Their files
aren't textures of their own, so a map names `NAME`; a numbered picture
with no frame after it, or past a gap, is a texture by its own name.

#### textures.ini

A project's `textures.ini` paints textures with the rules Strata paints
its own with, so a project needs no pictures for them, and sets how
fast and what for a texture there is. It is sections of `key=value`
lines, each `[NAME]` a texture; blank lines and those starting `#` or
`;` are skipped.

| Key | What |
|---|---|
| `paint=` | `bricks` (courses with mortar), `blocks` (stone blocks), `plates` (riveted metal), `tiles` (with grout), `carpet` or `noise` (a mottled fill): a texture painted, new or in place of one there is (keeping its number). Without it, the section sets only `ticks` and `use` of a texture there is |
| `ramp=` | Its colours: one of the palette's ramps, `gray`, `brown`, `tan`, `red`, `orange`, `yellow`, `green`, `olive`, `teal`, `blue`, `navy`, `purple`, `pink`, `flesh` or `rust`; gray when not given |
| `second=` | The mortar's (`bricks`) or grout's (`tiles`) ramp; tan and gray when not given |
| `shade=` | How light, 0 to 15 in its ramp; 8 when not given |
| `cell=` | A brick's, block's or plate's width and height, `32x16`, or a tile's or the noise's size, `16`; 4 to 1024, no bigger than the texture |
| `rust=` | 0 to 1: how much of it is rusted over |
| `seed=` | 0 to 1,000,000: which of the painter's pictures; 1 when not given |
| `size=` | Its sides, a power of two from 16 to 1024; 64 when not given |
| `frames=` | 1 to 64: painted again, by another seed, for each frame, as a moving texture |
| `ticks=` | 1 to 600: the ticks each of its frames shows |
| `use=` | `wall`, `flat` or `sky`: what the editor lists it under, when the size isn't the right guess |

A painted texture is the same every time it's painted, on any system.
It is painted after `textures/` is read, so one named as a picture
replaces it. A line it can't use is left out with a warning naming its
line, and a section with neither a `paint` nor a texture by its name, or
one painting `SKY` (which only marks the sky), is left out.

### Sprites

Every frame of every thing is painted by code: the monsters in their
walking, attacking, hurt and dying frames, items, keys, decorations,
projectiles and explosions, the scenery that breaks broken
(`CRATE_BROKEN`, `LAMP_BROKEN`, `PLANT_BROKEN`), and the player's
weapons with their flashes.
A picture in `sprites/` named as a frame (`GRUNT_WALK1`) replaces it;
its bottom row's middle stands on the thing's place. `reluva-tool strata
sprites` draws every frame on one sheet.

A monster's living frames are painted from five sides as well, so one
that's walking past, or away, is seen side on, or from behind. A frame's
picture of a side is `FRAME@n`: `@1` is its front, the frame itself, and
each number after it a step of 45 degrees round to the monster's left
as the viewer goes, so `@3` is its left side (it faces the screen's
left), `@5` its back and `@7` its right side. Painted are `@2` to `@5`;
`@6` to `@8` are `@4` to `@2` mirrored, unless there's a picture of
them. A frame with no picture of a side, such as a corpse's, an item's
or the player's weapon, looks the same from every side.

A project's picture of a frame stands for it from every side: the
built-in pictures of its other sides go, as they'd be another monster's.
Pictures `FRAME@n.png` beside it give it sides again; one of a side
alone, with no picture of the frame, replaces just that side.

### Sounds

Every sound is synthesised as the game starts: tones swept in pitch,
filtered noise and a rough voice, each shaped by an envelope. A WAV, OGG,
FLAC, MP3 or VOC in `sounds/` named as one replaces it:

`pistol`, `shotgun`, `rifle`, `plasma`, `rocket`, `explode`, `punch`,
`player_pain`, `player_die`, `oof`, `noway`, `item`, `weapon_up`,
`powerup`, `door_open`, `door_close`, `lift`, `lift_stop`, `switch`,
`teleport`, `secret`, `human_sight`, `human_pain`, `human_die`,
`drone_sight`, `drone_pain`, `drone_die`, `beast_sight`, `beast_pain`,
`beast_die`, `brute_sight`, `brute_die`, `active`, `claw`, `bolt`,
`splash`, `break` (glass or scenery breaking), `message`, `menu`,
`menu_choose`.

A sound file named as none of these is a new sound, named after its file
in lower case (`Growl.wav` is `growl`), for `things.ini` to give a thing
or a weapon ([things.md](../formats/things.md)). The new sounds are
numbered after Strata's own, in their names' order, so that the number
doesn't depend on the order the system lists the folder in; two files
of one name (`growl.wav`, `growl.ogg`) are one sound, the first of WAV,
OGG, FLAC, MP3 and VOC there is that can be read. A file that can't be
read is left out with a warning, and the next of its name tried; a
sound none of whose files can be read is Strata's own, or silent if
it's a new one.

A sound is heard from where it's made: quieter with distance, from
160 units to silence at 1,800, and to the left or right by its
direction. The distance is the way the sound goes, not a straight line:
each frame with sounds, the shortest ways from the player's sector to
the others are found, as a monster's hearing is
([gameplay.md](gameplay.md#monsters)), through the middles of the
openings passed. A sound is as far as the longer of the straight line
and its way, and muffled a little the longer the way is than the line
(at most 0.3 of the mixer's muffle, at 1,200 units longer). Unlike a
monster's hearing, a shut door (an opening with no height) or a wall
marked `blocksound` doesn't stop the way: it adds 320 units, and a
sound whose way passes one is muffled 0.7 more. A sound with no way at
all, only through solid walls, is twice as far as the line plus 320,
and wholly muffled. The player's own sounds are at the ear, and none of
this changes them.

Every effect also echoes as the room the player is in: none in a room
whose floor is smaller than 256 units square and whose ceiling is 128
high or less; the more the bigger and higher (a mix of up to 0.3, a
tail of up to three seconds); and a little, with a short tail, under
the sky. The numbers are Strata's own choice, by ear.

A monster's new cry (its sight, pain, death or idle sound,
marked as one where the world starts it) cuts off its last; its attack
cuts off nothing, whatever sound a project gives it.

A project's `sounds/captions.txt` gives sounds' captions, for the
*Captions* option ([interface.md](interface.md#the-status-bar)): a
line `name=Caption` for each, the name a sound's (Strata's own, or one
its folder adds), in any case. Blank lines and those starting `#` or
`;` are skipped; a caption longer than 48 bytes is cut, at a whole
character. A line with no `=`, or naming no sound, is left out with a
warning naming its line. A sound a project adds with no line has no
caption.

A sound started again in the same frame within 128 units of where it
was first started, or the player's own sound again, is played once,
louder: the two volumes sum as powers do, the square root of the sum of
their squares, never past full. A merged cry is each of its monsters',
and cut off by the next of any of them. At most 24 effects play at
once; past that, a new one cuts off the quietest of the world's, or
isn't played if it's the quietest itself. The player's own sounds are
always played, and never cut for another. The numbers are Strata's own
choice: enough for a room of monsters, few enough that a crowd's
shots don't clip each other into noise.

### Music

A map's `music` is one of Strata's own pieces or a file in `music/`,
named with its ending.
The pieces (`@pulse`, `@drift`, `@siege`, `@depths`, and `@victory` for
the ending) are composed as they're asked for, by rules and a seed from
their names: a chord progression with a bass line, drums, a pad, and a
tune or an arpeggio in later sections, played on the General MIDI
synthesizer. A MIDI file is played the same way; a tracker module (MOD,
S3M, XM, IT) is rendered and looped; a recording (WAV, OGG, FLAC, MP3)
is played as it is.

## In Reluva

`TextureSet` (`src/engines/strata/content/textures.cpp`), `SpriteSet`
(`src/engines/strata/content/sprites.cpp`), `SoundBank`
(`src/engines/strata/content/sounds.cpp`) and the composer
(`src/engines/strata/content/music.cpp`) make the built-in content, with
the painting helpers in `src/engines/strata/content/paint.cpp`;
`Content` (`src/engines/strata/app/content.cpp`) loads a project's over
them, and `AudioOut` (`src/engines/strata/app/audio_out.cpp`) plays the
sounds and music through Reluva's mixer. The MIDI synthesizer uses the
instruments chosen in Reluva's settings (`src/audio/sample_synth.h`).

## Sources and checks

- **Where the facts come from:** Strata's own code: every picture,
  sound and tune is made by it, from no other game's.
- **How it was checked:** the pictures by looking at
  `reluva-tool strata sprites` and `reluva-tool strata render`; the
  sounds and music not yet by ear
  ([UNCONFIRMED.md](../UNCONFIRMED.md#read-from-the-code-not-seen-running)).
