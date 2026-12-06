# SimCoaster: models (`.MD2`)

> **Status:** partial · **Code:** `src/engines/tpw/formats/md2.cpp` · **Checked on:** the US release's 1,980 `.MD2` files · **Confidence:** confirmed unless marked

## Overview

Everything in the park the game draws in 3D is a model: rides, shops,
features, the advisor and the worlds' terrain (`levels/<world>/terrain/base.MD2`,
1.6 MB). They are inside the archives, a folder each beside the
model's settings (`.sam`), scripts (`.RSE`) and textures, as
`levels/arabian/features/atmdesk/atmdesk.MD2`. The format is Bullfrog's
own and shares nothing with Quake II's `.md2` but the extension.
No description of it had been published: OpenTPW's page for it is
empty. All that follows was worked out from the files.

Of the 1,980 files:

| Kind | How many | What it is |
|---|---|---|
| A model | 698 | Its meshes, textures and node tree, below |
| An animation | 1,209 | Keyframes for a model: header flag 0x20, and the same counts as the model it moves (`waterideb.MD2` and `wateridec.MD2` for `wateride.MD2`): [md2-animation.md](md2-animation.md) |
| A header alone | 71 | The header and its box, no tables: mostly 256 bytes, beside a model whose name they carry with an `m` added (`atmdeskm.MD2` for `atmdesk.MD2`) |
| Another version | 2 | `generic/dynamic/garrow.MD2` and `rarrow.MD2`: version 24, laid out otherwise; not read |

## Layout

All numbers little-endian; offsets are from the start of the file;
floats are 32-bit.

### The header

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | 0x1CD15D46 |
| 0x04 | 4 | The version: 221 (24 for the two arrows) |
| 0x08 | 4 | 203: not worked out |
| 0x0C | 8 | Not worked out: differ from file to file |
| 0x14 | 4 | When the file was saved, as a Unix time: all 1,980 between 9 September 1998 and 14 December 2000 *(inferred)* |
| 0x18 | 20 | The file's name, as `atmdesk.MD2` |
| 0x2C | 4 | Near the file's size: up to 18 bytes short. Not worked out |
| 0x30 | 4 | Flags: 0x20 an animation; 1, 9, 13, 0, 3 and 5 for the others, not worked out |
| 0x34 | 2 × 12 | Counts for the whole file: at 0x36 the textures; 0x38 the blocks of positions (below); 0x3A the vertices, in fours; 0x3C the groups; 0x3E the faces; 0x40 the splines (16 of 16); 0x42 the nodes' records, in the tree or not (698 of 698); 0x44 the meshes; 0x46 the first node the table of uses describes, 0xFFFF for none, and 0x48 how many ([below](#the-nodes-uses)); 0x4A the normals. 0x34 is 0 in all |
| 0x50 | 4 × 12 | Where tables start: at 0x50 the textures; 0x58 the first mesh's positions; 0x70 the first node's record; 0x74 the other nodes' records (372 of 372 that have any); 0x78 the tree's root (no parent in all 698); 0x7C the table of uses. 0 in all of them for an animation or a header alone. The rest name the first mesh's tables again; 0x6C, set in 8, is not worked out |
| 0x80 | 24 | The whole model's box: least x, y, z, then most |

The header's counts are the sums of the meshes' own: its faces and
normals agree for 629 of the 698 models, its meshes for 625.

### The textures

At the header's offset (0x50), usually straight after the header
(0xB8), sometimes 4 bytes on (0xBC), for each texture 8 bytes: a flags
word (1 and 3 most often, with 0x10, 0x20 and 0x40 set on some), then 4
zero bytes. Then the textures' names, 20 bytes each, as
`deskpillars.tga`, up to where the header's word at 0x54 points: one for
each texture, but more for an animated one.

A texture with flag 0x40 is animated: its frames' names come in turn,
then a name for the animation, which no file has (`watr01` to `watr06`,
then `watr`; `walface01` to `walface08`, then `walface`). The names
don't say how many frames there are: a run of frames shares the first's
stem without its number at the end, or its number and a letter
(`tail2a`, `tail2b`, `tail2c`, `tail2d`, `tail`), and the animation's
name is the first to have another stem, to be the stem itself, or to
repeat a frame (`swampbank08` ... `swampbank01`, `swampbankm2`; `tv00`
... `tv09`, `tv01`) *(inferred)*; the last animated texture takes what
the plain ones after it leave. Read so, the names of all 698 models add
up exactly: the 622 without an animated texture have one name each, the
76 with them as many more as their frames. How fast the frames run, and
whether a model's animations choose them, isn't worked out.

