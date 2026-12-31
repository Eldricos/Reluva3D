# Star Trek: Legacy: the program's settings (`config.cfg`)

> **Status:** decoded · **Code:** `src/engines/stlegacy/formats/config.cpp` · **Checked on:** 1.0, 1.1 and 1.2, its `config.cfg` · **Confidence:** the file confirmed; LConfig's syntax from the code unless marked

## Overview

`config.cfg`, in the install's top folder, sets the program's variables
by name: 198 settings, the same in 1.0, 1.1 and 1.2. LConfig (0x660c10,
from a library shared with Empire Earth II) reads it at start-up, then
`myconfig.cfg` the same way, which isn't shipped: a player's own changes
(0x4679c0, 0x4679cb). Both are found by bare name; from which folder
isn't traced. They are read before [`db.pak`](pak.md) is loaded, so
either can set `g_bUsePackFile = 0` to have the loose object definitions
read instead of the pak's.

The variables are registered by the program's static constructors, each
with its name, type (integer, real or string), default and a flag
(0x6531d0, 0x653270, 0x653310); `g_bUsePackFile`, an integer of default
1, at 0x6a41c0. `log.cfg` is another LConfig file, with its own
handler (0x660580).

## Layout

Each line (0x660a10) is matched against, in order:

| Line | Does |
|---|---|
| `PREFIX :` | the lines after are that handler's ("No Config handler for prefix" when there's none) |
| `name = value` | sets a variable |
| `name += value`, `name *= value` | adds to or multiplies a number (0x660710) |

- `//` starts a comment. The game's file has `name = number`, with a
  comment after on some lines, a sign apart from its digits (`- 1`) on
  two, and a `;` after on one; what follows the number is passed over.
- **Names** are found in any case (0x652a60: a hash of the name in upper
  case, then `_stricmp`). A name not registered is an error logged
  ("Can't find value named"); a variable the flag marks as affecting the
  simulation can't be changed from a file, but the program reads
  `config.cfg` and `myconfig.cfg` with that check off (the third argument
  to 0x660c10, 1).
- **Values** are matched as `%s`, `%d` or `%f` (through 0x6698d0), by
  the variable's type *(inferred)*; how a number of the other kind is
  taken isn't traced. Of the game's settings, 170 set reals (18 of them
  written as integers) and 28 integers.
- **Numbers** are made by LConfig's own reader (0x671700), not the C
  runtime's: a sign; the whole part as a 32-bit integer, in eights after
  a leading `0` not followed by the point, in sixteens after `0x` (the
  letters `A` to `F` only); then, for one in tens, each digit after the
  point adds its value shifted up 16 bits and divided, as integers, by
  10, 100 and on (0x6717ad), so the fraction is in 65536ths and each
  digit can lose most of one; the two added and stored as a float
  (**traced**: a watch at 0x671815 as the hosted program read
  `cfg_enginePerformanceSlope = 0.3333` saw 21,841/65,536, 0.333267,
  stored at 0x737440 as 0x3eaaa200, where `0.3333` as a float is
  0x3eaaa64c). Whether the reals' variables all go through it isn't
  traced; those Reluva reads so (below) do.
- The file's own header describes `INCLUDE file` and handler prefixes
  (`LOG:`, `CAM:`, `MAP:`); the file uses none of them.

## In Reluva

- `stlegacy::parseConfig` (`src/engines/stlegacy/formats/config.h`)
  reads a file into its statements, each with its kind, name, value and
  handler, and lists the lines it can't read. `ConfigFile::find` is the
  last `=` of a name in any case, outside a handler's lines.
- `stlegacy::GameFiles` reads `config.cfg` and then `myconfig.cfg` for
  `g_bUsePackFile`, the one setting Reluva uses yet
  ([game-files.md](../systems/game-files.md#reading-the-games-data)).
- `reluva-tool stlegacy config <game folder>` reads both, and says
  whether `db.pak` is used.
- `stlegacy::configNumber` makes a number's value as the reader does;
  the native game reads the engines' settings and `cfg_CameraFOV` with
  it. A fraction past 31 digits, where the program's divisor wraps to
  0, is left out; the program would fault there *(guessed)*.
- A string's value is taken between double quotes. How the program reads
  one isn't traced, and no file of the game's sets one *(guessed)*.

## Sources and checks

- **Where the facts come from:** the file itself; `Legacy.exe` 1.0's
  LConfig, by a linear disassembly, at the addresses above, and its
  messages.
- **How it was checked:** `reluva-tool stlegacy config` on 1.0, 1.1 and
  1.2, in the game-files test's `data` step: 198 settings, 46 written as
  integers and 152 as reals, no line unread. `stlegacy.unit.data` reads a
  file made for it, with each kind of line, a name in another case, a
  sign apart and a line it can't read, and numbers made as LConfig makes
  them, worked by hand.

## Open questions

- Which folder `config.cfg` and `myconfig.cfg` are read from, and how
  LConfig reads a string or a number into a variable of the other type.
