# SimAnt: translations

> **Status:** partial · **Code:** `src/engines/simant/translation.cpp`, `src/engines/simant/database.cpp` (SHARED read and written), `src/common/resource_text.cpp` (the dialogs), `src/common/ne.cpp` (a resource moved), `src/engines/simant/host.cpp` (the program run), `src/emulation/x86/win16_input.cpp` (typed text) · **Checked against:** the English 1.34 install, with the steps below · **Confidence:** from the code unless marked

## Overview

A translation pack ([translation.md](../../../common/translation.md))
gives the words SimAnt shows in another language. Most are in its
`SHARED` database: the messages, the tutorial's speech bubbles, the info
texts and the menus. The rest are the program's own: 49 lines in its
data segment and its two dialogs. Its help has words of its own too.
Reluva writes each where the game reads it, so the game shows the pack's
words with no change to its code.

Not covered yet (T50c): the game's fonts stop at `ÿ`, so a letter past
it is drawn as `?`. The program saves and opens a file whose name has a
letter past ASCII with `_` for it.
Not covered at all: "Click here to continue" and the window titles in
the `WINGANT` and `MWINNT` window records, whose layout isn't known; and
words in pictures.

## How it works

### The databases

`SHARED`, `WINGANT`, `MWINNT` and `SOUND` are each an index (`.NDX`) and
its records (`.DAT`); the loader is at `7:86d2`.

- **The index:** a 20-byte header whose first two bytes are the count
  (lowest first), then 8 bytes a record: its place in the `.DAT` (4
  bytes), its number (2), its kind (1) and its flags (1). Bit 0 of the
  flags is a packed record (tested at `7:87a2`). `SHARED.NDX` is 4,164
  bytes: the header and 518 records.
- **The records:** a 14-byte header (`0x12345678`, the count in 2
  bytes, the size less 14 in 4, and 4 zero bytes), then each record in
  the index's order: `0x12345678`, 2 zero bytes, its length in 4, and
  its body.
- **A packed body:** its unpacked size in 2 bytes, then Okumura's LZSS:
  a ring of 4,096 bytes, all spaces, written from `0xfee` (made ready at
  `7:a62a`). A flag byte, its bits from the lowest, tells each next item:
  1 a byte as it is, 0 a reference of 2 bytes, `b0 | (b1 & 0xf0) << 4`
  its place in the ring and `(b1 & 0xf) + 3` its length (`7:a668`). The
  packer is at `7:a40b`. All 1,507 records of the four databases unpack
  to the sizes they give.

### What is shown

In `SHARED` (*confirmed* on screen with a made-up pack):

- **Lists** (kind 4), 119: a count (2 bytes, highest first), then each
  string as a length byte and its letters. The tutorial's bubbles mark
  a line's end with a written `\n`, a backslash and an `n`. List 2100
  is the names of the Mac fonts, Chicago, Geneva and Monaco, which
  aren't shown; lists 1800 and 1050 hold some of the program's own
  names among their words.
- **Texts** (kind 10), 94: letters ended by a 0, a line ended by a CR.
  Some have bytes after the 0 (record 212 has 481), which are kept.
- **The menus** (kind 6, number 0): a list of 4-byte places, one for
  each menu and ended by 0, each the place of a list of the places of
  its items' strings, also ended by 0. The first list is the bar's
  names (`&File` and on); `---` is a line between items. There are 41
  strings.

The lists and texts are Mac Roman, drawn by the game itself with its
own fonts `FONT1` to `FONT4` (Mac `FONT` resources). The menus are
Windows', drawn by it in its code page. `FONT1`, `FONT2` and `FONT4` end
at `0xFF`, `FONT3` at `0xD8` (`ÿ` in Mac Roman). The game's width
measure (`7:acc6` to `7:ad2d`) reads a letter's width from the font's
table without a check, so a byte past a font's last letter reads past
its table: a made-up pack's `Ÿ` (`0xD9`) stopped the program with a read
past its data at `00c7:ad13`.

