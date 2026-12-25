# Knights of the Old Republic: unconfirmed items

What Reluva does that hasn't been checked against the running original.
Reluva does nothing with the game yet, so these are what its pages take
for granted that the engine will rest on. The original hasn't been run,
so nothing has been seen running. Each page's Open questions hold the
rest.

## Read from the code, not seen running

- **The headers the program checks:** `KEY ` and `V1  ` in 24 bytes of
  `chitin.key`, `BIFF` and `V1  ` in 20 of a BIF
  ([key.md](formats/key.md)); `ERF `, `HAK ` or `MOD ` with `V1.0` in
  160 bytes, by the kind of archive opened, and no `SAV `
  ([erf.md](formats/erf.md)); `TLK ` ([tlk.md](formats/tlk.md)); `2DA `
  with `V2.b` or `V2.0` ([2da.md](formats/2da.md)); `LTR ` and `V1.0`
  ([ltr.md](formats/ltr.md)). Reluva's readers will take the same. A
  trace of each reader would settle what it does with the rest.
- **The type table:** 86 type numbers with their extensions, filled by
  the code ([resources.md](formats/resources.md#type-numbers)).
- **Settings the shipped `swkotor.ini` lacks:** `RefreshRate`,
  `AllowWindowedMode` and `Disable Vertex Buffer Objects` are among the
  program's key names ([files.md](formats/files.md#the-ini-files)). What
  each does, and its default, needs a trace.
- **The extension tests:** the 28 names tested in turn each set one bit
  of a mask
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#opengls-extensions)).
  What reads the mask, and which drawing path it picks, needs a trace.

## Seen running, not traced in the code

None yet.

## Inferred

- **The program is under SecuROM**, from its sections, the troubleshooting
  guide and the names of the modules inside it
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-protections-sections)).
  So it isn't hosted.
- **Resources' names are matched with case ignored**: every capitalised
  name in `rims/` has a lower-case namesake of its type in the key
  ([resources.md](formats/resources.md#resrefs)). Replacing a resource
  with a capitalised one in `Override/` would settle it.
- **A voice is found by its name:** its folders in `streamwaves/` are the
  name's characters 2 to 6 and 7 to 12, by the files and one string in
  the program ([resources.md](formats/resources.md#where-loose-resources-lie),
  [sounds.md](formats/sounds.md#the-voices-names)).
- **Texture Quality picks a row of `texpacks.2da`**, and so the world
  pack ([tpc.md](formats/tpc.md#the-three-world-packs)). Changing it in
  the original and watching which pack it opens would settle it.
- **Raw textures are R, G, B (and A), with rows from the bottom up**, by
  the fill textures' values and how a portrait and a font come out
  ([tpc.md](formats/tpc.md#pixel-formats)). A screenshot of the original
  would settle it.
- **GFF's type 16 is a rotation**, as a quaternion: all 1,137 have unit
  length ([gff.md](formats/gff.md#the-field-types)). **A creature's
  equipped items' struct types are their slots**, single bits
  ([gff.md](formats/gff.md#the-structs)).
- **Text bytes over 127 are Windows-1252**, in structures and script
  sources ([gff.md](formats/gff.md#the-field-types),
  [ncs.md](formats/ncs.md#the-sources)). The English string table has
  none to show it.
- **The program goes by routines' numbers alone**: it has only 30 of
  their names as text, and no `nwscript`, so Reluva needs a table of its
  own. Torlack has a routine's number as its place in `nwscript.nss`,
  from 0, and the file's 772 numbered comments and the shipped sources
  bear it out ([ncs.md](formats/ncs.md#calls-to-the-engine)).
- **Ten scripts call routines five below their sources'**: compiled
  against an older list, so the original calls whatever the number now
  names, and Reluva has to do the same
  ([ncs.md](formats/ncs.md#the-sources)). Playing past one of them, such
  as `k_act_bastadd`, would settle it.
- **Script object constant 0 is `OBJECT_SELF`**, from the 73 scripts
  whose sources name only it ([ncs.md](formats/ncs.md#the-constants)).
- **Lip-sync times are seconds**: a line's length matches its voice's at
  48 kbit/s. **A key's shape is numbered as `visemes.2da`'s
  `visemeid`**, 0 to 15. **The lip-sync is
  loaded from `localization.mod` and the module's `_loc.mod`**, by two
  strings in the program ([lip.md](formats/lip.md)).
- **A sound set's slot plays its string's sound**, and **a creature's
  `SoundSetFile` is a row of `soundset.2da`**, 65535 for none
  ([ssf.md](formats/ssf.md)).
- **Letter tables give the odds of the next letter**, a row each for a
  name's start, middle and end; `humanf`, `humanm` and `humanl` are
  women's and men's first names and last names
  ([ltr.md](formats/ltr.md)).
- **Models:** animation nodes are matched to the model's by number,
  animation lengths are seconds, a model uses its supermodel's
  animations, and MDX flag 0x80 is three bump-map vectors
  ([mdl.md](formats/mdl.md#animations),
  [supermodels](formats/mdl.md#supermodels),
  [the MDX](formats/mdl.md#the-mdx)).
- **An area's walkmesh is in the area's coordinates**, its room's AABB
  mesh moved by the fifth point and the room's place in the layout, and
  **an edge's number is the layout room it leads to**
  ([bwm.md](formats/bwm.md)).
- **A door hook is where a door goes**, the room's door node moved to
  where the room is ([lyt.md](formats/lyt.md)).
- **A room's VIS list is the rooms to draw from it**
  ([vis.md](formats/vis.md)).
- **`movies.2da` is the list of films to watch again**, by its columns
  ([movies.md](formats/movies.md)).
- **A MOD's description holds leftovers**, so Reluva can ignore it;
  whether the program reads it is open
  ([erf.md](formats/erf.md#the-description)).
- **What the game writes:** saves in `saves`, each named by a number and
  a name, its logs and screenshots, and `swkotor.ini` itself, by its
  strings and its `[Alias]` section
  ([files.md](formats/files.md#what-the-game-writes)). A save made by
  the original would settle the saves.

## Guessed

- **The game in progress is kept in `currentgame`, `tempclient` and
  `temp`** ([files.md](formats/files.md#what-the-game-writes)).
- **Script object constant 1 is `OBJECT_INVALID`**
  ([ncs.md](formats/ncs.md#the-constants)).
- **A TXI's `fps` is frames a second**, and **a texture reflects the cube
  map its `envmaptexture` names** ([txi.md](formats/txi.md)).
- **A sound set's runs of three slots are three takes of one call**
  ([ssf.md](formats/ssf.md)).
- **The first two of a placeable's or door's five points are where a
  creature stands to use it**, and a door's three walkmeshes are closed
  and open each way ([bwm.md](formats/bwm.md#the-five-points)).
- **A layout's tracks and obstacles are the minigames' pieces**
  ([lyt.md](formats/lyt.md)).
- **The letter tables' 28 letters are a to z and two marks**
  ([ltr.md](formats/ltr.md)).

## Settled

None yet.
