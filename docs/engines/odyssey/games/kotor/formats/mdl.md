# Knights of the Old Republic: models (`.mdl`, `.mdx`)

> **Status:** partial · **Code:** none yet · **Checked on:** US 1.0, all 3,071 MDL files with their MDX (2,832 models and 239 copies): 117,924 nodes, 78,416 meshes, 5,779,118 faces, 7,137 animations · **Confidence:** confirmed unless marked

## Overview

A model is two resources of one name: the MDL, a tree of nodes with
their meshes, lights, emitters and animations, and the MDX, the meshes'
vertices as rows of floats. All are binary; the install has no text
models.

| Where | MDL | MDX |
|---|---|---|
| `models.bif` | 2,445 | 2,445 |
| `items.bif` | 305 | 305 |
| `player.bif` | 63 | 63 |
| `party.bif` | 19 | 19 |
| `rims/global.rim`, `globaldx.rim` | 168 | 180 |
| `rims/miniglobal.rim`, `miniglobaldx.rim` | 40 | 40 |
| `rims/chargen.rim`, `chargendx.rim` | 30 | 30 |
| `rims/mainmenu.rim`, `mainmenudx.rim` | 1 | 2 |

Every model in `rims/` is a byte-for-byte copy of one in a BIF, and so
is every MDX; the counts on this page are over all 3,071 files, copies
included. An MDL's MDX is in the same BIF, or for a RIM in the RIM of
the same name with `dx` added. The `dx` RIMs also hold 13 MDX with no
MDL beside them (`FXC_droid01`, `fxmuzzle`, `cgmain_light`...), each a
copy of one in a BIF.

