# Knights of the Old Republic: testing

## Automated checks

### Unit tests

`tests/engines/odyssey/unit/`, a file per topic, each a suite
`odyssey.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `odyssey.unit.archives` | The program's 86 resource types both ways, and the names `<resref>.<extension>` and `<resref>.<number>`; a key with two BIFs, ERF, MOD, HAK and RIM files built in the test and read back, with their tables where the headers put them, names matched ignoring case, a BIF read only when one of its resources is, and as it is then when it's rewritten after the key opens; RIMs laid out as the game's, an empty one its header alone; each reader's refusals: too short, signature, version, a table, a name, a description or a resource past the end, counts and offsets that would wrap past 2^32, files cut short, an id or index past its table, a BIF name outside the key's folder |
| `odyssey.unit.areas` | A WOK built in the test, every part of it read (points, vertices, faces with materials, normals and distances, the box tree, adjacency, edges with rooms, perimeters), a PWK without the tree; each reject (signature, a part past the end, a face's vertex, a box, an edge or a perimeter past what it names); a layout of every section, door hooks among them, and its rejects; a visibility file by its indent, a seen room before any room, names matched without case; the camera placed for a level style, one turned to the north, and one looking straight down; and an area's map from `m01aa.are`'s `Map` struct, its fractions and its pixels, its two points and the start room where they fall, north to the right, places off the map, each north axis, and a struct missing or not spanning the map; an area's path points read, and a way planned round a wall by them; each placeable's rest by its `AnimationState`, and the change between two rests |
| `odyssey.unit.detection` | The engine is registered, and takes no empty folder for a game; a made-up install found as an unknown release, of no version, and not without its string table; the title without the game's files; Verify Game Files on it, whole, without a BIF the key names, with a module and the string table damaged, a BIF without a resource the key names in it (named, not the key), and without `global.rim`, a texture pack and a module's `_s` RIM; an import from two made-up CDs with InstallShield 6's version word: only the game's group, waiting for the second CD and refusing the first again, then whole, a CD added twice named so, and the header itself taken for its CD, its files the install's, detected and verified; another game's CD, and an install, not taken |
| `odyssey.unit.gff` | A GFF built by hand with a field of every type, 0 to 17, its field and list indices after gaps; the writer's layout record by record; every type written and read back, NaNs and −0 kept; the getters' defaults; each thing the reader turns away (too short, a version, no structs, a section, offset or index past the end, an unknown type, a localised string too short for its header, a struct or field reached twice, fields whose data adds up to more than the field data, nesting too deep, counts and sizes of `0xffffffff`, 1,025 structs, each in the one before by a struct field or a list, that each claim about a million fields or structs, the file cut short at every length) and the writer refuses |
| `odyssey.unit.models` | A model built in the test with a mesh, its faces, MDX rows and an animation of packed rotations and an event, read whole; packed rotations unpacked at their fields' ends, past unit length too; a skin whose bone map counts a depth-first walk that isn't the nodes' order, each slot's node and bind; each reject (too short, an ASCII model, the geometry header's type, a node reached twice, a face's vertex past the mesh, an MDX or MDL cut short) |
| `odyssey.unit.chargen` | Character creation's classes from their tables, the abilities' costs, limits, refunds and descriptions, the recommended scores, the skills' ranks, the feats granted, chosen, needed by others and recommended, and an LTR file read and its names made; the appearance column of each class |
| `odyssey.unit.conversations` | A conversation built in the test read: its root's fields, its starts in order with their scripts, an entry's speaker, voice, journal entry, animation and links, a field of view of 0 kept as the camera's own and a camera's number kept only at angle 6, the fields left out read as the program reads them, and a second way with its note; and the rejects: another kind of GFF, a start and a reply leading past their lists, nothing kept; and one played in a module built in the test: queued by its owner, a refused start passed over, the replies its scripts let through with `GetPCSpeaker` and `GetIsInConversation` answering a link's script, a reply given and the entry after it, its end script, a second asked for meanwhile refused, one broken off running its abort script, and a missing one |
| `odyssey.unit.menus` | A layout built in the test read whole, a list box's parts and a text's defaults among it, and two that aren't layouts; panels placed in a bigger and a smaller window; the main menu's layout for each width; a button drawn from a small install's pictures, its text centred in its font, then highlighted with a text given; the window's size from the ini, the logos' order and the main menu's buttons; the controls' keys read from `[Keymapping]`, an ini line set with the rest kept, and the launcher's adapter reading, refusing and writing keys; the options' defaults (Enable Tooltips, EAX and Force Software among them), their reading as the program reads them, their ranges and their writing; Reluva's key events' codes and the changed keys' writing; the message box fitted to messages of one line, of many and of too many; a scroll bar's arrows, track and thumb at each end of a list, with `DRAWMODE` 1, and its arrows found under the pointer; and the party selection screen on a small layout: a forced member kept in and one not available kept out, each with its message, no third member, one taken out and another brought in, Back refused with a member forced, Done asking more sharply with fewer than two, and its OK and Cancel; the main interface's layout for each width, and on a small layout a member's place shown only with someone in it, the notices and targets hidden, and its buttons taking the pointer; and the footlocker's items' icons by their base items, and a container screen's rows, Get Items, Close and Escape; and the tutorial windows in play: a row of two messages and an icon through Continue and OK, one of none, each once, none while one is up, and none with the option off; and the map's menus: its notes gone through by Up and Down, the inventory's tab and a row of it selected, back to the map by its tab, the equipment's tab, its body slot chosen and the clothing asked for, closed by Close and Escape; the equipment's slots by the program's table, and an item's by its `equipableslots` ; the messages' screen and its two lists |
| `odyssey.unit.objects` | A module's objects from an IFO, ARE and GIT built in the test: the program's order of lists and the numbers, a GIT's fields over its blueprint's, an empty script clearing one, a missing blueprint, a trigger's outline, a store's `ResRef`, and an IFO with no area |
| `odyssey.unit.resources` | The order of search on a made-up install: each kind's place, the last added first, Override's place, a container added again in place, one whose file no longer reads left in place holding nothing, archives of no resources not taken, folders listed at their top with resrefs cut and folded and unknown extensions left out; a resref past 16 characters cut, for the lookup and each container; the ini read as the program reads it (a line starting `]` too, lines kept to a NUL, the file ended at a CTRL+Z, and the reader going back over the next section's line by its length to a NUL and one more: CRLF, LF, a NUL in it, a 511-byte piece as it, before it and after one) and the aliases (case of section and key, empty values, defaults, `TEMP` and `TEMPCLIENT`, the `\` added); Texture Quality (2, none, 3, 4, -254, a change later); a module's archives loaded (a MOD before `_s`, `_a` and `_adx`, the lip-sync) and taken out, and one loaded again taken out and added at the heads again; the streams' paths, nested voices too, and a film named with a `.` opened by that path |
| `odyssey.unit.scripts` | Trask's joining as his conversation's script has it: made available by his template, the party screen asked for with him forced, the creature placed destroyed, then made a member behind the player, and made again in a module without his template from what the last module kept, with its globals; and `RemoveAvailableNPC`; A creature moved into a trigger and out, each of its scripts run once; A compiled script built in the test with every layout of operands (copies, each constant, a routine call, `DESTRUCT`, a structures' comparison, `STORE_STATE`, jumps), each instruction's place, size and operands, and its disassembly with and without routine names; each reject (signature, an unknown opcode or type, a `CONST` of no constant's type, operands or a string past the end, a jump into an instruction), the size field and byte 8 not checked; a made-up `nwscript.nss` with comments, `#define`, a string holding `;//`, defaults in brackets, and a statement that's neither; and the machine: arithmetic on ints, floats and strings, a structures' comparison, globals through `SAVEBP`, `JSR` and `RETN`, `DESTRUCT`, a routine's defaults (constants, `OBJECT_SELF`, a vector) and its vectors given and given back, an object for an int and an argument left out with no default, code held by `STORE_STATE` for `DelayCommand`, saved with an engine structure, read back by its `Code` or by name, and run, and each fault (division by zero, an empty stack, a wrong type, the limit, a routine stopping it, running past the end); and a module started: a spawn script's local boolean, its event to itself, its held code and its two actions a tick apart, the user-defined script the event runs, the area's `OnEnter` with the player entering, a global number kept as a signed byte, and a routine not written counted; and a footlocker's items read from its UTP and taken once into the party's, kept for the next module, then put on by slot, the one worn before back in the inventory, and kept too; and `ShowTutorialWindow`'s numbers as rows, and `SetTutorialWindowsEnabled`; `modulesave.2da`'s rows and save groups, and a module left and come back to ; a door locked and open unlocked by `SetLocked` and closed by its queued `ActionCloseDoor`, each change given to the area once ; a scoundrel making a belt by script, finding it by its tag and equipping it ; the scripts' animations' names, and three played for as long as their kinds say ; a Sith apprentice's race, faction and Force powers from its template, its faction changed, listening, and turned to a point ; a creature sent running to a waypoint, waiting until it's there ; the Endar Spire's entry's fades, film and return offer ; the feedback of items gained and of a member chosen |
| `odyssey.unit.sounds` | A GIT's area properties and a placed sound read with its UTS, and how loud a sound is by distance; Each of the sounds' three forms built round a short WAV or an MP3 tone, its wrapping found and passed over and the sound decoded; the empty header alone, and MPEG frames with no WAV after them, not taken for wrappings |
| `odyssey.unit.tables` | 2DA tables in both forms, read and looked up by row and column label: binary, binary parted by NULs, and text with a default, quotes, `****` and short rows; the program's quirks in both (the `DEFAULT` line, quotes that run on), the cap on a text table's cells; a text table asking for many defaults, and a binary one whose cells read tails of one string, holding a few times their size; a binary table whose strings run past the 65,536 bytes an offset can name; a binary label list ended by a line end, and by a CR LF; talk tables read, every field of each entry with the variances, each kind of string and reference fetched, strings of flags 2 and 6 among them; each reject of both readers, 32-bit wraps among them |
| `odyssey.unit.textures` | TPC textures built in the test of each format, their levels decoded with their rows turned top first; a cube map's six faces and an animated sheet's frames; each reject (a format, a size not a power of two, pixels past the end); TXI texts: keywords in other case, a keyword twice, tabs and bare line feeds, blocks of numbers, frames only with `proceduretype cycle`, a font's boxes. `common.unit` checks the shared DXT decoder |