The program's own words are in its data segment, 10, each ended by a 0:
the messages Windows shows in a box (`Do you want to save the current
ant hill?` at `10:165c`, `%s\nSaved correctly` at `10:1840`), the
titles of those boxes, the Pause item's two names (`10:0900`,
`10:0911`), and the file dialogs' titles and file type. The speed and
bookmark messages (`10:014b` to `10:01bc`) go to the same routine
(`1:92c0`, given `Game speed now slow.` at `1:0752` and
`Bookmark has been placed.` at `1:0962`), and are drawn by the game's
fonts (*inferred*: the ribbon's message line draws `Game Paused` with
them; these weren't seen on screen). Its other words are names, file
names and messages for its makers, and aren't in a pack.

Its two dialogs, `OPEN` and `SAVEAS`, are Windows 3 templates: 8-bit
text, unaligned, an item's class a byte from `0x80` or a name.

## In Reluva

### What a pack holds

Three tables:

- **`shared.tsv`:** `shared.dat` lines, keyed `list <number> <n>` (from
  1; an empty string keeps its place but isn't a line), `text <number>`
  and `menu <n>` (a `---` isn't a line). A written `\n` and a text's CR
  are each a line's end in the table.
- **`program.tsv`:** `simantw.exe` lines, keyed by their place
  (`10:165c`) and `dialog <name>.<n>` (from 0, the caption first).
- **`help.tsv`:** the help's words, as for the other games' helps.

The real game gives 2,409 lines: 769 in `shared.tsv`, 60 in
`program.tsv` (49 words and 11 dialog texts) and 1,580 in `help.tsv`.

### How a translation is written

- **SHARED** (`translateFiles`): the lists, texts and menus with the
  pack's words, written as a new `SHARED.NDX` and `SHARED.DAT` in a
  folder put over the profile's layers, so the program reads them in
  place of the release's. A packed record is packed again as literals
  only, which the game's unpacker reads as it reads its own.
- **The program:** the release's `SIMANTW.EXE` with its words written
  in place, each cut to the English's bytes and the rest spaces, as the
  places after each are other words. A translation that changes the
  `%` the program fills in (`%s` and the like) is shown in English. A
  changed dialog is written at the file's end and its resource entry
  pointed there; the old one stays, unused. The host runs this program
  in place of the release's, and a mod's patches are still checked
  against the release's.
- **Code pages:** the lists, texts and ribbon messages in Mac Roman for
  a pack in Windows-1252, a letter past `ÿ` as `?`; the menus, the
  program's other words and the dialogs in the pack's code page.
- **The help:** its words to the viewer, as the other games' are.
- **What's drawn with Windows' fonts:** the dialogs, the menus and the
  message boxes' bytes are the pack's code page's letters
  (`Win16Gdi::codePage`). Windows' own fonts have Windows-1252's, so
  with another code page a letter past ASCII is drawn in Reluva's font.

### Typed text

With a translation, letters typed come from the player's text, by their
own keyboard layout, in the pack's code page (`Win16User::typed`), as
for the other hosted programs (T36); the keys make only Backspace's,
Tab's, Enter's and Escape's. A letter the code page hasn't got isn't
typed. Without one, the keys type as an American keyboard's.

The only place the program takes typed text is the file dialogs' name.
A letter past ASCII shows there, but the program asks for the file
with `_` in its place: typed `zéq` saves `Z_Q.ANT` (*seen, not traced*:
the name the program passes to Windows already has the `_`). The names
Reluva lists in the dialogs are the pack's code page's; a file whose
name it can't spell isn't listed.

### What the check tells

`reluva-tool translation-check` tells a list's string past 255 bytes,
a program line longer than the English's bytes, one whose `%`s differ,
the letters past the fonts' last, and the help's lines that don't fit.
The dialogs' controls aren't widened: a longer word is cut where the
control ends.

## Sources and checks

- **Unit tests:** `simant.unit.database` reads and writes the records,
  a packed one among them, and the lists', texts' and menus' words;
  `simant.unit.translation` checks the lines a pack reads, what fill
  writes (Mac Roman, a written `\n`, a CR, `?` past `ÿ`), the check, and
  a pack written as a layer; `common.unit.windows_resources` (*win3
  dialog text*) and `common.unit.windows_formats` (*16-bit
  executables*) check a Windows 3 dialog's words and a resource moved.
- **With the game's files:** the `translation` step exports a pack in
  French, checks it, and checks the English as its own translation.
  The `translation-play` step plays the tutorial and save scripts with
  a made-up pack, which changes every shot, and with the English, whose
  shots are the game's; then types `zéq` into Save As with the made-up
  pack, and checks the game saved `Z_Q.ANT` ([TESTING.md](../TESTING.md)).
- **Typed text and drawing:** `common.unit.win16_windows` (*keys*)
  types a letter in Windows-1251 and checks the keys type no letters
  then; `common.unit.win16_gdi` (*text code page*) draws `0xc6` as
  Windows-1251's `Ж`, not Windows-1252's `Æ`.
- **The format:** worked out from `SIMANTW.EXE` 1.34 in a disassembler
  at the addresses above, and checked by reading every record of the
  four databases.