Two published descriptions were leads: Torlack's notes on Neverwinter
Nights' binary models, and an anonymous write-up of KotOR's, "mdl info"
([Sources and checks](#sources-and-checks)). Their facts are on this
page only as far as the files bear them out; where a field's meaning
comes only from them, it says so.

## Layout

The MDL starts with a 12-byte file header. Every offset in the rest of
the file counts from the end of that header, byte 12; offsets in a
structure's table count from the structure's start.

An **array** is 12 bytes: the offset of its first entry, the number of
entries, and the number again. The two counts are equal in every array.

### The file header

| Offset | Size | Field |
|---|---|---|
| 0 | u32 | 0 |
| 4 | u32 | The MDL's size less these 12 bytes |
| 8 | u32 | The MDX's size: 0 in 538, whose MDX files are empty |

### The geometry header

80 bytes, at offset 0: the model's, and the same again at the start of
each animation.

| Offset | Size | Field |
|---|---|---|
| 0 | 2 x u32 | 0x413670 and 0x405520 in every model; 0x4134f0 and 0x43ece0 in every animation: addresses in `swkotor.exe`'s code *(inferred)* |
| 8 | 32 | Name, NULs after: the resref in all but `dor_lma022`, which says `DOR_LMA02` |
| 40 | u32 | Offset of the root node |
| 44 | u32 | Node count: see [Supermodels](#supermodels) |
| 48 | 2 x 12 | Two arrays, empty in all |
| 72 | u32 | 0 |
| 76 | u8 | Type: 2 in every model, 5 in every animation |
| 77 | 3 | Not zero in 2,364: leftovers |

Torlack found the two addresses to be routines in Neverwinter Nights'
program, which makes them unreliable for telling node types apart
*(published)*. Here, too, they're values inside `swkotor.exe`'s code
section; the mesh header has another pair, which do differ by kind of
mesh ([The mesh header](#the-mesh-header)).

### The model header

88 bytes, at offset 80.

| Offset | Size | Field |
|---|---|---|
| 0 | u8 | Classification: see the table after this one |
| 1 | u8 | 0 in 2,776; 2 in 81 (18 cut scenes' cameras, 26 cut scenes' characters, 6 doors, and others such as `upgitem_light`, `p_hk47` and `s_male02`); 4 in 214 (placeables such as `plc_backpack` and the bags) |
| 2 | u8 | 0 |
| 3 | u8 | 1 in 2,982; 0 in 89: 83 rooms (`m02ab_02l`...), `rep_soldier`, `skyboxbase` and four `stuntroom...`. Torlack has the fog flag here *(published)* |
| 4 | u32 | 0 |
| 8 | 12 | Array of offsets of the animations' geometry headers |
| 20 | u32 | 0 in 2,665; a large number, such as 0x11d5a738, in exactly the 406 whose node count takes in their supermodel's. Torlack has a pointer to the parent model here, always 0 in Neverwinter Nights *(published)* |
| 24 | 6 x f32 | Bounding box: least x, y, z, then greatest. -99,999 to 99,999 in `gidy_intlight`; in the other 3,070, (-5, -5, -1) to (5, 5, 10), Torlack's defaults for Neverwinter Nights *(published)* |
| 48 | f32 | Radius: 13,000 in `gidy_intlight`, 40 in 666, and 7, Torlack's default, in the other 2,404 *(published)* |
| 52 | f32 | 1.0 in 2,904, others from 0.278 to 1.6: the animation scale *(published)* |
| 56 | 32 | Supermodel's name, or `NULL` |

Torlack has the first four classifications for Neverwinter Nights:
effect, tile, character and door *(published)*. What has each here:

| Value | Models | What has it |
|---|---|---|
| 0 | 1,306 | Rooms (1,270 named `m...`), `stuntroom...`, planets, interface models |
| 1 | 561 | Effects: `v_...` (250), `fx...`, `w_laserfire...`, and 224 `m...` |
| 2 | 23 | `dor_ukn02`, `lmg_distort`, `m17ab_00f`, `m26ad_hd` and 19 `v_...` |
| 4 | 679 | Characters (`c_...`, `n_...`, cutscenes' `m..._char...`), heads, and items such as `gi_armor01` and `i_adrnaline_001` |
| 8 | 56 | Doors |
| 16 | 22 | Lightsabers: `w_dblsbr_001`... |
| 32 | 421 | Placeables (`plc_...` 240), weapons and items (`w_...` 90, `i_...` 50), robes |
| 64 | 3 | `c_brith`, `m03mg_camera`, `m45mg_camera` |

### The names header

28 bytes, at offset 168, after the model header.

| Offset | Size | Field |
|---|---|---|
| 0 | u32 | Offset of the root node in 2,935; in the other 136 the node named `neck_g` |
| 4 | u32 | 0 |
| 8 | u32 | The MDX's size again |
| 12 | u32 | 0 |
| 16 | 12 | Array of offsets of the node names, NUL-ended strings one after another |

The first name is the root's. A node's number is its index here
([Nodes](#nodes)). The names count equals the number of nodes in the
tree in 2,909 of the 3,071; the rest name more.

### Nodes

Each node starts with an 80-byte header:

| Offset | Size | Field |
|---|---|---|
| 0 | u16 | Flags: its kind ([Node kinds](#node-kinds)) |
| 2 | u16 | Supernode ([Supermodels](#supermodels)) |
| 4 | u16 | Number: its name's index in the names array |
| 6 | u16 | 0 |
| 8 | u32 | 0 |
| 12 | u32 | Offset of its parent, 0 for the root |
| 16 | 3 x f32 | Position |
| 28 | 4 x f32 | Orientation, w first |
| 44 | 12 | Array of offsets of its children |
| 56 | 12 | Array of its controllers, 16 bytes each ([Controllers](#controllers)) |
| 68 | 12 | Array of f32: the controllers' data |

- After the header come the headers of its kind, each in turn: mesh,
  then skin, dangly, AABB or saber; or light, emitter or reference.
- The root is a dummy named as the geometry header says, in all. Every
  parent offset is right, in all 117,924 nodes.
- Numbers are unique in a model and less than its names count. In 2,875
  models they're the order a walk of the tree meets the nodes, parent
  before children; in 196 (`i_mask_011`, `pfbcm`, `lplanet_01`...) the
  names come in another order.
- The header's position equals the node's position key, in all 114,868
  nodes with one. Its orientation (w, x, y, z) equals the orientation
  key's (x, y, z, w), to within 0.000003, in 114,739 of 114,868, and its
  negative, the same rotation, in the other 129.

### Node kinds

The flags, all but the lightsaber's, are Torlack's for Neverwinter
Nights *(published)*. Each kind here was checked by the headers that
follow it.

| Flags | Kind | Nodes | Models with one |
|---|---|---|---|
| 0x001 | Dummy: the header only | 22,455 | 3,071 |
| 0x003 | Light | 5,599 | 812 |
| 0x005 | Emitter | 9,442 | 666 |
| 0x011 | Reference | 2,012 | 204 |
| 0x021 | Mesh (trimesh) | 73,576 | 2,439 |
| 0x061 | Skin mesh | 1,033 | 364 |
| 0x121 | Dangly mesh | 2,641 | 121 |
| 0x221 | AABB mesh: a room's walkmesh | 1,102 | 1,102 |
| 0x821 | Lightsaber mesh | 64 | 22 |

No node is Torlack's animated mesh (0x0a1).

### Controllers

A controller is 16 bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | u32 | Type |
| 4 | i16 | -1 in every model's controller; in animations, 16 in every position controller and 28 in every orientation one, the node header's offsets of the two, and -1 in the rest |
| 6 | u16 | Rows: keys |
| 8 | u16 | Index of its first time in the node's floats |
| 10 | u16 | Index of its first value: the time's index + rows, in all |
| 12 | u8 | Columns: floats a row |
| 13 | 3 | Leftovers |

- In models, every controller has one row: a time of 0 and its values.
  In animations, 282,693 have more; their times rise, the first is 0 in
  267,587, and none passes the animation's length.
- Columns with 0x10 added mean three values to a column, a bezier key
  as Torlack has it *(published)*. Seen as type and columns: (8, 19),
  (284, 19), (380, 19), (392, 19), (100, 19).
- An orientation with 2 columns in an animation (104,082 controllers)
  has one value a key, not four: the 2 is a flag for a packed rotation
  *(inferred)*. Read as floats, 47,759 of them have values that are
  NaN.
- A packed rotation is a u32 holding x in its low 11 bits, y in the next
  11, and z in the top 10, each a whole number over its field's middle
  (1023, 1023 and 511) less 1, so -1 to about 1; w is what makes the
  quaternion's length 1 *(inferred)*. Of the 581,363 packed keys, all but
  6,524 leave room for w; those are a little past length 1 by the fields'
  rounding, and their w is taken as 0. Unpacked so, the animations turn
  the characters' limbs in Reluva's viewer as walking and running do,
  which the inference rests on as much as the counts.
- Counting so, a node's controllers use exactly its float array, in all
  117,924 model nodes and all 215,709 animation nodes with controllers.
  178 animation nodes have floats but no controllers, and 16,380 have
  neither.

The types, by the kind of node that has them in models, counted in
nodes:

| Type | Columns | On | Torlack's name for Neverwinter Nights *(published)* |
|---|---|---|---|
| 8 | 3 | Every kind; 19,399 of the dummies | Position |
| 20 | 4 | Every kind; 19,399 of the dummies | Orientation |
| 36 | 1 | Meshes (71,038 trimeshes), 85 dummies | Scale |
| 100 | 3 | Meshes (71,039 trimeshes) | Self-illumination colour |
| 132 | 1 | Meshes (71,038 trimeshes) | None; his alpha is 128 |
| 76 | 3 | All lights | Colour |
| 88 | 1 | All lights | Radius |
| 140 | 1 | 5,589 lights | Multiplier |
| 96 | 1 | 2 lights | Shadow radius |
| 100 | 1 | 2 lights | Vertical displacement |
| 80 to 192, every 4 | 1 | All emitters | The emitters' below |
| 196, 200, 216 to 240 and 252 to 272, every 4 | 1 | 4,564 to 4,644 emitters each | The emitters' below |
| 284 | 3 | 4,644 emitters | The emitters' below |
| 380, 392 | 3 | All emitters | The emitters' below |

A node can have a type more than once: 911 trimeshes have each of 36,
100 and 132 twice (895) or three times (16), making 71,965, 71,966 and
71,965 controllers; 3 dummies have 36 twice, and the 2 lights 96 twice.

Emitters have 49 types in all: position, orientation and 47 of their
own. The program names those 47 and one more, `detonate` (502), which
no model has *(seen, not traced)*. The names are the program's own: its reader of text models compares a
line's first word with each name, its `key` form and its `bezierkey`
form, and hands the type to the code that keeps the values
*(from the code)*. The address is where the first of the three is
compared.

| Type | Name | At |
|---|---|---|
| 80 | `alphaEnd` | `0x4664f7` |
| 84 | `alphaStart` | `0x466396` |
| 88 | `birthrate` | `0x465df7` |
| 92 | `bounce_co` | `0x467011` |
| 96 | `combinetime` | `0x4675b0` |
| 100 | `drag` | `0x46765c` |
| 104 | `fps` | `0x466e34` |
| 108 | `frameEnd` | `0x466a8d` |
| 112 | `frameStart` | `0x4669e1` |
| 116 | `grav` | `0x467708` |
| 120 | `lifeExp` | `0x466b39` |
| 124 | `mass` | `0x466be5` |
| 128 | `p2p_bezier2` | `0x467446` |
| 132 | `p2p_bezier3` | `0x4674fb` |
| 136 | `particleRot` | `0x466d46` |
| 140 | `randvel` | `0x465d42` |
| 144 | `sizeStart` | `0x4665a3` |
| 148 | `sizeEnd` | `0x46670d` |
| 152 | `sizeStart_y` | `0x4667c2` |
| 156 | `sizeEnd_y` | `0x46692c` |
| 160 | `spread` | `0x466c91` |
| 164 | `threshold` | `0x4677b4` |
| 168 | `velocity` | `0x465c8d` |
| 172 | `xsize` | `0x466ea7` |
| 176 | `ysize` | `0x466f5c` |
| 180 | `blurlength` | `0x465b23` |
| 184 | `lightningDelay` | `0x4670bd` |
| 188 | `lightningRadius` | `0x467172` |
| 192 | `lightningScale` | `0x467227` |
| 196 | `lightningSubDiv` | `0x4672dc` |
| 200 | `lightningZigzag` | `0x467391` |
| 216 | `alphaMid` | `0x466442` |
| 220 | `percentStart` | `0x466177` |
| 224 | `percentMid` | `0x46622c` |
| 228 | `percentEnd` | `0x4662e1` |
| 232 | `sizeMid` | `0x466658` |
| 236 | `sizeMid_y` | `0x466877` |
| 240 | `m_fRandomBirthRate` | `0x465ea3` |
| 252 | `targetsize` | `0x467869` |
| 256 | `numcontrolpts` | `0x46791e` |
| 260 | `controlptradius` | `0x4679d3` |
| 264 | `controlptdelay` | `0x467a88` |
| 268 | `tangentspread` | `0x467b3d` |
| 272 | `tangentlength` | `0x467bf2` |
| 284 | `colorMid` | `0x46600d` |
| 380 | `colorEnd` | `0x4660c2` |
| 392 | `colorStart` | `0x465f58` |
| 502 | `detonate` | `0x465bd8` |

Torlack's list for Neverwinter Nights gives the colours as three types
of one float each; here each colour is one type of three.

### The mesh header

332 bytes, after the node header, in every node with flag 0x20. "mdl
info" lays it out; what the files show:

| Offset | Size | Field |
|---|---|---|
| 0 | 2 x u32 | Code addresses, by kind: 0x405750 and 0x405760 in trimeshes, AABB meshes and sabers; 0x405710 and 0x405720 in skins; 0x405740 and 0x405730 in dangly meshes; addresses in `swkotor.exe`'s code *(inferred)* |
| 8 | 12 | Array of faces, 32 bytes each ([Faces](#faces)) |
| 20 | 6 x f32 | A bounding box: the vertices' own in 38,576 |
| 44 | f32 | Radius: the farthest vertex from the next field's point, in 78,325 of 78,401 |
| 48 | 3 x f32 | A centre: the vertices' mean, to within 0.001, in 32,436; the box's middle in only 7,388 |
| 60 | 3 x f32 | Diffuse colour *(published)* |
| 72 | 3 x f32 | Ambient colour *(published)* |
| 84 | u32 | 0 in 77,736; else 1 to 13, whole numbers |
| 88 | 32 | Texture: a TPC in 58,552; none (empty or `NULL`) in 19,640; a TGA in 5; missing from the install in 219 |
| 120 | 32 | Second texture, the lightmap: a TGA in 38,889; none in 36,861; a TPC in 309; missing in 2,357 |
| 152 | 24 | NULs |
| 176 | 12 | Array of one u32: the faces' vertex count, 3 x faces, in all |
| 188 | 12 | Array of one u32: offset of a u16 list of the faces' vertices, in order, in all |
| 200 | 12 | Array of one u32, unknown |
| 212 | 2 x i32 | -1, -1 in 78,401; leftovers in the 15 trimeshes with no vertices |
| 220 | u32 | 0 |
| 224 | u32 | 3 in 78,338; leftovers in the 64 sabers and 14 of the 15 trimeshes with no vertices |
| 228 | u32 | 0, or leftovers |
| 232 | u32 | 0; 1 in 214 |
| 236 | 16 | Unknown: not all zero in 63,394 |
| 252 | u32 | Bytes in an MDX row; -1 in 15 trimeshes with no vertices or faces |
| 256 | u32 | What a row holds ([The MDX](#the-mdx)) |
| 260 | 11 x i32 | Where each part starts in a row, -1 for none |
| 304 | u16 | Vertices |
| 306 | u16 | Texture coordinate sets: 2, 1 or 0; 1 in every saber, which has none |
| 308 | u8 | 1 when the second texture is named, in all 41,555; 1 in one other |
| 309 | 2 | 0 |
| 311 | u8 | 0 or 1: casts a shadow ("mdl info"'s 256 at 310) *(published)* |
| 312 | u8 | 0 |
| 313 | u8 | 0 or 1: drawn ("mdl info"'s 256 at 312) *(published)* |
| 314 | 10 | Not looked at |
| 324 | i32 | Offset of its first row in the MDX |
| 328 | u32 | Offset of its vertices in the MDL, 3 x f32 each: the MDX's positions, in all |

- 78,416 meshes; 78,337 have the three arrays at 176, 188 and 200 with
  one entry, and 79 have them empty.
- The bytes 308 to 313 come in six patterns: 1, 0, 0, 0, 0, 1 in 41,550;
  render only in 14,084; none in 10,786; shadow only in 8,335; both in
  3,655; the lightmap byte alone in 6.
- The faces come straight after the mesh header in 73,561 trimeshes;
  other kinds' own headers come first.

### Faces

32 bytes each, 5,779,118 in all:

| Offset | Size | Field |
|---|---|---|
| 0 | 3 x f32 | Normal: unit length, but for 768 that are zero |
| 12 | f32 | Distance: -(normal . first vertex), in 5,766,386 of the 5,778,350 with a normal |
| 16 | u32 | Material: in an AABB mesh a row of `surfacemat.2da` ([walkmeshes](bwm.md#surface-materials)); in other meshes 1 in 2,619,873, 0 in 46, other numbers in the rest |
| 20 | 3 x i16 | The face across each edge, or -1: in range in all but 564 |
| 26 | 3 x u16 | Its vertices, all less than the mesh's count |

### The MDX

Each mesh's rows start at its offset in the MDX, one row for each
vertex, each as long as the mesh header says. The flags say what's in a
row:

| Flag | Part | Bytes | Where in a row |
|---|---|---|---|
| 0x01 | Position | 12 | The first of the eleven offsets: 0 |
| 0x20 | Normal | 12 | The second: 12 |
| 0x02 | Texture coordinates | 8 | The fourth: 24 |
| 0x04 | Second texture coordinates | 8 | The fifth |
| 0x80 | Three vectors for bump mapping | 36 | The eighth *(inferred)* |

- The row's size is the sum of its parts in every trimesh, dangly mesh
  and AABB mesh; in a skin it's 32 more, for the weights and bones
  ([Skin meshes](#skin-meshes)); sabers' rows are 0 bytes.
- Flags seen: 0x27 in 37,012 meshes, 0x23 in 22,005, 0x21 in 14,392,
  0xa7 in 4,529, 0xa3 in 362, 0xa1 in 23, 0x25 in 14, 0 in the 64 sabers
  and the 15 trimeshes with no vertices.
- Every mesh with 0x80, 4,914, has a texture whose TXI has
  `bumpmaptexture`; only one other mesh's does, and three more have
  `bumpyshinytexture` alone.
- The third, sixth, seventh and last three offsets are -1 in all.
- After a trimesh's, dangly mesh's or AABB mesh's last row comes one
  more, starting with 10,000,000 three times; not after a skin's.
- The positions equal the MDL's vertices in all 78,337 meshes with them.

### Skin meshes

100 bytes, after the mesh header:

| Offset | Size | Field |
|---|---|---|
| 0 | 12 | NULs |
| 12 | u32 | Where the four weights start in a row: the row's size - 32 |
| 16 | u32 | Where the four bone slots start: the row's size - 16 |
| 20 | u32 | Offset of the bone map |
| 24 | u32 | Its length: the model's names count, in 1,032 of 1,033 |
| 28 | 3 x 12 | Three arrays, as long as the bone map, and in its order: each bone's bind rotation (four floats, w first), its bind move (three floats), and an unknown number of bytes an entry. Torlack's Neverwinter Nights skin has three arrays in this place: the bones' inverse rest rotations, as quaternions, their inverse rest positions, and "bone constant indices" *(published)* |
| 64 | 16 x u16 | For each slot, its node's place in the walk; leftovers past the slots in use |
| 96 | 4 | Leftovers |

- The bone map has a float for each node: its slot, a whole number, or
  -1 if it doesn't move this skin. The slots in use run 0 to n - 1.
  "mdl info" explains the map this way round *(published)*.
- The map counts the nodes in a depth-first walk of the tree, each node
  before its children, in the order the children's arrays list them;
  not by the nodes' numbers *(inferred)*. In P_BastilaBB, 8 of the
  torso's 16 bones are another node by number. With the walk, each
  slot's bind is the bone's rest place in the model undone, after the
  mesh's: the bind rotation is the bone's turn undone times the mesh's,
  and the move is the mesh's place less the bone's, turned back by the
  bone's turn. That holds in all 11,955 slots of the 1,033 skins, within
  0.001, a quaternion and its negative taken as the same. Skinned with
  it, Reluva's viewer draws the characters whole, at rest and walking;
  by node number, their legs fold into their bodies.
- The list at 64 gives the same: each slot's node, in all 1,033. 22 skins
  use more than 16 slots, past the list's end.
- In the MDX, each vertex has four weights and four slots, as floats.
  The weights add up to 1 and the slots are whole numbers less than the
  skin's slot count, in every skin; a slot is -1 exactly where its weight
  is 0.
- "mdl info" has 30 bytes for the list at 64 and 6 unknown after
  *(published)*. It's 32 and 4.

### Dangly meshes

28 bytes, after the mesh header, as "mdl info" has them, in all 2,641:

| Offset | Size | Field |
|---|---|---|
| 0 | 12 | Array of f32, one for each vertex: the constraints *(published)* |
| 12 | f32 | 0.1 in 2,454, the commonest: the displacement *(published)* |
| 16 | f32 | 0.5 in 2,467, the commonest: the tightness *(published)* |
| 20 | f32 | 0.3 in 2,449, the commonest: the period *(published)* |
| 24 | u32 | Offset of the data right after the constraints, in all |

The constraints run from 0 to 255: 0 somewhere in all but 4 meshes, and
180 at most in 2,444. 2,444 meshes have the commonest three settings
together *(seen, not traced)*. That 0 pins a vertex and 255 lets it
move furthest is how Neverwinter Nights' are painted *(published)*.

### AABB meshes

4 bytes after the mesh header: the offset of the root of a tree of
boxes, which starts right after them in all 1,102. Each box is 40 bytes:

| Offset | Size | Field |
|---|---|---|
| 0 | 6 x f32 | The box: least, then greatest |
| 24 | u32 | Offset of the left child; 0 in a leaf |
| 28 | u32 | Offset of the right child; 0 in a leaf |
| 32 | i32 | The leaf's face; -1 in an inner box |
| 36 | u32 | Inner boxes: 1, 2, 4, 8, 16 or 32; 0 in leaves. Torlack's "most significant plane", +x, +y, +z, -x, -y, -z, which he gives with question marks *(published)* |

The leaves hold every face once, in all but `m02af_01a` (110 leaves, 140
faces). 980 of the models with one have a [WOK](bwm.md) of their name,
with as many faces; the other 122 have none.

Every model has one AABB mesh at most.

### Lightsaber meshes

64 meshes, all with 176 vertices and rows of 0 bytes in the MDX. After
the mesh header come three offsets, then two numbers from 86 to 98,
then fields not yet mapped *(seen, not traced)*:

| Offset | Size | Field | Seen |
|---|---|---|---|
| 0 | u32 | Positions, 12 bytes a vertex | The same as the mesh's own, at 328, in all 64 |
| 4 | u32 | Texture coordinates, 8 bytes a vertex | 24 x 176 after the positions in all |
| 8 | u32 | Normals, 12 bytes a vertex | 12 x 176 after the positions; (0, -1, 0) in `w_lghtsbr_001` |
| 12 | 2 x u32 | Unknown | 86 to 98, the two within 9 of each other |

The vertices are 44 columns of 4, each column running up the blade:
its bottom, the hilt's end, near the tip, and the tip. In all 64 sabers
column 1 lies at one edge of the blade and column 23 at the other, and
every other column on the centre line; the centre's texture
coordinates are 0.5 across, the edges' 1 and 0 *(seen, not traced)*.
So the two halves, columns 0 to 21 and 22 to 43, each make the blade
from its centre out to one edge, and their other 20 columns are likely
where the game keeps its trail as it swings *(inferred)*. The 12 faces
in every saber use only vertices 0 to 33, as in the 34-vertex planes
beside it, so they don't draw the blade *(seen, not traced)*.

### Lights

92 bytes, after the node header, laid out as Torlack has Neverwinter
Nights' lights *(published)*. Each node's data starts at 92 or later.

| Offset | Size | Field | Seen |
|---|---|---|---|
| 0 | f32 | Flare radius | |
| 4 | 12 | Array, unknown | Empty in all |
| 16 | 4 x 12 | Arrays of the flares' sizes, positions, colour shifts and texture names | Equal counts; 61 lights have flares (1 to 6), with textures such as `fx_flare01` |
| 64 | u32 | Priority | 1 to 5; one other |
| 68 | u32 | Ambient only | 0 or 1 |
| 72 | u32 | Dynamic type | 0, 1 or 2 |
| 76 | u32 | Affects dynamic objects | 0 or 1 |
| 80 | u32 | Shadow | 0 or 1 |
| 84 | u32 | Generates a flare | 0 in all, the 61 with flares too |
| 88 | u32 | Fading | 0 or 1 |

In the rooms of the Endar Spire's first area, `end_m01aa`, every light's
dynamic type is 1 or 2 and none affects dynamic objects; their
priorities run 1 to 5 *(seen, not traced)*. The lights' colour, radius
and multiplier are their controllers 76, 88 and 140.

### Emitters

The emitter's header ends at 224 in all 9,442: its first array's data
starts there *(inferred)*. Mapped so far, with Torlack's names for the
fields at 20 to 96 *(published)*.

| Offset | Size | Field | Seen |
|---|---|---|---|
| 20 | 3 x u32 | X grid, y grid and space type, 8 bytes later than in Torlack's | (4, 4, 0), (16, 16, 0), (16, 8, 0)... |
| 32 | 32 | Update | `single` 6,539, `fountain` 2,171, `explosion` 655, `lightning` 77 |
| 64 | 32 | Render | `billboard_to_local_z` 5,099, `normal` 3,227, `billboard_to_world_z` 459, `motion_blur` 440, `linked` 144, `aligned_to_particle_dir` 50, `aligned_to_world_z` 23 |
| 96 | 32 | Blend | `normal` 7,934, `lighten` 1,485, `punch-through` 19, `punchthrough` 4 |
| 128 | 32 | Texture | `fx_crowdtorso01`, `lka_bird02`, `fx_smoke`... |
| 160 | 32 | A model's name in 251 emitters of 71 models, 46 names (`plc_junkspeed03`, `fx_part_04`): Torlack's chunk *(inferred)* | |
| 187 | | `null` in 4,643 | |

The files write each of these strings one way, with capitals
(`Billboard_to_Local_Z`, `Punch-Through`); they're given here in lower
case.

### References

36 bytes, after the node header: a model's name in 32 bytes, a model in
the install in all 2,012, then a u32, 0 in 1,947 and 1 in 65: Torlack's
"reattachable" *(published)*.

### Animations

7,137 animations, in 1,208 models; 1,863 have none. `mgf_hud01` has the
most, 372, then `s_male02` and its two copies 166.
1,032 names, the commonest `impact` (236), `animloop1` (196) and
`default` (190).

Each is a geometry header (type 5), then 56 bytes:

| Offset | Size | Field |
|---|---|---|
| 80 | f32 | 0 in 977; the animation's length in seconds *(inferred)* |
| 84 | f32 | 0.25 in 3,641, 0 in 2,808: the transition time *(published)* |
| 88 | 32 | The name of one of the model's nodes: the model's own in 7,071 |
| 120 | 12 | Array of events, 36 bytes each |
| 132 | u32 | 0 |

- An event is a time (f32) and a name (32 bytes); 3,884 events, every
  time within its animation's length. 21 names: `snd_footstep` (1,228),
  `detonate` (1,050), `swingshort` (290), `hit` (286), `contact` (267),
  `swinglong` (222), `hitparry` (170), `clash` (122), `snd_hitground`
  (76), `swingtwirl` (55), `draw_weapon` (42), `door` (22),
  `manaandoor01_16` (14), `hitdamage` (11), `omenevent01` (9),
  `manaandoor01_03` (5), `fire0` (4), `cast` (4), `manaandoor01_17` (3),
  `manaandoor01_18` (3), `omenevent02` (1).
- An animation's nodes, 232,267, are all dummies holding only
  controllers. Their numbers are all less than the model's names count:
  a node is matched to the model's by number *(inferred)*. A
  supermodel's animation numbers the supermodel's nodes, whose numbers
  differ from the model's, so the viewer matches them by name.
- A position key is an offset from the node's place in the model, not a
  place of its own *(inferred)*. Of the 84,411 position controllers on
  animation nodes whose model node lies at least 0.05 from its parent,
  the first key of 79,050 is within a fifth of that distance from
  nothing, and only 2,439 are nearer the node's place than nothing.
  Taken as places, Reluva's viewer draws a character sunk and folded in
  the animations tried; added, standing. An orientation key replaces
  the node's turn *(inferred)*, as Reluva's viewer draws them whole so.
- The geometry header's node count equals the model's in 3,906, the
  model's names count in 3,193, and neither in 38. It's the animation's
  own tree's size in only 1,088.
- Of the 977 with length 0, 968 have no events and keys of one row.

### Supermodels

A model can name a supermodel, whose animations it uses *(inferred)*.
413 do, with 46 names as written and 45 ignoring case (`s_female02` 178
times, `s_female03` 124, `s_male02` 25). 410 are in the install; `CSpar2`
(named by `h_m_hi01`) and `S_Male02H` (`n_djedi_h`, `p_carthbbh`) aren't.
Supermodels have supermodels in turn, up to seven deep.

- **The node count.** In the 2,658 models without a supermodel, it's
  the tree's size. In 406 of the 410 with one, it's the tree's size plus
  the supermodel's count plus one, Torlack's rule for Neverwinter Nights
  *(published)*. The other 4 (`m01aa_c04_char01`...) and the 3 whose
  supermodel is missing count their own tree.
- **The supernode.** It's the node's own number in every model without a
  supermodel. With one, a node whose name is in the last model of the
  chain, the one with no supermodel, has that node's number in 19,128 of
  20,935; nodes it lacks have numbers from that model's node count up in
  2,366 of 2,804, and their own number in 438, the root among them.
  Torlack's Neverwinter Nights takes the supermodel's number, or -1
  *(published)*. Here, -1 never occurs.

## In Reluva

`formats/mdl.h` reads the binary MDL and its MDX: the tree breadth first,
each node's controllers with packed rotations unpacked to x, y, z, w,
every kind's header on this page, the skins' slots turned from walk
places into nodes with each slot's bind, and the animations' trees and
events. It checks every offset and array inside the file and every
face's vertices, and gives the reason when one is past them. ASCII
models aren't read: none ships.

The data viewer's 3D pages and the game (`render/scene.h`) pose a model by an
animation of its own or of its supermodels, nearest first, matching
nodes by name, with keys taken linearly between rows and rotations the
shorter way round. A bezier key's first three values are taken as its
point *(guessed)*. A mesh the model marks to be drawn but with neither a
texture nor a lightmap isn't drawn (1,009 of them, most a face's bones
and blockers such as the grounds round Dantooine's rooms) *(guessed)*.

## Sources and checks

- **Where the facts come from:** the files, with two published
  descriptions as leads *(published)*:
  - Torlack's notes on Neverwinter Nights' binary models (`binmdl.html`):
    arrays, the node flags, the controller structure and the names of
    controller types, the light, emitter, reference and AABB layouts,
    the model header's classification, fog flag, parent model pointer,
    defaults and animation scale, the skin's three arrays, and the
    node-count rule.
  - "mdl info" (`kotor_mdl.html`), a write-up of KotOR's models whose
    author isn't given: the geometry, model, names, animation, node,
    mesh, skin and dangly headers and the controller data. Each of its
    offsets was checked on every file; it's wrong on the skin's list at
    64 (32 bytes, not 30), the -1s it gives at 276 to 303 of the mesh
    header (not where there's a second set of coordinates or bump-map
    vectors), the "always 0" at 232 (1 in 214), the "always 3" at 224
    (leftovers in 78), the float at 84 (an integer), and the animation's
    model name at 88 (a node's name, the model's in 7,071 of 7,137).
- **How it was checked:** a throwaway reader over all 3,071 MDL files and
  their MDX: every header field on this page, the whole node tree with every
  parent offset, every controller against its node's floats, every face
  and its vertex list, every mesh's MDX rows against its MDL vertices,
  the skins' weights and slots, the AABB trees, and the supermodel chains;
  textures' names were looked up among the install's TPC and TGA files,
  and `swkotor.exe`'s sections were read to place the addresses.

## Open questions

- The **supernode** where the rule fails (1,807 named nodes, 438
  others), and what the game uses it for.
- The **packed orientation**'s layout is inferred from the files and the
  pictures; how the game rounds w past length 1 isn't traced.
- How the game **blends** an animation's keys: bezier keys' handles, and
  the transition time between animations.
- Fields not mapped: the mesh header's array at 200, the 16 bytes at
  236, the number at 84, and 314 to 323; the skin's third array at 28;
  the saber's arrays and numbers; most of the emitter's 224 bytes and
  its controllers' meanings; controller 132.
- The model header's byte 1 (0, 2 or 4) and the classification 64.
- Faces' material numbers outside AABB meshes.
- What the 136 models whose names header points at `neck_g` (heads and
  bodies such as `ad_saul` and `comm_a_f`) do with it.
- Where the 1,863 models without animations get theirs: a supermodel, or
  none needed.
