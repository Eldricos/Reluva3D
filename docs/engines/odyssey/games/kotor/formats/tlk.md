# Knights of the Old Republic: the string table (`.tlk`)

> **Status:** partial · **Code:** none yet · **Checked on:** US 1.0, `dialog.tlk` (49,138 strings) · **Confidence:** confirmed unless marked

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

20 bytes. The program reads them and checks the signature (0x41d516)
*(from the code)*.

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
  `SNDLENGTH_PRESENT` *(published)*. A reader can go by the resref alone.
- 0x8000 isn't in BioWare's document. Its 205 strings have no text and
  no sound, and are spread from 369 to 49,136.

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

## In Reluva

Not read yet: [phase 2](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** the file, with BioWare's *Talk Table
  (dialog.tlk) File Format* (`TalkTable_Format.pdf`) as a lead
  *(published)*. The sounds' resrefs were looked up in the install's
  folders and archives, and `stringtokens.2da`, `dialogtokens.2da` and
  `nwscript.nss` read for the tokens. The program's check of the signature, and its data,
  were read in `swkotor.exe` at the addresses given.
- **How it was checked:** a throwaway reader over every entry and every
  byte of the text. The counts are the reader's.

## Open questions

- What the 0x8000 flag means. The program's data holds the words 1, 2, 4
  and 0x8000 in a row, between `TLK ` and `V3.0` (0x736c70 to 0x736c97)
  *(from the code)*. What reads them isn't found.
- Why 12,528 strings name a sound that isn't in the install, 10,064 of
  them with an underscore first.
- Which code page the program reads text in. This table has no byte above
  0x7f to tell. The program's data holds two lists of letters with
  accented ones among them, coded as Windows-1252 and Latin-1 code them
  (0x745714, 0x745774) *(from the code)*. What uses them isn't found.
