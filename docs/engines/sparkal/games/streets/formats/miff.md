# Streets of SimCity: the scenarios and cars (MIFF, `.scn` and `.car`)

> **Status:** partial · **Code:** `src/engines/sparkal/formats/miff.cpp`, `src/engines/sparkal/formats/scenario.cpp` · **Checked on:** the English 1.0 CD's 36 scenarios and 15 cars · **Confidence:** confirmed unless marked

## Overview

The careers' missions (`scenarios\<career>\*.scn`, 36 in five careers)
and the cars (`Games\New Cars\` and `Games\Stock Cars\`, 15) aren't
text: each is a binary file of tagged chunks, starting with `MIFF`.
`RaceEdit.exe` and `WINSCURK.EXE` hold the same word, so the course
editor and SCURK may write files like them *(seen, not traced)*.

The program reads a file's 28-byte header (`0x512530`), then its chunks
one at a time, each by its tag. The scenario loader (`0x40799d`) checks
the header's second tag is `STSC` and goes through the chunks with a
switch on their tags, copying each one's data into the mission: a
number into a field, each checkpoint onto a list (`0x409068`), each
event's text into a buffer *(from the code)*.

## Layout

All numbers are little-endian. A tag is four letters that the program
compares as one number, so a file holds each the other way round:
`YTIC` in a file is `CITY`. These pages, and Reluva, spell them as the
program does.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `MIFF` |
| 4 | 4 | 2 in every file |
| 8 | 4 | A tag: `SCED` for a scenario, `STSC` for a car |
| 12 | 4 | A tag: `STSC` for a scenario, `SCAR` for a car; the one the scenario loader checks |
| 16 | 4 | 100 in every file |
| 20 | 4 | The file's length |
| 24 | 4 | 1 in every file |
| 28 | | The chunks, one after another, to the end of the file |

A chunk is its tag (4 bytes), its length, counting these 8 bytes (4),
then its data. Every file on the CD is filled by its chunks to its last
byte. Some chunks come in runs with a count before them (`#EVS` then
that many `EVNT`), but nothing is inside another.

Texts end with a 0 and are in Windows-1252 ("Don’t" has the byte 0x92).
The game's own marks are in them as two characters each: `\n` starts a
line, and `\c` starts some messages, centring them it may be
*(guessed)*.

### The scenarios

Every scenario has these chunks, in this order:

| Tag | Data | What it is |
|---|---|---|
| `CITY` | text | Its city's file, in `cities\` (`Chess_Co.sc2`) |
| `NAME` | text | Its title, as the careers list it (`01 Qualifier`) |
| `TIME` | 4 | 0 in 6 of them, otherwise 60 to 2,400: its time limit, in seconds it may be *(guessed)* |
| `CHKB`, `BNUS`, `PACK`, `AMMO`, `PRGN` | 4 each | Numbers not yet worked out; `BNUS`, 0 to 10,000, a bonus *(guessed)* |
| `LOCX`, `LOCY` | 4 each | Where the player starts, a tile (see below) |
| `LAPS` | 4 | The laps of a race: 1, 2 or 4 in the ten races, 2 in the five whose texts say "2 Laps"; 0 in the other missions *(inferred)* |
| `IANM`, `ITXT` | 1, text | Before it starts: a byte (0 in all), and the text shown |
| `WANM`, `WTXT` | 1, text | The same for winning it |
| `LANM`, `LTXT` | 1, text | And for losing it |
| `#AIS`, `ANAI` | 4, 48 each | How many other drivers, then each one: 12 numbers, two of them a tile packed as the checkpoints are *(seen, not traced)* |
| `#EVS`, `EVNT` | 4, varies | How many events, then each one (below) |
| `LABL` | texts | A text for each event, each ended by a byte 1, not 0; most are empty, the rest names of places and goals ("City Hall", "Recon Industrial Sector.") *(inferred)* |
| `#CHK`, `CHCK` | 4, 4 each | How many checkpoints, then each one: a tile, x in the low 2 bytes, y in the high |
| `EPSD` | 24 | 6 numbers not yet worked out |
| `#PKG`, `APAK` | 4, varies | How many packages, then each one *(seen, not traced)* |
| `EVTG` | varies | 391 in all, an event's number first in each; what they hold isn't known |

#### The tiles

The start and the checkpoints name tiles of the city: x is the row and y
the column of its grids, as `Sc2City` gives them (rows run through the
file first). Read that way, all 155 of the CD's starts and checkpoints
are on roads, and a race's checkpoints are along its course; read the
other way, 20 are *(inferred)*.

#### The events

An event is its number (others name it by that; many share 999), its
kind, then numbers whose count is set by its kind, then its texts:

| Kind | Bytes before the texts' length | How many on the CD |
|---|---|---|
| 0 | 32 | 122 |
| 1 | 44 | 326 |
| 2 | 44 | 28 |
| 3 | 28 | 32 |
| 4 | 28 | 13 |