Before this was found, the camera path model's later textures were read
one name each: its Land of Invention came out snow (`allsnow`) where the
same pieces in `atm.MD2` are grass (`ns_g02`), its one animated texture
(`walface01`, with its 8 frames) having shifted every name after it.

### Finding the textures

The names end `.tga`, but a texture is most often an `.fsh` bank of the
same name. Of the 9,529 textures the models name, Reluva finds:

| Where | How many |
|---|---|
| The model's own `textures/` folder (`levels/arabian/features/atmdesk/textures/deskpillars.fsh`) | 3,826 |
| Its world's shared `sharetex/` (`levels/arabian/sharetex/`) | 5,059 |
| The model's `stexture/` | 58 |
| Its world's `ssharete/` | 3 |
| Only in another model's or another world's folders, as `generic/sweather/lightning.fsh` | 423 |
| Nowhere | 160 |

and looks in that order, a bank before a `.tga` of the name. A world's
advisor (`levels/science/advisor/Advisor_SCI.MD2`) wears the front end's
advisor's textures, in `global/Advisor/textures/`, where Reluva looks for
them last: they were among the 423 found only elsewhere
([advisor.md](../systems/advisor.md)). `stexture/`
and `ssharete/` hold the same pictures smaller ([fsh.md](fsh.md)): for
a lower detail setting *(guessed)*, so last. Where the game looks for
the 583 not found so is not worked out; Reluva draws them grey.

The Intro World's surroundings (`levels/wIntro/terrain/base.MD2`) name
41 textures, Land of Invention's: two are in the Intro World's own
folders, the other 39 in Land of Invention's alone, whose ground the
Intro World's is cell for cell ([lnd.md](lnd.md)). Reluva looks for an
Intro World model's texture in Land of Invention's same folders where
its own lack it *(inferred)*; the counts above are from before it did.

### The nodes

