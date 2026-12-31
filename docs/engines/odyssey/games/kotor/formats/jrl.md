# Knights of the Old Republic: the journal (`.jrl`)

> **Status:** partial · **Code:** `src/engines/odyssey/formats/jrl.cpp` · **Checked on:** US 1.0, all 4 JRL files · **Confidence:** confirmed unless marked

## Overview

The journal lists the game's quests and the states each may be at. It
is a [GFF](gff.md) of kind `JRL `, version `V3.2`, resource type 2056.
Scripts and conversations' lines name a quest by its tag and put it at
one of its entries by the entry's ID
([journal.md](../systems/journal.md)).

- `global.jrl`, in `data/_newbif.bif`, holds the game's 101 quests and
  their 643 entries. The program reads it by the name `Global` as type
  0x808 (0x53a3e8, 0x5c2815) *(from the code)*.
- Three modules, `tar_m02ab`, `tar_m02ad` and `tar_m04aa`, hold a
  `module.jrl` in their `_s` RIM. One is empty; the others hold one
  quest, `Category000`, with entries 1 to 3. They look left over from
  the editor *(inferred)*. Whether the program reads them isn't known.

## Layout

The root holds one field, `Categories`, a list of the quests.

### A quest

| Field | Type | What it is |
|---|---|---|
| `Tag` | string | Its name for scripts and lines |
| `Name` | localised string | Its title in the journal |
| `Priority` | dword | 0 to 4: 14, 23, 39, 8 and 17 of the 101 |
| `Comment` | string | The writer's note |
| `PlotIndex` | int | A row of the plots' table, or −1 |
| `PlanetID` | int | The planet it's on, or −1 for none (27 quests) |
| `EntryList` | list | Its entries, below |

### An entry

| Field | Type | What it is |
|---|---|---|
| `ID` | dword | The state it is, as scripts and lines set it: 10, 20, 30, 50 and so on |
| `End` | word | 1 if reaching it finishes the quest: 182 of the 643 |
| `Text` | localised string | What the journal says at that state |
| `XP_Percentage` | float | A share of the quest's experience |

The fields and their meanings, save `PlanetID` and `XP_Percentage`,
match BioWare's description of the journal format for Neverwinter
Nights *(published)*. Every quest and entry in `global.jrl` has every
field.

## In Reluva

- `Journal` reads a JRL file's quests and their entries, and finds a
  quest by its tag, case ignored. A file of another kind is refused.
- `reluva-tool odyssey formats` counts them: `jrl: 4 files, 103 quests,
  649 entries, 182 of them ends`, with the conversations' lines that name
  a quest.
- `odyssey.unit.conversations`' `journal` case reads a quest of two
  entries built in the test, and refuses a file of another kind.

## Sources and checks

- The fields, their types and values come from the 4 files read by
  `odyssey gff` and `odyssey formats` *(confirmed)*.
- The meanings: BioWare's description of the Aurora engine's journal
  format *(published)*; the program's name for it, from the code.

## Open questions

- What `PlanetID`'s numbers name, and what `XP_Percentage` is a share
  of.
- Whether the program reads a module's `module.jrl`.