### The basic engine test

`odyssey.engine` (`tests/engines/odyssey/engine.cpp`), without the game's
files: so far it only checks that an empty install isn't taken for a
game, against its record (`data/engine-record.txt`).

### The game-files test

`tests/engines/odyssey/gamedata.cmake`, with the install in
`RELUVA_KOTOR`, or else the launcher's entry for the game; without
either, every step is skipped. The import step also needs
`RELUVA_KOTOR_CDS`, a folder holding the four CDs' files, each CD in a
folder of its own, and is skipped without it. Each step is a test,
`odyssey.gamedata.<step>`:

| Step | What it records |
|---|---|
| `release` | The release, as `reluva-tool detect` names it; another release fails, naming it |
| `archives` | `reluva-tool odyssey archives <game folder> -hash`: every resource of every archive read, a checksum for each archive |
| `formats` | `reluva-tool odyssey formats <game folder> -hash`: every GFF (written back and read again too), 2DA and the string table decoded, every level of every TPC and every TGA, every TXI, model, walkmesh, layout, visibility file and compiled script, and `nwscript.nss`; every DLG read as a conversation, its links inside their lists; each skin's binds checked against its rest pose; a checksum of each format's text, pixels or vertices |
| `scripts` | `reluva-tool odyssey scripts <game folder>`: every compiled script run once with routines giving back nothing, and each action they held run after a trip through a save's layout; how many finish, and the calls |
| `objects` | `reluva-tool odyssey objects <game folder>`: every module's objects, counted by kind, and the scripts they name looked for |
| `startup` | `reluva-tool odyssey startup <game folder> end_m01aa 3`: the Endar Spire started with a made-up player, a male soldier, its templates read, and 3 seconds let pass; each script run, the conversation started and its line, and each routine not written with its count |
| `menus` | `reluva-tool odyssey menus <game folder> -hash`: the 84 layouts read and drawn, each picture and font they name looked for, the drawings as a checksum; Reluva's table of the controls menu's 44 actions checked against `keymap.2da`; a Quick Character made by clicks, with its feats; four names from each LTR file; a Custom Character's skill and feat steps with their tutorial windows, and again without; Strength lowered below 8 and the skills' OK with points left, their windows closed, cancelled and answered; `end_m01aa`'s loading screen's picture, music and hint; and the Options menu clicked through, Feedback's Tutorial Popups turned off 1024 x 768 chosen on Screen Resolution, and Advanced Graphics' Cancel and OK |
| `play` | `reluva-tool odyssey play <game folder> ...`: the game run with no window, two logos skipped by a key and the third let play, the pointer over New Game, Quit clicked; its frames counted, its overlays and sound as checksums |
| `enter` | `reluva-tool odyssey play <game folder> ...`: the game run with no window from its start into the Endar Spire: New Game, a Quick Character, Play, the loading screen left by a key, the entry's film `01A` ended by another two seconds in, half a second in the area, still black, a run to the right of three seconds that the bunk room's closed door stops, the camera panned to the door, the door clicked, opened and run through, the window closed; as `play` |
| `areas` | `reluva-tool odyssey areas <game folder>`: every one of the 117 modules' areas loaded through the data viewer's own code, with a renderer that only counts: its rooms, walkmeshes and objects, every model it names, and each object posed once |
| `reach` | `reluva-tool odyssey reach <game folder> <module>`, for `end_m01aa` and `end_m01ab`: each module's area walked from its entry by the player's steps, with its doors as placed and then all opened, the rooms reached; and each door to another module followed to the waypoint or door it names there, on the ground |
| `media` | `reluva-tool odyssey media <game folder> -hash`: every sound in the archives and stream folders, and every film's frames and sound, decoded, a checksum of each |
| `resources` | `reluva-tool odyssey resources <game folder> -ini <file> -modules -hash`: the containers in the order of search after start-up and with each of the 117 modules loaded, every resource they supply read, a checksum of where each comes from. The ini is the step's own, written in its output folder with only `Texture Quality=2`, as the shipped one has, not the install's, which the player's options rewrite; every alias then takes the program's default, which names the same folder as the shipped ini's |
| `verify` | `reluva-tool odyssey verify <game folder>`: Verify Game Files as the launcher runs it |
| `import` | `reluva-tool import <disc 1> <folder> -patch <disc 2> ...`: the game imported from the CDs' files, a checksum of what the import says, and each file compared with the install's: all 15,459 the same |

