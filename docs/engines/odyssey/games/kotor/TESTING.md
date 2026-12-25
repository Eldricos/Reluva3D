# Knights of the Old Republic: testing

## Automated checks

### Unit tests

`tests/engines/odyssey/unit/`, a file per topic, each a suite
`odyssey.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `odyssey.unit.archives` | The program's 86 resource types both ways, and the names `<resref>.<extension>` and `<resref>.<number>`; a key with two BIFs, ERF, MOD, HAK and RIM files built in the test and read back, with their tables where the headers put them, names matched ignoring case, a BIF read only when one of its resources is, and as it is then when it's rewritten after the key opens; RIMs laid out as the game's, an empty one its header alone; each reader's refusals: too short, signature, version, a table, a name, a description or a resource past the end, counts and offsets that would wrap past 2^32, files cut short, an id or index past its table, a BIF name outside the key's folder |
| `odyssey.unit.detection` | The engine is registered, and takes no empty folder for a game |
| `odyssey.unit.gff` | A GFF built by hand with a field of every type, 0 to 17, its field and list indices after gaps; the writer's layout record by record; every type written and read back, NaNs and −0 kept; the getters' defaults; each thing the reader turns away (too short, a version, no structs, a section, offset or index past the end, an unknown type, a localised string too short for its header, a struct or field reached twice, fields whose data adds up to more than the field data, nesting too deep, counts and sizes of `0xffffffff`, 1,025 structs, each in the one before by a struct field or a list, that each claim about a million fields or structs, the file cut short at every length) and the writer refuses |
| `odyssey.unit.resources` | The order of search on a made-up install: each kind's place, the last added first, Override's place, a container added again in place, one whose file no longer reads left in place holding nothing, archives of no resources not taken, folders listed at their top with resrefs cut and folded and unknown extensions left out; a resref past 16 characters cut, for the lookup and each container; the ini read as the program reads it (a line starting `]` too, lines kept to a NUL, the file ended at a CTRL+Z, and the reader going back over the next section's line by its length to a NUL and one more: CRLF, LF, a NUL in it, a 511-byte piece as it, before it and after one) and the aliases (case of section and key, empty values, defaults, `TEMP` and `TEMPCLIENT`, the `\` added); Texture Quality (2, none, 3, 4, -254, a change later); a module's archives loaded (a MOD before `_s`, `_a` and `_adx`, the lip-sync) and taken out, and one loaded again taken out and added at the heads again; the streams' paths, nested voices too, and a film named with a `.` opened by that path |
| `odyssey.unit.tables` | 2DA tables in both forms, read and looked up by row and column label: binary, binary parted by NULs, and text with a default, quotes, `****` and short rows; the program's quirks in both (the `DEFAULT` line, quotes that run on), the cap on a text table's cells; a text table asking for many defaults, and a binary one whose cells read tails of one string, holding a few times their size; a binary table whose strings run past the 65,536 bytes an offset can name; a binary label list ended by a line end, and by a CR LF; talk tables read, every field of each entry with the variances, each kind of string and reference fetched, strings of flags 2 and 6 among them; each reject of both readers, 32-bit wraps among them |

### The basic engine test

`odyssey.engine` (`tests/engines/odyssey/engine.cpp`), without the game's
files: so far it only checks that an empty install isn't taken for a
game, against its record (`data/engine-record.txt`).

### The game-files test

`tests/engines/odyssey/gamedata.cmake`, with the install in
`RELUVA_KOTOR`; without it, every step is skipped. The launcher's entry
for the game will do too, once Reluva recognises the game (phase 3). Each step is a test, `odyssey.gamedata.<step>`:

| Step | What it records |
|---|---|
| `release` | The release, by `chitin.key`'s MD5 until Reluva recognises the game; another release fails, naming its MD5 |
| `archives` | `reluva-tool odyssey archives <game folder> -hash`: every resource of every archive read, a checksum for each archive |
| `formats` | `reluva-tool odyssey formats <game folder> -hash`: every GFF (written back and read again too), 2DA and the string table decoded, a checksum of each format's text |
| `resources` | `reluva-tool odyssey resources <game folder> -ini <file> -modules -hash`: the containers in the order of search after start-up and with each of the 117 modules loaded, every resource they supply read, a checksum of where each comes from. The ini is the step's own, written in its output folder with only `Texture Quality=2`, as the shipped one has, not the install's, which the player's options rewrite; every alias then takes the program's default, which names the same folder as the shipped ini's |

The records, in `tests/engines/odyssey/data/gamedata/us-1.0/`, hold only
counts, the game's file names and checksums; `RELUVA_GAMEDATA_UPDATE=1`
makes them again. The four steps take about 20 seconds with the files
cached.

### What the automated checks don't cover

- Everything a player would see: there's nothing to play yet.
- The order of search as the running game has it: it was read from the
  code, and nothing was run.

## A playthrough by hand

Not yet.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| December 2026 | US 1.0 | Linux | The unit tests; the game-files test's four steps, their records made and checked again |
