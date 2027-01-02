# Star Trek: Birth of the Federation: translations

> **Status:** done · **Code:** `src/engines/botf/translation.cpp`, `src/engines/botf/formats/lexicon.cpp` (its code page), `src/engines/botf/formats/font.cpp` (`letters`, `addLetters`), `src/engines/botf/ui/assets.cpp` (`setLettering`), `src/engines/botf/tools/screens.cpp` · **Checked against:** an import of the English retail release, with the steps below · **Confidence:** confirmed

## Overview

A translation pack ([translation.md](../../../common/translation.md))
gives the screens' words in another language. Reluva writes it into a
copy of `lexicon.dic`, put loose in a folder it reads above the mods'
layers, where the engine reads it in place of the archive's
([content.md](content.md)). The game's fonts lack most letters past
ASCII, so the letters a pack needs are added to them as Reluva loads
them, built of their own glyphs or made from the pack's `font.ttf`.

## How it works

### What is shown

The screens Reluva plays (the main menu, Options, Load Game, the Hall of
Fame, multiplayer setup, game setup and empire selection) take their
words from `lexicon.dic` ([lexicon.md](../formats/lexicon.md)): 47 of its
1,460 entries (T52). The rest are the game's after a new game's start,
which the engine doesn't play yet.

| Table | File | Keys | Lines |
|---|---|---|---|
| `lexicon.tsv` | `lexicon.dic` | the entry's number | 1,460 (the empty entries left out) |

- **All of the file:** a pack has every entry, so it is ready for the
  screens to come; only the 47 are seen now.
- **The game's code page:** the English has no byte past 0x7F; the
  German release's text is Windows-1252 (T52). Reluva reads the game's
  in Windows-1252 and a pack's in the pack's code page.
- **Not translated:** the main menu's and the screens' buttons, and
  their titles but Options' *Volume Control*, are pictures of words.
  The 22 `.tdb` tables' 3,394 strings (the empires' and the galaxy's
  descriptions, the names) are shown by no screen Reluva plays, so no
  table offers them yet ([tdb.md](../formats/tdb.md)). The few clips the
  screens play from `english.snd` (a game set up, an empire chosen) have
  no words on file, so there are no subtitles to draw.
- **Typed:** Multiplayer Setup's names and password, and Save Game's
  description. The engine saves no game yet, so no description is
  written.

### The fonts

The 21 `.fnt` fonts each have 120 glyphs: ASCII and 26 others
([fnt.md](../formats/fnt.md)). They lack 56 of Windows-1252's 74 letters
past ASCII, and every Cyrillic and Greek one. The 28-point sets of four
empires have empty cells for small letters. The screens Reluva plays
draw with the fonts their layouts name and `human15.fnt`, the main
menu's version line: `human15.fnt`, `human20.fnt` and `human28.fnt`, the
last for Options' title alone.

## In Reluva

### How a translation is written

- **lexicon.dic** (`fill`): the strings are written in the entries'
  order, each ending in a zero and in the pack's code page; then the
  table, its unknown first u32 kept, the count, and each entry's offset
  and length counting the zero, as the release lays it out. An entry the
  pack doesn't translate keeps its bytes.
- **Only what changes:** a pack whose `lexicon.dic` is the game's adds no
  folder (`translateFiles`).
- **Where:** in the profile's cache folder (`.reluva-cache/translation`
  in its save folder), emptied first; the tools write theirs in the
  system's temporary folder.

### How it's drawn and typed

- **Read** (`Lexicon::load`): in the pack's code page, Windows-1252
  without a pack.
- **Drawn** (`addPackLetters`, given to `Assets::setLettering`): each
  font, as it is loaded, gets a glyph for each letter of the pack's code
  page from 0x80 to 0xFF it lacks. It is built of its own glyphs where a
  letter and its accent are there (BitmapLetters), else made from the
  pack's `font.ttf` fitted to the font. The added glyphs are drawn in
  cells below the font's sheet, grey for the font's colour, one pixel
  apart, and advance a pixel past their width as the game's do. A letter
  the font has keeps its glyph.
- **Checked** (`letters`): `translation-check` counts a line's letters
  against every font the screens draw with, as an entry may be shown in
  any, and Options' title against `human28.fnt` alone (`Options' title`).
  A space counts as drawn: the fonts move the pen for it, with no glyph.
- **Sheets** (`bitmapFonts`): `translation-fonts` measures the fonts the
  screens draw with and draws the letters a pack's `font.ttf` makes for
  each.
- **Measured** (T61): each entry the screens Reluva plays draw is held
  against the text box each draws it in, in that box's first font with
  the pack's letters added, as `LayoutScreen::drawTextAt` draws it.
  Each is measured as `fill` gives it to the game, in the pack's code
  page, where a letter the code page lacks is a `?` (T70: game setup's
  *Irregular* past its field, with letters Windows-1252 lacks measured
  as the font's narrower space, was passed).
  Single lines are measured against the box's text width: Reluva draws
  them uncut, so a longer one runs past the box. Empire
  Selection's description is wrapped to the width and counted in rows
  against its height, which cuts it. A level is measured after its
  number ("1 BEGINNING"), and game setup's timers' None in capitals.
  Options' title is held to its box in `human28.fnt`, 160 pixels. The
  places are those of `options_screen.cpp`, `setup_screen.cpp` and
  `empire_screen.cpp` (from the code); a save's description is the
  player's, as no game is saved yet. The English, held up as its own
  translation, fits everywhere. The made-up pack has 11 lines too long:
  the title (176 pixels), the two timers' labels (155 and 138 to 131),
  game setup's IMPOSSIBLE and DOMINATION (97 and 92 to 91), level 3
  (96 to 95) and all five descriptions (17 to 19 rows to 14).
- **Typed:** a typed letter is kept where the field's font draws it
  (`LayoutScreen::typeInto`), so the pack's added letters can be typed.

## Sources and checks

- **Unit tests** (`botf.unit.translation`):
  - *lexicon*: the entries offered, the empty one left out, in UTF-8 from
    Windows-1252; one written back in its code page, the file laid out as
    the game's; a Cyrillic one read in Windows-1251; a file too short
    refused;
  - *added letters*: the font's own letters, its space among them; a
    letter added, drawn, measured, and one it has left as it is;
  - *translate files*: a pack's `lexicon.dic` written over the game's and
    read through `stbof.res`, and no folder without a pack.
  - *too long*: Options' title one pixel too wide for its box told, and
    one that fits not; the description wrapped to three rows where its box
    holds two; a level measured after its number; an entry no screen draws
    not told.
- **With the game's files** (`botf.gamedata.translation`): the export of
  all 1,460 lines is made again with none new, and checked with nothing
  to report. The English as its own translation finds nothing to report.
- **Drawn** (`botf.gamedata.translation-play`): `reluva-tool botf
  screens` draws each screen as it opens and checksums it. With a made-up
  translation of every line, Options, game setup and empire selection
  are drawn otherwise; the other four draw no lexicon line as they open
  on a fresh install. With the English as its own translation, every
  screen is the game's.
- **Made-up packs** (by hand, 2026-12-31): the Cyrillic pack with
  DejaVu Sans as its `font.ttf` checks with nothing to report, and
  Options shows its lines in Cyrillic. Without a `font.ttf`, its letters
  can't be built of the fonts' own. The Latin pack's letters past
  Windows-1252 (`č`, `ğ`, `ł` and the rest) can't be written in its code
  page, and `Å` can't be built: no glyph of the fonts has a ring to lend.
  The check names each.