The records, in `tests/engines/odyssey/data/gamedata/us-1.0/`, hold only
counts, the game's file names and checksums; `RELUVA_GAMEDATA_UPDATE=1`
makes them again. The steps take about 40 seconds with the files
cached, `media` about two and a half minutes more and the import about
45 seconds.

### What the automated checks don't cover

- Everything a player would see, but that an area is drawn after the
  loading screen: the frame was looked at by hand, with
  `reluva-tool odyssey mainmenu <game folder> 800x600 <out.png> ... key`.
- What the data viewer draws: its pictures were looked at by hand, with
  `reluva-tool odyssey view <game folder> <page> <out.png> -3d ...`
  (the textures, a font, menus, a dialogue's tree, a film's frame, characters
  at rest and walking and running, a walkmesh, the Endar Spire and
  Dantooine's courtyard); no test compares them. Nor do the tests hear
  a sound or see a film play.
- An import from the CDs' images: the image reader for cabinets isn't
  merged yet.
- What's only done for the US 1.0, as the unit tests' made-up files
  can't match its hashes: its title's version, 1.0, isn't checked by any
  test; Verify Game Files' count of each folder's archives runs in the
  game-files test on the whole install, and was seen naming `lips` on a
  copy with that folder emptied, by hand.
- The launcher by hand: the details panel, the icon, the documents,
  and the import's windows haven't been looked at in the
  launcher itself; the hooks they use are checked by the unit tests
  above and `gui.unit.library_maintenance`.
- The order of search as the running game has it: it was read from the
  code, and nothing was run.

## A playthrough by hand

Not yet.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | US 1.0 | Linux | The unit tests; the game-files test's four steps, their records made and checked again |
| December 2026 | US 1.0 | Linux | Detection, Verify Game Files and the import from the four CDs' files (copied out of the images): the steps `release`, `verify` and `import`, their records made and checked again |
| December 2026 | US 1.0 | Linux | The data viewer: the steps `formats`, `areas` and `media`, their records made and checked again; its pages looked at by hand, on lavapipe's Vulkan |
