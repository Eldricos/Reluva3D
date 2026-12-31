# Star Trek: Legacy: maps (`.sol`)

> **Status:** partial · **Code:** `src/engines/stlegacy/formats/sol.cpp` · **Checked on:** 1.0, 1.1 and 1.2, all 66 maps · **Confidence:** from the code unless marked

## Overview

A map, in `sol/`, is a world as the game's load and save stream writes
it: the same format as a saved game, with no saved game's part. The
campaign's missions and the skirmish maps are maps; the skirmish screen
lists them by their multiplayer description's game type
([running.md](../systems/running.md)).

## Layout

**Two text lines' items** come first, each `name [count] =` and its
value on the next line, CR LF ended (0x54c7bd): `version` (2198 to 3021
in the install) and `BinaryMode` (`true` in every map). A map in text
mode, the same items written out as text, is possible for the program;
the install has none, and Reluva refuses one.

**Records** follow to the file's end: a `u32` type, a `u32` size, and
that many bytes. A reader asks for a type and a size, and the stream
checks both (0x54c300). The types:

| Type | What | Reader |
|---|---|---|
| 0 | bytes: a string's, before version 3003 | 0x54c400 |
| 1 | a flag, 1 byte | 0x54d220 |
| 2 | a string's bytes (from 3003), or a buffer written whole | 0x54d390 |
| 3 | 2 bytes: an object's name's length | |
| 4 | an integer, 4 bytes | 0x54d240 |
| 5 | a number, a `float` | 0x54d280 |
| 8 | 4 bytes: an object's address when written, kept as its identity | |
| 9 | a vector, 3 `float`s | 0x54d2e0 |
| 11 | a matrix, 12 `float`s: three axes, then the position | |

A string is an integer, its length, then its bytes, with no record for
an empty one (0x54d390; the type by version at 0x54d3af).

### The header

In `Legacy.exe`: 0x5f4a80.

- A version below 2198 is refused: "is way too old to load" (0x5f4a9d).
- To 2300 (0x5f4b81), the older reader (0x5f4810): a time stamp, then
  the description.
