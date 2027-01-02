# The Mystery of the Mummy: translations

> **Status:** done · **Code:** `src/engines/phoenixvr/translation.cpp`, `src/engines/phoenixvr/game/panels.cpp` (its tips), `src/engines/phoenixvr/tools/play.cpp` (`-translation`) · **Checked against:** the English CD's game folder, with the steps below and shots of made-up packs · **Confidence:** confirmed

## Overview

A translation pack ([translation.md](../../../../../common/translation.md))
gives the game's numbered lines in another language. Reluva writes them
into copies of the game's lists, and writes the pack's letters into a
copy of the font, in a folder it reads above the mods' layers
([content.md](content.md)). The game then reads the copies by their
numbers, as it reads its own lists.

## How it works

### What is translated

| Table | File | Keys | Lines |
|---|---|---|---|
| `items.tsv` | `data/EN/items.txt` | `item <n>` | 92 |
| `questions.tsv` | `data/EN/winmsgs.txt` | `question <n>` | 3 |
| `level1.tsv` to `level5.tsv` | `level<n>/data/EN/msgs.txt` | `message <n>` | 45, 60, 47, 66, 37 |
| `tips.tsv` | `reluva/tips.txt`, a file of Reluva's own | the tip's English | 13 |

- **Numbers** are the game's own, as `parseTextList` counts them
  ([text.md](../formats/text.md)). An empty line, or a line of spaces,
  still holds a number's place. A comment, or a line of `&`s alone, holds
  none. Lines of spaces aren't offered, since there's nothing in them to
  translate.
- **A message's times** (`&1` after the text) are not part of its
  English. They are kept after the translation as they were, and so is
  each line's end: CR LF, a lone LF, or a CR with whatever byte the game
  takes after it.
- **The tips** are the program's own English, from Panels() (0x47cbe0),
  and no file of the game's has them. `tips.txt` is in the release, but
  the program never reads it. Reluva gives the tips to the pack as a file
  of its own. The panels show each tip's translation in its place
  (`Game::setTips`).
- **Not translated:** the words in pictures (the letters, the notebook's
  pages, the labels in the panoramas) and in films, and the save slots'
  "Level %d" caption, which is drawn in `Courier9_17`.

## In Reluva

### How a translation is written

- **Code page:** each line is written in the pack's code page
  (Windows-1252, 1250, 1251 or 1253). The game draws each byte with the
  font's cell for it.
- **What a line can't hold:** a CR, LF, tab or NUL becomes a space. A
  message's `&` would end its text there, so it is shown as `+`, and the
  check names the line. A line the game would take for a comment (`//`),
  or for none (`&`s alone), is written with a space before it, so that
  the numbers after it keep their places.
- **The font** (`data/Courier8_14.tga`, 8 x 14 cells, four across, from
  `!`): each pixel's grey is also its alpha. Reluva writes the glyph of
  each byte from 0x80 to 0xFF in the pack's code page into its cell:
  the font's own glyph where it has the letter, one built of its own
  parts (a base letter and the accent of another), or one made from the
  pack's `font.ttf`. A byte with none of these gets the release's box:
  its own cell is Latin-1's letter, so a Czech `ł` (0xB3) would show as
  `³` (seen in T51). A space has no cell, since the game moves on a cell
  for it. In the release, 0x7F to 0x9F are all one box, so none of them
  is taken as a letter. A pack may bring its own `Courier8_14.tga`, which
  then takes the letters.
- **The English:** a pack whose lines are the English still writes the
  font. Five box cells, Š Ž š ž Ÿ (0x8A, 0x8E, 0x9A, 0x9E, 0x9F), become
  letters built of S, Z and Y with their accents. No list is written.

### Where it's drawn

The game wraps each line as it draws it (drawText, 0x4057e0), and
`translation-check` measures it the same way. Words break at spaces. A word too long for a line starts a
new line at each letter until the rest of it fits (0x40588c).

- **Messages:** the frame (`Frame0010TranspSmall.tga`, 327 x 122) from
  (24, 42) holds five lines.
- **Questions:** the box (`window1.tga`, 263 x 139) from (50, 40) holds
  seven, but OK and Cancel are drawn over it, their pictures 27 high
  with their middles at y 267, so a question is held to the four rows
  above them (T70's shots; a fifth row short enough to end left of OK
  is seen, yet told).
- **Things in the hand:** the label (400 x 60) holds four.
- **Tips:** one line, not wrapped, as wide as its bytes in the font's
  cells and 2 pixels more (0x413a6b). A tip is centred on its button
  (`Panels::tipPlaces`), so it's held to twice the way from the
  button's middle to the nearer edge of the screen, or the English's
  width where that's wider; a tip on several buttons to the least
  (T70: the loading menu's Back tip at x 561 was cut at the screen's
  edge, which the old check, against 640, passed).

The English already has two messages that need a sixth line: level 1's
message 13 and level 2's message 73. The check names them when the
English is held up as its own translation, and the game cuts them as it
draws them.

### Subtitles

The messages are the game's subtitles. `display_message` shows a
message in the frame and plays its voice (`data/EN/voice/%04d.wav`)
together, and only while messages are on. A translated message is
therefore shown while its English voice speaks. Reluva draws no
subtitles of its own over the game, so `contentSupport` doesn't name
subtitles, and the pack has no `subtitles.tsv`. New voices are not part
of a translation.

## Sources and checks

- **Unit tests** (`phoenixvr.unit.translation`): which lines are offered
  and their numbers; what fill writes (times, places, line ends, `&`,
  comments); the tips; the frame's five lines and the label measured; a
  pack written into a layer, and one that changes nothing adding none;
  and a Czech pack's Ů built of the font's U and the ring of its Å, with
  the box not taken as a letter, and the box for its ł.
- **With the game's files** (`phoenixvr.gamedata.translation`): the
  export of all 363 lines, made again with none new, and checked. The
  English as its own translation finds just the two six-line messages.
- **Played** (`phoenixvr.gamedata.translation-play`): the whole game,
  played by the play step's moves with a made-up translation of every
  line (`play -translation`). Every move does as it did and only the
  messages differ. With the English as its own translation, the play is
  the game's own.
- **Seen** (2026-12-29): made-up Cyrillic and Central European packs,
  with DejaVu Sans Mono as `font.ttf`, show their letters in the frame in
  Courier8_14's cells. Again in T51 (2026-12-30), the first two
  messages of level 1: in Greek and Cyrillic with DejaVu Sans Mono, every
  letter drawn; in Central European without a `font.ttf`, the letters
  built of parts drawn, and `ł` and `đ`, which can't be built, shown as
  `³` and `ð` before this round gave them the box, and as the box after
  (the check names them: 279).