Then the length of the next two texts (4 bytes), a message and a label,
each with its 0; the name of a sound, a `.wav`, with its 0; and 4 bytes,
`cd` in every one, which is what Microsoft's debug libraries fill
memory they haven't been given with, so it's left as it was *(inferred)*.
All 521 events on the CD fit this.

What the numbers mean is mostly still to find. Kinds 1 and 2 hold two
tiles as their 7th to 10th numbers (x, y, x, y), at the corners of the
area that sets the event off: the police's "*** City Police Alerted
***" covers a corner of the first race's city, and Galahad's "Welcome
to Mad Mikes Fish and Bait Shop" covers one building *(inferred)*. The
corners aren't always given lowest first. Kind 0 carries money as its
4th number in the bonuses and penalties (500 with "500 Bonus", −200
with "200 Penalty") *(inferred)*.

### The cars

A car's chunks, in order, as the 15 have them:

| Tag | Data | What it is |
|---|---|---|
| `CAR ` | 4 | 0 in all |
| `NAME` | text | In 5 of them: the same as the plate |
| `LCNP` | text | Its licence plate, the name the game shows it by |
| `VALC` | 4 | What it's worth, in dollars: the program has "Value of Car = $%d" (`0x692fa4`) *(inferred)* |
| `MILE` | 4 | Its mileage, 0 in all *(guessed)* |
| `C_ID` | 24 | A part (below) |
| `F_ID`, `F_PD` | 24, 4 or 28 | The frame, and numbers for it |
| `F_#M`, then `F_MI` and `W_ID` | 4, then 4 and 24 each | How many places the frame has for weapons; then each weapon, its place and its part |
| `E_ID`, `E_PD` | 24, 4 or 8 | The engine |
| `A_ID`, `A_PD` | 24, 4 or 28 | The armor; all 0 where there's none |
| `T_ID`, `T_PD` | 24, 4 or 8 | The tires |
| `MAXG`, `GAS ` | 4 each | The fuel it holds, and has *(guessed)* |
| `#_AP`, then `APID`, `APM#`, `AP_#` | 4, then 24, 4, 4 each | Something else carried, in 5 of them |
| `#_CM`, then `CMID` | 4, then 24 each | Another, in 10 |
| `DONE` | 4 | 0: the end |

The program lists a car's "tires", "engine", "frame" and "armor"
together (`0x6931a0`), which is where the letters' meanings come from
*(inferred)*.

The parts are named by 24-byte numbers. Those of frames, engines,
armor and tires share their first 20 bytes and differ in the last 4;
the 20 weapons' are four numbers, each on several cars. No file on the CD holds any of them
again, and `Streets.exe` holds only parts of them, so what each names is
still to find.

## In Reluva

`MiffFile` (`src/engines/sparkal/formats/miff.cpp`) reads any MIFF
file: its two tags and its chunks, checking its length and that its
chunks fill it. `Scenario` and `CarFile`
(`src/engines/sparkal/formats/scenario.cpp`) take one of each kind: a
scenario's title, city, start, texts, checkpoints and events, each
event's numbers and texts; a car's plate, worth, fuel and weapons. The
other chunks stay in the file, read as they are.

- **The data viewer's scenarios and cars page** lists every `.scn` in
  `scenarios\` and every `.car` in `games\`. A scenario is shown with
  its numbers and texts, its events one a line, and its city from above
  with the start, the checkpoints and the events' areas drawn on it; a
  car with its fields and every chunk.
- **`reluva-tool sparkal miff <file>`** gives a file's chunks, and a
  scenario's or a car's fields as read.

## Sources and checks

- **Where the facts come from:** the CD's 51 files, taken apart with a
  script; the header's length, and the scenario loader's check and its
  switch, from `Streets.exe` (`0x512530`, `0x40799d` to `0x409e0f`);
  the parts' names from its strings.
- **How it was checked:** every scenario and car read by `reluva-tool
  sparkal miff`; the viewer's page drawn on all 51, headless, and
  looked at, the checkpoints on the races' courses;
  `sparkal.unit.miff` reads a scenario and a car built in the test,
  their numbers, texts (in Windows-1252), checkpoints and events, and
  refuses damaged ones (not MIFF, a wrong length, a chunk shorter than
  its header or past the end, an event of an unknown kind, too short
  for its kind, its texts' length wrong, its sound cut off, a
  checkpoint of the wrong size).

## Open questions

- What the scenarios' other numbers are (`CHKB`, `PACK`, `AMMO`,
  `PRGN`, `EPSD`), and the other drivers', packages' and `EVTG`
  records.
- What sets each kind of event off and what it does; where `LABL`'s
  texts are shown.
- What part each 24-byte number names, and where the game keeps them.
- Whether `RaceEdit.exe` and SCURK write these files.
