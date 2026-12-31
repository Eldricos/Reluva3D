# Star Trek: Legacy: object definitions (`.odf`)

> **Status:** decoded · **Code:** `src/engines/stlegacy/formats/odf.cpp` · **Checked on:** 1.0, 1.1 and 1.2, all 1,670 `.odf` files, 25 `misc/gui_*.cfg` and 1,681 objects · **Confidence:** from the code; the files' contents confirmed unless marked

## Overview

Text files of `key = value` lines that define the game's ships, stations,
weapons, explosions and other objects, in `odf/` and its folders; the
interface's configurations, `misc/gui_*.cfg`, are in the same syntax.
ParameterDB reads them: an object by its name, opened through the
program's item cache ([where files are found](../systems/game-files.md#where-the-program-finds-a-file))
or, for a name ending in `odf`, from [`db.pak`](pak.md), which holds them
all already read. An object's file may include others, which give it
the keys it doesn't define itself.

## Layout

The loose reader (0x62e100) reads the file whole, makes it a C string
(so a NUL ends it), and goes through it once, changing it in place:

- **A line** ends at an LF. When the next character is a space or a tab
  the LF is made a space, and the line goes on: a value can run over
  lines. Else the LF is made a NUL. A CR is kept, as the value's last
  character.
- **A record** is the first `=` on a line: the key is from the line's
  start to it, with the spaces and tabs before the `=` dropped and its
  letters lowercased; the value is from the first character after it but
  spaces and tabs, to the line's end. Another `=` on the line is the
  value's. A line with no `=` (`[Section]` lines, comments) gives
  nothing.
- **There are no comments**: a line of `// key = value` is a record whose
  key starts `//`, and `// text` after a value is the value's. Readers
  of a value stop where they stop (below), so the game's trailing
  comments are harmless.
- **An include** is a line starting `#include`, in any case (by
  `_strnicmp`, so `#include` with anything after it): its name is
  between the next two `"`, even past the line's end, as the lines after
  aren't split yet (0x62bf40). With no closing quote the program faults;
  Reluva refuses the file. The line gives no record.
- **The includes** are read after the file, in their order, each with its
  own includes, depth first, from the loose files: a loose file's
  includes are never taken from the pak.

### Keys

An object's records go into a table of 64 buckets (0x62c330), the file's
own first, then each include's: a key already there is refused, so
**the first definition wins**: the object's over its parents', an
earlier include's over a later one's, and a file's first line of a key
over its others. A lookup lowercases the key asked for (0x62c490).

### Values

The getters read the value's text from its start, and stop where the C
library's functions stop:

| Address | Reads | How |
|---|---|---|
| 0x62c510 | an integer | `atoi`: blanks, a sign, digits; past 32 bits it wraps |
| 0x62c550 | a real | `atof` to a `float`, through 0x62bec0, which sets the C library's locale to "English" around it when the game's language isn't |
| 0x62c590 | true or false | the whole value `true` or `false` by `_stricmp`, else `atoi` not 0. A CR at the value's end makes neither word match |
| 0x62c710 and others | a name or text | between the first two `"`; none is taken as no value |
| 0x62c610, 0x62c000, 0x62c9d0 | three, three, four reals | `sscanf` with `%g,%g,%g`; `%g%g%g`; `%g%g%g%g` |
| 0x62c050, 0x62c0d0 | three, two integers | `%d%d%d`, `%d%d` |

In the game's loose files, the values by what they look like (for keys
not starting `/`): 8,602 quoted strings and 1,998 of several, 8,156
integers, 7,160 reals, 681 `x,y,z`, 878 of three numbers and 1,169 of
four or more, 7 of two, 69 empty, 13 other.

### Weapons and damage

The keys the damage and weapons go by, read by the classes at the
addresses given ([combat.md](../systems/combat.md) has what they do):

