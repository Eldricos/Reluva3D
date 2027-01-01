# Star Trek: New Worlds: translations

> **Status:** done · **Code:** `src/engines/newworlds/translation.cpp`, `src/engines/newworlds/formats/string_table.cpp` (`write`), `src/engines/newworlds/formats/fif.cpp` (`letters`, `addLetters`, `setFontLettering`), `src/engines/newworlds/game/mission_script.cpp` (`scriptLines`, `setScriptWords`), `src/engines/newworlds/tools/game_run.cpp` (`--translation`), `src/engines/newworlds/tools/play.cpp` (`briefing-shots -p`) · **Checked against:** the English retail install, with the steps below · **Confidence:** confirmed

## Overview

A translation pack ([translation.md](../../../common/translation.md))
gives the campaign's and the tutorials' words in another language.
Reluva writes the string tables and mission lists it changes into a
folder it reads above the mods' layers, where the engine reads a table
in place of the archive's member of that name ([content.md](content.md)).
The lines of Reluva's own mission scripts are given to the scripts as
they run. The game's text is UTF-16 and its fonts are by code point, so
a pack's letters go in as they are, in any script; the letters the two
fonts lack are added to them as Reluva loads them, built of their own
glyphs or made from the pack's `font.ttf`.

## How it works

### What is shown

| Table | Files | Keys | Lines |
|---|---|---|---|
| `strings.tsv` | the missions' string tables, `str/eng/miss/*.stb` ([stb.md](../formats/stb.md)) | the string's id | 858, in 44 tables |
| `missions.tsv` | `level.dat` and `kapla.rse` ([level.md](../formats/level.md)) | the mission's short name | 50 titles |
| `reluva.tsv` | Reluva's mission scripts (`reluva.txt`) | the English | 602 |

- **The tables:** those a mission of either list names for any side
  (`missionTableName`): 44 of the 47. The other three are shown by
  nothing Reluva plays: `cvr01.stb` and `cvr02.stb`, which no mission
  names (the C missions share `cvr03.stb`), and the front end's
  `frend.stb`, as the front end is drawn from `STNW.exe`'s dialogs
  ([front-end.md](front-end.md)). They hold the briefings' pages, the objectives and the
  reasons for failing. Their strings keep their markup: a page's
  `~HEADING~`, `\n` and the `%d` codes.
- **The titles:** once each, under the first list that has it:
  `level.dat`'s 39 (its commented-out bonus missions among them), then
  the 11 only `kapla.rse` has (the head-to-head maps, among others).
  `kapla.rse`, which the front end's list is read from, is given the
  translation of each title it shares with `level.dat`. A title can't
  hold a line end.
- **The scripts' lines:** each message's text and its sender as shown
  (`Intelligence`, `Incoming transmission from Narok`). A text's `{1}`
  and `{site:...}` codes are filled in after it is translated, so a
  translation keeps them.
- **Not translated:** the panels' labels and titles (*COLONY DETAILS*,
  *TRICORDER*, *MISSION OBJECTIVE*), drawn from Reluva's own constants
  in the game's words, and `STNW.exe`'s about box, credits and network
  line: no table offers them yet. The front end's pictures of words stay
  as they are.
- **Spoken:** the briefings' 372 clips have no subtitles: each step's
  page is on screen as its clip plays ([briefings.md](briefings.md)).
- **Typed:** nothing Reluva plays takes typed text; its multiplayer
  isn't played yet.

### The fonts

The engine draws a pack's text with two of the 12 fonts
([fif.md](../formats/fif.md)): `fe8pt`, the front end's (the mission
titles in its list), and `fe5pt`, the briefing pages', the panels' and
the messages'. Both have Latin-1 but for 127 to 160; `fe5pt` holds
capitals in its small letters' places. Each line is checked against
both. `fepnttle`, the panels'
titles', draws only Reluva's English.

## In Reluva

### How a translation is written

- **String tables** (`fill`, `StringTable::write`): the table is written
  again with its strings in their order, each in UTF-16 ending in a zero;
  a letter past U+FFFF as a surrogate pair. A string the pack doesn't
  translate keeps its text, so a table the pack leaves alone is written
  as it was read.
- **Mission lists:** a translated title replaces the text after a line's
  second comma; the other lines, the comments and the line ends are kept.
- **Only what changes:** a table or list the same as the game's is not
  written; with none changed no folder is added (`translateFiles`).
- **Where:** in the profile's cache folder (`.reluva-cache/translation`
  in its save folder), emptied first, a table at its name in the archive
  (`str/eng/miss/fed01.stb`); without a profile, in the system's
  temporary folder.

### How it's drawn

- **Read:** the tables' strings as UTF-8, as for the game's own; the
  lists' titles as their bytes, UTF-8.
- **The scripts** (`setScriptWords`): a message's text and sender are
  looked up by their English as a run says them; one the pack hasn't
  stays English.
- **Drawn** (`addPackLetters`, given to `setFontLettering`): each font,
  as `loadGameFonts` reads it, gets a glyph for each letter of the pack's
  text it lacks, built of its own glyphs where a letter and its accent
  are there (BitmapLetters), else made from the pack's `font.ttf` fitted
  to the font. The added glyphs are drawn in rows below the font's
  image, a pixel apart. A letter the font has keeps its glyph.
