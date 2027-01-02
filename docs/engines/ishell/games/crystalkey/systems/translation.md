# The Crystal Key: translations

> **Status:** done · **Code:** `src/engines/ishell/translation.cpp`, `src/engines/ishell/formats/document.cpp` (each string's place), `src/engines/ishell/game/draw.cpp` (fields in the code page), `src/engines/ishell/controls.cpp` (typed letters), `src/engines/ishell/tools/play.cpp` (`-translation`, `fields`) · **Checked against:** an import of the English 1.1 release, with the steps below · **Confidence:** confirmed

## Overview

A translation pack ([translation.md](../../../../../common/translation.md))
gives what the title's fields show in another language. Reluva writes it
into copies of the documents that show it. It puts them loose in the
`Content` of a folder it reads above the mods' layers, and the runtime
reads them in place of the archive's ([content.md](content.md)). The
fields are drawn in Reluva's stand-ins for Arial and Times New Roman, so
the pack's letters are drawn from TrueType faces, not from a bitmap font.

## How it works

### What is shown

A field shows strings of two kinds
([documents.md](../formats/documents.md)):

- a `cField`'s `Text`: 78 strings in 9 documents (the CD prompts, and the
  save and restore pages);
- a `cFieldTextCommand`'s `Value`, which a script writes into the field
  its `Target` names: 13, the prompts for one CD or the other.

The T45 audit counted only the first kind. A `cFieldCookieCommand` (92
of them) fills a field from a cookie, such as a saved game's name, which
is the player's own and not the game's text. Every other string is a
cookie's name or value, a token, an element's name or a URL, which the
scripts compare and the player never sees.

| Table | File | Keys | Lines |
|---|---|---|---|
| `fields.tsv` | `reluva/fields.txt`, a file of Reluva's own | the text's English | 9 |

- **Each text once:** the wrong CD's prompt is in six fields, and the
  save page's texts are in two. A pack has a line for each different text, keyed
  by its English. The pack's line is written into every document that
  shows it.
- **Left out:** `<Empty>`, the free slots' text. The restore page's script
  compares a slot's text with it (`cIfCookieCommand`, `Value is
  "<Empty>"`), and the saved games' table holds it for each free slot.
  Translated, a free slot would no longer be taken for one. The slots'
  numbers (`1:` to `10:`) have no letters, so they aren't offered.
- **Typed:** the save page's name box takes what the player types. The
  original took it from Windows in its ANSI code page, and keeps the bytes
  in `gmsv.tab`.
- **Not translated:** the words in pictures and films. The `Scripts`
  documents are the authoring tool's own and are never shown.

## In Reluva

### How a translation is written

- **In place:** the parser keeps each string's place in its document
  (`Value::at`, `Value::size`). The string is replaced there, and the
  rest of the document is kept byte for byte.
- **Code page and escapes:** the translation is written in the pack's
  code page (Windows-1252, 1250, 1251 or 1253). A quote and a backslash
  get a backslash before them. Every byte that isn't printable ASCII is
  written as `\$` and its hex (`\$E9` for é in Windows-1252), the
  documents' own byte escape.
- **Only what changes:** a document none of whose fields the pack
  changes isn't written, and a pack that changes nothing adds no folder.

### How it's drawn and typed

- **Drawn** (`Runtime::setLetters`): a field's bytes are taken as letters
  of the pack's code page, Windows-1252 without a pack, and drawn as
  those letters. The faces are Liberation Sans and Serif, built in. They
  have the letters of all four code pages, Cyrillic and Greek included.
  A Latin letter with an accent that a face lacks is built from its
  letter and the accent. A letter the faces have nowhere is drawn from
  the pack's `font.ttf`, where it brings one. `translation-check` counts
  the letters in the same way.
- **Measured:** a field wraps its text as it draws it (`fieldLines`). The
  check counts the lines a translation takes in the field it is shown in,
  against the lines the field's height holds, cut where a later, shown,
  opaque field drawn over it starts (the save page's prompt under the
  saved game's name box, found in T70's shots; a picture over a field
  isn't held, as whether it covers it is in its pixels), and names a
  word wider
  than the field, which the field clips at its edge (from the code). The
  room is the field's width, or the English's widest row where that is
  wider. A field's width the game adjusts as it plays (`GetDataWidth`)
  isn't known to the check, which takes the width the document gives.
- **Typed** (`Controls::setCodePage`): what the player types is taken as
  bytes of the pack's code page, as Windows gave the original its typing.
  A letter the code page hasn't got is left out.
- **Saved games' names:** the launcher lists them from the bytes in
  `gmsv.tab`, read in the code page of the profile's translation.

## Sources and checks

- **Unit tests** (`ishell.unit.translation`):
  - which texts are offered: once each, with the free slot and the
    numbers left out, and the command's prompt in its field's font;
  - a pack written into each document that shows its text, with its
    quotes and bytes escaped;
  - a Cyrillic pack written in Windows-1251;
  - a pack that changes nothing adds no layer;
  - a field's one line measured;
  - a byte drawn as a letter of each code page;
  - typing in Windows-1251 and 1252;
  - the saved games' names in each code page.
- **With the game's files** (`ishell.gamedata.translation`): the export
  of all 9 lines is made again with none new, and checked. The English as
  its own translation finds nothing to report.
- **Played** (`ishell.gamedata.translation-play`): the whole game is
  played by the play step's moves with a made-up translation of every
  line (`play -translation`). Every move does as it did. The restore and
  save pages' fields (`playthroughs/translation.txt`) say the made-up
  lines. With the English as its own translation, the play is the game's
  own.
- **Made-up packs:** in Cyrillic, Central European and Greek, every
  letter is drawn by the faces, with no `font.ttf`. The two longest
  lines, with the made-up packs' padding, take three lines where the
  field holds two. The check names them, as it should.