| Object | Key | Read | Unless given |
|---|---|---|---|
| a craft | `hasHull`, `hasShields`, `hasEngines`, `hasSensors`, `hasWeapons` | true or false (0x4c8f74 to 0x4c90ef) | false |
| a craft | `hullLevel`, `shieldsLevel` | integers (0x490b03, 0x48f616) | 1000 |
| a craft | `shieldRechargeRateModifier`, `shieldDisableTime` | reals (`ShieldClass` +0x44, +0x50) | 1; `g_timeShieldsDown` |
| a craft | `hasHullPlating`, `receivesRandomSystemDamage`, `is_starbase` | true or false (+0x25c, +0x250, +0x279) | false, true, false |
| a craft | `photonHullDamageReduction`, `repairRate` | reals (+0x254, +0x320) | 1, 0 |
| a craft | `weapon1` and on | names, until one isn't there | |
| a weapon | `classLabel`: `cannon` or `launcher` | its class | |
| a weapon | `weaponType` (`phaser`, `photon`), `ordName` (its shot's definition, whose `classLabel` `pphaser` makes a pulse) | a word, a name (0x63afdd, +0x14) | |
| a weapon | `fireArc`, `range`, `shotDelay`, `weaponDamage`, `hitChance` | reals (+0x338, +0x344, +0x3d4, +0x340, +0x348) | 40, 0, 0, 3, 1 |
| a weapon or its shot | `shotSpeed`, `lifeSpan` | reals | 0 |

A key spelled otherwise is another key: STL12's ambusher has
`hasshield` in its own file, which nothing reads, and its shields from
`hasShields` in its includes.

## In Reluva

- `stlegacy::parseOdf` (`src/engines/stlegacy/formats/odf.h`) reads a
  file as 0x62e100 does, giving its records, its includes, and the text
  and offsets the pak would hold; `OdfTable` keeps an object's keys,
  first one winning; `odfInteger`, `odfReal`, `odfBool`, `odfQuoted`,
  `odfReals` and `odfIntegers` are the getters.
- `stlegacy::GameFiles::readOdf` (`src/engines/stlegacy/game_files.h`)
  opens an object by name, from the pak or the loose files as the program
  would ([game-files.md](../systems/game-files.md#reading-the-games-data)).
  An include that is being read already is passed over and listed: the
  program would recurse until its stack ran out. None of the game's
  does.
- `reluva-tool stlegacy odf <game folder>` reads every object the pak or
  the item cache's folders hold by its name, and again from the loose
  files alone, comparing the two; then every loose `.odf` and
  `misc/gui_*.cfg` on its own, with the census of values above.
  `reluva-tool stlegacy odf <game folder> <name>` shows one object's
  files and keys.
- The data viewer's ODFs page shows each object's files and keys, from
  the pak or the loose files alone
  ([viewer.md](../systems/viewer.md#in-reluva)).
- `stlegacy::readCombatDefinition` (`src/engines/stlegacy/game/combat.h`)
  reads the weapons' and damage's keys above.
- Where the program walks back over the blanks before an `=` with no
  stop, past the line's start on a line of blanks and `=`, Reluva stops
  at the line's start. No game file has such a line.

## Sources and checks

- **Where the facts come from:** `Legacy.exe` 1.0's ParameterDB, by a
  linear disassembly, at the addresses above; the files themselves, every
  one read, and [`db.pak`](pak.md), which holds what the program's own
  reader made of each.
- **How it was checked:** `reluva-tool stlegacy odf` and `pak` on 1.0,
  1.1 and 1.2 (the same files in each), in the game-files test's `data`
  step: 1,695 files read, 30,429 records; 1,681 objects, all from the pak,
  84,465 keys; from the loose files alone, 1,669 the same and 12 with no
  loose file, 5 includes not found. Each of the 1,670 loose files rebuilds
  its pak entry byte for byte. `stlegacy.unit.data` reads files made for
  it: continued lines, a second `=`, includes in any case and over a
  line, a NUL, keys' case, the first key winning, and the getters' edge
  cases.
- The getters' rounding is the C library's, not compared with Visual C++
  7.1's on the original *(inferred)*
  ([UNCONFIRMED.md](../UNCONFIRMED.md#inferred)).