- **Small letters as capitals:** where a font's own a to z are its
  capitals, as `fe5pt`'s are, a small letter made from `font.ttf` is
  made as its capital: one made small, in the five rows of `fe5pt`'s
  capitals, is too small to read, and `ğ` came out a solid block (seen
  in T58). `fe8pt` has small letters of its own, and gets small ones.
- **The fonts' background:** a font's cells are taken as clear where
  they hold their commonest value: 1 in `fe5pt`, not 0, so letters made
  for it fit its own (`GameFont::letters`).
- **Made-up lines** (`madeUpMarks`): end in `]` but open with nothing, as
  a page's `~HEADING~` is read only where it opens its string.
- **Checked** (`letters`): `translation-check` counts a line's letters
  against both fonts. A letter drawn in its plain form, as the game's
  own curly quotes are drawn as straight ones (`GameFont::glyph`),
  counts as drawn.
- **Sheets** (`bitmapFonts`): `translation-fonts` measures `fe5pt` and
  `fe8pt` and draws the letters a pack's `font.ttf` makes for each, small
  letters as the TrueType has them.
- **Measured** (T62): `translation-check` holds each line to the room
  where the game cuts it, in `fe5pt` with the pack's letters added,
  wrapped at spaces as the HUD wraps it (`wrapText`, from the code). The
  rooms are `mission_ui.h`'s, which the screens draw with too:
  - a briefing page's heading, one line in 160 pixels, and its text, 108
    pixels of lines under it. Only the pages a briefing's steps show are
    measured (`briefingScript`): a table's strings after its last
    heading, its messages and objectives, run together into a page no
    step shows;
  - an objective's row on COMMAND, 244 pixels wide and 42 high, as
    `MISSION OBJECTIVE: ... - INCOMPLETE`;
  - a script's message on COMMUNICATIONS, 232 by 46 pixels, its first
    line a line below its sender's, and its sender, in capitals with its
    colon, one line in 232 pixels. A position (`{a}`, `{b}`) is measured
    as three digits and a site as `<000:000>`, as said; a unit's name,
    `{1}`, as written.

  The mission's report grows to hold its lines, and the headings,
  senders and titles drawn elsewhere aren't cut, so those aren't
  measured. The English, held up as its own translation, fits
  everywhere, once five of Reluva's own messages were made shorter to
  fit their four lines (C1's attack from the south, C9's two, C11's
  two). The made-up pack has 104 lines too long: 82 messages, 6
  senders, 13 objectives and 3 briefing pages. A made-up line's fill-ins
  are made up with it (`{śíťë:...}`), so play doesn't fill them in; a
  translator keeps them as they are.

## Sources and checks

- **Unit tests** (`newworlds.unit.translation`):
  - *string table*: a table written as it was read, a string changed and
    read back, one past U+FFFF among it;
  - *adapter*: the tables the lists name offered, the front end's not; a
    title once, under its first list; a title written into its line,
    comments and line ends kept, one with a line end left out; a table's
    string written by its id;
  - *translate files*: a pack's table and lists written as a layer and
    read through the archive and `readLevels`, `kapla.rse` given
    `level.dat`'s title, the pack's letters gathered; a script's sender
    said translated; no folder without a pack;
  - *font letters*: a font's own letters, one added in a row below its
    image and measured, one it has left as it is;
  - *made capitals*: `ж` made of a pack's TrueType as `Ж` for a font
    whose small letters are its capitals, and as `ж` for one with its
    own;
  - *too long*: a briefing page's heading a pixel too wide and its text
    a line too many, an objective's row, a message's sender and text,
    each against one that just fits; a page no step shows not told; a
    position measured as three digits.
- **With the game's files** (`newworlds.gamedata.translation`): the
  export of all 1,510 lines is made again with none new, and checked with
  nothing to report. The English as its own translation finds nothing to
  report, none of it too long.
- **Drawn** (`newworlds.gamedata.translation-play`): `game-run -m C4 -m
  F1` plays the tutorial and the first Federation mission as the `game`
  step does. With the English as its own translation, every point's hash
  is the game's. With a made-up translation, C4's communications panel
  shows its script line made up, and every point but C4's briefing, a
  picture, differs. The made-up pack's Latin Extended-A letters
  (`ğ`, `ł` and the rest) can't be built of the fonts' own, as no glyph
  has a breve or a stroke to lend, and it has no `font.ttf`: the check
  counts 1,358 such lines, and 104 too long for their room.
- **By hand** (2026-12-31): the made-up Cyrillic pack, with DejaVu Sans
  as its `font.ttf`, checks with nothing to report. `game-run` shows C4's
  communications line in Cyrillic, and `briefing-shots -p` F1's pages,
  each `~HEADING~` and text, in `fe5pt`. Its small letters are drawn
  small, where the font's own Latin are all capitals. A made-up line's
  padding has no spaces to wrap at, and runs out of its page.
