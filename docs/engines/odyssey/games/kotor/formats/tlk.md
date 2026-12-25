# Knights of the Old Republic: the string table (`.tlk`)

> **Status:** decoded · **Code:** `src/engines/odyssey/formats/talk_table.cpp` · **Checked on:** US 1.0, `dialog.tlk` (49,138 strings) · **Confidence:** confirmed unless marked

## Overview

`dialog.tlk`, in the install's folder, holds the game's text: 49,138
strings, in English, 5,384,104 bytes. Other files name a string by its
index here, its string reference: columns of the [tables](2da.md) such as
`texpacks.2da`'s `strrefname`, and, by BioWare's documents, the
[GFF](gff.md) structures' localised strings and the
[sound sets](ssf.md) *(published)*. A string may name a sound too, most
often its voice.

It's as BioWare's talk table document for its Aurora engine has it,
version 3.0, but for what
[Against BioWare's document](#against-biowares-document) lists. There's no
`dialogf.tlk`: BioWare's document has one only for languages whose text
changes with the player character's gender *(published)*.

## Layout

### The header

20 bytes. The program reads them and checks the signature (0x41d516),
but not the version: for any but `V3.0` it reads entries of 36 bytes,
with no sound length (0x41dea1) *(from the code)*. BioWare's document has
no sound length in the tables before 3.0 *(published)*.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `TLK ` |
| 4 | 4 | `V3.0` |
| 8 | 4 | Language: 0, English in BioWare's table *(published)* |
| 12 | 4 | Strings: 49,138 |
| 16 | 4 | Offset of the text: 1,965,540, where the entries end |

### The entries

At 20, 40 bytes for each string, in the order of their references from 0:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Flags: see [The flags](#the-flags) |
| 4 | 16 | The sound's resref, NULs filling what the name doesn't; all NULs for none |
| 20 | 4 | Volume variance: 0 in all, and BioWare's document says it isn't used *(published)* |
| 24 | 4 | Pitch variance: 0 in all, and likewise not used *(published)* |
| 28 | 4 | Offset of the text, from the text's start |
| 32 | 4 | The text's length in bytes, with no NUL |
| 36 | 4 | The sound's length in seconds, a float: 0.0 in all |

### The flags

| Flags | Strings | With text | With a sound's resref |
|---|---|---|---|
| 7 | 48,535 | All | 32,494 |
| 6 | 398 | None | 359 |
| 0x8000 | 205 | None | None |

- Bit 0 is set on exactly the strings with text: BioWare's
  `TEXT_PRESENT` *(published)*.
- Bits 1 and 2 are set on every string but the 205, with a sound or
  not, and every length is 0.0. They're BioWare's `SND_PRESENT` and
  `SNDLENGTH_PRESENT` *(published)*. The program reads the resref and the
  length only where they're set (0x41dfa7, 0x41df7d) *(from the code)*.
  Here that comes to going by the resref alone.
- 0x8000 isn't in BioWare's document. Its 205 strings have no text and
  no sound, and are spread from 369 to 49,136. The program passes over a
  string flagged so, as if the table hadn't it (0x41defc)
  *(from the code)*. [Behaviour](#behaviour) says more.

### The text

- It runs from 1,965,540 to the end of the file, 3,418,564 bytes: each
  string's text straight after the one before, in order, none shared,
  with no gaps, the last ending at the end of the file.
- Every byte is 7-bit ASCII: none is above 0x7f, and none is a NUL. The
  only control byte is the line feed, 5,133 times; there's no carriage
  return.
- 786 strings hold names in angle brackets: `<CUSTOMn>` 683 times, n a
  number; `<FullName>` 125; `<FirstName>` 12; and 30 more names. Most
  are tokens for the program to fill in *(inferred)*.
  `stringtokens.2da` lists the words (`FullName`, `Man/Woman`), and
  `dialogtokens.2da` gives the buttons (`<abutton>`) a font code each. The
  program's data holds `CUSTOM` and `<UNRECOGNIZED TOKEN>` (0x736ca4,
  0x736cac) *(from the code)*. The `<CUSTOMn>` tokens are the scripts' to
  set, by routine 284 of the game's `nwscript.nss`, `SetCustomToken`
  *(inferred)*.

### The sounds

32,853 strings name a sound, 26,212 names in all. 26,912 of the 32,853
use all 16 characters, the shortest has 5, and 41 have capitals. Where
they are, by name, case ignored:

| Found | Strings |
|---|---|
| In `streamwaves/`, two folders down | 13,179 |
| At `streamwaves/`' top | 6,442 |
| In `streamsounds/` and `sounds.bif` | 647 |
| In `streamsounds/` alone | 52 |
| In `sounds.bif` alone | 5 |
| Nowhere in the install | 12,528 |

10,064 of the 12,528 not found begin with an underscore, where the voices
that are there begin with `n`; of the 10,065 that begin with an
underscore, one is found.

### Against BioWare's document

- Bits 1 and 2 of the flags are set on strings with no sound, and with
  no length.
- The 0x8000 flag isn't in it.
- Nothing else differs.

## Behaviour

How the program fetches a string by its reference (0x41ddf0):

- BioWare's reference for none is 0xFFFFFFFF *(published)*. It gives no
  text and no sound, and the fetch reports it found (0x41de50, 0x41e135)
  *(from the code)*.
- Any other loses its top 8 bits (0x41dea9) *(from the code)*. BioWare's
  document has bit 24 choose a module's own talk table *(published)*.
  This program doesn't look at it *(from the code)*.
- The reference is looked up in each talk table loaded, up to seven, in
  turn (0x41de71). A table it's past the end of, whose entry can't be
  read, or whose entry is flagged 0x8000, is passed over. If none has it,
  there's no text and no sound, and the fetch reports it not found
  (0x41e0f0) *(from the code)*. Which tables it loads besides
  `dialog.tlk` isn't known.
- Beside each table it tries one of the same name with `F` after it, for
  the feminine text, and uses the first for both when there's none
  (0x41d680) *(from the code)*. BioWare's document has `dialogf.tlk` so
  *(published)*. This release has none.
- A string the feminine tables haven't got is fetched again from the
  others (0x41df4c) *(from the code)*.
- The text is read only where bit 0 is set (0x41dfd2), and its tokens
  filled in when the caller asks (0x41d980) *(from the code)*.
- Only the text's start is checked against the file's end, and a string
  whose text starts past it reads as not found (0x41dffd)
  *(from the code)*.
- For each reference it makes the message "Invalid STRREF %d passed to
  Fetch" (0x736cc4), then drops it unshown *(from the code)*.

## In Reluva

- `TalkTable` (`src/engines/odyssey/formats/talk_table.h`) reads a talk table and
  keeps the whole file. `entry()` gives a string's entry as stored: its
  flags, sound resref, the two variances, the sound's length and its
  text. `fetch()` gives a string as the program fetches one, as
  [Behaviour](#behaviour) says: by the reference's low 24 bits, its text,
  sound and length only where the flags say so, nothing for one past the
  end or flagged 0x8000, and nothing, found, for 0xFFFFFFFF. It has the
  one table, so nothing is looked up in another.
- The text is given as stored, its tokens and line feeds in it; what
  code page it's in isn't settled, and every byte of this table's is
  ASCII.
- It rejects, saying why: a file with no `TLK ` signature; a version but
  `V3.0`, as no table of another is known; entries, the text's start, or
  any entry's text, with text or not, that run past the end, which the
  program would pass over or read short. In `dialog.tlk` the 603 strings
  without text have none.
- `reluva-tool odyssey tlk <dialog.tlk> [strref...]` prints the strings
  given, or all: each one's reference, flags, sound, length and text,
  its line feeds as `\n`, and for those given whether the game finds
  them. A reference is a number from 0 to 0xFFFFFFFF, or -1 for none.
- `reluva-tool odyssey tables-check <folder or file>...`, given the
  file, prints its counts: over `dialog.tlk` this page's, 49,138
  strings, 48,535 with text, 32,853 with a sound of 26,212 names, the
  flags' three values with their texts and sounds, 3,418,564 bytes of
  text with 5,133 line feeds and none above 0x7f, and no length or
  variance but 0.
- `reluva-tool odyssey formats <game folder> [-hash]` reads the
  install's `dialog.tlk` with its other formats and gives the same
  49,138 strings, 48,535 with text and 32,853 with a sound. `-hash` adds
  an MD5 of every string as `tlk` prints it, which the game-files test
  records.
- `odyssey.unit.tables` (`tests/engines/odyssey/unit/tables.cpp`) builds
  talk tables and reads every field of each entry, the variances among
  them. It fetches each kind of string and of reference, with strings
  whose flags leave out their text, sound or length, and checks each
  reject.

## Sources and checks

- **Where the facts come from:** the file, with BioWare's *Talk Table
  (dialog.tlk) File Format* (`TalkTable_Format.pdf`) as a lead
  *(published)*. The sounds' resrefs were looked up in the install's
  folders and archives, and `stringtokens.2da`, `dialogtokens.2da` and
  `nwscript.nss` read for the tokens. The program's check of the
  signature, its loading, its fetch and its data were read in
  `swkotor.exe` at the addresses given.
- **How it was checked:** a throwaway reader over every entry and every
  byte of the text. The counts are the reader's.
- **Reluva's reader** was run over `dialog.tlk`: every entry, as
  `reluva-tool odyssey tlk` prints it, is as two more throwaway readers
  read it, and `tables-check` gives this page's counts.

## Open questions

- Why 205 strings are flagged 0x8000, which makes the program pass them
  over. Its data holds the words 1, 2, 4 and 0x8000 in a row, between
  `TLK ` and `V3.0` (0x736c70 to 0x736c97) *(from the code)*. What reads
  them isn't found.
- Which talk tables the program loads besides `dialog.tlk`, into its
  seven places.
- Why 12,528 strings name a sound that isn't in the install, 10,064 of
  them with an underscore first.
- Which code page the program reads text in. This table has no byte above
  0x7f to tell. The program's data holds two lists of letters with
  accented ones among them, coded as Windows-1252 and Latin-1 code them
  (0x745714, 0x745774) *(from the code)*. What uses them isn't found.
