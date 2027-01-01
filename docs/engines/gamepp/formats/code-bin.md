# Game++: scripts (`code.bin`)

> **Status:** partial · **Code:** `src/engines/gamepp/formats/script.cpp`, `src/engines/gamepp/formats/script_listing.cpp` · **Checked on:** US retail 1.0, all 1,671 scripts · **Confidence:** confirmed unless marked

## Overview

One of Game++'s objects is a folder in the main archive, and its script is
the folder's `code.bin`; `info.pro` beside it gives its id, its parent's
(`inheritID`) and the events it answers ([pro.md](pro.md)). What the
scripts do and how they run is in [scripts.md](../systems/scripts.md).

## Layout

All numbers are little-endian, 4 bytes unless said. A string is its
length, then its characters. A flag is a byte, 0 or 1.

### The parts

Every part, and every record in it, starts with its class's version, here
in brackets. The parts follow one another in this order:

| Part | Version | What's in it |
|---|---|---|
| The template | 1 | Nothing else |
| Attributes | 0 | A count, and 4 bytes each |
| Its own enumerations | 0 | A count; each a name (string), a number, a count, and as many options: name (string), number |
| References | 0 | A count, and as many objects' ids; −1 for one deleted |
| Names | 1 | A count, and 34 bytes each: below |
| Variables, structures, arrays, arrays of structures, resources | 1 each | Five lists of data: below |
| Events, messages, threads | 1 each | Three lists of code: below |

A name is what a line's words call something by: 22 characters, NUL-ended;
the id of the object it's from; and four 2-byte numbers, the third its
type *(inferred)*, the second the library of its kind.

### Data

A list is a count, then as many items: a number, −1 for one deleted with
nothing after it, then the record.

| Record | Version | Fields, before what all have |
|---|---|---|
| Variable | 0 | Its first value; a flag |
| Structure | 0 | How many words it takes |
| Array of structures | 0 | As an array's first |
| Array | 0 | Which name is that of the Int with its size; what each in it starts as; a flag |
| Resource | 1 | A number; its file and folder (strings); an id |

All have then: version (0); type, the library of it; offset; a number; an
id; a number; 2 flags; name (string).

### Code

A list is a count; a flag, and if it's set two numbers and a name
(string); then items as above. A thread is such a list too, of its states,
with its name.

| Record | Version | Fields, before its section |
|---|---|---|
| Event | 0 | 2 numbers, which event *(inferred)* |
| Message | 2 | A number; a byte; its arguments: version (1), a count up to 8, their types, the number lines use for each, a byte each, and their names (strings) |
| State | 0 | A number |

A section is its version (0), 3 numbers, its name (string), whether it has
code, and the block of code.

### A block of code

| Size | Field |
|---|---|
| 4 | 0, the version |
| 4 | N, the number of lines |
| 4 | Not worked out |
| 4 | The block's length |
| 4 | 0 |
| 4 × N | Where each line starts |
| | The lines |

Lengths and places are in 4-byte units, places from the first of the N.

### A line