The models are made of a tree of nodes, from its root at the header's
0x78. Each starts:

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | Its type: 1 or 0x401 a mesh; 0x200 a helper (`baseobject`, `Head01`, a camera); 0x208 a spline ([below](#a-spline)); 4, 0x300 and 0x600 others, not worked out |
| 0x04 | 4 | Its parent node, or 0 |
| 0x08 | 4 | The next node of the same parent, or 0 |
| 0x0C | 4 | Its first child, or 0 |
| 0x10 | 64 | A 4 × 4 matrix placing it in its parent's space: the translation in the last four floats, so as column-major and applied to a column vector |

A helper then has its number (4 bytes) and where its name is (4 bytes):
0x58 bytes in all.

Helpers mark places in the model by their names. On the rides, the
seats: `Head01` on (the Tesla Tastic Spinner's 8, the Craazy Clock's
24), `SpriteHead01` on the robot's 16, numbered by seat and moving with
it; a bouncy ride's bouncers' places, `Sprite 01` (the Bellows
Bouncer's 8, over its cushion); where riders walk on, `sprite position
01` or `Sprite pos1`, on the ground; `entrance01` and `exit01`, at
the entrance and exit; and `smoke emitter1`, `particle01`, `camera`,
`Destroy`, for effects. What a seat's helper marks is a rider's head,
it seems by its name; what the bouncers' mark, their middle, as they
stand about 4 units over the cushion *(inferred)*.

The 281 nodes of type 0x401 are meshes as type 1's are, laid out the
same and drawn: the front end's hall has its right wall so
(`sidewallright`, [front-end.md](../systems/front-end.md)). What the
0x400 says isn't worked out.

The nodes' records lie in two arrays: the meshes' (0xA0 bytes each),
then the others' (0x58 bytes each), every node of the 698 models on its
array's stride. The animations number the nodes by their places in these
([md2-animation.md](md2-animation.md#a-tracks-record)). The first
record (0x70) is the tree's root in 598 models; in the other 100 it's
a node lower down, and the tree read from it left out the rest: 379
meshes in all. The Land of Invention's end feature was one plane of its
air show's seven, its gates lay flat without their sign, and 444 tracks
of the end feature's animations named nodes past its count. Read from
the root (0x78), every node is in the tree and every track finds its
node.

A mesh's place in the model is its matrix times its parent's, and so on
up the tree: placed so, the meshes of 695 of the 698 models fill the
header's box to within 1% of its size, against 343 placed by their own
matrices alone. What makes the other three differ isn't worked out.

### A spline

The worlds' camera paths (`levels/science/obstacles/Camera/camera.MD2`,
the same file in all three) have a node of type 0x208, `Camera pathr`:
the spline the fly-in's camera follows ([fly-in.md](../systems/fly-in.md)).
Its points lie between the textures' names (the header's 0x54) and the
first mesh's positions (0x58):

| Offset | Size | Field |
|---|---|---|
| 0x00 | 20 | 0, 0, 0x10000, 0xC0 and 0, in all three: not worked out |
| 0x14 | 12 each | The points: x, y and z, in the spline's node's space |
| then | 16 | A record: 2, how many points (36), where they start (0x14 on from the block), 0 |

The 36 points are 12 knots, each with its handles: the in handle, the
knot, the out handle, as 3ds Max keeps a Bézier spline's: each knot lies
between its two in line with them, and the path drawn so runs along the
worlds' road *(inferred)*. The last knot's out handle is the first point
again. The front end's camera path has a block there too, of other
words, not read.

### A mesh

After its 0x50 bytes of node, a mesh has, from the node's start:

| Offset | Size | Field |
|---|---|---|
| 0x50 | 4 | A number, 0 upwards, as a helper has: what it counts is not worked out |
| 0x54 | 4 | Where its name is |
| 0x58 | 2 | How many positions |
| 0x5A | 2 | How many groups |
| 0x5C | 2 | How many faces |
| 0x5E | 2 | How many vertices |
| 0x60 | 4 | Where its positions are |
| 0x64 | 4 | Its normals |
| 0x68 | 4 | Its vertices' texture coordinates |
| 0x6C | 4 | Its groups |
| 0x70 | 4 | Its faces |
| 0x74 | 4 | 0 in all |
| 0x78 | 24 | Its positions' box, in its own space: least x, y, z, then most |
| 0x90 | 4 | 0 in all |
| 0x94 | 4 | Its vertices' positions |
| 0x98 | 8 | 0 in all |

0xA0 bytes in all.

- **Positions**: four to a block of 48 bytes, the four's x, then their
  y, then their z, the last block padded with zeros: laid out for
  four-at-a-time arithmetic, it seems *(guessed)*.
- **Vertices**: a vertex is a corner as drawn, with its own texture
  coordinates and normal; vertices at the same point share a position.
  For each, its position's number (2 bytes), and, in the other table,
  its texture coordinates: four vertices' to a block of 32 bytes, the
  four's u, then their v, as the positions are laid out. v runs up the
  texture: from its last row to its first.
- **Normals**: three floats each: one for each vertex, then one for each
  face. 27 meshes number their faces' normals past the end of this
  table, into what follows it.
- **Faces**: 8 bytes each: its normal's number, then its three
  vertices'. A face's front is the side from which its vertices turn
  clockwise, in Reluva's right-handed world with z up *(inferred)*: the
  front end's model drawn with the backs left out loses nothing it
  shouldn't, and its well then looks as in the recording
  ([front-end.md](../systems/front-end.md#the-effects)). The game
  draws a face from its front only, in every model *(inferred)*:
  3,310 of the 7,641 meshes, 165,548 of their 415,599 faces, have a
  twin at the same corners wound the other way, which only drawing
  from the front would need; and 379 of the 380 meshes closed all
  round wind their faces the same way, their fronts outwards, as
  drawing so needs. The meshes nearly closed but wound inwards are
  ones seen from inside or above: the lakes' surfaces, the chasm, the
  monorail tunnel's inside, the swamp.
- **Groups**: 16 bytes each, a run of faces drawn with one texture:
  where the texture's entry is (0 for none), the first face (2 bytes),
  how many (2 bytes), the lowest and highest vertex they use (2 bytes
  each), and a flags word: 1 on 537 groups (beams, flames, lightning,
  signs, water), drawn unlit, at full brightness *(inferred)*: so the
  front end's beam and glow look as in the recording. A texture whose
  entry's flags have 2 is blended by its alpha (the beam's top fades
  out so); the others' texels under half alpha are left out
  *(inferred)*. One mesh's groups
  (`pbobsl.MD2`'s `Loft01`) cover fewer than its faces.

A few meshes have texture coordinates that can't be meant (not numbers,
or millions): 3 of the 7,641.

### The nodes' uses

What the game uses a node for: an emitter of particles or sounds, a
seat, a place to stand. At the header's 0x7C, 20 bytes for each of
0x48 nodes in a row, from the node 0x46, numbered as the animations
number them: its use's bits (4 bytes), its number among those of its
use (4 bytes), then 0 in most (1, 4 or 16 in 85 of the 2,783). 389 models have the
table, every record on a node of the file *(confirmed)*; what the bits
mean is *(inferred)* by the names of the nodes they're on, over all of
them:

| Bit | Records | Seen as |
|---|---|---|
| 0x100 | 1,076 | A particle emitter: `smoke`, `dust`, `snow particle`, `Fx1` |
| 0x200 | 140 | A sound emitter: `sound`, `sound emitter`, `helisound` |
| 0x400 | 275 | On a helper, `Destroy`: where a building's destruction is set off; on 87 meshes (the staff's hats, hands) not worked out |
| 0x800 | 450 | Where a rider stands or walks on: `sprite pos01`, `entrance01`, `exit01` |
| 0x80 | 417 | A seat: `Head01`, `SpriteHead01` |
| 0x1000 | 132 | A camera: `camera`, `first_person`; a ride's on its car or seat, looking along its z, its y up *(inferred)* |
| 0x400000 | 134 | A track piece's join: `enter track`, `exit track`, `mid track`, told apart by 0x1000000 and 0x2000000 |
| 0x100000 | 36 | A stack's height: `stackheightnode` |
| 0x10000000 | 65 | A vehicle's mesh: `car`, `logcar`; 0x20000000 (19) its detailed one, `cockpit`, `carhi` |
| 0x1 | all 2,783 | Every record; 0x10 on 2,552, nearly all helpers |

The number is what a script names it by: the front end's `Fx1` to
`Fx4` are particle emitters 11, 12, 13 and 14, which its script sets
off together, and `Dummy01`, over the well, is 1
([front-end.md](../systems/front-end.md)); the water ride's six
`waterfx` helpers are 20 to 25, its entrances and exits 1 to 4.

## In Reluva

`Model` (`src/engines/tpw/formats/md2.cpp`) reads a model's textures and
meshes, each placed by its nodes' matrices; it tells an animation and a
header alone from a model but reads neither. `reluva-tool tpw md2-check
<game folder> [model]` reads every model, or lists one's meshes and
their groups' textures, and counts the models whose meshes fill their
header's box. The game-files test runs it (`tpw.gamedata.models`).

`findTexture` (`src/engines/tpw/textures.cpp`) finds a texture as above.
The viewer's Models page draws each model in 3D (`src/engines/tpw/ui/model_view.cpp`,
in software): its meshes placed, textured, lit by each face's own
slope, the texels whose alpha is under half left out. The game's y is
up; the viewer's world has z up, and swapping the two axes also turns
the game's space, left-handed as Direct3D's, into a right-handed one:
drawn so, the front end's hall matches the recording, its paintings the
right way round ([front-end.md](../systems/front-end.md)). `reluva-tool tpw md2-shot <game folder> <model>
<out.png> [yaw pitch]` writes a model drawn so to a PNG. Faces seen from
behind are left out, in every model, as above; the few thin parts made
of one side only (the sleigh's runners, a track's open end) vanish
from behind, as they would in the game *(inferred)*.

## Sources and checks

- **Where the facts come from:** the US release's models (November
  2026). The node tree and tables by following their offsets across all
  1,980 files; the blocks of positions by the padding zeros at every
  fourth float of a mesh's last block; the vertices' position table by
  its values, never past the positions' count; the matrices' order by
  the header's box, which the meshes fill only when each is placed by
  its parents' matrices too; the texture coordinates' blocks by the
  faces' shapes: their edges' lengths in the texture against their
  lengths in the model vary less read in blocks in 4,215 meshes, read as
  pairs in 182 (838 can't tell), and read so, the hall's carpet is
  square tiles where pairs make streaks; v's direction by the hall's
  paintings, seen in the recording. Drawn flat-shaded from these, the ATM desk,
  the water ride with its statue, its ring and the bobsled with its rider
  come out whole, every face in place; drawn textured, the shops of the
  Arabian world are a chip box, a drinks bottle, a hot dog, a magic lamp
  and a balloon stand, on sand; the front end's hall matches the
  recording's frame.
- **How faces' sides were checked:** every mesh's faces matched by
  their corners' places, for twins wound the other way, and their
  edges paired, for meshes closed all round, and those meshes' volume
  summed by its sign; models drawn with the backs left out, whole.
- **How it was checked:** `reluva-tool tpw md2-check` reads all 698
  models with every index in range. The unit tests
  (`tpw.unit.formats`) read a model built in the test, and fail cut or
  broken ones.

## Open questions

- The animations' tracks of textures ([md2-animation.md](md2-animation.md)).
- The header's words at 0x08 (203), 0x0C, 0x10, 0x2C (near the file's
  size) and 0x6C, and its flags.
- The uses' third word, and the bits not in the table above.
- The textures' flags, and the groups'.
- The node types other than meshes and helpers, and what type 0x401's
  0x400 says.
- Why three models' meshes don't fill the header's box.
- Where the game finds the textures Reluva doesn't.
- What the headers alone are for: a model's size before it loads,
  perhaps *(guessed)*.
