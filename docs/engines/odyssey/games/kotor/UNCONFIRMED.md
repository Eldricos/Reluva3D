# Knights of the Old Republic: unconfirmed items

What Reluva does that hasn't been checked against the running original.
Reluva reads the game's archives, tables, strings and GFF structures,
and finds a resource in the program's order; these are what it takes
from the program's code or the files, and what its pages take for
granted that the engine will rest on. The original hasn't been run, so
nothing has been seen running. Each page's Open questions hold the
rest.

## Read from the code, not seen running

- **The headers the program checks:** `KEY ` and `V1  ` in 24 bytes of
  `chitin.key`, `BIFF` and `V1  ` in 20 of a BIF
  ([key.md](formats/key.md)); `ERF `, `HAK ` or `MOD ` with `V1.0` in
  160 bytes, by the kind of archive opened, and no `SAV `
  ([erf.md](formats/erf.md)); `TLK ` ([tlk.md](formats/tlk.md)); `2DA `
  with `V2.b` or `V2.0` ([2da.md](formats/2da.md)); `LTR ` and `V1.0`
  ([ltr.md](formats/ltr.md)). Reluva's key, BIF, ERF, 2DA and
  string-table readers take the same, but for the few
  [KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#by-choice) lists; letter
  tables aren't read yet. A trace of each reader would settle what it
  does with the rest.
- **The type table:** 86 type numbers with their extensions, filled by
  the code and read out of it whole, an extension looked up with A to Z
  folded ([resources.md](formats/resources.md#the-programs-table)).
- **How an archive's resource is found:** a key's ids kept to 30 bits,
  the BIF from bits 20 to 29 and the index from bits 0 to 13
  ([key.md](formats/key.md#the-resource-table)); every BIF's table read
  as the key loads, a resource then found by its index alone
  ([key.md](formats/key.md#a-bifs-resource-table)); an ERF's resource by
  its id's low 14 bits ([erf.md](formats/erf.md#the-key-list)).
- **How a table is read and looked up:** a label ends at a tab or a NUL,
  the binary form's first line checked for `DEFAULT` too, its strings'
  size unread; the byte after the labels counted passed over whatever it
  is, so a line end there ends the list as its NUL would; columns and
  rows found by label with case ignored, a row or column the table lacks
  giving the default
  ([2da.md](formats/2da.md#behaviour),
  [the column labels](formats/2da.md#the-column-labels)). The text form
  is read as the program's loader reads it, but only unit tests have
  tried it: the game has no table in it
  ([2da.md](formats/2da.md#the-text-form)).
- **How a string is fetched:** by the reference's low 24 bits, `0xFFFFFFFF`
  empty and found, an entry flagged `0x8000` passed over, up to seven
  tables tried in turn with a feminine one beside each
  ([tlk.md](formats/tlk.md#behaviour)). Reluva's `TalkTable` does the
  part for one table.
- **The order of search:** folders, then ERF-kind archives of flag 1,
  RIMs, ERF-kind archives of flag 2 and keys, the last added of each
  first. A module adds its lip-sync, its `_a`, `_adx` and `_s` RIMs or
  its MOD, and its own RIM. Override isn't the first folder asked
  ([resources.md](formats/resources.md#the-order-of-search)). Watching
  which file the original opens for a resource in two places would
  settle it.
- **A container added again** is emptied and loaded in place, keeping
  its place, and the add succeeds even if that fails; **an archive of no
  resources isn't taken**, nor a key of no BIF and no resource, so nine
  modules' lip-sync MODs are never asked
  ([resources.md](formats/resources.md#archives)).
- **A module loaded again is taken out and added again**: the game
  deletes the loaded module's object, whose destructor takes its archives
  out, before it makes the new one, whose constructor adds them, so
  they're at the heads of their kinds again
  ([resources.md](formats/resources.md#a-modules-resources)).
- **Names are matched with case ignored**, a resref cut to 16 characters
  and the type's number exact
  ([resources.md](formats/resources.md#matching)). That the fold is to
  lower case is inferred: it's in the runtime's encrypted pages.
- **The ini is read by the program's own reader**, section and key with
  their case kept and only the first section of a name searched; an alias
  set to nothing isn't stored, and an alias is found by its start
  ([files.md](formats/files.md#the-ini-files),
  [resources.md](formats/resources.md#aliases)).
- **Texture Quality picks a row of `texpacks.2da`**, and so the world
  pack: none, or 4 and over, take row 0; under 4, its low byte is the
  row, and a row past the end adds no pack; a change later puts the new
  world pack first among flag 2's archives
  ([resources.md](formats/resources.md#texture-packs)). Changing it in
  the original and watching which pack it opens would settle it.
- **A voice is found by its name**, its folders in `streamwaves/` the
  name's characters 2 to 6 and 7 to 12, and the streams and films are
  opened by their paths, not through the order of search
  ([resources.md](formats/resources.md#opened-by-path),
  [sounds.md](formats/sounds.md#the-voices-names)).
- **Settings the shipped `swkotor.ini` lacks:** `RefreshRate`,
  `AllowWindowedMode` and `Disable Vertex Buffer Objects` are among the
  program's key names ([files.md](formats/files.md#the-ini-files)). What
  each does, and its default, needs a trace.
- **The extension tests:** the 28 names tested in turn each set one bit
  of a mask
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#opengls-extensions)).
  What reads the mask, and which drawing path it picks, needs a trace.

- **The class buttons' classes:** by their descriptions, the program's
  class bytes being filled in as it runs
  ([chargen.md](systems/chargen.md#the-screens)).
- **The options' screens:** which option each switch, slider and choice
  sets, by its label ([options.md](systems/options.md#the-screens)).
- **Enable Tooltips' default:** 1, which the program's defaults don't
  set ([options.md](systems/options.md#the-options-and-the-ini)).
- **The controls:** a key code as `bindablekeys.2da`'s row and 6, and
  what some of `keymap.2da`'s columns mean ([controls.md](systems/controls.md)).
- **The start:** the window's size from the ini, the logos' films and
  their order, the main menu's model, animation, camera hook and field
  of view, and its music's two choices ([menus.md](systems/menus.md)).
- **Menus:** the main menu's layout by the window's width, a panel's
  placement in a bigger window, and a text's defaults (alignment 9,
  white) ([gui.md](formats/gui.md#behaviour)).

## Seen running, not traced in the code

- **A reflection is mixed in by one minus the texture's alpha:** in
  screenshots of the original, the Endar Spire's bunk-room floor shows
  none of the patches that the alpha would give, and a Sith soldier's
  armour is as black as the mix makes it, not silver as added
  ([drawing.md](systems/drawing.md#a-reflections-share)).
- **Creatures cast shadows that keep `ShadowOpacity` of 255** of the
  floor under them, the player and Trask in screenshots of the Steam
  release; one US 1.0 install drew none
  ([drawing.md](systems/drawing.md#in-reluva)).
- **A door is lit nearly to white by the rooms' lights**, though none of
  them is marked as affecting dynamic objects
  ([drawing.md](systems/drawing.md#what-lights-a-door)).

## Inferred

- **A text's `ALIGNMENT`** as 1, 2, 4 left, centre, right and 8, 16, 32
  top, middle, bottom; a control drawn in its `HILIGHT` under the
  pointer, its `SELECTED` when on ([gui.md](formats/gui.md)).
- **`OBJECT_INVALID` is 0x7f000000**, what an object read with no
  `ObjectId` gets ([scripts.md](systems/scripts.md#in-reluva)); and **a
  GIT's tag, conversation, links and scripts go over its blueprint's**
  ([objects.md](systems/objects.md#in-reluva)).

- **`SAVEBP` sets BP to the top of the globals and pushes the old one**,
  and a routine fills in the trailing arguments a call leaves out; a held
  script's stack pointers count elements
  ([scripts.md](systems/scripts.md#the-stack)).

- **A skin's bone map counts a depth-first walk of the tree**, and its
  arrays at 28 are each bone's bind: so in all 11,955 slots
  ([mdl.md](formats/mdl.md#skin-meshes)).
- **A packed rotation's layout**, 11, 11 and 10 bits over their middles,
  and **an animation's position keys are offsets** from the node's
  place ([mdl.md](formats/mdl.md#controllers),
  [animations](formats/mdl.md#animations)); both make the characters
  walk as they should, but neither was traced in the program.
- **Other releases' files:** the 1.03 patch, the digital releases and
  other languages' are taken to keep `swkotor.exe`, `chitin.key` and
  `dialog.tlk` in the folder's root, as detection looks for them there,
  and their CDs' cabinet to hold the game in the group with the program
  and the key, as the import finds it
  ([README.md](README.md#releases)). No copy of any was checked.

- **The program is under SecuROM**, from its sections, the troubleshooting
  guide and the names of the modules inside it
  ([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-protections-sections)).
  So it isn't hosted.
- **The module's file is copied into `currentgame/`** before it's
  loaded, by the copy's arguments; that the call is a file copy is
  inferred ([resources.md](formats/resources.md#a-modules-resources)).
- **A folder is listed only at its top**: the listing goes through a
  slot the protection fills (0x5e5a3d), taken for a find-first call, so
  attribute 0x10 is a folder's; Reluva's `GameFolder` lists no subfolder
  ([resources.md](formats/resources.md#folders)).
- **`miniglobal.rim`, `subglobal.rim`, `legal.rim` and the `dx` twins
  are never read**, nor `lips/` but for `localization.mod` and the
  modules' `_loc.mod`: the program names only `global`, `mainmenu` and
  `chargen` ([resources.md](formats/resources.md#a-modules-resources)).
- **A module's load is asked for by a message that reaches the object's
  maker**: 0x4b8fa0 sends it through 0x56c570, and 0x4ba9b8 handles a
  record with its fields; the way between them wasn't traced
  ([resources.md](formats/resources.md#a-modules-resources)).
- **Texture Quality is read as C's `atoi` reads a number**: the
  conversion is in the runtime's encrypted pages
  ([resources.md](formats/resources.md#texture-packs)).
- **A film named with a `.` is opened by that path from the game's
  folder**: the test for the `.` is in the runtime's encrypted pages
  (0x6f5e20), read as `strchr`, and the path is from the working folder
  ([resources.md](formats/resources.md#opened-by-path)).
- **The ini is read in text mode, as Microsoft documents it**: a CRLF
  read as LF and a CTRL+Z the file's end. The game's runtime, Visual C++'s
  of 2002, is taken to do as the documentation says, with `_fmode` left
  as it is ([files.md](formats/files.md#the-ini-files)).
- **The ini is opened, read and gone back over by the runtime's
  `fopen`, `fgets` and `fseek`**: the calls are in its encrypted pages
  (0x6f55dd, 0x6f6ca9, 0x6f6359), read by their arguments; so a line is
  read to 511 characters, and going back over a CRLF line lands on the
  line itself ([files.md](formats/files.md#the-ini-files)).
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
  `visemeid`**, 0 to 15 ([lip.md](formats/lip.md)).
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
- **A save is a MOD archive**: the reader that opens a `sav` wants `MOD `
  ([erf.md](formats/erf.md#overview)). A save made by the original would
  settle it.
- **The Endar Spire's four beds are the player's sizes**, by class and
  gender, and a portrait's `sex` is the scripts' gender
  ([conversations.md](systems/conversations.md#the-endar-spires-opening)).
- **`SoundExists` was added to the conversations after the rest**:
  numbered after every other field, though last in each struct
  ([gff.md](formats/gff.md#the-order-of-the-records)).
- **What the game writes:** saves in `saves`, each named by a number and
  a name, its logs and screenshots, and `swkotor.ini` itself, by its
  strings and its `[Alias]` section
  ([files.md](formats/files.md#what-the-game-writes)). A save made by
  the original would settle the saves.
- **Bumpy-shiny textures reflect their cube map off the normal map's
  normal**, by the form the program's bumpy-shiny vertex program gives
  its texture coordinates; the ARB vertex programs do the NV ones' work;
  the fragment program remaps the frame's colours; the bumped-out program
  draws a shell over a mesh ([drawing.md](systems/drawing.md#the-gpu-programs)).

## Guessed

- **The loading screen's picture:** drawn over the whole panel, the
  layout naming none; a new game's first hint a gameplay one
  ([loading.md](systems/loading.md#the-picture)).
- **The tutorial windows' icon, and the feat step's flag:** the
  icon's box, and the bit the feat step's window waits on taken as set
  ([tutorials.md](systems/tutorials.md#in-reluva)).
- **Random Name's first and last names:** what the name screen asks
  for ([names.md](systems/names.md#in-reluva)).
- **A new character's feats:** one chosen, from `featgain.2da`'s level
  1; the feat screen's order and look
  ([chargen.md](systems/chargen.md#feats)).
- **Character creation's look and steps:** the screens on black, the
  order the steps can be taken in, the name's limits, the summary's
  vitality and defence, and which of an ability's or skill's buttons
  show it when hovered ([chargen.md](systems/chargen.md#in-reluva)).
- **A new character's skill points and ranks:** the points, a rank's
  cost and the most ranks, worked out in the encrypted pages
  ([chargen.md](systems/chargen.md#skills)).
- **`fnt_d16x16` drawn in `dialogfont16x16`:** its TXI doesn't fit its
  picture ([gui.md](formats/gui.md#in-reluva)).
- **The Key Mapping screen:** which keys it refuses, its box's texts,
  Escape ([controls.md](systems/controls.md#the-key-mapping-screen)).
- **The Options menu's look and feel:** its screens centred over the
  main menu's 3D view, a switch's box, a slider's thumb, Escape, and
  when the options are written; the Screen Resolution window over the
  Graphics screen, and its size taking effect at the next start; the
  Advanced screens' choices' limits and Escape as their Cancel
  ([options.md](systems/options.md#in-reluva)).
- **Key codes 0 to 5** as the mouse's buttons
  ([controls.md](systems/controls.md#key-codes)).
- **The main menu's look and feel:** its layout stretched to the window,
  the controls left out, a button's highlight, a logo skipped by a key
  or a click ([menus.md](systems/menus.md#in-reluva)).
- **How a menu's border and text are drawn:** a fill stretched within
  the edges, edges and corners turned to face out, text wrapped at
  spaces, pictures sampled bilinearly ([gui.md](formats/gui.md#in-reluva)).
- **How a module starts, and what runs after:** the order of its
  start-up scripts, events and held code run after the script giving
  them, an action not written taking a tick; and what the routines give
  where `nwscript.nss`'s comments say nothing
  ([routines.md](systems/routines.md)).

- **How the script machine meets the unusual:** an int passed where an object is declared and the other way,
  an argument left out with no default, shifts and the lowest number
  divided by -1, and its limit of instructions; and what Reluva writes
  for held code's `Code`, `InstructionPtr`, `StackSize` and `TotalSize`
  ([scripts.md](systems/scripts.md#in-reluva)).

- **Where the ini reader lands after going back over an LF line**, a
  line with a NUL or a 511-byte piece: Reluva seeks in the file's own
  bytes, but Microsoft promises a text-mode seek only by 0 or to a place
  `ftell` gave ([files.md](formats/files.md#the-ini-files)).
- **A Texture Quality too big for a number wraps round**, as Reluva reads
  it ([resources.md](formats/resources.md#texture-packs)).
- **How Reluva writes what no GFF of the game has:** a negative CHAR or
  SHORT as its own bytes with zeros above them, and a struct with no
  fields with `0xffffffff` for its field
  ([gff.md](formats/gff.md#in-reluva)). The order the program itself
  lays its GFFs out in, as in its saves, is open too.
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
- **The data viewer's choices:** of a TXI keyword written twice the last
  ([txi.md](formats/txi.md#in-reluva)); `envmaptexture` and
  `bumpyshinytexture` making a texture's alpha its reflection's share,
  and `blending additive` additive; a bezier key's first three values its point, and a
  mesh with no texture or lightmap not drawn
  ([mdl.md](formats/mdl.md#in-reluva)); a creature's body, head and
  facing ([PLAN.md](PLAN.md#decisions)).
- **How a reflection is drawn:** added by one minus its alpha over a
  blended texture, the cube map's directions the world's, a normal map's
  green along the game's v; the viewer's M key shows the other ways to
  compare with pictures of the original
  ([drawing.md](systems/drawing.md#in-reluva)).
- **How a door, placeable or creature is lit:** the area's
  `DynAmbientColor`, red in the low byte, and the four room lights that
  light it most, hardly fading inside their radius
  ([drawing.md](systems/drawing.md#in-reluva)).
- **The shadows:** that only creatures cast, all of them, from
  their strongest light with the shadow flag, to a plane under their
  feet, and that every creature casts
  ([drawing.md](systems/drawing.md#in-reluva)).
- **The saber blades:** that their other columns are the trail, and
  that the file's faces aren't drawn
  ([mdl.md](formats/mdl.md#lightsaber-meshes)).
- **The emitters:** how their controllers move, size and draw the
  particles, but for the controllers' names
  ([drawing.md](systems/drawing.md#in-reluva)).
- **The water:** a height map's normals by its slopes times
  `bumpmapscaling`, a sheet's frames left to right then down, and
  `wateralpha` how opaque the water is
  ([drawing.md](systems/drawing.md#in-reluva)).
- **The grass:** where it grows, how much, which way and how lit
  ([drawing.md](systems/drawing.md#in-reluva)).
- **The fog:** the ARE's `MoonFog` fields at night, by the depth along
  the view rather than the distance, and past the rooms cleared to its
  colour ([drawing.md](systems/drawing.md#in-reluva)).
- **The creatures:** the model's own textures where neither of a
  creature's is found; the player in the body's first variation as the
  Endar Spire starts ([creatures.md](systems/creatures.md#in-reluva)).
- **Moving:** the player running along the camera's way at the
  `PLAYER` row's rate, turned at once, kept on the walkmesh by the face
  nearest their height, stopped by doors' and placeables' walkmeshes
  as a point ([moving.md](systems/moving.md#in-reluva)).
- **Fights in a conversation:** `CutsceneAttack`'s three-second turn and
  its blow at one and a half; `ScriptDamaged` run only for damage done;
  the dead lying in `ANIMATION_LOOPING_DEAD`'s pose; an instant death
  effect held off by `SetMinOneHP`; the camera's lines meeting the rooms'
  faces and shut doors; a made creature not shown appearing; and the area's test before them left out; a jump dropping what the creature
  was doing, and one to an object facing its way; a creature's most
  hit points its template's `HitPoints` with Constitution's, and the
  modifier the d20's
  ([conversations.md](systems/conversations.md#in-reluva)).
- **Leading:** `GetPartyMemberByIndex`'s order with a member leading;
  the one played before following from where they stood; the player
  leading again in each module; a locked door's `OnFailToOpen` run
  with the one played as its opener; `<FullName>` the player's
  ([party.md](systems/party.md#in-reluva)).
- **The party:** a member made a metre behind the player, or where the
  player stands if no one can stand there; members standing still in a
  conversation, one running stopping to stand; the leader
  first in `GetPartyMemberByIndex`, then the members as they joined; the
  party screen's double click bringing a member in or out, the area
  still behind it, and its exit script run as the player after Done or
  Back; members following from 2.5 metres to 1.5;
  `DestroyObject` at once; the party, the NPCs available and the globals
  kept from one module to the next, the members made again behind the
  player from templates read as they were made available;
  `RemoveAvailableNPC` leaving the party as it is
  ([party.md](systems/party.md#in-reluva)).
- **The main interface:** which controls show outside a fight, member
  2's place, the party's bars full, the layout placed as given in any
  window, the interface gone behind the party selection, and the
  minimap one to one with the map fixed and the arrow turned
  ([interface.md](systems/interface.md#in-reluva)).
- **Containers:** a placeable picked by its walkmesh and used from the
  nearer of its walkmesh's first two points; `OnOpen` as the screen
  opens, `OnInvDisturbed` once when Get Items takes them all, and
  `OnClosed` as it closes; the screen's rows, icon and name, and its
  label the container's name ([items.md](systems/items.md#in-reluva)).
- **Tutorial windows in play:** one asked for while another is up
  waiting, the area's creatures standing still behind one, and
  `SetTutorialWindowsEnabled` holding every one back
  ([tutorials.md](systems/tutorials.md#in-reluva)).
- **Modules kept:** what a module keeps, coming back running neither
  its load script nor its spawns, its doors shown open, and a group
  dropped before the module entered is found
  ([modules.md](systems/modules.md#in-reluva)).
- **Paths:** the way planned over the path points, the floor a click
  is on, and when a way counts as clear
  ([moving.md](systems/moving.md#in-reluva)).
- **A placeable's changes:** each played at once and in full, the
  container's screen shown as its lid lifts, and the doors and
  placeables going on behind the screens
  ([placeables.md](systems/placeables.md#in-reluva)).
- **Feedback:** when the program gives an item's and a member's, and
  the messages' list's look ([menus.md](systems/menus.md#in-reluva)).
- **Fades and films:** a fade's shape and what it covers; the area
  waiting while a script's film plays
  ([routines.md](systems/routines.md#the-routines-written)).
- **Creatures sent by scripts:** their walks planned as the player's, how
  near is there, and when they give up
  ([moving.md](systems/moving.md#in-reluva)).
- **Creatures to scripts:** the player human and of faction 0;
  `GetHasSpell` a count; `SetFacingPoint` and `SetFacing` at once;
  experience none to start, and never below 0
  ([routines.md](systems/routines.md#the-routines-written)).
- **Scripts' animations:** how long a loop for 0 seconds plays; the
  humanoid's or the other name by what the model has; number 0's names
  ([animations.md](systems/animations.md)).
- **Items by scripts:** two alike one object; `CreateItemOnObject`
  refusing a template that doesn't read; the equip actions in any slot
  and on the holder; `GetHasSkill` for any rank
  ([items.md](systems/items.md#in-reluva)).
- **Doors by scripts:** `ActionOpenDoor` and `ActionCloseDoor` done
  at once, and a door closing by `closing1` then `closed`
  ([doors.md](systems/doors.md#in-reluva)).
- **The equipment:** what opens it, a slot chosen and its items
  listed, OK putting one on, the description left out, and body
  armour's look ([equipment.md](systems/equipment.md#in-reluva)).
- **The inventory:** what opens it, the rows drawn as the container's,
  the description shown, and the portrait
  ([menus.md](systems/menus.md#in-reluva)).
- **The map:** what opens it, how the map, its notes and the leader are
  drawn, going through the notes, and the area's creatures standing
  still behind the menus ([menus.md](systems/menus.md#in-reluva)).
- **An area's sounds:** the music looped at once, the day's ambient
  loop, the volumes out of 127, the evenly falling loudness, each
  interval from the end of the sound before and the variations at
  random ([sounds.md](systems/sounds.md#in-reluva)).
- **Triggers:** crossed as the outline is seen from above, whatever its
  points' heights, and only by the player
  ([triggers.md](systems/triggers.md#in-reluva)).
- **Doors:** picked by their closed walkmesh, run to the use point on
  the player's side, opened at once with `opening1` then `opened1`, the
  first opened walkmesh then in the way; the opening sound's loudness
  and pan by distance; no locks' messages yet; a door to another
  module, once open, taking the player there, to its link's waypoint
  ([doors.md](systems/doors.md#in-reluva)).
- **The camera:** a metre above the player's feet and `HEIGHT` above
  that what it turns about, `PITCH` from straight down, `VIEWANGLE` the
  height's angle, Pan Camera turning it `ROTATION` degrees a second
  ([camera.md](systems/camera.md#in-reluva)).
- **The letter tables' 28 letters are a to z and two marks**
  ([ltr.md](formats/ltr.md)).
- **Conversations:** one at a time, started where its two stand, a
  missing condition script taken as true, `GetIsInConversation` true of
  its owner, the one it's with and its line's speaker and listener, and
  `GetGender` `GENDER_NONE` for what isn't a creature
  ([conversations.md](systems/conversations.md#in-reluva)).
- **The conversation screen:** the line's and the replies' places and
  colours, from two screenshots; a click or key ending a line, the
  keys that give a reply, a line's time without a voice, and a single
  reply with no words given by itself
  ([conversations.md](systems/conversations.md#the-screen)).
- **A conversation's voices:** a line lasting as long as its voice, the
  voice stopped when the line is ended early, and played unplaced
  ([conversations.md](systems/conversations.md#in-reluva)).
- **Conversations' placed cameras:** `Orientation` turning
  anticlockwise from north, `Pitch` from straight down, and a paused line not ended by
  a click or a key
  ([conversations.md](systems/conversations.md#cameras)).
- **The journal:** a line's quest set as it's said, with no override,
  and a state set again changing nothing
  ([journal.md](systems/journal.md#in-reluva)).
- **Lines' animations:** `OWNER` and `PLAYER` as the two sides, and each
  played once as the line begins
  ([dlg.md](formats/dlg.md#animations)).
- **Computers' screens:** the line and its replies shown at once, the
  highlight yellow, the skills' cover drawn unless `ComputerType` is 1
  ([conversations.md](systems/conversations.md#computers)).
- **Lip-sync:** the 16 shapes as `talk`'s frames, a head without one
  taking its body's, and a straight line from shape to shape
  ([lip.md](formats/lip.md#the-faces-shapes)).
- **Subtitles:** a voiceless line's words kept with Subtitles off, its
  two other conditions untraced
  ([conversations.md](systems/conversations.md#subtitles)).
- **Animated cut-scenes:** the camera model and stunts at the area's
  origin, the hook looking down its −z, a line lasting its animations
  ([conversations.md](systems/conversations.md#animated-cut-scenes)).
- **Conversations' shots:** the second of the two sides always taken,
  the sight lines tried only against the rooms' drawn faces, angle 4 standing where the
  last line's camera stood, the replies shot at the first's angle, the turns to
  whom they speak with by a guessed sign, a head turning to its look at
  once
  ([conversations.md](systems/conversations.md#in-reluva)).
- **The journal's screen:** the two lists by a quest's end, the sort
  button's four orders in turn
  ([journal.md](systems/journal.md#in-reluva)).

## Settled

None yet.