| Size | Field |
|---|---|
| 4 | Its header: below |
| 4 | Library: whose line it is ([scripts.md](../systems/scripts.md#libraries)) |
| | Its words |

| Bits of the header | |
|---|---|
| 12 to 15 | How deep it's nested |
| 16 to 21 | Its length in 4-byte units |
| 22 | 1 |
| 28 | Its random numbers are to be the same on every PC of a game between players (0x50eb20, [multiplayer.md](../systems/multiplayer.md#chance)): on 288 lines, 51 of them with a random number |
| 30 | It's switched off, and does nothing *(inferred)* |

The other bits are leftovers, or not worked out.

A line of a library from `0x180` on, of `0x39` or of `0x3b` starts with its
command: its group in the high half, its number in the low. The language's
own lines have where they jump instead, in lines:

| Library | Line | Words before what it works out |
|---|---|---|
| `0x80`, `0x81` | NOOP (a blank line); Comment (a length in a byte, then its text) | |
| `0x82` to `0x85` | Assert, Call Parent, Stop, Set | |
| `0x88`, `0x89` | And, Or | |
| `0x8b` to `0x8d` | Wait Forever, Wait, Wait If | |
| `0x9c` to `0x9f` | If, Else, ElseIf, EndIf | 2: the next branch, the end |
| `0xa4`, `0xa5`; `0xa8`, `0xa9` | While, EndWhile; Do, Until | 1 |
| `0xaa` to `0xad` | Loop Var, Loop Forever, Loop, EndLoop | 1 |
| `0xb0`, `0xb1` | For, EndFor | 1 |
| `0xb4` | Switch | 1: its end and its first case, in 2 bytes each, the first case lower |
| `0xb5` to `0xb9` | Case, Case Range, Or Case, Or Case Range, DefaultCase | 2: the next case and its own first line, in 2 bytes each, the second lower; the end |
| `0xba` | EndSwitch | 1 |

A line that sends, calls or runs something has the number of its name
after what it's sent to:

| Library | Commands | Words |
|---|---|---|
| `0x39` | `0x5`, `0xa`, `0x14`: Send, Call, Send Net | An object, a name, arguments |
| `0x39` | `0x7`, `0xf`, `0x19`: the same to itself | A name, arguments |
| `0x3b` | `0x0`, `0x5`, `0xa`: Run Thread, Stop Thread, Change State | A name |
| `0x3b` | `0x11`, `0x2a`: Boot Object Message, and Net | An object, a name, arguments |
| `0x3b` | `0x12`, `0x2b`: Boot Template Message, and Net | A template, an object, a name, arguments |

Four of Network's commands (library `0x3a8`) have a text at the end of the
line, as a Comment has ([scripts.md](../systems/scripts.md#libraries)):
`0x3c0000` alone, and `0x3c0001`, `0x5a0000` and `0x5a0064` after a part.

### An expression

Parts and operators in the order they're worked out: each operator is one
word, its library in the high half and its number in the low (0x6104e0),
and takes what comes before it and the parts that follow. An assignment
is operator 5 of its type, and ends with 10.

A part is 3 words:

| Word | What |
|---|---|
| 1 | In the low 12 bits, the library that reads the part (0x506161); in the 4 above, which of the program's quick ways to read it (0x7c45d8): 1 a variable or a structure, 2 a Const, 3 a Value, 0 none; in the high half, which it is |
| 2 | The value, or in the high half the member of a structure or the option of an enumeration, from 1 |
| 3 | An id, or `0xffffffff` |

| Library | Which it is | Second word |
|---|---|---|
| `0x20` Value | Its type | The value: `0x20d3020 0x40000000` is the Float 2.0 |
| `0x21` Const | Its type | Which |
| `0x22` to `0x24` Variable, Structure, Resource | The number of its name | Member, in the high half |
| `0x25`, `0x26` Array, StructureArray | The number of its name | Index in the low half: with `0x8000` a number, without it a variable's name; member in the high |
| `0x29` EventFunction | Which of the event's arguments *(inferred)* | |
| `0x2b` Template Flag | The number of the enumeration's name | Option |
| `0x2c` SubsystemVars | A library | Which of the program's own numbers, in the high half |
| `0x2d` Enum | The enumeration's `enumID` ([pro.md](pro.md)) | Option |
| `0x39` Message | Which of the message's arguments | |

In a String's joining operators each part has a word before it, for what
goes between them ([scripts.md](../systems/scripts.md#working-things-out)).

Some lines, most of them switched off, were pasted from other scripts, and
their numbers lead to no name of their kind in this one. The program then
finds nothing and takes 0 (0x506150); the listing says `nothing`.

An Angle is in 65536ths of a turn. The program writes in some of these
words as it runs: a Const's third becomes an address.

## In Reluva

- **`readScript`** reads all of it, and `listScript` writes it as text:
  what it declares, then its code. A line switched off starts with `-`.
- **The commands' and operators' names** aren't in the archive, nor in
  Reluva: `readScriptLibraries` takes them from the player's own
  `focom.exe`, run in the emulator until its scripts start, 2 seconds.
  Without them a listing has numbers.
- `reluva-tool gamepp script` lists one, and the data viewer has a page
  of them ([data-viewer.md](../systems/data-viewer.md)). How they run is
  in [scripts.md](../systems/scripts.md).

## Sources and checks

- **Where the facts come from:** the scripts compared with each other;
  the program's reader (0x6c17a0) and its classes; the libraries it
  registers, and the calls it makes as it runs
  ([hosting.md](../systems/hosting.md)).
- **How it was checked:** all 1,671 are read to their last byte, 162,970
  lines, each starting where its block says, and a separate reader
  agrees. If and EndIf come out as many, those switched off too. In the
  listing every word of every line is a part, an operator, text or a small
  number. The one operator that isn't among the program's is Sky's
  `0x11b`, on 6 lines, for which it does nothing (0x6c6d30).
  `gamepp.gamedata.contents`
  keeps the counts and a checksum of the listing, and `gamepp.unit.script`
  tries a made-up script, whole and damaged.
- **Confidence:** confirmed for the layout; inferred where marked.

## Open questions

- One line's header is spoilt in the game's own file (MP07's
  `Vehicle Booters/Booter`), without its length; the next line's start
  gives it. How the program takes it hasn't been seen.
- The numbers not named above.
- One EndLoop fewer (1,599) than there are loops (1,600).