- From 2301: a description (a string, empty in a map), a type (0 for a
  map; else a saved game's part follows, 0x5a0780), and from 3001 a time
  stamp (0x5f4bb3; before, the program takes the time it loads), a
  `time_t`: October 2006 in the newest maps.

### The multiplayer description

In `Legacy.exe`: 0x5af0c0. Its writer (0x5ae480) names each record. `MPDVersion` is 5 in every map;
the reader has paths for 2 to 5, and Reluva reads 5 only. Then, in
order: `MPDType`, `MPDGUID`, `MPDDescription` (the map's name),
`MPDFullpath`, `MPDFilename`, `MPDCreatorName` (strings),
`MPDMinExtent`, `MPDSize` (vectors), `MPDStarDate` (a number),
`MPDScriptFile`, `MPDRuleFile` (strings), `MPDMapUnits`,
`MPDLockedTeams`, `MPDLockedResources` (flags), `MPDDefTime`,
`MPDLatCollect` (numbers), `MPDOffLimit`, `MPDStLoc` (integers: the
second the number of start locations); then **nine start slots**
(0x6db430), each `SLPos` (a vector), `SLType`, `SLLkTeam`, `SLLkRace`,
the four resources `SLLat`, `SLMetal`, `SLCrew`, `SLDil` (numbers),
`SLTName` and `SLColor`; then from version 3004 (0x5af4da) `MPDGameType`
and `MPNumPlayers` (else the reader sets 1 and 2), and from 3011
(0x5af512) `MPMapID` (else 0).

| Maps | Version | Game type, players, identity |
|---|---|---|
| The campaign's | 3021 | 1, 2, 0 |
| `dm*` | 3021 | 2, 4, the map's |
| `pc*` | 3021 | 6 (`pconias` 2), 4, the map's |
| `mp*` | 3021 | 0x10, 4; their era variants 0, 4 |
| `mpcastor`, `mpkantare` | 3012 | 8, 7, 16 and 17 |
| two test maps | 3005 | 1 and 0, 2; no identity |
| the oldest | 2198 to 3001 | the reader's own: 1, 2, 0 |

### The world's settings

The load bar's counts (written by 0x5f3a30): an integer, the number of
pairs (2 in the maps), each a name and a count. Then, in the order the
saver writes them (0x5f4490): an entity sequence (an integer); the
world's extent, six numbers, x's least and greatest, then y's, then
z's (0x4829d0 reads them to +0 and +0xc, +4 and +0x10, +8 and +0x14 of
0x766f08; STL12's is 0 to 51,200, −25,600 to 25,600 and 0 to 102,400 in
the program's memory, **traced**), and a flag (read by 0x482a60: with the flag
set, six more follow, a new extent the objects' x and z are mapped into
from the first, 0x4823f0; no map of the install sets it, and Reluva's
reader doesn't read the second extent, so it refuses a map with one,
its world's settings not as it reads them,
[systems/scene.md](../systems/scene.md#placing-the-objects));
`BackgroundArt` (a
100-byte buffer, 0x5e7d98), its intensity; `StarfieldOdf` (100 bytes,
0x5ee716), its transform (a matrix), intensity and colour; a race's name
(128 bytes, 0x5f455d); then the number of objects.

### Objects

Each object starts with its definition's name: its length (type 3) and
the name with its NUL (type 2); then the GameObject's own part (its
records written from 0x486f3d): `EntityID` (an integer), its position (a
vector), its team (an integer), its label (40 bytes, the name scripts
find it by), its address (type 8) and its transform (a matrix). Its
class's own part follows, as many records as its classes write.

Reluva doesn't read the classes' parts: it finds each next object by
that shape of eight records, a name's length equal to the name's size
and the name ending in a NUL *(inferred)*. In every map the objects so
found are as many as the count says, which Reluva requires.

### After the objects

The teams, the mission (`[AiMission]`, 0x40faa7), the AI's paths
(0x406016) and more, kept as records unread. Reluva finds the mission by
its records' shape: its class (40 bytes, `EmptyMission` in every map),
its address, then the mission's script and rules DLLs' names (64 bytes
each) *(inferred)*.

### Paths

The AI's paths follow the mission's records at once (the loader
0x406d30, a path's reader 0x406790, its constructor 0x406370): 64 bytes,
an integer (0 in every map), the number of paths, then each path:

- its address (4 bytes, type 0);
- its name: a string, its bytes of type 2, or of type 0 in the oldest
  maps (`STL24Nowhere`, 2198, has type 2 as well);
- the number of points, then the points: from version 3002 (0x406868)
  a vector record each, before it one record of all their floats;
- three values: 4 bytes (+0, 5 when the path is made), a number (+4,
  0.01) and an integer (+8, 6; read from version 0x812, 0x406978).

Every map of the install reads so: 2,036 paths in the 66, STL12's 109
with 306 points. A path is found by its name, compared exactly
(0x4060c0).

## In Reluva

- `stlegacy::readSol` (`src/engines/stlegacy/formats/sol.h`) reads a map
  as above into a `SolMap`: every record (type, size, where), the header,
  the description with its slots and game type, the world's settings,
  each object's own part with its records, the mission's names and the
  paths (`paths`, `pathsRead`); `namedRecords` counts what was read by
  name to the mission's, `pathRecords` the paths' records. A map whose
  paths aren't of that shape is read without them.
- `reluva-tool stlegacy maps <game folder>` reads every map, with each
  object's definition found as the program finds one
  ([odf.md](odf.md)), and each mission's DLLs; a line each with its
  counts and a checksum, then summaries. `reluva-tool stlegacy maps
  <game folder> <map>` shows one map.
- The data viewer's Maps page shows each map's objects from above, its
  slots and settings ([viewer.md](../systems/viewer.md#in-reluva)).
- Not done yet: the objects' class parts, the teams, the paths' three
  values' meaning.
  Reluva refuses a text-mode map, a description version other than 5,
  and a saved game ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)).

## Sources and checks

- **Where the facts come from:** `Legacy.exe` 1.0's load and save
  stream, map header reader and multiplayer description, by a linear
  disassembly, at the addresses above; the writer's record names; the
  maps themselves.
- **How it was checked:** `reluva-tool stlegacy maps` on 1.0, 1.1 and 1.2
  (the same maps in each), in the game-files test's `assets` step: 66
  maps (51 of version 3021, 1 of 3018, 2 each of 3012, 3005, 3001 and
  2200, 6 of 2198), 943,976 records, 63,043 read by name; 6,553 objects
  of 206 definitions, every one found; 66 missions, 82 DLLs named, 8 not
  in the install (those of `STL11`, `STL17`, `STL24Nowhere` and `STL27`,
  maps of version 2198). `stlegacy.unit.assets` reads maps
  made for it, of versions 3000, 3002, 3005 and 3021, and refuses the
  cases above; `stlegacy.unit.game` reads paths of both layouts. The
  paths were counted in every map by a script on 1.0's install, and
  STL12's are flown in the native game ([native-game.md](../systems/native-game.md#movement)).
- The load bar's use, and the objects' and mission's framing by shape
  are guesses that fit every map *(inferred)*
  ([UNCONFIRMED.md](../UNCONFIRMED.md#inferred)). The extent's
  rescaling is read from its loader, not seen.
