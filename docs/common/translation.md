# Reluva: translations

A plan for translating a game's text and subtitles into another
language, and for subtitles over games that have none. It starts with
Murder on the Orient Express and Latin-script languages, as the owner
chose on 2026-12-23. Other scripts, other games and subtitles drawn over
a game come after it works there.

Status: the first phase (T1 to T7, Orient Express in Latin-script
languages) accepted by the owner on 2026-12-24; the second (T8 to T14,
the five other games whose text Reluva draws) on 2026-12-25; the third
(T15 to T20, subtitles over the game and the text the hosted and
emulated games' own programs draw) on 2026-12-26; the fourth (T21 to
T26, Cyrillic and Greek) and the fifth (T27 to T32, the remaining
games) on 2026-12-27; the sixth (T33 to T37, more languages) on
2026-12-28. The seventh (T38 to T44, closing the gaps) done on
2026-12-29, the eighth (T45 to T51, the new engines) accepted on
2026-12-30, the ninth (T52 to T58, the owner's files) on
2026-12-31, and the tenth (T59 to T66, closing the gaps again) on
2027-01-01. The eleventh (the places still unmeasured and unseen)
planned: T67 to T71.

## What it is

A player chooses a language for a game, and a translation pack
someone made shows the game's text in it:

- the dialogue, the movies' subtitles, the journal, the items and the
  menus;
- the game's files never changed, as for mods;
- the pack shared, ordered and checked as mods are (where it came from,
  its signer);
- a translator given every line to translate, with the English beside
  it, and told what is missing, out of date, too long for its box, or
  in letters the game's fonts lack.

Not in it: text in pictures (buttons, signs, the newspaper's photos),
the voices, and translations themselves. Packs are the community's, as
mods are, and never committed here.

## What Reluva supports

The pack and a profile's choice of it (T2), shared by every engine,
Orient Express's text in it (T3), the translator's two commands for it
(T4), and the launcher's choice of it, with profiles shared with their
language (T5). Since T8 the pack's reading, checking and tools are
every engine's, each engine saying where its game's text is
([For every engine](#for-every-engine)). And Then There Were None's
text since T9 ([below](#and-then-there-were-none)), Star Trek
Generations' since T10 ([below](#star-trek-generations)), Clue's since
T11 ([below](#clue)), The Fallen's since T12 ([below](#the-fallen)),
Jedi Knight's and Mysteries of the Sith's since T19
([below](#jedi-knight-and-mysteries-of-the-sith)), Elite Force's
([below](#elite-force)), Midtown Madness 2's since T28
([below](#midtown-madness-2)), LEGO Alpha Team's since T29
([below](#lego-alpha-team)), Ultimate Yahtzee's since T30
([below](#ultimate-yahtzee)), and both Need for Speeds' since T31
([below](#the-need-for-speeds)).
Every other game
still says it can't show a translation, and a profile that chooses one
doesn't start. Since T16 a pack's spoken lines can be shown over a
game's picture ([Subtitles over a game](#subtitles-over-a-game)); Clue's
butler is the first heard so.

### Orient Express

A pack is applied as the game reads its files (`awe/translation.h`):
over the files as the profile's mods leave them, each table the pack
has lines for is read with those lines in its Translation cells, quoted
where a cell needs it, every other byte as it was. So the game's own
reading shows them, and a mod's change to any other column of the same
table stands. What the start shows, and what it can't, goes in the
game's log: how many of the game's lines are shown, how many are out
of date, how many name text the game hasn't got.

The lines a pack can translate are each cell of a column followed by a
Translation column, in every table under `Text\`, but for `0` and empty
cells. Their keys:

| Table | Key | Columns |
|---|---|---|
| `Dialogue\`, `Movies\` | Name, Conver., Thread and Nest, joined by ` / ` | Line |
| any other | its first cell | each column of text, by its heading |

The second row with the same key adds ` #2`, the third ` #3`, in the
table's order: a thread's lines share their four cells. An item's name
as `itemlist.txt`'s *Flipped Description* isn't a line: it is a print
card's match, which the magnifier compares (T7, [Played with a made-up
translation](#played-with-a-made-up-translation)). Nor is a clipping's
photograph, the `.jpg` in `clippings.txt`'s fourth row, which the
scrapbook loads by that name: T70's shots show the picture gone when
it's translated. With the English 1.0
install that is 4,595 lines, no key twice: 3,191 of dialogue, 214 of
the movies' subtitles, 705 of the journal, 369 of the items, 59 exits'
labels and 57 of the interface (4,621 until T7 left out the 11 print
cards' matches, 4,610 until T70 left out the 15 photographs). Each was filled with a
marked translation and read back from its own cell
(`awe.unit.translation`, and once with the real install on
2026-12-23).

Each line's font is the use `Text\fonts.txt` gives it: *dialogue* for
the dialogue and movies, *inventory item descriptions*, *journal text*
and *location descriptions* for the exits; none for the interface,
whose strings are drawn in several.

Reluva draws no English of its own in the game's screens: its messages
come from `interface.txt` (the placard's *Save Game* is `ingamemenu2`).
The names of the game's controls and Reluva's error messages are
Reluva's interface, not the game's, and stay as they are.

**Where it's drawn (T63).** The check now holds an item's description
(`itemlist.txt`, font 6) and the journal's lines to their places too,
from the program (from the code):

- `itemlist.txt` in style 6 fills the item bar, 420 by 48 (0x41cae0):
  named when its rows' height is more than 48, or the English's where
  that is more;
- the scrapbook's pages (every file but `clippings.txt`) in style 4,
  410 wide (0x41e860): named for a word wider than the page.

**The interface (T69).** The check now holds the rest of the places
whose room the program gives (from the code):

- combine's messages (`combine1` to `3`) in the item bar, as the items'
  descriptions;
- the map's names (`map1` to `5`) in their sections of the bar, 175,
  172, 173, 176 and 179 wide (the bar's ends, 0x48d650, drawn at
  0x417290), a wider name taking a second row below the bar's 15; and
  `map6` over the player's car, 40 high at the narrowest car's 172;
- a fingerprint card's description (the `print` items) in its 115 by
  136, in font 12 from its foot up (0x41d7c0), no longer held to the
  bar, where a card is never drawn;
- the placard's `ingamemenu2` on `placard.tga`'s width, 270 in the game,
  in the location descriptions' font (0x415511);
- the sliders' labels (`options1` to `3`) on the options screen's
  `sliderbar.jpg`, 256 in the game, in the options screens' font
  (0x42c090);
- a clipping's parts in their boxes (0x41f8d0, 0x41fbc0): the date in
  352 by 16 (font 11), the headline in 372 by 56 (font 9, or 10 where 9
  takes more than 2 rows), the sub-headline in 200 by 82 (font 10), the
  caption in 136 by 40 (font 11). A part is its row's place under its
  sub-heading; the fourth is the photograph's file name.

The pictures' widths are read from the game's files as the check runs.
Not held: the check boxes' labels (`options4` to `9`), which end 10 to
the left of their box with nothing known to stop them; the entries'
columns, set by the other rows; a clipping's name in the list, never
cut; `quit`, `quit2` and `over` on `mainmenuwin.tga`, not traced for
this game.

### And Then There Were None

Its tables have no Translation column the game reads: its dialogue's
*Line Translation* is `0` in every row, and the game shows the *Line*
(`GameInfo::dialogue.translation` is off for it). So a pack's line is
written over the English, in the cell the game shows, read as each of
Reluva's readers reads its table:

| Table | Key | Column | Read as | Font |
|---|---|---|---|---|
| `Dialogue\` (not its `events\` scripts) | Name, Conver., Thread and Nest, joined by ` / ` | *Line* (the 8th) | a table, by position (`0x431160`) | *dialogue* |
| `Text\itemlist` | Item Name | *In-game Item Description* (the 7th) | a table, its cell's quotes taken off (`0x41b220`) | *font 6* |
| `Text\journal\` general, characters, docs, books | Sub-Heading | *Sub-Heading*, once for all its rows; *Entry* | lines after the first, by tabs; under 10 letters left out (`0x41c360`) | *font 5*; *font 4* |
| `Text\interface` | the tag before `=` | (none) | `tag=text` lines | none: several |

A heading is one line for all its rows, written into each: the journal
lists an entry under the heading it has, and its contents leave out a
heading the one before has in it (`0x41c84e`), so a heading translated
differently in two rows would split its entries. The journal and
`interface.txt` are read line by line, so a tab or line end in a
translation becomes a space. Text not touched: the items' ids and
journal tab names (*Examine*), the journal's conditions, `menu.txt` and
`errors.txt` (which Reluva doesn't read).

With its install (2026-12-24) that is 2,379 lines, no key twice: 1,920
of dialogue in 77 tables, 141 items, 279 of the journal (239 entries
under 40 headings) and 39 of the interface. Each kind was filled with a
translation and read back from its cell (`awe.unit.translation`,
*attwn*), and the whole made up and held up to the install (the
*translation* step). Played with a made-up translation of every line
(2026-12-24, the *translation-play* step): a route of 2,103 actions from
New Game to the credits said 1,398 lines, every one the pack's; the
search's first 2,109 actions played as they do in English (the same
scenes, the same 248.3 minutes of game time); a line seen in the
dialogue box, its Extended-A letters drawn. The journal's tabs and
documents, an item's description and each of the four codas: T14's
([Acceptance with the real games](#acceptance-with-the-real-games)).

Its fonts are the code's own list, not a `fonts.txt` (`attwn.cpp`).
Since T9 they compose a missing letter and draw what they can't in
Arial, as Orient Express's do, Latin-1's letters as well as
Extended-A's ([Letters the font lacks](#letters-the-font-lacks)):

| Font | Uses | Latin-1 (of 96) | Extended-A (of 128) | Accents |
|---|---|---|---|---|
| Arial, Arial Narrow | dialogue, items, fonts 0 and 3 | 96 | 128 | all |
| Innsbruck (`INNSWFTE.TTF`) | fonts 2, 7, 8 | 95 | 10 | all but the double acute |
| RulyRG (`RULYRRG_.TTF`) | the journal, fonts 4 and 5 | 58 | 0 | `` ` ¨ ´ `` |

So in the journal `Ý ý ÿ`, and Extended-A's letters with an acute
(`ć ś ź ń`), are RulyRG's own letter and accent; `Ç ç ß Æ æ Ø ø`, and
Extended-A's with any other accent, Arial's. ATTWN's English has no
letter its fonts lack (its quotes, dashes and ellipses are in each), so
it draws as before.

**Where it's drawn (T63).** The check holds an item's description and
the journal's words to their places, from the program (from the code):

- `itemlist` in font 6: one row of 265 (0x4187a3);
- a journal's entry in font 4, column `Entry`: a word wider than 230
  (0x41ccb0);
- a sub-heading in font 5, whose second row is wider than 230.

**The interface (T69).** The check now holds (from the code): the
journal's tabs (`tab1` to `4`) centred in 76, 66, 64 and 61, in font 5
for the tab shown and 4 for the others, the wider of the two measured
(0x41b544, 0x41bdc6); a tab's name as the contents' title, in font 5,
cut in rows of 230 as a sub-heading; the sliders' labels (`options1` to
`3`) in font 7, centred in 200 from x 512 (0x424290); and the quit
question (`quit2`) on `mainmenuwin.tga`'s width, 338 in the game, in
font 8 (0x42a9a0). Not held: the check boxes' labels (`options4` to
`9`), ending at x 645 with nothing known to stop them on the left; the
contents' rows are held in font 4 from x + 115 (0x41c720) to the
paper's edge in `journalborder.tga`, at x + 356 by its pixels: 241, or
the English's width where that's wider. 225, where the entries end,
told rows T70's shots show fit on the paper.

### Star Trek Generations

The game reads no language of its own: every line is English in a file
it shows as written. So a pack's line is written over the English, in
Windows-1252 (the fonts' codes are its bytes), where the game reads it
(`stgenerations/translation.h`):

| Text | File | Key | Column | Table | Font |
|---|---|---|---|---|---|
| Subtitles | each `.TXT` beside a `.WAV` of its name, in its archive and folder | `subtitle` | (none) | `subtitles-<archive>.tsv` | `STELLAR.FNT` on the bridge, `ACTION.FNT` in a mission, `FONTSCAN.MET` in combat |
| Scans | `STELLAR.DAT/DESIGN/UNIVERSE.INI` | the section | *ShortScan*, *LongScan*, *SoranScan*, *DeadScanText* | `scans.tsv` | `STELLAR.FNT` |
| The story's scans | `STELLAR.DAT/DESIGN/STATES.INI` | `SetText <kind> <object>`, a second of the same `#2` | (none) | `scans.tsv` | `STELLAR.FNT` |
| Ending texts | `OPTIONS.DAT/TEXT1.TXT`, `TEXT2.TXT` | `line <n>`, from the 4th | (none) | `screens.tsv` | the one its 3rd line names (`CREDITS.FNT`) |
| Credits | `sgens.exe`, the table at `0x5401cc` | `record <n>` | *heading*, *name* | `credits.tsv` | `CREDITS.FNT` |

A subtitle's lines are joined with spaces, as the game draws it on one
line. A scan is the first of its key in its section, sections and keys
matched without case, as the game's INI reader does; a key that names
a file is never one. The story's `SetText` lines change a scan as the
story goes (the space station's): their command
and its two words stay, the text after them is the pack's. The audit
had them as not to touch; they are the scanner's text as much as
`UNIVERSE.INI`'s are, and without them a translated station's scan
would turn English when the story changes it. An ending text's first
three lines (its picture, its music and its font) aren't text. Its
lines are centred by hand, with spaces before them, and drawn from the
left: a pack's line keeps the English's middle, a space less before it
for each two letters more. The credits are 228 records of 12 bytes
(heading, name, style), drawn in order; a blank line's record (style
0) has no text. A pack's credits are new strings in a section added to
the program (`.reluva`), the records pointed at them; the file in the
game's folder isn't changed, the program read is the one the pack's
files are over.

With the 2 CD English release's import (2026-12-24) that is 2,732
lines, no key twice: 2,360 subtitles in 14 tables (one per archive),
177 scans (163 of `UNIVERSE.INI`, 14 `SetText`), 17 lines of the two
ending texts and 178 of the credits. Made into a pack and held up to
the game with nothing changed: no problems but 96 subtitles too long,
the game's own English (55 on the bridge, 38 in missions, 3 in combat),
which the game cuts at the edge too. Each kind was filled, read back
and seen in the game with a made-up translation (2026-12-24, `play
--translation`): a mission's subtitle line, a combat message, the
bridge's short-range scan, the credits from the program written and
the ending text `EnterpriseDestroyed` shows. The *translation-play*
step plays the mission and the combat with one (every subtitle said
the pack's) and rolls the credits and the ending text with it and
without (their frames differ). Each seen in a shot: T14's
([Acceptance with the real games](#acceptance-with-the-real-games)).

*Too long* is where each is drawn: a subtitle in a mission wider than
the HUD's text line (630 pixels), on the bridge than its panel (632),
in combat more than the 110 letters its message line holds (cut
there); an ending text or credits line wider than the screen, measured
with its spaces before it. Scans are wrapped and scrolled, never too
long.

The fonts are bitmaps whose codes are Windows-1252's bytes. Since T10
a missing letter is built of the font's own base letter and accent
([Letters the font lacks](#letters-the-font-lacks)), `.MET`'s of its
light pixels in `SCANNER.RAS`. A letter without its base or accent in
the font is still a missing letter, left out (a space in combat):

| Font | Drawn in | Has (of Latin-1's 96) | Can't draw, of Windows-1252 |
|---|---|---|---|
| `ACTION.FNT` | missions' subtitles | French, German and Italian letters, `… ‘ ’ “ ” œ` | `Å Æ Ð Ø Þ å æ ð ø þ Œ ¿ ¡ Ã Ñ Õ ã ñ õ` (no `~` to build with) |
| `STELLAR.FNT` | the bridge's subtitles and scans | as `ACTION.FNT` | as `ACTION.FNT` |
| `CREDITS.FNT` | ending texts, credits | as `ACTION.FNT`, and `~` | `Å Æ Ð Ø Þ å æ ð ø þ Œ ¿ ¡` |
| `FONTSCAN.MET` | combat's messages | ASCII 32 to 127 | as `ACTION.FNT`, and `ß ì í î ï œ` |

So French, German and Italian need nothing more; Spanish and
Portuguese need `ñ ¿ ¡ ã õ`, the Nordic languages `å æ ø`, which a
pack's font brings (a file of the game's font's name, `.fnt`, `.met`
or `SCANNER.RAS`, in the archive the game reads it from). Extended-A's
letters aren't in Windows-1252: the game's text can't hold them, and
the check names each as a missing letter. A scan's `~` is the scanner's
paragraph break (`Bridge::startScan`), not a letter: its font is named
*STELLAR.FNT, scans*, which has it.

Not translated: the menus' and the HUD's labels, which are pictures,
and the file names in `UNIVERSE.INI`.

**The scanner (T63).** A scan's text is wrapped at spaces into the
scanner's box, 153 pixels from the panel's x 100 to 253
(`Bridge::kScanTextWidth`, shared by the bridge and the check); a `~`
starts a paragraph. The check names a scan with a row wider than the
box, a word the wrap can't break.

### Clue

Clue reads no language of its own either: its English is in text files
and in `dialogInfo.res`, shown as written. A pack's line is written over
the English, in Windows-1252, where the game reads it, and the files it
changes are read over the game's and its mods' (`clue/translation.h`):

| Text | File | Key | Table | Font |
|---|---|---|---|---|
| The ticker's sentences | `TickerStrings.txt` | `line <n>` | `ticker.tsv` | `ticker` (dialogInfo.res's 2), packed |
| The notepad | `Notepad.txt`, its `//` lines left out | `line <n>` | `notepad.tsv` | `notepad` (1) |
| How to Play's seven topics | `Setup.txt`, `Character Movement.txt`... | `line <n>` | `how-to-play.tsv` | `ticker` (2), in dialog 5's box |
| The credits | `clue Credits.txt`, `EAI_credits.txt` | `line <n>` | `credits.tsv` | `small` (0), in dialog 14's box |
| Labels and buttons | `dialogInfo.res`: its Texts and TextButtons | `dialog <d> / control <c>` (the control's place) | `dialogs.tsv` | the control's |
| Reluva's own | `reluva.txt` (Reluva's, not the game's) | the English | `reluva.tsv` | where Reluva puts it |

A text file's blank lines are none; each line keeps its place and its
line end, as the game finds a sentence by its line: the ticker's line
*n* is suspect *n* / 663's sentence *n* % 663 (`Play::readTexts`), each
written out whole (*Mrs. White suggests it was Colonel Mustard in the
Kitchen with the Rope.*), never built of parts. A label is a string of
at most 255 bytes (its length a byte), its `|` a line break; a pack's
longer one is cut there and named by the check. Image names, the
other controls' text, aren't lines.

Reluva's own English is that of its front end where the game had none:
the computer players' levels, the network screens it adds (games by
address instead of the Game Zone) and their messages (*%1 has
joined.*). `reluva.txt` holds each line's English and, after a tab,
the pack's; `%1` to `%9` stand for what Reluva puts in (a name, a
number). Lines are translated as they are shown, so a message a
network game's host sends in English shows in the player's language,
matched by its pattern. A player's chat isn't translated. The line
written in the ticker's font is without an apostrophe or brackets,
which it hasn't got (*Please Enter the Address of the Host*, *Den:
2/4*): its English was changed to fit (T11).

With the 2.0 install (2026-12-24) that is 4,508 lines, no key twice:
3,978 ticker sentences, 24 notepad lines, 61 lines of How to Play,
72 of the credits, 345 labels of 42 dialogs and 28 lines of Reluva's;
the 2.2 patch's and the CD's (each set) the same count. The UK set's
English differs from the US's in 3,054 ticker sentences (its names:
*Miss Scarlett*, *Rev. Green*), 7 lines of How to Play and a few
labels (*Are you sure you want|to exit Cluedo?*), so a pack is the
set's: the tools' `-game clue-uk` names it on the CD, where both
are, and the check says which it read. Held up to the game with the
English as its own translation: no problem but letters
How to Play's topics have that font 2 hasn't got (38 lines; 41 in the
UK set), `' - " ( ) ·`, which Reluva draws as nothing
(`docs/engines/clue/UNCONFIRMED.md`). Played with a made-up
translation (`clue game-run -translation`, 2026-12-24): the menus, the
seat labels with Reluva's own (*is|Human*), the notepad and the ticker
all the pack's; with the English as its translation, every screen the
game's own.

*Too long* is where each is drawn: a ticker sentence wider than its
strip (558 pixels, `kTickerRight - kTickerLeft`) or than its English
(two of the game's own are 579 and 588); a label wider than its box,
or a Text with more lines than its box holds where the dialog doesn't
scroll, either measured against the English's own if it is over; a
label with no box of its own, drawn from its point on (*You now have
enough players to begin*, under Start Game), wider than the room
across its row to the first button or field, or to the screen's edge
(found in T66's shots; a centred one isn't measured); a title centred
across the screen under a picture to the plate it's drawn on, the
picture's width (the logo's 201 pixels, under Connection Options',
Preferences' and How to Play's titles); a label with no bottom to its
rows above the first label below it that is shown with it (the
players' picker's names over its seats' *is*), both found in T70's
shots; a
notepad line wider than the widest English one. How to Play and the
credits scroll; Reluva's lines are in boxes of many sizes, not
measured.

The fonts are bitmaps, frame *n* of a font's animation letter *n* of
Windows-1252. A missing letter is built of the font's own base letter
and accent ([Letters the font lacks](#letters-the-font-lacks)), its
colours the glyphs' own. What each can't draw, built letters counted
(every release's the same):

| Font | Drawn in | Has (of Latin-1's 96) | Can't draw, of Windows-1252 |
|---|---|---|---|
| `small`, `14ptfont`, `16ptfont`, `18ptup`, `largeu`, `notepad` | labels, buttons, the notepad, the credits | 65 (`notepad` 64): the letters of the Western languages, `¡ ¿ ß Ø ø Å å Æ æ Ñ ñ` | `^` `` ` `` `€ ‚ ƒ „ … † ‡ ˆ ‰ ‹ › ‘ ’ “ ” • – — ˜ ¢ £ ¤ ¥ ¦ § ¨ ª « » ¬ ¯ ° ² ³ ´ µ ¶ · ¸ ¹ º ¼ ½ ¾ × ÷ Þ þ` (`largeu` and `_`) |
| `ticker` | the ticker, How to Play | 60 | as the others, and `" # % & ' ( ) * + - < = > ? @ [ \ ] _ { } ~ ® ± ¿ ß Ð ð Ø ø`, which has nothing to build them of |

So French, German, Spanish, Italian and Portuguese need nothing more
in the labels but their quotation marks (`« »`, `„ “`); the ticker
lacks the apostrophe, `?` and `ß`, which a pack's font brings: a
font's files by name (`ticker.a`, `ticker.res`) in the pack take the
game's place. Extended-A's letters aren't in Windows-1252, so the
check names each as missing.

At the start a profile's pack is written into its save folder's
`.reluva-cache/translation` (the temporary folder's where there is
none), only the files it changes, and that folder is the top layer
the game reads. Not translated: the pictures (the cards, the logo),
the players' names and chat, and the launcher's list of saved games.

**How to Play and the credits (T63).** Their words are wrapped in the
dialog's box as the game wraps them (`DialogView::wrap`): How to Play in
dialog 5's control 11 and dialog 39's control 3, the credits in dialog
14's control 3. The check names a row wider than its box, or than the
English's widest where that is wider.

**Reluva's own lines (T69).** Each is held in the dialog controls the
front end puts it in (`frontend.cpp`, `frontend_net.cpp`), the smallest
where it's in several, as a game's dialog line is: the seat's *is|%1*
in dialog 17's controls 23 to 28 and dialog 13's 22 to 27, with the
levels and *Human* drawn in it; *Game %1* in dialog 3's and 36's slots;
Host and Join Game's lines in dialog 11; a game's *%1: %2/%3* in dialog
12's controls 6 to 10; the lobby's chat lines in dialog 13's 37 to 39;
the network messages in dialog 27's control 1. What fills each is at its
longest, in the font's widest letters: a name at the 32 letters every
name box takes, a slot's number 1 to 8, a game's name at 37, its players
at 6 of 2 to 6, an address as *###.###.###.###:#####*, the port 23398.
The system's error text in *Cannot host: %1* has no bound: it's measured
as written, with the English's width as the floor. Not held: the slot
name typed in Save Game, whose boxes have no right edge; *Human* as the
player's name in the game's own screens; a game's name from a host with
another pack, which has no bound. Confirmed from the code and
`dialogInfo.res`.

**Centred labels with no box (T69).** There are none to hold:
`ui.cpp` centres a label only in a box with a width (`centreX && w > 0`),
so one with no right edge is drawn from its left, and no Text control of
the 2.0 release's `dialogInfo.res` has *centreX* with no right edge.
Confirmed from the code, for the one release whose dialogs were read.

### The Fallen

The Fallen keeps its English in Unreal's `.int` files, read by section
and key (`localized` variables, the levels' objectives and scans, the
documents), and in its dialogue tables, one spoken line a row, which
the HUD shows as subtitles. A pack's line is written over the English
in its file, in Windows-1252, where the game reads it, and the files it
changes are read over the game's and its mods' (`unreal/translation.h`):

| Text | File | Key | Table | Fonts |
|---|---|---|---|---|
| Spoken lines | `int/*_Dialogue.txt`, the `LINE` column | the record (`SIS001`, ` #2` for one again) | `dialogue.tsv` | the HUD's blue |
| Documents | `int/Document.int` | `<section> / <key>` (` #n` for a key again) | `documents.tsv` | the documents' |
| Items, tricorder scans, the HUD's labels | `int/Classes.int` | `<section> / <key>` | `items.tsv` | the HUD's blue |
| Levels: objectives, scans, messages, saved games' names | the other `int/*.int` | `<section> / <key>` | `maps.tsv` | the documents' for an objective's title and lines, the blue for the rest |
| Menus, messages, the console | `System/<package>.int` of a script package, not `Editor`'s, its `[Public]` left out | `<section> / <key>` | `interface.tsv` | not known: not checked |

A value is taken as the game reads it: from past the `=` to the line's
end, less spaces, and less the quotes it is written in. A key written
twice in a section (`Text=`, the lines of an objective) is counted on,
in a section written twice as well, as the game reads them all. Keys
that set how a thing looks, not what it says (`Color`, `Image`,
`BadImage`), and values that are a number or a truth (`bCritical`,
`bActive`, `MissionLevel`), aren't lines. A spoken line that begins with `[` is a note of what's heard
(*[SCREAMS IN AGONY]*), which the game doesn't show: not a line, and a
pack's line that begins with `[` is named by the check, as the game
would hide it. A pack's line is written back as its file has it: in
the quotes the English had, its own quotes doubled in a dialogue table,
in quotes where reading it would take off quotes it begins and ends
with; a tab or line break as a space.

The scripts' strings are UTF-8 since T12: what the files hold is read
as Windows-1252, its curly quotes, dashes and `…` as the ASCII the
fonts draw (`gameText`), the rest as its letters. `Len`, `InStr`,
`Mid`, `Left` and `Right` count letters, `Caps` makes an accented
letter its capital, `Chr` and `Asc` take a letter's code. English is
ASCII after that, so the game's own text reads and draws as it did.

With the English release (2026-12-24) that is 4,808 lines, no key
twice: 1,948 spoken lines, 109 of the documents, 1,524 of the items
and HUD, 1,019 of the levels and 206 of the menus and messages. Held
up to the game with the English as its own translation: no problem;
played so, every file written is the game's own byte for byte, and the
screen is the game's own. Played with a made-up translation (`unreal
play <game> <map> translation <pack>`, 2026-12-24): the HUD's labels,
the level's name and the messages the pack's; its spoken lines, which
began with `[`, hidden as notes. A made-up line opens with nothing
since T60, so the made-up pack's subtitles are shown.

*Too long* is only that note: the HUD wraps its messages, subtitles
and documents to its panels, so no length is measured.

The fonts are Unreal's, a page of 256 letters each, its letters drawn
in the page's colours and tinted by the HUD (`formats/font.md`). The
HUD draws all its text in capitals (`Caps`): a letter is checked as
its capital, which every font of its group has to draw. A letter a
font hasn't got is built of its own letter and accent
([Letters the font lacks](#letters-the-font-lacks)), drawn with room
above it, raised so its letter stands where the font's own do: the
HUD's small fonts draw their capitals from their glyphs' top row. What
each group can't draw of Latin-1, built letters counted:

| Fonts | Drawn in | Can't draw |
|---|---|---|
| The HUD's blue (`Hud_Font_Tiny`, `Small` and `Med_Light_Blue` and `_Dark_Blue`) | spoken lines, messages, scans, reports | `À È Ì Ò Ù` (its Small and Med fonts have no `` ` ``), `Ã Õ Ñ Å Æ Ø Ð Þ ß Œ`, `¡ ¿ « »`, and the signs |
| The documents' (`Hud_Font_*_Orange`, `_Gold`, `_Purple`) | documents, objectives | `Ã Õ Ñ Å Æ Ø Ð Þ ß Œ`, `¡ ¿ « »`, and the signs |

So French and German draw but for `œ`, `ß` and their quotation marks,
and their graves in the blue fonts; Spanish lacks `ñ ¡ ¿`. A pack's
fonts take the game's place: a package `Textures/TranslationFonts.utx`
in the pack, its Fonts named as the game's (`Hud_Font_Small_Dark_Blue_Import`),
is read with the game's, and the canvas draws a Font of its by that
name in place of the game's; the check counts its letters. `reluva-tool
unreal fonts <game>` lists every font's letters, and `unreal fonts
<game> <font> <letters> <out.ppm>` draws them, their own or built.

At the start a profile's pack is written into its save folder's
`.reluva-cache/translation` (the temporary folder's where there is
none), only the files it changes, and that folder is the top layer the
game reads. Not translated: the textures with words in them (the
menus' buttons), the movies, the speech, and Unreal's own `Language=`
setting, which Reluva doesn't follow (`.int` only).

**Not known (T63).** Where each line is drawn is set by `DS9_Hud`'s
compiled scripts (their `ClipX` and `CurX`), which aren't traced, so no
width is measured.

### Harbinger

Harbinger shows its English in three places: the reply menu's labels,
the game menu's questions, and the credits. Its spoken lines (5,941 on
file) had no subtitles: since T17 they are shown over the game, as
[Subtitles over a game](#subtitles-over-a-game) says. The game's text is ASCII; a
pack's is written in Windows-1252 (`stharbinger/translation.h`):

| Text | Where the game has it | Key | Table | Font |
|---|---|---|---|---|
| The reply menu's labels | `CCR.ALL` in disc 1's `SSE/SSE.ALL`, an entry a dialogue, its labels NUL-terminated | the dialogue's entry (`ccr.all/com010`), `choice <n>` | `labels.tsv` | `SHORT.FNT` |
| The game menu's questions, the name prompt, the automatic saves' names | `DEEP.EXE`, compiled into Reluva | the English | `menu.tsv` | `SHORT.FNT` |
| The credits | `DEEP.EXE`'s 269 lines | the English, each line once | `credits.tsv` | `HAN.FNT` |
| Reluva's own: *Quit the game?*, *Right button: yes Left button: no* | Reluva | the English | `reluva.tsv` | `SHORT.FNT` |

A label is keyed by its place in its dialogue's entry, which is the
choice number the menu reads it by (`menuLabels[item.choice]`), an
empty label left out. A translated label is written in its place, the
entry's NULs kept, and `CCR.ALL` and its `CCR.LST` are written again
whole. The menu shows a label's first 24 bytes, as the game does (a
25-byte buffer: [research/dialogue.md](../engines/stharbinger/research/dialogue.md)),
so a label longer is *too long*. The game's 1,717 labels are at most 24
bytes. The other lines are measured in their font's pixels against
their place: the confirmation box's 358 pixels, the description bar's
326 (the name prompt, the automatic saves' names), the credits' 380. A
glyph's width includes the gap after it, so a line's last ink is a
pixel short of its width: in the question box that pixel falls on the
frame, in the bar, which has none, on its last black column (T70's
shots, with `stharbinger shots -saves`).

**The menu's room (T69).** The menu goes right of its conversation's
hotspot, at x + w + 10, while the dialogue's widest label fits before
640 less 20; else left, ending 10 before the hotspot and starting at 0
at least (`Game::layoutMenu`). So a dialogue's labels have 619 − x − w
or x − 10, the larger, beside each hotspot it's held at, and the check
takes the tightest: each CONVERSE of the scene scripts (`CC`), its
hotspot placed by the HOTSPOT and SETRECT that give its x and width as
constants, the names from `CD` and `CH`. A label wider than that in
`SHORT.FNT`, as cut to 24 bytes, is told, with its scene and hotspot;
no dialogue's labels have less room than their widest English. The
tightest ordinary room is TURBO's door for `com010`, 210 pixels. Two
hotspots span the screen (HABITAT's *forcefld*, PROMBAR's *advance*),
where even the English runs over the hotspot: there the English's 20
pixels are the room. Not held: a hotspot placed only by variables (none
in the game), and a choice's label taken from its spoken line, which
the pack's tables don't hold. Confirmed from the code; the places match
a second reading of the scripts' dump, 96 of 96.

The menu's lines and the credits are kept as text files in the pack's
layer (`TEXT/MENU.TXT`, `TEXT/CREDITS.TXT`, `TEXT/RELUVA.TXT`): a line's
English, then after a tab what's shown. The game reads them at its
start and shows a line's translation where it would show the English.
A credits heading keeps its `*`, which only marks it a heading; the
credits name the same person in more than one place, a line translated
once for all of them.

The fonts are bitmaps of 95 glyphs from the space to `~`, their height
the line's (`SHORT.FNT` 13, `HAN.FNT` 19). A letter they lack is built
of their own ([Letters the font lacks](#letters-the-font-lacks)), and
drawn with room above it: `SHORT.FNT`'s capitals start at its glyphs'
top row, as The Fallen's small fonts' do. `HAN.FNT`'s `` @ ^ _ ` { | } ~ ``
are other shapes (blanks, an underlined `A`, `B` and `a`, ™, ©), so no
accent is taken of them, and they aren't counted as letters. What each
font can't draw of Latin-1, built letters counted:

| Font | Drawn in | Can't draw |
|---|---|---|
| `SHORT.FNT` | the reply menu, the game menu | `Å Æ Ð Ø Þ ß` and their small letters, `Œ œ`, `¡ ¿ « »`, curly quotes, dashes and the signs |
| `HAN.FNT` | the credits | the same, and every grave, circumflex and tilde (`À Â Ã È Ê Ì Î Ñ Ò Ô Õ Ù Û` and their small letters) |

`SHORT.FNT`'s `` ` `` leans as an apostrophe does, so a grave built of it
looks like an acute. A pack's `ART/SHORT.FNT` or `ART/HAN.FNT` takes
the game's place, and the check counts its letters.

With the English release (2026-12-24) that is 1,900 lines: 1,717
labels, 9 of the menu, 2 of Reluva's and 172 of the credits. Held up
to the game with the English as its own translation: no problem, no
file written, and the reply menu's, the game menu's and the credits'
screens the game's own. Played with a made-up translation (`reluva-tool
stharbinger conversations <game> 1 <pack>`): every conversation played
through, its 955 labels shown all the pack's; its shots
(`stharbinger shots`) differ from the game's.

At the start a profile's pack is written into its save folder's
`.reluva-cache/translation` (the temporary folder's where there is
none), only the files it changes, and that folder is read over the
game's and its mods'. Not translated: the pictures with words in them
(the game menu's buttons), the videos and the speech.

### Jedi Knight and Mysteries of the Sith

Both games' own programs draw their text, in Reluva's x86 emulator
(`sith host`); it is in string tables (`.uni`,
[uni.md](../engines/sith/games/jk/formats/uni.md)) that the program reads as
files, through the drive C the emulator gives it. A pack's lines are
written into copies of those tables, laid over C: where the program
looks first (`sith/translation.h`):

| Text | Table | Key | Pack's table | Font |
|---|---|---|---|---|
| Menus, messages, the HUD, multiplayer | `ui\jkstrings.uni` (JK 787, MotS 1,102 strings) | the string's key | `jkstrings.tsv` | `text` |
| The cut scenes' subtitles (JK only) | `ui\cutstrings.uni`, 187 keys, 123 with text | `CUT_n` | `cutstrings.tsv` | `subtitlefont` |
| The credits | `ui\credits.uni` (JK 322 with text, MotS 270) | `CREDITS_…` | `credits.tsv` | `creditlarge` where the key holds *big*, else `creditsmall` |
| The engine's own messages | `misc\sithstrings.uni` (JK 25, MotS 26) | the key | `sithstrings.tsv` | `text` |
| A level's lines, objectives, goals; MotS's subtitles for its voices | each episode's `misc\cogstrings.uni` (JK1 140, JK1CTF 49, JK1MP 6; JKM 734, each other MotS episode 37) | the key | `cogstrings-<episode>.tsv` | `text` |

A string is read as the game's reader (0x4359b0) reads its line: lines
before `MSGS` and after `END` aren't strings, nor a blank line or one
whose first letter is `#`; the key is between the line's first two
quotes, then a number, then the string between the next two. A key
twice in a table (MotS's `GUI_JEDIONLY_HINT`) is told apart by its
place (`GUI_JEDIONLY_HINT #2`). An empty string or one without quotes
(one in JK's credits) isn't a line. A `COG_` string starting with `|`
is a cut scene's line MotS shows even without full subtitles, the `|`
left out (0x424871): its English is the rest, and the `|` is written
back before its translation.

A translated string is written in its line in Windows-1252, from its
opening quote; what followed its closing quote, a comment, is dropped.
The game can't show a `"` in a string, nor a line break: a quote is
written as `'`, a break as a space. The reader reads a line in pieces
of at most 254 bytes (0x435b77): a string that would take its line past
that is cut there, and is *too long* to the check. A string with
`printf` arguments (`%s`, `%d`) keeps them in the English's order; a
translation that doesn't is shown in English, as the game would read
the wrong argument, and the check names it.

Where the program looks for a table, measured (`sith host -files`): a
resource's at `C:\ui\…`, then `C:\resource\ui\…`, then the CD, then its
`Resource` archives; an episode's at `C:\misc\cogStrings.uni`, then
`C:\episode\<episode>\misc\…`, then the episode's archive. So the
translated tables are written at C:'s top: the resources' at `ui\` and
`misc\`, an episode's in `episode\<episode>\misc\`. A mod's loose
`misc\cogstrings.uni` at the top is every episode's, and then the pack
translates that one, as `cogstrings.tsv`.

The fonts (`.sft`, [sft.md](../engines/sith/games/jk/formats/sft.md)) are
bitmaps of byte codes. A letter is drawn if its Windows-1252 byte has a
glyph; a space is never drawn from one (0x4346fb). `text` is the
letters every text font of `ui\sft\` has (`small0`, `small1`, `med0`
to `med2`, `large0` to `large2`, `flfont0` to `flfont2`, `fltitle`, the
`msgfont`s, `subtitlefont`): ASCII but `{ | } ~` (the large fonts
lack them), and 43 of Latin-1's, `¡ ¿ À Á Â Ã Ä
Ç È Ê Í Ñ Ò Ô Õ Ö Ú Ü ß` and the small letters `à` to `ü` but `ð ý þ
ÿ ø å æ`, as the check lists them. They lack `É Ë Î Ì Ï Ó Ù Û Œ`, the
curly quotes and `€`, which the game shows as nothing. The games' own
English has one such letter: `~`, the grave key's name (`DIK_GRAVE`),
which the large fonts lack. A pack's
`ui\sft\<font>.sft` takes the game's place, and the check counts its
letters. For a pack that brings none, the game's text fonts are written
again with its letters (T25, below), as the program draws only what a
font has.

At the start a profile's pack is written into its save folder's
`.reluva-cache/translation` (the temporary folder's where there is
none), only the tables it changes, and that folder is laid over C:
above the mods. Not translated: the pictures with words in them (the
menus' titles), the cut scenes' sound, the levels' voices without a
string.

**The cut scenes (T63).** `ui/cutstrings.uni`'s lines are drawn in
`ui/sft/subtitlefont.sft` in an area 620 by 120 (0x4352c0, 0x434cca;
[smk.md](../engines/sith/games/jk/formats/smk.md)). The check wraps each
in that font, rows the font's height and gap apart, and names a line
with more rows than the area holds, or a row wider than 620.

Not known: where the menus, the HUD, the credits, `sithstrings` and
`cogstrings` are drawn, which the code doesn't say; Mysteries of the
and the font "Paused" is drawn in. Mysteries of the Sith's cut-scene
lines, which have no `cutstrings.uni`, are the `COG_` keys whose TRES
numbers the cut scenes name (JKM.EXE 0x4247fc: `COG_7`, `COG_8` or
`COG_9` and four digits, and `COG_50148` and `COG_50166`), held in
`subtitlefont` to 620 wide and from row 385 to the screen's bottom, 5
rows, the `|` mark taking no room (T70, from its shots: a sixth row is
cut by the screen's bottom). 11 of those 159 keys no cut scene uses, so
one made too long is told though it's never drawn.

### Elite Force

Elite Force's text is in `ext_data/*.dat` in its pk3s, read by its
programs (the QVMs, and single player's DLLs in Reluva's x86 emulator)
through Reluva's own file system. A pack's lines are written into copies
of those files, laid over the game's above everything else it mounts
(`idtech3/eliteforce/translation.h`):

| Text | File | Key | Pack's table |
|---|---|---|---|
| Holomatch's menus | `mp_normaltext`, `mp_buttontext` (a button, then its description) | the string's place, from 1 (`7`, `7 description`) | `mp_normaltext.tsv`, `mp_buttontext.tsv` |
| Holomatch's HUD and messages | `mp_ingametext` | its place | `mp_ingametext.tsv` |
| Items, objectives, the tactical messages | `mp_itemnames`, `objectives`, `tactical` | the key before the string | `mp_itemnames.tsv`, … |
| Items' and the info screens' names | `items`, `infostrings`: blocks with a `pickupname`, `infostring` | the block's name | `items.tsv`, `infostrings.tsv` |
| Single player's menus and HUD | `sp_normaltext`, `sp_buttontext`, `sp_ingametext` | its place | `sp_normaltext.tsv`, … |
| The Expansion's tour | `sp_logs`, `sp_padd2s`, `sp_library`, `sp_astrometrics`, `sp_holodeck`, `sp_turbolift`, `sp_transporter` | the heads it sits under and its word (`LOG3 TEXT2`, `PADD5 HEADING1`) | `sp_logs.tsv`, … |

The font is `text`: the letters all three of the game's fonts
(`ext_data/fonts.dat`, tiny, medium and big) have.

**As the game reads them**, measured in its code:

- A string is between quotes, and may hold line ends; the parser keeps
  1,024 bytes of one (ui.qvm 114797, efuix86.dll 0x40003d16). A
  translation longer is cut there, and is *too long* to the check. A
  `"` can't be in one: it's written as `'`, and a line end or tab as a
  space. The text is written in Windows-1252.
- A `/` alone is the menus' empty place (ui.qvm 9049): not a line.
- A string with printf conversions (`%d`, `%02d`; a `%` before
  anything else is a percent sign, as the PADDs' `75%`) keeps them in
  the English's order, or is shown in English.
- **A file has a size its reader takes**: a larger one isn't read, and
  a larger `mp_normaltext` stops the game (ui.qvm 8953):

  | File | Bytes | Where |
  |---|---|---|
  | `mp_normaltext`, `mp_buttontext` | 15,000 | ui.qvm 8953, 9236; 1.0's 9311 |
  | `mp_ingametext` | 5,000 | cgame.qvm 5121 |
  | `mp_itemnames` | 5,000 | qagame.qvm 7687 |
  | `sp_normaltext` | 55,000 | efuix86.dll 0x40006942 |
  | `sp_buttontext` | 11,000, of which 10,999 read | efuix86.dll 0x40006793, 0x400067b2 |
  | `sp_ingametext` | 4,000 | efgamex86.dll 0x2002a2c8 |
  | `sp_logs` | 110,000 | the Expansion's efuix86.dll |
  | `sp_library`, `sp_astrometrics` | 50,000 | the Expansion's efuix86.dll |
  | `sp_turbolift` | 10,000 | the Expansion's efuix86.dll |
  | `sp_holodeck`, `sp_transporter` | 5,000 | the Expansion's efuix86.dll |

  The Expansion's own efuix86.dll takes 14,000 of `sp_buttontext`; an
  install with both single players reads the one file with both, so
  the lower is kept. `sp_padd2s`, `objectives`, `tactical`, `items` and
  `infostrings` have none found (the PADDs' English is 60,007 bytes).
  A translated file is written with its comments left out when whole
  it would be larger; if it still is, the last lines that don't fit
  stay in English, and the check names the first.
- **Which file**: the code asks for `<name>.dat` when `g_language` is
  empty or `ENGLISH`, else `<name>_<g_language>.dat`, then `<name>.dat`
  (qagame.qvm 7547 to 7648). The pack's copy is the plain name's, so it
  is shown with the game's own setting; with `g_language` set to
  `DEUTSCH` or `FRANCAIS` the game reads its own German or French.
- On a pure server the game's code reads the copy too: Reluva doesn't
  hide loose files there.

The fonts map each byte to a glyph (`{x, y, length}`, -1 for none); each
of the three has 165: ASCII, 127, 159 (Windows-1252's `Ÿ`), `¡ © ® ¯ ¿`
and `À` to `ÿ`. They lack the curly quotes, `€` and `Œ`, which the game
draws as nothing; its own English has a few (`’` twice in
`sp_normaltext`, and more in the Expansion's PADDs and `infostrings`). A
pack's `ext_data/fonts.dat` and `gfx/2d/chars_tiny.tga`,
`chars_medium.tga`, `chars_big.tga` take the game's place, and the check
counts its letters from them. For a pack that brings no `fonts.dat`,
the game's are written again with its letters (T25, below), as the
game's code draws only what they have.
The menus' fields draw with another picture, `gfx/2d/charsgrid_med`,
a grid with the byte as its cell: it is written again with the pack's
letters, with a shader script that lets Holomatch's fields reach the
grid's letters past 0x7F
([T39](#t39-elite-forces-fields-2026-12-29)).

At the start a profile's pack is read with the game's mount (the session
the launcher hands the start); the files it changes are made in memory,
not on disk. Not translated: the pictures with words in them, and the
voices.

**Not known (T63).** Elite Force has no `.menu` files or layout data,
and its fonts' gap and scale on each screen aren't on file, so no width
can be measured.

### Midtown Madness 2

Reluva draws Midtown Madness 2 itself: its menus, results and HUD are
Reluva's code, writing the game's text in Reluva's own 5×9 bitmap
font (`font::drawText`), by code point. So a pack's text goes to it as
Unicode, with no code page, from six kinds of file
(`age/translation.h`):

| Text | File | Key | Pack's table |
|---|---|---|---|
| The game's strings: the menus' and the races' words, the lessons' names and messages | `mmlang.dll`'s string tables | the string's id (`357`) | `strings.tsv` |
| The cities' names and their races' | `tune/<city>.cinfo` in `mm2core.ar`: `LocalizedName`, and the lists `BlitzNames`, `CircuitNames`, `CheckpointNames` | the key, and a list's place from 1 (`BlitzNames 3`) | `cities.tsv` |
| The cars' names and colours | `tune/<car>.info`: `Description`, and the list `Colors` | the same (`Colors 2`) | `cars.tsv` |
| What a race opens, said on its results (T42) | `race/<city>/<city>_rewards.csv`: each row's message, after its four fields | the row, from 1 after the heading (`row 3`) | `rewards.tsv` |
| Reluva's own lines (T42): its menus' hints and fields, the network's messages, the race's words where the game has none, the keys' names, the help viewer's labels | `reluva.txt`, which isn't the game's: Reluva gives it among the game's files (`age/own_text.h`, `common/own_text.h`) | the line's English, `%1` to `%9` for what's put in it | `reluva.tsv` |
| The help (T42): `MM2HELP.HLP`'s topics' titles and paragraphs, and its index | `reluva-help.txt`, which Reluva gives where the game has the help (`common/help_translation.h`) | `topic 3 title`, `topic 3 paragraph 2`, `keyword 10`, `contents 4` (from 1) | `help.tsv` |

With the English release (2026-12-27) that is 812 lines: 639 of
`mmlang.dll`'s 667 strings (its 28 font names, *Gill Sans MT, 10, 16,
0, 400*, aren't lines: Reluva draws its own font), 66 of the two
cities (their names and 64 races: only the first `Count` of a list,
as the game reads them), and 107 of the 20 cars (their names and 87
colours, 51 different). Since T42, 4296: 20 rewards' messages (10
a city), Reluva's 162 lines of its own (145, and the help viewer's 17)
and the help's 3302 (135 topics' titles, 2625 paragraphs and 542 index
words; the help has no contents file).

**As they're written**:

- `mmlang.dll` is written again in memory with every string table in
  a section added at its end, which the resource directory then points
  to (`replacePeStrings`;
  [mmlang.md](../engines/age/games/mm2/formats/mmlang.md#translated)).
  Its strings are UTF-16, so any letter fits.
- A tune file keeps every byte but the values translated, its CRLF line
  ends among them. A list's items are split by `|`, and a line ends a
  value: a translation with a line end, or a `|` in a list's item, is
  shown in English, and the check names it as too long for where it's
  drawn, with why.
- A rewards message keeps its row's fields, and the rows their order;
  `parseRewards` cuts commas and spaces from a line's end, so a
  translation ending in one, or with a line end, is shown in English and
  named by the check.
- `reluva.txt` is written as each line's English, a tab and its
  translation; `GameStrings::say` shows the translation, or else the
  English, with what's put in it. A line with a tab or a line end in it
  is shown in English and named by the check.
- The help's words are filled into `reluva-help.txt` below a heading
  saying they're a translation's, and the viewer puts them in place of
  the help's own as it loads it (*The helps* below).
- The menus cut and pad some columns to a number of letters (the
  results' names to 30, the replays' to 24, the network games' lists);
  since T28 by letter rather than byte (`font::column`), so a letter of
  more than one byte isn't split.

**Letters**: Reluva's font has ASCII and some Latin-1 of its own. A
letter it lacks is built of its own parts, as T8's are (an accent over
its base letter), or made of the pack's `font.ttf` fitted to the font's
5×9 cell: sized by its H, and a letter wider than the cell squeezed into
it (`font::translationLetters`). The pack's letters are given to the
font while the game runs (`font::setExtraLetters`), and taken back when
it's left. The check counts a letter as drawn by the same test. Without
a `font.ttf`, a Cyrillic or Greek letter is the font's stand-in, as
before.

At the start a profile's pack is read over the game's mount, mods and
all; the files it changes are made in memory. The tools name a pack
with `-set translation-pack=<folder>` (`run-copy`), or `-translation`
(`age menus`, which draws the race picker and the garage without 3D).

Not translated: the words in pictures, which are most of the menus'
(388 pictures in `mm2tex.ar`'s `jpg/`, the buttons in `texture/`);
Reluva's own English (its fallbacks and about 26 lines of its own, as
"Amateur" beside the driver's name, "Automatic", "(locked)"); the help
(`MM2HELP.HLP`); and the voices. Names a player types, and the
network's chat, are sent in UTF-8 but cut by byte at the network's
limits.

**What the check measures (T63).** The lines the check calls "too long
for where it's drawn" above are those it can't write: a line end, a
`|`, a comma or a space at the end, a tab. It holds lines to Reluva's
own cuts too:

- a race's name in a city's lists (`BlitzNames`, `CircuitNames`,
  `CheckpointNames`) past the records' table's 24 letters
  (`kRaceNameLetters`), where it's cut;
- a rewards message, wrapped at spaces into rows of 44 letters
  (`kUnlockLetters`) as the results screen wraps it: a word longer than
  a row, or more than the 6 rows (`kUnlockRows`) the screen shows below
  the box's top. Several messages opened at once are joined, so one
  alone is the least it takes.

The counts are Reluva's own, shared with the screens, not the game's.
The results' columns aren't measured for the game's strings: no table
says which of `mmlang.dll`'s strings go there. The lobby's are (T70,
from its shots): a car's `Description` to the 19 letters of its column
with teams, the narrower (29 without), and `mmlang.dll`'s 122 to 125
(COPS, ROBBERS, BLUE, RED) to the team column's 9, the English's
length being the room where it's longer.

**Reluva's own lines (T69).** Each is held where Reluva draws it, in
its font's 6 pixels a letter at its scale: in its `tune/widget.csv`
box, from x + 6 (not held where the game has no `widget.csv`); in the
lobby's chat, cut at 58 letters; in the message box's 4 rows of 38
(`wrapWords`); in a table heading's columns (the lobby's, the sessions'
and the records'); centred by its bytes, as `drawCentred` places it; or
to the screen's edge or the next thing from its x. What fills it is at
its longest: a driver's name at the 20 letters typed, a player's at
the network's 40, a server at 31, a replay's name at 40, the game's own
strings by number, and the longest city, race, colour and key name
shown. Where the English is already past its room (eight chat lines,
the sessions' *via server* and its suffixes, the stunt's *%1 m from the
end*, *%1 won*, *%1 (Professional)*, *Keypad Enter*), the room is the
English's. Not held: the 12 help lines MM2 never draws (it opens the
help in English), and fill-ins with no bound, measured by their known
part (the system's error text, `options.txt`'s key numbers). Whether
*%1  (%2)* at the top runs into the HUD's clock isn't known: the clock's
pictures' width wasn't found, so it's held to the screen's edge.
Confirmed from the code, the one heading's 85 letters from the records
picture's width. The English held up as its own
translation fits. The made-up pack has 11 race names too long.

### LEGO Alpha Team

Reluva runs LEGO Alpha Team's own program, which reads its text from six
tables in `Locale_en.pac` and draws it, by byte, with the `.DDF` bitmap
fonts in `Etc.pac` ([ddf.md](../engines/netimmerse/games/legoalphateam/formats/ddf.md)).
So a pack's text goes to it as the tables written again in the pack's
code page, and its fonts as the `.DDF` files and their pages written
again with the pack's letters at that code page's bytes
(`netimmerse/alphateam/translation.h`).

| Table | What it has | Pack's table |
|---|---|---|
| `BRIEFING_EN.TXT` | the missions' briefings | `briefing.tsv` |
| `CREDITS_EN.TXT` | the credits | `credits.tsv` |
| `ETC_EN.TXT` | the menus' and screens' words | `etc.tsv` |
| `KBD_EN.TXT` | the keys' names | `kbd.tsv` |
| `SPACES_EN.TXT` | the places' names | `spaces.tsv` |
| `UNITS_EN.TXT` | the team's and the enemy's names | `units.tsv` |

A table is Windows-1252 with CRLF line ends: a `==key==` line, then the
entry's lines, up to a blank line; a line starting `#` is a comment.
An entry may have several lines (the credits, ten of the briefings),
which the pack's line has joined by line ends. With the English release
(2026-12-27) that is 516 entries with text.

**As they're written**: only the entries' lines change; the keys,
comments, blank lines and line ends are kept. A line of a translation
can't be blank, start with `#` or be a `==…==` line, or the table would
read otherwise; and the game's text window hides what is between a `[`
and the next `]`, and all after a `[` with none (measured on the title
screen, 2026-12-27; the game's own tables have no `[`). Such a
translation is shown in English, and the check names it as too long
for where it's drawn, with why. So a made-up line here is marked with
`«` and `»` rather than brackets (`madeUpMarks`).

**Fonts**: the 12 fonts have the same 211 letters, Windows-1252's but
`€ Ž ž ¯`, on two 256×256 pages: bytes 33 to 127 on page 0, 128 to 255
on page 1, drawn smaller and scaled by the game. Which font draws which
line isn't known, so every font is given every letter the pack needs,
and the check counts a letter as drawn only if all 12 have it. For a
pack in another code page, each font's bytes from 128 are the pack's
letters: the font's own where the letter is the same, else built of its
own parts or made of the pack's `font.ttf`, as T23's, sized to page 1's
cell. Page 1 is written again with them packed in rows, and the font's
records pointed at them; page 0, with ASCII, is kept. A letter there is
no room for, or none to make, has an empty record and is drawn as
nothing.

At the start a profile's pack is read over the game and its mods: the
tables and fonts it changes are written to the save folder's
`.reluva-translation`, and the two archives rebuilt over the others with
them, as a mod's are (the game asks for a member loose in its folder
first, so one there is used instead, and named in the log). The tools
name a pack with `-translation <folder>` (`netimmerse at-run`).

Not translated: the words in pictures (the menus' buttons and the
mission cards' titles); the voices; the program's own text. The
program's `toupper` and `isspace` are the emulator's C library's,
ASCII only (T27's audit): a line the game puts in capitals would keep a
non-ASCII letter as it is (not measured).

**Not known (T63).** The size and wrap of every window are in
`LoadComp.dll` or a UI file not yet identified, so no width is
measured.

### Ultimate Yahtzee

Reluva runs Ultimate Yahtzee's own program in its x86 emulator, and
draws the program's windows, menus and text itself, in its 5×9 font
(T27's audit). The program's words are its resources: string tables,
menus, dialogs and the combo boxes' lines (`DLGINIT`), and MFC40.DLL's
strings and dialogs. Each of the game's three editions has its own
program; a pack is a language beside them, over the English one
(`yahtzee/translation.h`).

| File | What it has | Pack's table |
|---|---|---|
| `YAHTZEE.EXE` | 195 strings, 10 menu items, 147 dialog lines, 12 combo-box lines | `yahtzee.tsv` |
| `DLLS/WIN95/MFC40.DLL` | 337 strings, 29 dialog lines, a combo-box line | `mfc40.tsv` |
| `reluva.txt`, Reluva's own (T42) | the Save and Load dialog's 11 lines, the help's title and its 2 messages, the help viewer's 17 labels | `reluva.tsv` |
| `reluva-help.txt` (T42), from `YAHTZEE.HLP` and `YAHTZEE.CNT` | 2 topics' titles (the rest have theirs in their text), 494 paragraphs, 12 contents lines, 13 index words | `help.tsv` |

A string's key is its number (`1001`); a resource's, its kind, number
and place (`menu 2.1`, `dialog 376.0`, `combo 376.0`, the combo boxes'
lines being `DLGINIT`'s). Of the program's 321 strings, 126 are file
names (no space, a three-letter extension), which aren't words and
aren't given. With the English release (2026-12-27) that is 731 lines;
since T42, 1283. Reluva's own files are UTF-8, as Reluva draws them,
whatever the pack's code page.

**As they're written**: the resources changed are written again in a
section of their own at the file's end, the rest of its resources kept
where they are (`replacePeResources`), and the program loaded from
those bytes; the files on disk aren't changed. Strings and dialogs are
Unicode, which the emulator gives the program in the pack's code page
(`LoadStringA`, the dialogs' text, `MultiByteToWideChar`, `GetACP`);
combo boxes' lines are written in the code page. Menus are built by the
program itself from their resource, keeping each UTF-16 unit's low byte
as a letter, at most 99 (0x40aebb): a menu's text is written as its
code-page bytes, each as the unit U+00XX, which comes back as the byte;
a menu's text past 99 letters is cut, and the check says so.

**A dialog's room** (T41): a label, a button's or a check box's title
that a pack's words make too long is given room in the dialog written,
measured as Reluva draws it (`gdi.cpp`, the emulator's dialog units,
the pack's letters). Its control is made wider first, by its alignment
(a left-aligned label rightwards, a centred one and a push button both
ways, a right-aligned one leftwards; a check box's, a radio button's
and a group box's never move), as far as 2 units before a control
beside it, 4 inside a group box around it, or the dialog's own margin;
then, where it wraps, taller, as far as the control below it; then a
left-aligned label moves left. A label alone in its row makes the
dialog wider, up to 600 pixels, the rest moved by half as much. What
still doesn't fit is the check's (*doesn't fit in its dialog*); its
end isn't drawn.

**What's filled in**: a string with printf's conversions (`%d`,
`%5.1f`) or MFC's numbered places (`%1`) has to keep them, in order, or
it's shown in English and the check says why; `%%` and a lone `%` are
the text's own.

**Drawn**: the program's text is drawn by Reluva in its font, by code
point once converted from the pack's code page; the letters its font
lacks are built or made of the pack's `font.ttf`, as T28's. Without a
`font.ttf`, a Cyrillic or Greek pack's letters draw as `?`. Reluva's
font has no `©` (the About box), in English as in a pack.

**Reluva's matches**: the host knows four of the game's own messages
(the CD prompt, the Battle rule, leaving's question, the players'
dialog) by their string or dialog numbers, which the emulator gives in
the program's code page (`programString`, `programDialogCaption`), so
a pack's words are matched too.

At the start a profile's pack (or the `translation-pack` setting) is
read over the game; a pack runs the English edition, in the pack's code
page. The tools name one with `--translation <folder>`
(`yahtzee retail-check … translation`).

Not translated: the words in pictures (the scorecards, the tables'
plaques; about 59 a language); the help file; Reluva's own Save and
Load dialog, English in every edition.

**The combo boxes (T63).** A combo box's lines (its `DLGINIT`) are
held to the field the box shows them in: the box's width in pixels,
less its margins and the arrow's button (4 + `kComboArrowWidth` + 2),
or the English's widest where that is wider, in the dialog's font. A
longer line has its end cut. Four lines of the made-up pack's are 2
pixels over. `DialogLayout`'s controls now carry their ids to find the
box a `DLGINIT` fills.

Not known: where the string tables' 532 strings are drawn, whose
rectangles are set as the game plays.

**Reluva's own lines (T69).** Each is held to its room: the Save and
Load dialog's title in 374 pixels of its title font, *No saved games*
in 360, *File name* and the status lines in 370, the buttons in 78, all
in the dialog's letters (`gdi.cpp`); the help's title to the 49 letters
its heading keeps; the help viewer's lines in its fixed 6 pixels a
letter (12 at scale 2), the tabs in 79, the search field in 587, the
foot in 499 up to Close and *Tab/Enter: follow link* in 135 up to
Print, its buttons in 116, 80, 85 and 93 (`graphics/help_viewer.cpp`).
Where the English is wider, its width is the room. Not held:
*Illustration unavailable.*, only in a page saved for print, and *Tab:
next link  Enter: follow*, only in a viewer without printing, which
Yahtzee never opens. Confirmed from the code; a viewer room is whole
letters, so a pixel either way within a letter changes nothing.

### The Need for Speeds

Reluva runs both games' retail programs in its x86 emulator, and each
draws its own text, by byte, from its `.ffn` fonts (T27's audit). A
pack's text is laid over the game's files as a mod's layer, in the
pack's code page, and the fonts it draws with are written again with
the pack's letters (`nfs/translation.h`), as T25 does for Jedi Knight's
and Elite Force's.

| Game | File | What it has | Pack's table |
|---|---|---|---|
| Need for Speed III | `FeData/text/text.<lang>` | the front end's 1,929 strings, 1,905 with words | `text.tsv` |
| | `FeData/menus/*.mnu` | 41 lines of their own (`text=` that isn't a string's key), in 6 menus | `menus.tsv` |
| | `GameData/CarModel/*/car.viv`'s `fedata.<lang>` | the showroom's words of 17 cars, 519 lines | `cars.tsv` |
| Need for Speed II SE | `FeData/pc/text/text.<lang>` | 1,498 records, 1,453 lines with words | `text.tsv` |
| | `GameData/DashHud/pc/textsim.<lang>` | the race's 15 messages | `textsim.tsv` |

The language is the install's (`install.win`: NFS III its first line,
NFS II SE the word after that line's first three characters), English
if it's none Reluva knows; a pack's table names the English file, and is
written as the language's (`text.ger`). A string's key is its number in
the table; a menu's line, its number among the menu's `text=` lines; a
car's, its number in `fedata`. With the US Classics NFS III that is
2,465 lines; with NFS II SE, 1,468.

**As they're written**: a table again in its own layout, NFS II SE's
with each line's place kept (`writeTextTable`); a menu with its line's
value replaced; a car's `car.viv` rebuilt with its `fedata` written and
every other file as it was. They're written into a folder of their own
(one for each save folder, under the temporary folder), which the host
reads over the game and its mods.

**The fonts**: each `.ffn` a line draws with is written with the
letters the pack's text has at their bytes, built of the font's own or
made of the pack's `font.ttf` (`fontForText`, `writeFontGlyphs`); its
other glyphs are kept where they are. A made letter's ink is the font's
own commonest solid level: at the edge's level, Cyrillic was drawn
faint. Each new glyph's picture starts at a column of 8, as the front
end's fonts' do. The code page's small letter whose byte less 0x20 is
no letter of the code page (Greek's `ς`, 0xF2) is drawn as its capital
there, which is where the program puts it in a title.

- **NFS III's titles** are drawn from `sci20`, whose glyphs the program
  makes at start, from a fixed alphabet for each language (pointers at
  0x564160 to strings at 0x5494fc, read at 0x4d9406), into codes from
  0xE0 (0x4d9484), in tables of 270 (0x8b763c on), 46 letters past the
  other fonts' 224 (`kTitleLetters`). For a pack the host writes over
  the English string an alphabet of the space and the letters of the
  pack's front-end text, put into capitals as the program does (bytes
  from 0xE0 less 0x20, and a to z: 0x4d9320, 0x4d9348), in their bytes'
  order, and points the six languages' pointers at it. Past 45 letters
  the least used are left out, drawn as spaces, and the host says
  which. Bytes below 0xE0 the program leaves as they are, so `sci20` is
  written with a small letter's capital at its byte (`і` as `І`). The
  line under a title (*Single Race*) uses the same alphabet.
- **NFS III's `arial10b`** is copied at start (0x4d94d3 to 0x4d9551)
  into a 256-wide texture from row 128 (0x8b7614), its glyphs 0x20 to
  0xFF one after another (0x4d9240), x and y kept as bytes (0x8b7858,
  0x8b774a), a row ended where x + width + 4 would pass 255 (0x4d92ad).
  Its glyphs past the texture's foot aren't drawn: the first written
  font ran out at 0xEA, and Cyrillic's `л` on vanished. So it's written
  with only the bytes the front end's text and the cars' words draw
  (every other glyph past 0x7F left empty), and the host says which
  letters are past the room (`pastGlyphCache`). The model, each glyph
  its advance and a pixel wide and a row the font's line height, is
  what fitted what was seen: with it the retail font fills up to 0xF9;
  its last six aren't confirmed.
- **NFS II SE's `swiss36`** (the *RACE* button and the other size-36
  lines) holds 20 of `swiss36a`'s glyphs, the same pixels and offsets.
  Written alone, with its `Ö` emptied, the game stopped in its menus;
  it's written as `swiss36a` is, with the pack's letters, and the check
  reads its letters there. Any font's own glyph at a byte the pack's
  text has no letter for is kept.
- **NFS II SE's front end** draws each line in the font of its record's
  size (0x4056e0: 13, 14, 16, 18 and 36); the five lines of size 24
  (*km*, *miles*, *laps*, *lap*) pick none and draw in the font left
  from the line before, so the check names no font for them.

**What's filled in**: nothing; the programs fill in none of these
lines' words (T27).

At the start a profile's pack (or the host's `-translation <folder>`)
is written and laid over the game (`translationFiles`); the launcher's
Language section is every engine's.

NFS II SE's race messages are drawn from `HUD.FSH`'s pictures of
capitals, one a byte ([text.md](../engines/nfs/formats/text.md#nfs-ii-ses-race-messages)):
the pack's `textsim` lines are written in capitals where the code page
has them, and `HUD.FSH` with a picture for each letter they draw, then
for the code page's other letters, the most used in the pack's text
first, as far as the program's 99 pictures go. A letter is the game's
own picture, one built of them (*А* as *A*, *Ã* of *A* and *Ñ*'s
tilde), or made of the pack's `font.ttf` and outlined as the game's
are; the game's strokes are two pixels wide, so a bold `font.ttf`
matches them best. A picture of another letter at a byte the pack's
letter has none for is taken out (*Ñ* where Windows-1251 has *С*), and
the letters with none are told. A pack's own `HUD.FSH` is used as it is.

Not translated: the words in pictures (NFS III's titles' and HUD's,
NFS II SE's 27 a language); the programs' start-up messages; the
two-byte fonts' mode (Chinese, Japanese and Korean, later).

**Where it's drawn (T68).** NFS II SE's lines of `text.eng` are held
against the screen's edge from the x, style and font their record
gives: 640 less x for a line from its left, x for one from its right,
twice the nearer for a centred one, in the font the size picks
(`swiss13`, `fixed14`, `swiss16`, `swiss18`, `swiss36`) with the
pack's letters, as the game will have them. Its race messages are held
to the screen's 640, each byte's picture in `HUD.FSH` moving the pen on
by its centre's x plus its x, or 10 for a byte with none (0x467412).

**Not known (T68).** 828 of NFS II SE's lines have x and y of 0 and
are placed by the program, which isn't traced; the 5 of size 24 pick
no font. Neither is measured: a shot of the main menu shows one of
them, *single race* at the top right, past the screen's edge with the
Central European pack, and cut there. Where a race message starts
isn't traced, so it's held to the whole screen, which is more room
than it has. NFS III's `.mnu` files give no widths, but for three text
boxes in `instcar.mnu`, which the game never shows (T68), and the
cars' table isn't studied.

### A translation pack

A folder, added to the library as a mod is, whose `reluva.mod.ini` says
what it is:

```ini
[mod]
schema = 1
id = motoe-french
name = Français
version = 1
type = translation

[compatibility]
engine = awe
game = motoe

[translation]
language = fr
```

The engine and game are required, since a pack's keys are one game's
text; the language is a tag of two or three letters and up to three
subtags (`fr`, `pt-br`, `sr-latn`). Only a translation names a language.

The language also says the pack's letters (T22, `translationScript` in
`common/translation.h`): its script subtag where it has one (`latn`,
`cyrl`, `grek`: `sr-latn` is Latin, `az-cyrl` Cyrillic), else the
language's own. Belarusian, Bulgarian, Macedonian, Russian, Serbian and
Ukrainian, and Bashkir, Chuvash, Kazakh, Kyrgyz, Mongolian, Tajik and
Tatar, are Cyrillic; Greek (`el`) is Greek; every other language is
taken as Latin, as nothing yet shows another script. A game that reads
a byte a letter is given the pack's text in its language's code page
(`translationCodePage`, T34): Windows-1251 for Cyrillic, Windows-1253
for Greek, and for Latin Windows-1250 where the language is written
with Central Europe's letters (Bosnian, Croatian, Czech, Hungarian,
Polish, Romanian, Serbian in Latin, Slovak, Slovenian, and the two
Sorbians: Windows' own code page for each) and Windows-1252 for any
other. Their tables in `common/text.cpp` are the Unicode Consortium's
mappings, which glibc's `CP1251`, `CP1253` and `CP1250` match byte for
byte. Romanian's comma-below `Ș ș Ț ț` aren't Windows-1250's (it has
the cedilla forms), so the check names them. The languages after
Ukrainian have letters Windows-1251 lacks (Kazakh's `ә`, Tatar's `ң`),
which the check names. A pack with no manifest, as a translator's
folder may be before it's added, is Latin.

Its tables are every `.tsv` file in the folder, read in the order of
their names: UTF-8, tab-separated, the first line the headings `file`,
`key`, `column`, `english`, `translation`, then one line of the game's
text each:

```text
file	key	column	english	translation
text/itemlist.txt	knife	In-game Item Description	A kitchen knife.	Un couteau de cuisine.
```

- `file` is the game's file, as the game names it (`Text\itemlist.txt`
  is `text/itemlist.txt`); `key` and `column` name the row and column,
  as the engine's adapter keys them (T3).
- In every cell but `file`, `\t`, `\n` and `\\` stand for a tab, a line
  end and a backslash. Lines that are empty or start with `#` are
  skipped.
- An empty `translation` is a line not translated yet. The same file,
  key and column in two lines is refused, naming both.
- At most 16 MiB a table and 500,000 lines a pack.

### Held up to the game

`checkTranslation` (`common/translation.h`) holds a pack up to the
game's text, as the engine's adapter lists it with the font each line
is drawn in. It shows a translation only where the game has that line
and its English is the one the translation was made from. It reports:

- **untranslated**: the game's lines the pack doesn't translate;
- **unknown**: the pack's lines for text the game doesn't have;
- **out of date**: made from other English than the game's, after a
  patch or a mod changed it. The game's English is shown there until the
  translator updates the line;
- **missing letters**: letters the line's font can't draw, each once. The
  line is still shown.

### The translator's tools

Two of reluva-tool's shared commands (`devtools/translation.cpp`), for
a game whose engine can show it a pack: Orient Express, so far. The game
is the first an engine finds in the folder that can; any other is
refused, as it can't show a pack yet. Where a folder holds more than
one game, `-game <id>` (to either command) names it: Clue's CD holds
`clue` and `clue-uk`. Both print the game they read.

```bash
reluva-tool translation-export <game folder> <pack folder> -language fr
reluva-tool translation-check <game folder> <pack folder>
```

`translation-export` writes the pack's tables from the game's text,
every line with its English and an empty translation, in six tables by
where the text is shown: `dialogue.tsv`, `movies.tsv`, `journal.tsv`,
`items.tsv`, `interface.tsv` and `exits.tsv`. A new pack gets a
`reluva.mod.ini` for its language (`-language`, needed only then). Run
over a pack, it keeps every line the pack has as it is, the out-of-date
and unknown ones included, which are the translator's to update or
delete, and adds the game's lines it hasn't got, untranslated, after
them (`exportTranslation`). So a pack is brought up to a patch or a mod
that adds lines without losing any work.

`translation-check` holds the pack up to the game, as the start does,
and lists, the first ten of each unless `-list` is given:

- the lines untranslated, out of date, and not the game's text;
- the letters each line's font can't draw, by the fonts
  `Text\fonts.txt` names;
- lines too long for where they are drawn (`overlongTranslations`): a
  dialogue line or subtitle needing more rows at the dialogue box's
  width (944 pixels, `DialogueTables::wrap`) than any of the game's own
  English lines takes, 4 in the English 1.0 release, or an exit's label
  wider than the widest English one (224 pixels). The game's boxes were
  made for its English, so its longest is the limit taken, not a size
  traced in the original program. Other text isn't measured.

It ends with `translation check: N problem(s)` and fails if there are
any; untranslated lines aren't problems.

Where the pack has a `font.ttf` (T23), the check says how many of the
lines with letters their font lacks have every one in it, and lists
those that haven't (*letters neither its font nor the pack's font.ttf
has*): a letter its code page lacks is in neither.

```bash
reluva-tool translation-fonts <game folder> <pack folder> [picture folder]
```

`translation-fonts` (T23) measures each of the game's bitmap fonts as
the pack over it has them: how many rows, the rows of an H and the one
its feet are on, the clear columns before and after a letter, and the
pixel values its letters have. With the pack's `font.ttf`, it says the
size each font's letters are made at and those the TrueType font can't
make, and, given a folder, draws each font's own letters and the pack's
script's capitals and small letters made of it into a picture there.
Generations', Clue's and Harbinger's fonts are known to it
(`TranslationAdapter::bitmapFonts`); Generations' are drawn in a grey
for each value, as their colours are the screen's palette's.

With the English 1.0 install (2026-12-23): the export writes all 4,621
lines in six tables (4,610 since T7, 4,595 since T70), and again over
itself adds none and changes no byte; the check of a pack with a line of each kind found each: a line
made from changed English, one for an item the game hasn't got, seven
Polish letters Calisto MT lacks (its `ó` is there), a dialogue line of
9 rows and a label of 530 pixels. The `translation` step of the
game-files test does the export, the second export and the check
([motoe's TESTING.md](../engines/awe/games/motoe/TESTING.md)).

### Letters the font lacks

Calisto MT, the font of nearly all the game's text, has 6 of Latin
Extended-A's 128 letters ([Sources and checks](#sources-and-checks)).
For the rest (T6), in this order:

1. **The pack's own font.** A font file in the pack under
   `Interface/Fonts/`, named as one of the game's (`calist.ttf`,
   `arial.ttf`, `arialn.ttf`), is read in the game's place
   (`packFonts`, `translatedFiles`), and drawn wherever `Text/fonts.txt`
   names that font. One the game hasn't got is left out: no row could
   name it. The start's log names each one used. Its letters are the
   translator's choice, and so are its sizes: a font made to other
   measurements sets and wraps the text otherwise.
2. **Made of the font's own letter and accent.** A Latin Extended-A
   letter the font lacks, but whose base letter and spacing accent it
   has, is drawn from those two (`Font::setComposedLetters` in
   `graphics/truetype.h`): `ż` of `z` and `˙`, `Č` of `C` and `ˇ`, `ő` of
   `o` and `˝`. Calisto MT has every spacing accent (`´ ¸ ¨ ˆ ˇ ˘ ˙ ˚ ˛ ˜
   ˝ ¯`) and a dotless `ı`, so all but a few of Extended-A's letters
   are drawn in its own style:
   - an accent above sits over the base's middle, raised over a
     capital or a tall letter by as much as its top is above the
     x-height;
   - a macron at the acute's height and cut to its letter's width, as
     Calisto MT's `¯` is a bar the width of a letter's whole advance,
     at an overline's height;
   - a cedilla under the middle, an ogonek at the right edge;
   - the caron of `ď`, `ľ`, `ť` and `Ľ` as an apostrophe after the
     letter.
3. **Arial.** A letter that can't be made so is drawn in the game's own
   Arial (`Font::setFallback`), which has all of Latin-1 and Extended-A,
   at Calisto MT's em size, on its baseline: the stroked letters `ł`,
   `đ`, `ħ`, `ŧ`, and `ĳ`, `ĸ`, `ŀ`, `ŉ`, `ŋ`, `ſ`, `ĵ`, `ģ`, Latin-1's
   `·`.

None of this touches the game's own text: no English line has a letter
its font lacks (checked with the English 1.0 install, every line in the
font its use names), and the composing and the fallback only draw
letters the font hasn't got. The fonts of other engines don't compose
or fall back. A letter none of them has (an emoji, Cyrillic) is still a
*missing letter*.

**Another script's** (T22): a letter the game is given in a code page
that hasn't got it (`é` in Windows-1251) is shown as `?`, and is a
missing letter whatever the font, in a line whose font isn't known as
well (`checkTranslation`'s code page). The game's bitmap fonts were
read as Windows-1252's (`bitmapFontLetters` takes both code pages), so
a letter of another is drawn as itself only where the two have it at
the same byte (`text::codePageShows`): a Cyrillic pack's `Д` is byte
0xC4, which Generations', Clue's and Harbinger's fonts, and Jedi
Knight's and Elite Force's, draw as `Ä`. With the games' own fonts every
Cyrillic and Greek letter is missing, as T21 found; T23 is for the
fonts a pack brings. The start's log names the script and code page,
and how many lines have letters the code page hasn't got.

**A pack's own fonts** (T23). A pack may hold fonts in the game's
own format, named as the game's (`packFiles`), read in their place; or
a TrueType font, `font.ttf`, which the letters the game's fonts lack are
made of.

- A pack's font in the game's format is a font for the pack's text, so
  its bytes are its code page's letters: a Russian pack's at 0xC9 is
  `Й` (`TranslationAdapter::fontCodePage`, `glyphsInCodePage` in
  `graphics/bitmap_letters.h`). The game's own are Windows-1252's.
- The letters made of `font.ttf` (`MadeLetters` in
  `graphics/made_letters.h`) are drawn to the measure of the game's font
  they are made for (`measureBitmapFont`): at the size whose H is as many
  rows as the font's, its feet on the font's H's, with the font's clear
  columns before and after, a pixel inked where the letter covers half
  of it, or where it's the middle of a stroke too thin to cover any
  pixel by half, and in the colour the font's letters most often have in
  that row. A font whose letters shade from row to row (Generations'
  *ACTION*: three values) keeps its rows' colours; outlines, shadows and
  grey edges within a row aren't made, only the row's commonest value.
  Ink above the font's rows or below them is cut.
- Which TrueType font to bring is the translator's: a bold, narrow one
  beside Generations' *ACTION*, a plain one beside Clue's. One font
  makes every font's letters, each at its own size; a font's small
  letters are made as the TrueType font has them, even where the game's
  are small capitals (Clue's *16ptfont*).
- A letter of another script made of parts (T23): Cyrillic's `Ё Ѓ Ї Ќ
  Ў Й` and `Ѐ Ѝ`, and Greek's with a tonos or a dialytika
  (`letterParts`), so a pack's font or a TrueType font with the base
  letter and the accent has them, as Latin's built ones are. A Greek
  capital's tonos goes before it, at its top (`Ά`); where the font has no
  tonos, an acute is taken for it.

The games Reluva draws draw the made letters (T24: Generations, Clue,
Harbinger, The Fallen), and the check counts them as their fonts' own.
For the programs that draw their own (T25: Jedi Knight, Mysteries of
the Sith, Elite Force) the check counts the letters `font.ttf` would
bring apart, as above.

`translation-check` counts a composed letter as the font's own, and
lists the lines with letters drawn in Arial apart (*letters drawn in
Arial, as their font lacks them*: Arial is the font the engine's
adapter names, `TranslationAdapter::borrowedFrom`), as they may look
out of place beside the font's own: not a problem.

Seen with the English 1.0 install (2026-12-24), drawn by
`GameFonts` in the dialogue's style: *Zażółć gęślą jaźń*, *Příliš
žluťoučký kůň úpěl ďábelské ódy*, *Árvíztűrő tükörfúrógép* and every
composed capital and small letter, magnified. The accents are Calisto
MT's and sit clear of their letters; `ł` in Arial is a little lighter
than Calisto MT's strokes. No player has read it yet.

### For every engine

Since T8 (2026-12-24) a pack's reading, checking, export and progress
are shared (`common/translation_files.h`). What an engine gives is its
game's files and an adapter for them (`TranslationAdapter`), from
`MetaEngine::translationFiles`:

- its lines (`text`), each with its key and the font it's drawn in;
- the pack's table a file's lines are exported to (`table`);
- a file with the pack's lines written in where the game shows them
  (`fill`), called once for each file a pack has lines for, however
  often the game reads it (`translatedFiles`);
- the pack's files read in place of the game's, its fonts
  (`packFiles`);
- each font's letters (`letters`), and the font a missing one is
  borrowed from (`borrowedFrom`);
- the lines too long for where they're drawn (`overlong`).

`applyTranslation` puts a session's pack over the files the engine
starts the game with, `translationProgress` gives the launcher's
counts, and the two commands above use the same adapter: an engine that
gives one gets the tools, the launcher's progress and the start's log
with nothing more. `awe` gives Orient Express's (`awe/translation.h`),
the same tables, cells and fonts as before. Its game-files steps
(`patch`, `content`, `translation`, `translation-play`, the route to
the credits with the made-up pack) gave the same records after the
move, 2026-12-24.

**Code pages.** A game whose text is bytes, a letter each, draws a
pack's UTF-8 in its code page (`text::toCodePage`: Windows-1252 or
ASCII), a letter it hasn't got as `?`. A check counts such a letter as
missing whatever its font has (`bitmapFontLetters`).

**Letters built from a bitmap font's own.** A bitmap font's glyphs are
a byte a pixel, in whatever the font's pixels are (palette indices, a
level of grey). `BitmapLetters` (`graphics/bitmap_letters.h`) builds a
letter the font lacks of its base letter and an accent, as
`letterParts` (`common/letters.h`) decomposes Latin-1's and Latin
Extended-A's letters: the table TrueType's composing uses, which still
takes Extended-A's only. The accent is the first of:

1. one of the font's own letters with that accent, less its base
   letter: the rows over the base letter's top (under its bottom, for a
   cedilla or an ogonek), the clear rows between them kept. A
   capital's accent for a capital and a small letter's for a small
   one, if the font has both: a font may draw them flatter over
   capitals;
2. the font's spacing accent, or the ASCII mark like it: `'` for an
   acute or `ď`'s caron, `` ` ``, `^`, `~`, `"` for a diaeresis, `°` for a
   ring, `,` for a cedilla, `-` for a macron, `.` for a dot; a clear row
   above the letter, none under it;
3. made of another: a caron is a circumflex turned over, a double acute
   two acutes, an ogonek a cedilla turned round.

The accent is centred over the base's ink (an ogonek at its right
edge, a macron cut to its width). A small `i`'s dot is taken off first
(the ink over its first clear row), and `ď`, `ľ`, `ť`, `Ľ` are wider by
an apostrophe and a column. The pixels are the font's, so its colours
are too. A bitmap font has no room over a capital, as a cell is a line
high: the accent is drawn at the glyph's top, over the letter's top
row if it must. A letter that isn't made of parts (`ł`, `ø`, `æ`), or
whose base or accent the font hasn't got (an ogonek in a font with no
cedilla nor comma), stays missing.

Generations draws built letters since T10, in its four fonts
([Star Trek Generations](#star-trek-generations)), Clue since T11 in its
seven ([Clue](#clue)), The Fallen since T12 in its HUD's, given room
above the letter ([The Fallen](#the-fallen)), Harbinger since T13 in
its two, raised as The Fallen's ([Harbinger](#harbinger)). They are tested with fonts made in the tests
(`common.unit.letters`, `stgenerations.unit.translation`,
`clue.unit.translation`, `unreal.unit.translation`,
`stharbinger.unit.translation`), glyph by glyph,
and seen in the games' own fonts in their games.

### Played with a made-up translation

T7 played the game through with a translation of every line, made up
from the player's own install, no translator's text needed:

- `translation-export -made-up` fills each untranslated line with
  `madeUpTranslation` (`common/translation.h`): each Latin letter
  accented, the rest as it was, between brackets, a third longer with
  tildes. *Monsieur Poirot!* is *[Mőńśíëůř Pőířőť! ~~~~~]*. A line of
  words gets its tildes as words of up to five (T60), so a game that
  wraps at spaces wraps it as it would a translation; a line of one
  word gets them in one run, as one word stays one word translated.
  The accents
  are Latin-1's and Latin Extended-A's of each kind T6 draws: the
  font's own, composed, and Arial's `ł`. A line shown in English, cut
  short, or in a letter the font lacks stands out. It is a test, not a
  language: its tag is `qps`, a private-use one.
- In the pack's script (T22): a pack whose language is Cyrillic or
  Greek is made up in that script's letters, the same way. Each Latin
  letter is one of its code page's, its letters past ASCII among them:
  Cyrillic's `ё ґ і ј љ ў ї` from Windows-1251's 0x80 to 0xBF, Greek's
  tonos and dialytika letters and `ς`. *English* is *[Ёнґлісх~~]* in
  Cyrillic. Their tags are `qps-cyrl` and `qps-grek`.
- In Central Europe's letters (T34): a pack in a language of
  Windows-1250, or `qps-ce`, is made up in its letters, those Windows-1252
  lacks among them (`ą č đ ě ł ň ő ř ś ť ů ź`, `Ă Ć Ď Ę Ł Ń Ŕ Ť Ű`).
  *Load* is *[Łőąđ~]*.
- `game-run -play <route> -translation <pack>` plays the route with the
  pack applied to the files as a profile's language is
  (`applyTranslationFolder`). It counts each line said, as the dialogue
  logs it, as the pack's or the game's English.
- `translation-check -over <folder>` lays a folder of files over the
  game's, as an add-on's official layer is (`openFilesUnder`), to see
  what a patch or a mod puts out of date.

The gamedata step `translation-play` does the first two, and `patch`
holds a made-up pack up to Patch 1's files.

**Found: the print cards.** The first run stopped in act 6b, 142
actions short of the credits. Antoinette's report to Poirot didn't offer
*The footprints in the snow belong to Foscarelli*, so its required line
was never said and the act couldn't end. That choice's condition,
`tag printfoscarelli=printsill`, is set when the magnifier matches two
print cards. A card matches when its *Flipped Description* names the
other: `itemlist.txt`'s 11 `print…` cards hold another card's name
there (`printsill`'s is `printfoscarelli`), not a description. The pack
had translated those cells, so no card matched. The original's reader
takes a cell's Translation (`0x420c6e`), so a pack with those cells
translated likely breaks the original's puzzle too: which field its
magnifier compares (`0x41e2e0`) isn't traced. Reluva matches as before,
and those 11 cells are no longer lines: the export doesn't write them,
and a pack's line for one is *not the game's text*, left out. A
description that is an item's name (*Gun* for `gun`) is still a line.

Checked with the English 1.0 install (2026-12-24):

| What | Found |
|---|---|
| The made-up pack held up to the game | 4,610 of 4,610 lines translated, 0 out of date, 0 with letters no font has; 3,149 with letters drawn in Arial (`ł`); 59 too long: 9 lines of dialogue in 5 rows where the game's take at most 4, and 50 exits' labels wider than 224 pixels |
| The route played with it | 1,075 of 1,075 actions, to the credits; 2,221 lines said, every one the pack's |
| Seen on screen (the route with `-3d -sound`, `-shot <n>l<k>` and `<n>c<k>`) | the first line and a long one in the dialogue box, wrapped as the English is; a choice box; Mrs. Hubbard's line of 5 rows, its fifth over the box's bottom edge, as *too long* warns |
| The pack held up to Patch 1's files | 0 out of date: Patch 1 changes `Text/acts.txt`, two scenes and the program, but `acts.txt` has no Translation column, so no line a pack holds |
| The pack held up to a mod changing one line (*Monsieur Poirot!* to *Monsieur Poirot, wait!* in `Act01a.txt`, by hand) | that line out of date and untranslated, shown in English; the other 4,609 translated |

Not seen on screen in T7: the journal, the inventory's descriptions,
the movies' subtitles and the menus with the pack, though their tables
are filled as the dialogue's are; and the exits' labels, which Reluva
doesn't draw. T14 saw the inventory's names, the journal's books and
the documents' names
([Acceptance with the real games](#acceptance-with-the-real-games)).
The made-up pack's lines a third longer than the English
are longer than most translations, so the 59 too long are more than a
real one would have.

### A profile's language

A profile plays in at most one translation, chosen apart from its mods
(`ContentManager::setTranslation`): a translation can't be enabled as a
mod, and only one registered for the profile's game can be chosen. It
is kept in the profile's own file (`translation` under `[content]`) and
reaches the game through its session (`ContentSession::translation`),
checked again as the game starts: its folder still there, still a
translation for this game, and the engine one that can show it
(`ContentSupport::translations`). Safe mode plays without it. Removing
the pack from the library is refused while a profile, or a profile's
previous copy, still names it.

### In the launcher

The Mods window has a **Language** section under Community Mods: a list
of **The Game's Own Text** and each translation added for the game, with
its language, choosing the selected profile's (`drawModsLanguage` in
`gui/launcher_mods.cpp`). A translation is added as a mod is, with **Add
Mod Folder...** or **Add Mod Package...**, and listed with the mods, but
has no box to turn it on there. Beside the chosen one, how far it is
with the game's text: *1,234 of the game's 4,610 lines translated; 3
out of date, shown in English*, and lines for text the game hasn't got
or with letters its font lacks, if any, and its subtitles (T22): *12 of
the game's 34 spoken lines subtitled* where the engine knows them, else
*2 subtitles, the game's spoken lines not known* (`MetaEngine::translationProgress`,
counted as `translation-check` counts, against the game's release, not
the profile's mods). That is worked out on a thread of its own; with the
real install it takes about 60 ms. A game that can't show a translation
has no list, and says so.

### Shared profiles

A shared profile (**Export...**) names its translation as it names its
mods, in its list of mods after them, with its package and where it
came from. Its slot (`PortableContentProfile::translationIndex`) is kept
in a `[translation]` section that names a required feature,
`required_features = translation`, as per-resource choices are kept: a
Reluva that doesn't know it refuses the file, instead of enabling the
pack as a mod. On import, the copy chosen for that slot must be a
translation, and every other slot's must not; it becomes the new
profile's language. **Import Without Them** leaves the language out
with the slot. A per-resource choice can't name the translation's slot,
nor can the mod that runs as the game.

Its subtitles setting (T22, `PortableContentProfile::subtitles`) goes
with it as `subtitles = off`, `on` or `speaker` in `[portable]`, none
for the game's way, and is the imported profile's. It names no required
feature: a Reluva without subtitles leaves it, as it shows none. A
setting a profile can't hold is refused.

### Subtitles over a game

A pack's `subtitles.tsv`, at its root, holds the game's spoken lines,
one a sound (`common/subtitles.h`):

```text
sound	from	to	speaker	english	translation
com010/4			Computer	Turbolifts to the Habitat Ring are not currently functional.	...
com02y/26	0	2400	Sisko	...	...
roll die			Butler		
```

- `sound` is the sound's name as the engine plays it, lower case, `/`
  between folders and its extension dropped (`subtitleSoundName`:
  `Turn_MS.WAV` is `turn_ms`); or an archive's entry, named so by its
  engine (T17's Harbinger, its conversation and line).
- `from` and `to`, whole milliseconds into the sound, split a long one
  into lines; both empty, the line is the whole sound's. A sound has one
  line for the whole or spans that don't overlap.
- `speaker` is who says it, shown with the setting below. A cell's
  escapes are a text table's (`\t`, `\n`, `\\`), and 100,000 lines at
  most. A line with no words is a place for them, as `translation-export`
  writes one for a sound whose words aren't on file: read, never shown.
- An empty `translation` shows the `english`: an English pack of words
  that aren't on file (T18, below) is one whose translations are empty.

It isn't one of the pack's text tables: `readTranslationPack` leaves it
out, and a pack of only subtitles is a pack with no text lines.

**When a line is up.** The engine tells the pack's lines
(`SubtitleTrack`) as each sound starts, with its length where it knows
it, and as it stops. A line is up while its sound plays, 300 ms more,
and at least its reading time: a second and 60 ms a letter, about 17
letters a second (`subtitleReadingTime`). A sound stopped short of its
length (a line skipped, the scene left) takes its lines with it at once;
one of no known length is its stop's, and up a minute at most if never
stopped. A span from at or after a sound's end never comes. The track is locked, so an engine may tell it from its audio's
thread.

**How it's drawn.** Over the game's picture, after the game's own
drawing (`System::setScreenOverlay`, shown by the SDL backend in 2D and
3D alike, the window's scaling with it): white letters on a dark band
(alpha 170), centred, at a 20th of the picture's height (24 pixels at
480, 12 at least), each line wrapped to nine tenths of its width, two
rows at most. A line too long for two rows is shown two at a time
through the time it's said; with two lines up, the last two rows
(`subtitleRows`, `SubtitleOverlay` in `graphics/subtitle_overlay.h`).
The band's bottom is a 20th of the picture's height up, or just above
a bar the game keeps there (Clue's, rows 413 on). The game's own
picture is never changed: its screens' checksums are the same.

**The font.** The pack's own `subtitles.ttf`, else the system's, found
by name (`systemFontPaths`): Arial on Windows, Helvetica or Arial on
macOS, DejaVu Sans or Noto Sans on Linux and the BSDs. None is
committed. A font that isn't TrueType is passed over. As the game
starts, its log says how many lines and in which font, and how many
have letters the font lacks; with no font, nothing is shown, and it says
so.

**What the check measures.** `translation-check` wraps each subtitle as
the overlay wraps it at 640 by 480 (`SubtitleOverlay::widestRow`, rows
of at most `rowRoom`, 568 pixels: nine tenths of the width less the
band's margins) and lists a line with a row wider than that: a word the
wrap can't break, which runs past the band. A line's length isn't
measured: the overlay pages it two rows at a time. It measures in the
font the overlay would draw in, the pack's `subtitles.ttf` or else the
system's, so without a `subtitles.ttf` the result depends on the
machine the check runs on.

**A profile's setting.** `subtitles` under `[content]` in the profile's
own file (`ContentProfile::subtitles`, `ContentManager::setSubtitles`):
`off`, `on`, `speaker` (on, with who speaks: *Butler: ...*), or none,
the game's way: on when the profile's language holds subtitles, else
off (`subtitleChoiceMode`). It reaches the game through its session
(`ContentSession::subtitles`); safe mode plays without it. In the Mods
window, a **Subtitles** list under the Language one, for games whose
engine shows them (`ContentSupport::subtitles`): *The Game's Way*,
*Off*, *On*, *On, With Who Speaks*. A shared profile doesn't carry it
yet.

**Which engines.** Each engine tells the track its sounds and keeps its
own lines out: `startSubtitles` (`graphics/subtitle_overlay.h`) reads
the session's pack, sets the overlay and gives the engine its track.
Since T16:

| Game | What is told | Where |
|---|---|---|
| Clue | The butler's 34 lines, by file, with their lengths; stopped when the next starts or the game's sounds stop. Told with no sound device too, so the lines are still shown; not with *Butler Voice* off, as a line is shown with what is heard | `Play::sound`, `Play::stopSounds` |
| Clue (T18) | The same, its words a pack's alone: the 28 not on the ticker, each with its length, as places (`TranslationAdapter::subtitles`); the six turn lines the ticker shows never drawn over it | `butlerLines`, `clue::translationAdapter` |
| Harbinger (T17) | Each conversation line said with its voice, by its dialogue and line (`com010/4`), with its length; stopped when the next starts or the conversation ends; told by the game's own clock, and with no sound device too | `Game::startSpeech`, `Game::stopSubtitle` |

The tools: `reluva-tool clue game-run <game> -translation <pack>
[-subtitles off|on|speaker] -shots <folder>` writes its shots with the
subtitles over them, as a window shows them (`blendOverlay`).
`reluva-tool stharbinger conversations <game> [runs] [pack] -subtitles
<choice>` counts the lines said, told and shown; `stharbinger shots ...
-subtitles <choice>` draws a line said with its subtitle over it.

**A game's own lines.** Where the words are on file, the engine gives
them in its English (`TranslationAdapter::subtitles`), and
`startSubtitles` shows them with the pack's (`SubtitleStart::game`,
`shownSubtitleLines`):

- each of the game's lines in the pack's translation, and with its
  speaker where it names one, if the pack's line is for the same sound
  and span and was made from the same English; else in the game's
  English. An out-of-date line is shown in English, as the text's are;
- for a sound whose words aren't on file, the pack's lines for it, as
  [below](#subtitles-over-a-game) (T18);
- then the pack's lines for sounds the game doesn't name (its engine
  couldn't read them, as two of Harbinger's): the pack fills the gap;
- a pack's line for another span of a sound the game has a line for
  isn't shown: the game's line is.

So with no pack, *On* shows the game's English; the game's way is on
only when the pack holds subtitles, as the game had none. The tools
write and check them with the text: `translation-export` writes
`subtitles.tsv` of the game's lines, keeping the pack's (`-made-up`
fills them too); `translation-check` says how many are translated, and
which are untranslated, out of date, of a span the game hasn't, or for
sounds the game doesn't name, and the lines with letters the
subtitles' font (the pack's or the system's) lacks. An engine whose clock
isn't the System's gives its own (`SubtitleStart::clock`), and clears
the track when its clock starts again (`SubtitleTrack::clear`).

**Sounds whose words aren't on file** (T18). The engine gives them too,
with no English, their lengths where it knows them, and marks those
whose words the game shows itself (`SubtitleLine::length`,
`shownByGame`). Their words are written by a person who listened, never
by a machine, and none are committed: an English pack (`en`) holds
them in `english`, its translations empty; a pack of another language
holds them in both, or in `translation` alone. So:

- `translation-export <game> <pack> -language en -spoken-only` writes a
  pack of the subtitles alone, a pack's tables left as they are (and
  refused for a game whose spoken lines Reluva doesn't know): a place,
  with no words, for each such
  sound, for its listener to fill in, splitting a long one into spans
  if they like (`from` and `to`, in the time the game plays it); an
  export into a pack that has them keeps theirs. `-made-up` fills the
  places with the sound's name, made up (`[Ťëśť: řőłł ďíë~~~~]`): never
  anyone's words.
- the game shows each span the pack has words for, with the game's
  speaker where the pack names none, and nothing for a place; places
  alone don't make the language one with subtitles, for the game's way;
- `translation-check` says how many of those sounds are written, which
  aren't, which lines are in English alone (all of an English pack's),
  and as problems a span from at or after its sound's end and a line
  for words the game shows itself: neither is ever shown. A pack's line
  for a sound the engine doesn't name is shown as it is, if the game
  plays it, and listed.

### The plan

The rounds of the first phase, each tested with synthetic data, then the
real game; all done, and the phase accepted on 2026-12-24:

1. **T1, audit** (done: [Sources and checks](#sources-and-checks)).
2. **T2, the pack** (done: [A translation pack](#a-translation-pack)): a translation pack as a kind of mod, with a
   `reluva.mod.ini` naming its game and language. It holds UTF-8 tables
   of `file`, `key`, `column`, the English and the translation. A
   profile chooses at most one language per game, above its mods. The
   pack is read and checked: every key known, the English it was made
   from still the game's (else *out of date*), and its letters drawn by
   the fonts the text uses.
3. **T3, Orient Express's text** (done: [Orient Express](#orient-express)): the tables' Translation cells filled
   from the pack as the game reads them, above any mod that changes the
   same tables. Each table's rows keyed by what names them (*Name* for a
   line, *Item Name*, *Tag*, a journal's heading and row). Exits'
   labels read from `navigation.txt`, if the original program does.
   Which Translation columns the original program reads, confirmed in
   its code.
   Reluva's own English, any drawn that isn't from the tables, found
   and listed.
4. **T4, the translator's tools** (done: [The translator's tools](#the-translators-tools)): two new commands of the awe tool.
   `translation-export` writes a pack's tables with every line in English and nothing
   translated; `translation-check` reports what is untranslated, out of
   date, too wide for its box in the font it's drawn in, or in letters
   the font lacks.
5. **T5, the launcher** (done: [In the launcher](#in-the-launcher), [Shared profiles](#shared-profiles)): a language list in the Mods window, the pack's
   progress shown with it, and a pack added as a mod is.
6. **T6, Central European letters** (done: [Letters the font lacks](#letters-the-font-lacks)): a font in the pack drawn in
   Calisto MT's place; else a missing letter made of the font's own
   letter and accent, or drawn in Arial.
7. **T7, acceptance with the real game** (done: [Played with a made-up translation](#played-with-a-made-up-translation)): a made-up translation
   generated from the player's own install, accented and lengthened
   (*[Ëñglïsh téxt~~~]*), played until it is seen on screen, as P9.4's
   mods were. Patch 1, which changes `Text/acts.txt` and two scenes,
   shows what *out of date* catches.

After it, in later phases: the other games whose text Reluva draws (the
second phase, below), then subtitles drawn over a game that has none,
then other scripts.

### The second phase: the other games

Started 2026-12-24, with the plan's defaults (*Start T8*): the same
packs, tools, launcher and checks for the five other games whose text
Reluva draws, still in Latin-script languages. T8 to T14 done 2026-12-24,
accepted 2026-12-25.

**Audit** (2026-12-24, by reading each install and Reluva's code; the
ATTWN fonts' letters counted again by hand):

| Game | Its text | Fonts | What stands in the way |
|---|---|---|---|
| And Then There Were None (`awe`) | 77 dialogue tables (1,920 lines) under `Dialogue/`, `Text/itemlist` (141 items), 4 journal tables (239 rows), `interface` (39 `key=value` lines); cp1252, scrambled `.act` files read as `.txt` | TrueType: Arial Narrow (dialogue, items) and Arial have every letter; Innsbruck (menus) 95 of Latin-1, 10 of Extended-A; RulyRG (journal) 58 and 0 | No Translation columns but the dialogue's, which the game never shows; `translatableText` reads only `Text/`; the fixed font list skips composing and the fallback; a journal heading is matched by its text |
| Star Trek Generations | about 2,360 subtitle files (one beside each spoken line, the same name in several archives), 163 scans in `UNIVERSE.INI`, two text screens, the credits in `sgens.exe`; ASCII, upper case | 4 bitmap fonts with Latin-1's French, German and Italian letters, not `ñ ¿ ¡ ã õ å æ ø` nor Extended-A | Each string a byte of cp1252; a file keyed by archive and path; menus and HUD labels are pictures |
| Clue | 12 text files (the ticker's 3,978 lines: each suggestion written out, 663 a suspect), 345 labels of 42 dialogs in `dialogInfo.res`; cp1252; US and UK sets | 7 bitmap fonts, frame n letter n of cp1252: ASCII and most of Latin-1; the CD's ticker font lacks some punctuation | Reluva's own English in its front end; the UK set's English differs from the US's |
| The Fallen (`unreal`) | 91 `.int` files (about 3,270 strings: documents, objectives, tricorder scans, menus), 13 dialogue tables (about 2,100 lines, every one shown as the HUD's text); cp1252 | 46 Unreal fonts, one 256-letter page each, colours drawn in: only `SmallFont` has Latin-1; the HUD's have ASCII, the large ones capitals only | Fonts; Unreal's own `Language=` isn't followed (`.int` only); a missing letter is skipped silently |
| Harbinger | 1,717 dialogue menu labels (at most 24 bytes) shown; 5,941 spoken lines on file, never shown (no subtitles); the credits in `DEEP.EXE`; ASCII | 2 bitmap fonts, ASCII only | Fonts; its spoken lines need subtitles over the game, a later phase |

Text not to touch, seen in the audit: ATTWN's item ids and journal tab
names in `itemlist`; Generations' `STATES.INI`, the first three lines
of a text screen, file names in `UNIVERSE.INI`; Harbinger's clip names
(their letters drive the lip-sync), speaker codes and recording notes.

**Rounds**, each tested with synthetic data, then the real game:

8. **T8, shared parts** (done: [For every engine](#for-every-engine)).
   Each engine gives its game's lines and reads a
   pack's over its files, as `awe` does; the tools (`translation-export`,
   `-check`, `-made-up`) and the launcher's progress shared, not per
   engine. A pack's text written in the game's code page (cp1252, or
   ASCII), a letter outside it a *missing letter*. For bitmap fonts:
   which letters a font has, and a missing one built from the font's
   own glyphs, its base letter and an accent taken from one of its
   accented letters (`é` less `e`) or its ASCII marks (`` ` ' ^ ~ " , ``),
   in the font's colours; a pack may bring a font file in the game's
   place, as T6.
9. **T9, And Then There Were None** (done: [And Then There Were
   None](#and-then-there-were-none)). Its tables under `Dialogue/` and
   `Text/`, keyed as Orient Express's. With no Translation columns, a
   pack's line written into the column shown (*Line*, *In-game Item
   Description*, *Entry*), and `interface`'s values by key. Composing
   and the Arial fallback for Innsbruck and RulyRG. A heading
   translated once for all its rows.
10. **T10, Star Trek Generations** (done: [Star Trek
    Generations](#star-trek-generations)). Its subtitles keyed by archive and
    path, the scans by section and key, the text screens by line, the
    credits by place; the subtitle panel's width for *too long*.
11. **T11, Clue** (done: [Clue](#clue)). Its text files by file and
    line, the dialogs by dialog and control (no dialog has items);
    Reluva's own English as a table of its own. Each ticker line
    translated as written (no sentences built from parts, which the game
    doesn't do); the check names the US or UK set.
12. **T12, The Fallen** (done: [The Fallen](#the-fallen)). `.int`
    strings by file, section and key; the dialogue tables by line. Its
    letters built from its fonts' own, or a pack's font package in
    place of the game's; the scripts' strings UTF-8.
13. **T13, Harbinger** (done: [Harbinger](#harbinger)). Its menu labels by dialogue and choice, cut at
    24 bytes as the game cuts them; letters as T12. Its spoken lines
    wait for subtitles over the game.
14. **T14, acceptance with the real games** (done: [Acceptance with
    the real games](#acceptance-with-the-real-games)): a made-up translation of
    each, played or run until it is seen on screen: ATTWN's route to
    each of its codas, the content checks' runs for the others, with
    shots of each kind of text.

Questions for the owner, with what the plan takes if not told
otherwise: all five games, in this order; letters built from a bitmap
font's own glyphs, a pack's font as well; ATTWN's packs written into
the shown columns; Clue's ticker translated line by line; Reluva's own
English in a game (Clue's front end, Generations' and Harbinger's
menus) translatable as a table of its own.

### Acceptance with the real games

T14, 2026-12-24: each game's translation and translation-play steps
rerun with the current build, all 12 passing, then each game played or
run with a made-up pack (`translation-export -language qps -made-up`)
until its text was on screen, and shots of each kind looked at.

The made-up pack's letters are every accent of Latin-1 and Extended-A,
more than a bitmap font has. Where a game's fonts have neither the
letter nor its parts, the check names it (*letters its font can't
draw*) and the shot shows a blank or `?`. For the shots of Generations,
Clue, The Fallen and Harbinger, the pack was written again by hand
(a scratch script, not committed): each letter Windows-1252 lacks as
the same base with an accent it has (`ł` as `l`), and each letter the
fonts lack as well (`å ñ ã õ`; Harbinger's also `š ž`) the same way,
until the check found none. Clue's fonts lack `[`, `]` and `-`, so its
pack lost its brackets and padding; Generations' subtitle font has no `~`, so its
pack padded with `-`. What T8 to T13 counted, the letters the fonts
lack, is unchanged.

| Game | Run | Seen in the pack's text |
|---|---|---|
| And Then There Were None | the route's first 45 actions, then `key` and `point` | a line in the dialogue box, a choice box of three, an item's description in the inventory, the journal's tabs and a document's name; Extended-A drawn |
| And Then There Were None | each of the four codas' routes (2,103 or 2,104 actions) | to the credits with *coda#2bothalive*, *coda#3lombardalive*, *coda#4veraalive* and *coda#1neitheralive*; 1,398 lines said in each, every one the pack's |
| Orient Express | the route's first 20 actions, then `key` and `point` | an item's name in the inventory, the journal's books, a document's name |
| Star Trek Generations | the translation-play step's four runs, with `--shot` | a mission's subtitle, combat messages, the ending text *EnterpriseDestroyed*, the credits; every letter drawn, built ones included |
| Clue | `game-run -shots -translation` | the main menu, the network question, a suspect's player dialog, the player list with Reluva's own *Normal CPU*, the in-game menu, the save dialog, the ticker |
| The Fallen | `unreal play` M04_KiraL1 and TrainingRoom | the HUD's labels, the tricorder's title, the level's name, a spoken line's subtitle in the HUD's capitals, built accents above them |
| Harbinger | `stharbinger shots` | the new-game question, the credits, a conversation's choices |

The awe tool's playthroughs gained two actions for this, `key` and
`point` (`acts.md`): the search never takes them, so they are written by
hand after a route.

Not seen on screen: Orient Express's movie subtitles and menus, and
ATTWN's; The Fallen's documents and objectives, which come later in
its levels than the tool plays; Harbinger's spoken lines, which wait for
subtitles over the game. Text in pictures (Harbinger's menu buttons,
Clue's suspects' names, Orient Express's passport) isn't a line and
stays English.

### The third phase: subtitles over the game

Planned 2026-12-25, after the second phase was accepted; T15 to T20
done 2026-12-26, accepted 2026-12-26. A game's
spoken lines shown as subtitles Reluva draws over its picture, where
the game shows none, in the player's language or in English, and the
text of the games whose own programs draw it. Still Latin-script
languages.

What is known before the audit:

- Harbinger holds its 5,941 spoken lines in its conversations' files
  (`CCQ`) but never loads them, and draws no subtitles
  (`stharbinger/research/dialogue.md`). The words are on file; when
  each is said is the conversation's.
- Jedi Knight and Mysteries of the Sith draw their own cut scenes'
  subtitles, from strings in `.uni` files, in the programs Reluva runs
  in its x86 emulator. Elite Force sends a cut scene's
  voice line to its client game as a text key (`ct`), which it draws.
  Their text is translatable as files are; their fonts are the
  programs'.
- For the rest (LEGO Island, LEGO Alpha Team, Midtown Madness 2, the
  Need for Speeds, Ultimate Yahtzee, Birth of the Federation), whether
  their voices' words are anywhere on file isn't known.
- Reluva's own drawing has no font with Latin-1's letters: its
  launcher's is ImGui's, ASCII only, and no font may be committed.

The rounds, each tested with synthetic data, then the real game:

15. **T15, audit** (done: below): for each game not yet done, what it says aloud
    (voices, their files and count), whether the words are on file,
    how Reluva knows a line is being said (the sound it plays, the
    script that plays it), the text its own program draws and its
    fonts, and what stands in the way.
16. **T16, subtitles over a game, shared** (done: [above](#subtitles-over-a-game), and below): a pack's `subtitles.tsv`,
    a line keyed by the sound it is said with; Reluva shown when each
    sound starts and stops by the engine, and drawing the line over the
    game's picture, after the game's own drawing: wrapped to the picture, two lines at most at once,
    held as long as the sound plays and a reading time more, at a size
    the picture's. A setting of the profile's: subtitles off, on, or
    on with who speaks. Its font: the pack's, else the system's
    (Arial on Windows, Helvetica on macOS, DejaVu Sans or Noto Sans on
    Linux), found by name; the check says what letters each lacks.
17. **T17, Harbinger's spoken lines** (done: [above](#subtitles-over-a-game), and below): its `CCQ` lines as the
    English of `subtitles.tsv`, each shown when its voice is played;
    the English shown with no pack, as a setting.
18. **T18, games with voices and no words on file** (done: [above](#subtitles-over-a-game), and below): a pack may hold
    a line's English too, written by a person who listened (never
    machine transcribed), as an English subtitles pack (`en`): its
    check says which sounds it covers. The first game the audit finds
    the best fit.
19. **T19, the text their own programs draw** (Jedi Knight's and Mysteries
    of the Sith's done: [above](#jedi-knight-and-mysteries-of-the-sith), and below; Elite Force's:
    [above](#elite-force), and below): Jedi Knight's, Mysteries
    of the Sith's and Elite Force's strings and their fonts, as the
    second phase's games were, where the audit finds the program reads
    them from files Reluva can lay a pack's over.
20. **T20, acceptance with the real games** (done: below): each subtitle seen on
    screen with a made-up pack, played until said, with shots.

Questions for the owner, with what the plan takes if not told
otherwise: Harbinger first, as its words are on file; the overlay's
font the pack's, else the system's, none committed; English
subtitles as a pack of their own where the game has no words on file,
written by people; subtitles off by default where the game had none,
on when the profile's language holds them, and never for a line the
game shows itself; the hosted and emulated games' own text in T19,
after the overlay.

**T15, the audit** (2026-12-25): each game's install read, sounds and
lines counted, and Reluva's code read where each sound is played and
each frame drawn; every count checked again by a second reader, and the
disputed ones measured a third time. No one listened: where a sound's
words aren't on file, whether it is speech at all is the file's name's
guess, and whether a line on file is what the voice says word for word
isn't checked anywhere.

| Game | Spoken | Words on file | How Reluva knows a line is said |
|---|---|---|---|
| Harbinger | 5,942 conversation clips in 72 `DIALOGUE` archives (5,001 with sound, 5.25 h); 56 crew calls in the action sequences' `.VCE` cue lists; 24 movies with sound | The conversations': `CCQ` (in `SSE.ALL`), 5,941 lines, ASCII, a clip by its dialogue and line; 4,990 with text and sound, 15 text and no sound (stage text, a hum), 10 sound and only a note; `COM02Y` has 84 clips to 83 lines, so it may be one out from line 26. The words with their timings again in `PHONEMES` (50,853 words). The crew calls' and movies': none | `Game::startSpeech` plays every conversation line, its end known to the millisecond; the crew calls in `Arcade::playSound`, its handle dropped; movies by their frame clock |
| Elite Force | Scripted lines of the cut scenes and missions (ICARUS); 1,588 combat and AI calls; 42 Bink movies; the Expansion's tour narration | The scripted lines': `real_scripts/<map>/*.pre`, 1,985 voice lines with text, 200 without, in English, German and French (the Expansion's only English and German), keyed by the sound's path. The calls', the movies': none | The scripts' sounds through the sound system call Reluva serves the game's code. The game shows a cut scene's lines itself; with its default `g_subtitles` 2 it leaves the mission's lines unshown (18 shown to 25 with 1, in `voy1`'s first 3,000 frames) |
| Jedi Knight | Level lines played by cogs (135 voice files named), stormtroopers' and others' calls by sound class, Capture the Flag's announcer | Cut scenes': `ui\cutstrings.uni`, 187 `CUT_n` strings, chosen by a per-frame track in 20 Smacker files, shown by the game with full subtitles on. Calls: 190 of 486 sound-class lines carry their words as a comment. Level lines: a few print a `COG_` string beside them | Inside its own program, in the x86 emulator: Reluva sees only DirectSound buffers, not which sound they hold |
| Mysteries of the Sith | 497 voice files (`voice\`), 34 calls in `sound\`, 46 in `voiceuu\` named by nothing | 494 of the 497 have a `COG_<digits>` string of their number (22 of the calls' are only a label: *being hit 1*); cut scenes' as `COG_` strings by their `TRES` chunk, shown by the game | As Jedi Knight's |
| LEGO Island | About 1,000 clips in 26 `.SI` files: the characters, the Infomaniac on the radio, voice-overs | None: the `.SI` files name their objects only | Not known: in 400 frames of the hosted program DirectSound's `Play` was never called |
| LEGO Alpha Team | Training voice-over (112 clips), Ogel's monologues (12, 4.6 to 38 s), mission goals, briefings, names of parts and units | Goals (55), briefings (14) and names (88 of 95) in its `*_EN.TXT` tables, by their ids, shown by the game; training and Ogel: none | The sounds the game's code hands to Reluva's sound layer (`AddSource`), by name; music and ambience come that way too |
| Midtown Madness 2 | Race announcers, Crash Course instructors, Cops and Robbers' announcer, menu words, drivers' and pedestrians' shouts | None: 526 `.csv` cue tables name an event's clips, not their words | Reluva's own code plays each; some drop the handle |
| Need for Speed III | Police radio (three voices a track), the dispatcher, officers at the car, race calls, the showroom's narration; English, and on the CD Spanish | None (`text.eng`'s 1,929 strings are the HUD's) | The hosted program's sound calls; where a bank's slot starts, not yet traced |
| Need for Speed II SE | The showroom's narration (169 sounds, English; Spanish too), the race's calls and countdown in five languages | None | Not known |
| Ultimate Yahtzee | One word, *Yahtzee!* (and an older take of it) | Its name is its words | The sound library's calls, served by Reluva; not tried |
| Birth of the Federation (no install here: its docs and code only) | The interface's and advisors' lines in `english.snd`, the opening movie, the empires' movies, the endings | None known; 20 `.scr` files guessed to be the endings', not decoded | Reluva's own code plays the interface's; the endings aren't played yet |
| The games already done | OE: 23 movies without a table; ATTWN: the chapter cards' narration, 35 movies; Generations: 1,318 sounds without a `.TXT` (short calls, mostly), 14 movies; Clue: the butler (34 lines), its videos; The Fallen: its intro | ATTWN: two movies' words in its dialogue tables. The rest: none | Each in Reluva's own code: the butler's voice already held in `Play::sound` |

What it means for the rounds:

- **A line has three kinds of key**: a sound's name (a path, lower
  case, no extension: most games); an archive's entry (Harbinger's
  dialogue and line, Birth of the Federation's `english.snd` entry, a
  Need for Speed bank and slot, with its language); or a movie or long
  sound and a span of its time.
- **A line the game already shows isn't shown again**: Elite Force's
  cut scenes at the player's `g_subtitles`, Mysteries of the Sith's
  printed lines, Alpha Team's goals and briefings, and the five games
  already subtitled.
- **Three groups by what Reluva knows**: in its own code, ready
  (Harbinger, Clue, Orient Express and ATTWN, Generations, The Fallen,
  Midtown Madness 2, Birth of the Federation); through the stand-ins
  it serves a hosted game's code, measured (Elite Force, Alpha Team) or
  near (Yahtzee); and not yet known (Jedi Knight and Mysteries of the
  Sith, whose sounds are buffers; LEGO Island; both Need for Speeds).
  T16 serves the first two; the third stays a named gap until traced.
- **The best first game with no words on file** (T18): Clue's butler,
  34 lines of 2 to 3 seconds, keyed by file, its sound already held in
  Reluva's code and nothing on screen for it. Then ATTWN's chapter
  narration and Harbinger's crew calls.
- **Text the programs draw** (T19): Jedi Knight's, Mysteries of the
  Sith's (whose program asks for loose files before its archives,
  measured) and Elite Force's can be laid over as files. Alpha Team's
  `*_EN.TXT`, the Need for Speeds' text files, Midtown Madness 2's
  `mmlang.dll`, Yahtzee's string tables and Birth of the Federation's
  are as near, though no adapter reads them yet; Yahtzee's breaks
  Reluva's own matches of its English captions. LEGO Island's text is
  pictures.
- **Not in this phase**: Star Trek: New Worlds, not yet playable; and
  any movie or sound whose words aren't on file, until a person writes
  them.

**T16, subtitles over a game** (2026-12-25): the table, the track,
the overlay, the setting and the launcher's list, as
[above](#subtitles-over-a-game), with 10 cases of
`common.unit.subtitles` on made-up packs and a font made in the test.
With the real Clue (the US install, 2.0), `game-run` with a pack of
made-up lines for the butler's 34 sounds (`[Těšť: roll die]`, none of
them his words), `-subtitles speaker`: *34 lines, with who speaks, in*
DejaVu Sans; the human's first turn's prompt shown at 38 and 39 s, as
*Butler: [Těšť: roll die]*, above the bar; the screens' checksum the
same as without it. What was found:

- **Clue's ticker already shows "..., it is your turn."**, the line
  said with `turn_<suspect>`: T18's English pack for the butler leaves
  those six out, as a line the game shows itself; the four prompts and
  the disproving and accusing lines aren't on screen.
- **Reluva's Clue cuts the turn's line short**: the prompt is played at
  once after it, and stops it (`Play::beginTurn`), where the recordings
  hear the prompt about 3 s later
  ([Clue's known differences](../engines/clue/KNOWN_DIFFERENCES.md#not-yet-as-the-original)).
- Not done in T16: the other engines' sounds (T17 on), a shared
  profile's setting, and a game-files step with a record; the shots
  were checked by eye.

**T17, Harbinger's spoken lines** (2026-12-25): the game's lines from
its files, merged with a pack's, exported and checked, as
[above](#subtitles-over-a-game); `common.unit.subtitles`' *game's
lines* case and `stharbinger.unit.game`'s *conversation subtitles* (a
conversation of four lines made in the test, its English and a pack's
over it). A line is its dialogue's `CCQ` entry's text without its
`[label]` and `{notes}` (`Dialogue::getSpokenText`), keyed
`<dialogue>/<line>` as its voice is read (`DIALOGUE/<name>`'s entry
of that number); who says it by its clip's name in `CCF`
(`speakerName`: `kdkdax42` is Dax's), none for the codes not known
(`set`, `wey`, `car`, `dev`). With the English release (disc 1):

- **5,000 lines**, of the 5,941; 936 are only a label or notes. Five
  have notes whose braces don't pair: three say the line is now
  null, and two lose words in them, `rasms010/7` (*The Prophets are the
  very center ...*, an unclosed `{` where a `(` was meant) and
  `xmidarc5/3` (*Oh no you don't ... Breaking to pursue ...*); a pack
  may give those two, as sounds the game has no words for.
- **Every conversation played once** (`stharbinger conversations <game>
  1 -subtitles on`, 70 conversations): 1,160 lines said with their
  voice, 1,158 told, 1,097 different lines shown. The two not told: a
  door's sound (*{sound of door opening and closing ...}*) and
  `xmidarc5/3`. With a made-up pack for all 5,000 (`-made-up`), each
  shown in its brackets; `translation-check` finds none out of date or
  not the game's, and none with letters DejaVu Sans lacks.
- **Shots** (`stharbinger shots`): COM010's first line, *Computer...*
  (Bannik's), a second in, in English with *On*, and *Bannik:
  [Çőmpůťëř...~~~]* with the made-up pack and *speaker*. The menu's, the
  question's and the credits' shots are of the game's own picture,
  without the overlay: with English subtitles on, the same as without
  them, so telling the lines changes nothing in the game.

Not done in T17: the crew calls of the action sequences (56, no words
on file) and the movies; the words' own timings in `PHONEMES`, which
would let a long line be split where it's said, rather than paged
through; a shared profile's setting; the launcher's progress, which
counts the text's lines, not the subtitles'.

**T18, games with voices and no words on file** (2026-12-25): Clue's
butler, the audit's best fit, as [above](#subtitles-over-a-game);
`common.unit.subtitles`' *no words on file* case and
`clue.unit.translation`'s *butler's lines* (his 34 lines' files, and
their lengths from sounds made in the test, at Clue.exe's rate). With
the real Clue (the US install, 2.0):

- **28 places** written by `translation-export -language en
  -spoken-only`, each *Butler*'s: the four prompts, and the disproving
  and accusing lines of each suspect; not the six turn lines. Nothing
  else in the pack: its text tables aren't an English pack's.
- **A pack of made-up test words** (*Test words, not his: roll the
  die.*, none of them the butler's), with a sound split in two spans, a
  span past its sound's end, a turn line and a sound that isn't his:
  `translation-check` says 3 of the 28 written, the 25 others, the four
  lines in English only, and two problems, the late span and the turn
  line; the other sound listed.
- **Played** (`game-run -translation <pack> -subtitles speaker
  -shots`): *5 lines (0 translated; 4 the pack's for sounds whose words
  aren't on file)*; the human's first turn's prompt shown at 38 to 40 s
  as *Butler: Test words, not his: roll the die.*, the game's speaker,
  as the pack names none; the turn's line before it not drawn over the
  ticker.
- **The game-files steps** (`clue.gamedata.translation`, `-play`, and
  Harbinger's): their English copy of a pack now keeps
  `subtitles.tsv`'s six columns, which it took as a text table's five;
  Harbinger's records, made before T17, brought up to its subtitles and
  Clue's to the butler's places.

Not done in T18: the butler's words themselves, a person's to write;
the other games without words on file (ATTWN's chapter narration,
Harbinger's crew calls, next by the audit), which need their engines to
name their sounds; a span's times in the file's time rather than the
game's (Clue plays its sounds 65/64 fast, so a span 1.5 % early).

**T19, the text their own programs draw: Jedi Knight and Mysteries of
the Sith** (2026-12-25): their string tables and fonts, as
[above](#jedi-knight-and-mysteries-of-the-sith), with 6 cases of
`sith.unit.translation` on tables, fonts and archives made in the test
(test words only). With the real games (the US retail releases):

- **Exported**: Jedi Knight 1,452 lines in 7 tables (`jkstrings` 787,
  `cutstrings` 123, `credits` 322, `sithstrings` 25, the episodes' 140,
  49 and 6); Mysteries of the Sith 2,243 in 7 (`jkstrings` 1,102 with
  `GUI_JEDIONLY_HINT #2`, `credits` 270, `sithstrings` 26, the
  episodes' 734 and three of 37). Held up as its own translation, each
  game's English has no problem but the one `~` its large fonts lack.
- **A made-up pack**: every line shown (*1452 of the game's 1452
  lines*, *2243 of 2243*); the lines too long for their line, by
  design, 7 in Jedi Knight's first episode and one in Mysteries of the
  Sith's `jkstrings`.
- **Played** (`sith host -translation`): the program reads the
  written tables at `C:\ui\jkstrings.uni`, `C:\misc\sithStrings.uni`,
  `C:\ui\credits.uni` and `C:\episode\jkm\misc\cogStrings.uni`, as
  measured; its menus and a level's loading screen show the made-up
  text, the letters its fonts have drawn (`á ë Ñ`) and the others as
  `?`. Jedi Knight played on into Nar Shaddaa with it.
- **The game-files steps** (`translation`, `translation-play`, each
  game's): the New Player screen with the made-up pack differs from the
  game's own; with the English as its translation it is the game's,
  byte for byte, as without a pack.

The shared made-up translation keeps a printf conversion (`%s`, `%-3d`,
`%%`, Windows' `%S`) as it is: accented, every line of the games' with
one was refused. The other games' translation steps, rerun with it,
are unchanged.

Not done in T19 for these games: the pictures with words in them, and
the voices' sound.

**T19, Elite Force** (2026-12-26): its text files and fonts, as
[above](#elite-force), with 7 cases of `idtech3.unit.translation` on
files and fonts made in the test (test words only), and a case of
`idtech3.unit.content` that a profile's pack reaches the start's mount.
With the real game (the English CD's 1.0, the patched 1.2, the
Expansion Pack on its own and over 1.2, as imported):

- **Exported**: 1.0 2,779 lines in 11 tables; 1.2 2,855 in 11; with the
  Expansion 4,457 in 18. Held up as its own translation, each English
  has no problem but the curly quotes the fonts lack (2 lines, the
  Expansion's 12).
- **A made-up pack**: every line in its file (*2855 of the game's 2855
  lines*); too long by design, as the made-up lines are longer: in 1.2
  10 strings past 1,024 bytes and `sp_normaltext`'s last 260 lines
  kept in English to stay under 55,000; with the Expansion 24 strings,
  and the last lines of `sp_normaltext`, `sp_buttontext` and `sp_logs`.
- **Played** (`ui-run`, `sp-menus -translation`): Holomatch's menus as they start,
  single player's and the Expansion's, each drawn with no pack, the
  made-up pack and the English as its translation. The pictures drawn
  (their places, colours and shaders, as a digest) differ with the
  made-up pack, and with the English are the game's, in every release.
- **The game-files steps** `translation` and `translation-play` hold
  that, with records for each release. The menus' records changed, as
  the tools now print the digest.

Not done in T19 for Elite Force: the pictures with words in them, the
voices, and `g_language`'s other languages translated.

**T20, acceptance with the real games** (2026-12-26): every game's
`translation` and `translation-play` steps rerun with the current
build, all 18 passing (Orient Express, And Then There Were None, Clue,
Elite Force, Jedi Knight, Mysteries of the Sith, Generations,
Harbinger, The Fallen). Then each game with subtitles over it, or with
its own subtitles, played with a made-up pack
(`translation-export -language qps -made-up`) until its lines were
said, and the shots looked at. To know which lines were said, the
subtitle track now prints each one as it starts, at a debug level of 1
(`clue game-run -subtitles` sets it); and `clue game-run -computers
<seconds>` lets six computer players play, as the butler speaks on
computer players' turns that the plain run never reaches.

| Game | Run | Said and seen |
|---|---|---|
| Clue | `game-run -translation -subtitles speaker` | the butler's *roll die* on Miss Scarlet's turn, drawn over the board as *Butler: [Ťëśť: řőłł ďíë~~~~]* |
| Clue | `game-run -computers 1500`, three players | 30 lines said, 7 different (*can disprove* and *cannot disprove* each for three suspects, *accused correct*), the accusation's shown over the bar |
| Clue | `game-run -computers 2400`, six players | 69 lines said, 13 different: *can disprove* and *cannot disprove* for each of the six suspects, and Colonel Mustard's *accused correct*, drawn over the bar |
| Harbinger | `stharbinger conversations -subtitles speaker`, one run | 70 conversations, none stuck; 1,160 lines said, 1,158 told to the track, 1,097 shown, every one the pack's; *Bannik: [Çőmpůťëř...~~~]* in the shot |
| Jedi Knight | `sith host -translation`, New Game with a player's `fullsubtitles 1` | the cut scenes 01-02A and 03-04A: every line the pack's, under the picture, the letters its font lacks as `?`; without full subtitles, only the location's caption |
| Mysteries of the Sith | the same, with Jedi Knight's CD 2's marker beside its CD | the opening and *s1l1ocs*, the first level's cut scene: every line the pack's |
| Elite Force | `ui-run -v -translation`, its picture list drawn again from the paks' images (a scratch script) | Holomatch's title, welcome, the holodeck's label and the copyright lines, in brackets, the letters its fonts lack as `?` |

Jedi Knight's and Mysteries of the Sith's cut-scene subtitles are the
games' own (`CUT_` strings in `cutstrings.uni`), drawn by the program;
the pack only replaces their text. With or without a pack the program's
debug output says *Premature 'END' found after only 787 lines in
'ui\jkstrings.uni'*, and the same for its other tables: the games' own
files, not the pack.

Not seen or not done:

- Elite Force's cut scenes' subtitles (`real_scripts/<map>/*.pre`,
  shown by the client game) are not in its adapter's tables, so stay
  English; nor are its levels' voices.
- Of Clue's 28 butler lines, 15 were said across the runs: the
  others are three prompts said only on a person's turn when a room or
  passage is near (the plain run's is *roll die*), the four other
  suspects' *accused correct*, and the six *accuse incorrect*, as no
  computer player accused wrongly.
- Harbinger's crew calls and its movies have no subtitles yet.
- Jedi Knight's and Mysteries of the Sith's subtitles for voices in
  their levels, past the first cut scenes: not played to.
- No shot for Elite Force comes from its own renderer: the picture is
  put back together from the list, which is what the steps check.

### The fourth phase: other scripts

Planned 2026-12-26, after the third phase was accepted; T21 to T26
done 2026-12-27, accepted 2026-12-27. It is the plan's
last step since T1, *then other scripts*. First the ones written left to
right whose letters stand alone, Cyrillic and Greek: each fits an 8-bit
code page (Windows-1251, Windows-1253) as the games' Windows-1252 does,
and needs no shaping. Every game done so far, and the subtitles over
them, the same way: the pack written in UTF-8 as now, the game given
its text in the code page it reads, with a font that has the letters.

21. **T21, audit** (done: below): for each game done, how its text would carry
    another script: where its bytes become letters (Reluva's TrueType
    drawing, a bitmap font indexed by byte, the program's own); whether
    each font, and each program, can hold a code page other than
    Windows-1252, measured where the program draws; which fonts a
    pack can lay over the game's, as a mod's files; and which of the
    overlay's system fonts have the letters. Every count checked again
    by a second reader.
22. **T22, shared** (done: below): a pack's script and code page, said in its
    language; the text converted to it where the game reads it; the
    check of what the code page and the fonts lack in that script; a
    made-up pack in Cyrillic and in Greek, as `-made-up` is for Latin
    letters, test words only. Two leftovers of the third phase that every
    pack meets: a shared profile carries its subtitles setting, and the
    launcher's progress counts the subtitles' lines.
23. **T23, fonts a pack brings** (done: below): a pack's own fonts, bitmap or
    TrueType, used in place of the game's where the game's lack the
    letters; their letters checked as the game's are. None committed:
    the tests' fonts made in the test.
24. **T24, the games Reluva draws**: Orient Express, And Then There Were
    None, Generations, Clue, The Fallen and Harbinger, and the
    subtitles over them, with the made-up packs (done: below).
25. **T25, the programs that draw their own**: Jedi Knight's, Mysteries
    of the Sith's and Elite Force's text in the code page and fonts the
    pack brings, where T21 finds the program can show them (done:
    below).
26. **T26, acceptance with the real games**: each game's text and
    subtitles seen on screen with a made-up pack in each script, with
    shots (done: below).

Questions for the owner, with what the plan takes if not told
otherwise: Cyrillic and Greek first; right-to-left scripts (Hebrew,
Arabic, which needs its letters joined) and Chinese, Japanese and
Korean (thousands of letters, two bytes each, lines broken without
spaces) a later phase with an audit of their own; a game whose fonts or
program can't hold another script named as such, not forced; and the
third phase's other gaps (Elite Force's cut-scene lines, Harbinger's
crew calls and movies, the games with no adapter yet) after this phase.
Added after T21's audit: a game's fonts made from a TrueType font, in
the game's own format, sizes and colours, as T23's way, a pack's own
bitmap fonts taking their place where it has them.

**T21, the audit** (2026-12-26): each game done read for where its
text's bytes become letters, Reluva's code and the fonts' files, the
TrueType fonts' letters counted from their character maps, and Elite
Force's programs run with a line of the bytes Windows-1251 keeps its
letters at; every finding checked again by a second reader.

| Game | Its text, as read | Where it becomes letters | Another script | Its fonts |
|---|---|---|---|---|
| Orient Express, And Then There Were None | tables as UTF-16, or UTF-8 with its mark (`decodeText`; without one, Windows-1252); a pack's written as UTF-16 | Reluva's TrueType, by code point | ready: no code page | the games' own Arial and Arial Narrow: every letter of Windows-1251 (`№` too) and of Greek; Calisto, Innsbruck and RulyRG none, so where they're used a letter comes from Arial, as Extended-A's do now |
| Star Trek Generations | a byte a letter, Windows-1252 | Reluva's bitmap fonts, a glyph a byte (the `.FNT`'s codes are 16 bits; the text's a byte) | a code page, and fonts with the letters at its bytes | `ACTION`, `STELLAR`, `CREDITS` `.FNT`, `FONTSCAN.MET`: Latin only. A small letter missing is drawn as its capital, `a` to `z` only |
| Clue | a byte a letter, Windows-1252: the text files, `dialogInfo.res`, Reluva's own | Reluva's bitmap fonts, frame *n* letter *n* | as Generations | seven fonts, Latin only |
| Harbinger | ASCII; a pack's Windows-1252 | Reluva's bitmap fonts: at most 224 glyphs, from the space, so a byte each | as Generations | `SHORT.FNT`, `HAN.FNT`: ASCII only |
| The Fallen | `.int` files and dialogue tables read as Windows-1252, the scripts' strings UTF-8 | Reluva's canvas, by code point: a letter's page its code over 256 | no code page: a font with pages for U+0370 (Greek) and U+0400 (Cyrillic). The files are read as Windows-1252, with no UTF-16 or mark read, so can't hold them; nor can the scripts' own string constants (a wide one's letters past ASCII become `?`); `Caps` changes only Western letters' case | the HUD's, one page each, Latin only; a pack's `TranslationFonts.utx` already takes their place |
| Jedi Knight, Mysteries of the Sith | the `.uni` tables, read by the program as bytes | the program's `.sft` fonts, by byte (their codes 16 bits, in ranges) | a code page, and fonts at its bytes; the program's case changes are ASCII only (the C library's, and the emulator's `LCMapString`); the emulator says code page 1252 | the 15 text fonts of `ui\sft\` (Mysteries of the Sith's 17): Latin only |
| Elite Force | `ext_data/*.dat`, read by its programs as bytes | `fonts.dat`'s three fonts of 256 entries, into three pictures | a code page, and a `fonts.dat` and pictures with the letters. Its big and tiny fonts point a small letter at its capital's picture (`a` and `A` the same entry, 0xE0 and 0xC0 too); measured with a line of 0xC0 to 0xC5 and 0xE0 to 0xE5, drawn as the same six | Latin only |
| Subtitles over a game | UTF-8 | Reluva's TrueType, by code point | ready | the pack's `subtitles.ttf`, else the system's, found by its path, with no fallback: DejaVu Sans and Liberation Sans have every letter of both; Arial as the games' copies; Helvetica on macOS (its first face) not measured |

What it means for the rounds:

- **Two kinds of game.** Where letters are found by code point (Orient
  Express, ATTWN, The Fallen, the subtitles), no code page is needed,
  only fonts with the letters: the first two have them, The Fallen
  needs its files read as UTF-8 and a pack's fonts with more pages.
  Where letters are found by byte (Generations, Clue, Harbinger, Jedi
  Knight, Mysteries of the Sith, Elite Force), the pack's text goes to
  the game in a code page, Windows-1251 or Windows-1253, and its fonts
  have the letters at that code page's bytes.
- **Reluva's own byte tables.** Each engine converts a pack's text in
  one place, to Windows-1252 (`toCodePage`, whose code pages are ASCII
  and Windows-1252), and the bitmap fonts' built letters and the check
  read a byte as Windows-1252's letter (`windows1252CodePoint`, about
  ten places): with another code page they would build `À` for `А`.
- **No game's fonts have the letters**, but Orient Express's and ATTWN's
  Arial: a pack in another script brings every font it shows, about 30
  across the byte games, each drawn in the game's own format. Making
  them from a TrueType font, in the game's format, sizes and colours,
  is what would make such a pack something a translator can make
  (T23's question).
- **Built letters** are Latin's only (`letterParts`): Greek's with a
  tonos (`ά έ ή ί ό ύ ώ`) and Cyrillic's `Ё Й Ї Ў` are a base and a mark
  too, which the tables could add.
- **Case**: The Fallen's `Caps`, Generations' capital for a missing small
  letter and the emulator's case changes are Western or ASCII only.
- **Typed text** reaches every game as ASCII or Latin-1 (Jedi Knight's
  keys as a US keyboard's, Harbinger's names ASCII, Elite Force's and
  Clue's Latin-1): a player's name can't be typed in another script.
  That's input, not the pack's text, and stays a named gap.
- **The emulated Windows** is code page 1252's (`GetACP`, and
  `IsValidCodePage` takes only 1252 and 437), but in part Latin-1's:
  `MultiByteToWideChar` widens a byte as Latin-1's letter, whatever code
  page it's asked for, `WideCharToMultiByte` makes any letter past it
  the default character, and `GetStringType` and `CompareString` know
  only Latin-1's letters. Jedi Knight and Mysteries of the Sith draw
  their bytes without them, as measured in T19; whether any of their
  text goes through them isn't measured yet: T25 writes their fonts by
  byte, and T26's shots show what they draw. The programs' C library
  asks the code page (`GetCPInfo`), which matters for the two-byte code
  pages of Chinese, Japanese and Korean, a later phase.

**T22, shared** (2026-12-26): a pack's script from its language, the
two code pages, the text converted to the pack's where each engine
writes it, the check of what the code page and the fonts lack, made-up
packs in both scripts, and the two leftovers (sections above: [A
translation pack](#a-translation-pack), [Letters the font
lacks](#letters-the-font-lacks), [Played with a made-up
translation](#played-with-a-made-up-translation), [In the
launcher](#in-the-launcher), [Shared profiles](#shared-profiles)).

- **Where the code page goes.** The adapter is made for the pack's
  script (`TranslationAdapter::forScript`) as the pack is applied, its
  progress counted or checked; its `codePage()` is what `fill`,
  `letters` and `overlong` use. Clue, Generations, Harbinger, Jedi
  Knight, Mysteries of the Sith and Elite Force take the script's code
  page. Orient Express and ATTWN take none (`kUnicode`): their tables
  are written as UTF-16. The Fallen keeps Windows-1252, as its files are
  read as that, so a Cyrillic or Greek pack's letters are `?` there and
  said so, until T24 writes them as UTF-8 (below). The game's own
  English is read as before, in Windows-1252.
- **The manifest is read.** `readTranslationFolder` reads the pack's
  `reluva.mod.ini` for its language, and refuses a pack whose manifest
  can't be read, as the library would. Four engines' tests had written
  packs with manifests the library refuses (no schema, the language
  under `[mod]`); they're written as real ones now.

Checked with the real games (2026-12-26): a made-up pack in each script
(`translation-export -language qps-cyrl -made-up`, and `qps-grek`) for
every game done, held up to it with `translation-check`:

| Game | Given in | Lines | With letters missing | Subtitles |
|---|---|---|---|---|
| Orient Express | Unicode | 4,610 | 0: 4,551 lines' letters drawn in Arial | (none known) |
| And Then There Were None | Unicode | 2,379 | 0 | (none known) |
| Star Trek Generations | Windows-1251, -1253 | 2,085 | 2,085 | (none known) |
| Clue | Windows-1251, -1253 | 4,508 | 4,508 | 28 of 28, none missing in DejaVu Sans |
| Harbinger | Windows-1251, -1253 | 1,900 | 1,900 | 5,000 of 5,000, none missing |
| The Fallen | Windows-1252 | 4,808 | 4,808 | (none known) |
| Jedi Knight | Windows-1251, -1253 | 1,452 | 1,452 | (none known) |
| Mysteries of the Sith | Windows-1251, -1253 | 2,243 | 2,243 | (none known) |
| Elite Force (1.2) | Windows-1251, -1253 | 2,855 | 2,822: the other 33 are numbers and signs | (none known) |

The same counts in both scripts, but Clue's lines too long for where
they're drawn: 106 in Cyrillic, 523 in Greek, measured in the bytes'
Latin glyphs. Clue played with the Cyrillic pack (`clue game-run
-translation`): its log says *in Cyrillic, given to the game in
Windows-1251*, and its screens show the bytes in its Latin fonts (`Ò`
for `т`, nothing where a font has no glyph), as the check says. That
is the state T23 and T24 start from.

Not done here: Reluva's own byte tables (T21's "about ten places") still
read the bytes as Windows-1252, the fonts are the games' own, and typed
text is still Latin-1's.

**T23, fonts a pack brings** (2026-12-26): what every engine needs to
draw a pack's fonts, shared (sections above: [The translator's
tools](#the-translators-tools), [Letters the font
lacks](#letters-the-font-lacks)):

- A pack's own fonts in the game's format, which every engine already
  read in place of the game's (T8 to T19), are its code page's: the
  adapter for a pack knows its files (`TranslationAdapter::forPack`,
  which also gives the script) and says which code page a font file's
  bytes are letters of (`fontCodePage`). Engines' font loaders and
  their drawing key their letters by it (T24, below).
- A pack's `font.ttf`, the letters the game's bitmap fonts lack made of
  it, each to its font's measure (`MadeLetters`); the check counts what
  it brings; `translation-fonts` measures the fonts and draws the made
  letters. The engines' bitmap fonts are given for Generations, Clue
  and Harbinger (`bitmapFonts`); The Fallen's pages of letters, and the
  programs' fonts, are T24's and T25's (below), as their formats are
  their own.
- Cyrillic's and Greek's letters made of parts, in bitmap fonts and
  TrueType ones.
- None of the tests' fonts is committed: every one is made in its test
  (`tests/support/truetype_writer.h`, and glyphs drawn as rows of
  digits).

Checked with the real games (2026-12-26), with DejaVu Sans (the
system's, outside the repository) as each made-up pack's `font.ttf`:

| Game | Lines with letters its fonts lack | Of those, every letter in `font.ttf` | Left |
|---|---|---|---|
| Star Trek Generations | 2,085 | 2,084 | 1: a name with `Ö`, kept in the made-up text, which neither code page has |
| Clue | 4,508 | 4,508 | 0 |
| Harbinger | 1,900 | 1,900 | 0 |
| The Fallen | 4,808 | 0 | all: given in Windows-1252 until T24 |
| Jedi Knight | 1,452 | 1,452 | 0 |
| Mysteries of the Sith | 2,243 | 2,243 | 0 |
| Elite Force (1.2) | 2,822 | 2,816 | 6: `à ä ö ß` in names and German words |

The same in Cyrillic and in Greek. `translation-fonts` measured every
font of the three games it knows: Clue's seven (11 to 19 rows of
capitals, a clear column each side, one colour), Generations'
*ACTION.FNT* (12 rows of capitals in 16, no clear columns, three values
shading down the rows) and *CREDITS.FNT*, Harbinger's *HAN.FNT* and
*SHORT.FNT* (13 and 9 rows, a clear column after). Generations' install
here has no CDs, so its scanner's fonts weren't among its lines'. In
the pictures the made capitals stand on the fonts' baselines and are
as tall as their own; DejaVu Sans' strokes are thinner than
Generations' bold, narrow *ACTION*, as a translator choosing a font
would see. No player had read them in a game yet: that was T24.

**T24, the games Reluva draws** (2026-12-26): a pack's text drawn in the
games whose drawing is Reluva's, in its code page, with the letters
made of its `font.ttf`:

- **A byte is its code page's letter.** Generations, Clue and Harbinger
  read a text's bytes in the pack's code page, and their bitmap fonts'
  in their file's (`fontCodePage`: Windows-1252 for the game's own).
  Each byte is drawn as its letter: the font's own glyph for it, else
  one built of the font's (T8, T23), else one made of `font.ttf` to the
  font's measure (T23), else nothing (`TextLetters`,
  `FontLettering`, `graphics/text_letters.h`). Before, a Cyrillic byte
  was drawn as the font's Latin-1 glyph of that byte (`Ò` for `т`). The
  game's own text, with no pack, is drawn as before: its bytes and its
  font's are the same code page, so each byte is the font's own glyph.
  The engine is handed the pack's code pages and font at its start
  (`TranslationLettering`, which `applyTranslation` fills), and gives
  each font it loads its lettering by the font's file: Generations'
  *ACTION*, *OPTIONS*, *STELLAR*, ending and credits fonts and its
  scanner's (`COMBAT.DAT`); Clue's fonts by their `.a` files, its
  ticker's too; Harbinger's *SHORT.FNT* and *HAN.FNT*.
- **The Fallen's files in UTF-8.** A pack in another script is written
  whole as UTF-8 with a byte order mark (`gameCodePage` is `kUnicode`
  for it), the game's own lines in those files re-encoded with it; a
  Latin pack's are Windows-1252, as before. Reluva reads a file with
  the mark as UTF-8 (`utf8File`, `gameFileText`): the `.int` files'
  values, the documents and the dialogue tables, with the typographic
  quotes, dashes and ellipsis folded as before. A font's letters are
  read from all its pages, not only the first 256 (`fontLetters`), so
  a pack's *TranslationFonts.utx* can hold Greek or Cyrillic; the
  letters no font has are made of `font.ttf`, which Reluva puts over
  the game's files as *Reluva/font.ttf* (`kLettersFontFile`) for the
  canvas to read (`ScriptLevel::builtLetter`). The HUD's capitals
  (`Caps`) are Greek's and Cyrillic's too (`toUpperLettersUtf8`).
- **The check counts the letters as drawn** (`translationFontLetters`):
  a letter of the pack's code page the font has, built or made. A
  game's Windows-1252 font no longer counts a Cyrillic byte as drawn
  because it has a Latin-1 glyph for it. `translation-check` shows what
  `font.ttf` would bring apart only for a game that doesn't make
  letters of it; since T25 every game does, and what it still lists
  found no place in the game's fonts.
- Orient Express, ATTWN and the subtitles already drew by code point,
  in TrueType fonts with Greek and Cyrillic (the games' Arial, the
  subtitles' font), so they needed no change.
- Tested with fonts made in the tests: a Windows-1252 font drawing a
  Windows-1251 pack's text, its own glyphs, made ones and none, and the
  check of it (`common.unit.letters`, *text letters*); The Fallen's
  files in UTF-8, written and read, and its capitals
  (`unreal.unit.translation`, *UTF-8 files*, *font pages*); Generations'
  and Harbinger's fonts with a Windows-1251 pack's text, a made Ж at the
  font's Æ byte and Harbinger's `€` at its own byte
  (`stgenerations.unit.translation`, `stharbinger.unit.translation`,
  *pack letters*). Clue's mapping of a byte to its font's frame has no
  unit test, as its fonts need the game's data to be read; it's seen in
  the real game.

Checked with the real games (2026-12-26), DejaVu Sans as `font.ttf`, as
in T23:

| Game | Lines with letters its fonts can't draw, Cyrillic | Greek |
|---|---|---|
| Star Trek Generations | 1: the name with `Ö` (T23's) | 1: the same |
| Clue | 0 | 0 |
| Harbinger | 0 | 0 |
| The Fallen | 0 | 0 |

And played with the made-up packs, in both scripts:

| Game | Run | Seen |
|---|---|---|
| Star Trek Generations | `stgenerations play` to the credits, and *EnterpriseDestroyed* | the credits and the ending text in made letters, `ё` built of `е` |
| Clue | `game-run -translation`, and `-subtitles speaker` | the main menu, setup, player choice, buttons and ticker, `Ґ` among them; the butler's *roll die* over the board as *Butler: [Тёст: ролл діё~~~~]* and *[Τέστ: ρόλλ δίέ~~~~]* |
| Harbinger | `stharbinger shots` | the menu, the new-game question (*Στάρτ ά νέώ γάμέ?*), the credits, a line's subtitle |
| The Fallen | `unreal play` M04_KiraL1 with the rifle drawn, and TrainingRoom | the HUD's labels, *[МЕД]* and *[ЩЕАПОН]*, *[ΜΕΔ]* and *[ΩΕΑΠΟΝ]*, in the HUD's colours |
| Orient Express | the route's first 20 actions, then the inventory and the journal | an item's name, the journal's books (*[Труё Црімё Сторіёс~~~~~~]*, *[Τρύέ Χρίμέ Στόρίέσ~~~~~~]*) |

Not seen: ATTWN's dialogue box. A run of its route's first 45 actions
said 65 lines, every one the pack's, but no shot between its actions
caught one shown; it draws them with the same code as Orient Express.
The speaker's name over a subtitle (*Butler*) is the pack's
`subtitles.tsv` cell, which the made-up packs leave in English.
Harbinger's credits show `[` and `~`, the made-up markers, in
*HAN.FNT*'s own glyphs for them (`(` and an underlined `a`).

**T25, the programs that draw their own** (2026-12-26): Jedi Knight's,
Mysteries of the Sith's and Elite Force's fonts written again for a
pack's text, each byte at its letter in the pack's code page, as the
games' programs draw a byte from their fonts as it is and know no code
page. A letter is the font's own where it has it, else built of its
parts (T23) or made of the pack's `font.ttf` to the font's measure;
a byte with none has no glyph, so the game draws what it draws for one
it lacks. A pack that brings a font of its own keeps it; a pack that
changes none of the text changes no font.

- **Jedi Knight and Mysteries of the Sith** (`sith/translation.h`,
  `fontForText`): a `.sft` is read and written back byte for byte
  (`writeFont`, `writeBitmap`; the formats report says where one isn't).
  The glyphs the font keeps stay in its strip; those built or made are
  added after them, in the strip's own colours: a made letter's
  outline in the colour of the font's edges, its inside in that of its
  insides (`BitmapFontMeasure`'s `edge` and `fill`, measured row by
  row), as the games' fonts outline their letters. A strip of more than
  256 colours isn't written. The fonts are written into the
  translation's folder at `ui\sft\`, where the program looks first: 17
  of Jedi Knight's, 19 of Mysteries of the Sith's, with the made-up
  packs in both scripts. Every one of the games' fonts writes back the
  same, and the check finds no line with letters they can't draw.
- **Elite Force** (`idtech3/eliteforce/translation.h`, `fontsForText`):
  `ext_data/fonts.dat` and its three pictures (`gfx/2d/chars_tiny.tga`,
  `chars_medium.tga`, `chars_big.tga`, 256 by 256, white letters with
  their coverage in the alpha) written over the game's. How the game
  draws a byte, measured in ui.qvm's letter drawing (3637): a font's
  place for a byte is `{x, y, length}` in its picture, and the rows
  taken of it are the font's base (tiny 10, ui.qvm 3838; big 24, 4109;
  medium 16, 4377) and more for some bytes, drawn lower by as many or
  fewer, from a table per font (ui.qvm data 1512 and 1516 for tiny,
  3560 for medium, 5608 for big). The tables give Windows-1252's
  accented letters the rows of their accents; they're the same in
  ui.qvm, cgame.qvm, efuix86.dll and efgamex86.dll of all three
  releases. A letter for another code page is drawn into those rows
  of its byte: what it has past them is cut, and counted, as Cyrillic's
  `Ё` at 0xA8, which the tables give no more rows. `fonts.dat` is read
  into 20,000 bytes (syscalls.md); written, it is at most 14,604.
- The tiny and big fonts have capitals only, `a` to `z` at `A` to `Z`'s
  places: a small letter of the pack's code page is drawn as its
  capital there, at the capital's place where both bytes are drawn in
  the same rows, else with the capital's glyph placed for it. The
  medium font has small letters of its own, and is given them.
- Where a font gains letters, its picture is packed again from the top
  left, a row and a column between letters for the picture's filtering:
  the letters kept copied as they are, then the alphabet (0xC0 up),
  then the rest, the tallest first in each; bytes drawn alike share a
  place. One with no room is none, and counted. With the made-up packs
  every letter has room; the big picture keeps a third free.
- The start (`translateMounted`) writes the fonts with the text files
  into the game's mount, and the log says so, with the counts of
  letters cut and with no room. `idtech3 ui-run` and `sp-menus` take
  `-written folder`, to write the translation's files out to look at;
  `sp-menus` takes `-v`, to list the last frame's pictures as `ui-run`
  does.
- A byte its code page has no letter for (Windows-1251's 0x98) is given
  no made letter: no text has it (`TextLetters`).

Tests: `sith.unit.translation` (*fonts for text*, and the Cyrillic
pack's fonts written by `translateFiles`), `sith.unit.formats` (fonts
and bitmaps written back the same), `common.unit.letters` (*outlined*),
`idtech3.unit.translation` (*fonts for text*: kept letters by their
pixels, made letters in their byte's rows, capitals, the cut and the
crowded picture, the round trip, the errors; and the start writing
them, but not over a pack's own `fonts.dat`). Fonts and pictures are
made in the tests.

Checked with the real games (2026-12-26), DejaVu Sans as `font.ttf`:

| Game | Lines with letters its fonts can't draw, Cyrillic | Greek |
|---|---|---|
| Jedi Knight | 0 | 0 |
| Mysteries of the Sith | 0 | 0 |
| Elite Force (1.2) | 6: Latin letters the made-up pack left, which Windows-1251 hasn't got | 6: the same, Windows-1253 |

Letters cut in Elite Force: Cyrillic tiny 11, medium 6, big 6; Greek
tiny 9, medium 2, big 9. Seen, drawn from the pictures listed by
`ui-run -v` and `sp-menus -v`: Holomatch's main menu in both scripts
(*[ХОЛОМАТЦХ~~~]*, *[ΏΈΛΧΌΜΈ…~~~]*, the copyright line in the tiny
font), the single player's main menu, and the Expansion's Holomatch.
`Ё` is drawn without its dots. Jedi Knight and Mysteries of the Sith
on screen: T26, below.

**T26, acceptance with the real games** (2026-12-27): every game's
`translation` and `translation-play` steps rerun with the current
build, all 18 passing. Six records were rewritten (Orient Express,
And Then There Were None, Clue, Generations, Harbinger, The Fallen;
T25 rewrote Jedi Knight's, Mysteries of the Sith's and Elite Force's),
none for a fault:

- Each one's export line now says the pack's script (*in Latin
  letters*, T22); the records predated it.
- Generations' credits and ending draw letters built of parts (T24).
- The Fallen's check counts 4,805 lines with letters its fonts can't
  draw, not 4,602: it counts the letters as drawn (T24), and the
  made-up Latin pack's `Ť`, `ő`, `ř` and the like, which its fonts'
  pages lack and which this pack brings no `font.ttf` for, are counted
  besides the `~`.

Then the three games T25 changed, played with the made-up packs in
Cyrillic and Greek (DejaVu Sans as `font.ttf`):

| Game | Run | Seen |
|---|---|---|
| Jedi Knight | `sith host -translation`, to the players' screen | the title (*[Плаяёрс~~]*, *[Πλάψέρσ~~]*), the difficulty, the buttons, in made letters with the fonts' outline |
| Jedi Knight | the same, New Game with a player's `fullsubtitles 1`, 120 seconds | 01-02A's caption (*Нар Схаддаа – Тхё Вёртіцал Ціtя*), and 03-04A's lines under the picture in the subtitle font, every one the pack's (*[I щант яоу то рёмёмбёр сон…]*, *[Ί ώάντ ψόύ τό ρέμέμβέρ σόν…]*) |
| Mysteries of the Sith | the players' screen; then New Game, 150 seconds | the menus in both scripts; the opening and *s1l1ocs*'s lines (*[Цаптаін Катарн, рёпорт то Опс…]*, *[Χάπτάίν Κάτάρν, ρέπόρτ τό Όπσ…]*) |
| Elite Force | `ui-run -v` and `sp-menus -v`, the pictures drawn again from the list (T25's shots) | Holomatch's main menu in both scripts, the single player's main menu, the Expansion's Holomatch |

The games Reluva draws (Orient Express, And Then There Were None,
Generations, Clue, The Fallen, Harbinger) were seen in both scripts in
T24's shots; since then their drawing changed only in not making a
letter for a byte its code page has none for, and their steps' screens
are the records'.

Not seen or not done:

- And Then There Were None's dialogue box, as in T24.
- Elite Force's cut scenes' subtitles (`.pre`) and its levels' voices,
  as in T20; and no Elite Force shot from its own renderer.
- Jedi Knight's and Mysteries of the Sith's lines past their first cut
  scenes, as in T20.
- The made-up packs' `~` markers run past a line's end where the line
  is long, wrapping to the screen's edge in the cut scenes: the
  markers' length, not the game's.

### The fifth phase: the remaining games

Planned 2026-12-27, after the fourth phase was accepted, as the owner
chose: the games with no translation adapter yet, each in Latin,
Cyrillic and Greek as the others now are. Two of them Reluva draws
itself (Midtown Madness 2, LEGO Alpha Team), one it reimplements with
its own languages (Ultimate Yahtzee), and two are retail programs it
hosts, which draw their own (Need for Speed III, Need for Speed II SE).

27. **T27, audit** (done: below): for each of the five, where its text is (Midtown
    Madness 2's `mmlang.dll`, Alpha Team's `*_EN.TXT`, Yahtzee's string
    tables, the Need for Speeds' text files), how it is read and drawn,
    what limits a line (sizes, buffers, the screen), and what its fonts
    hold and in what format; whether each program, measured where it
    draws, can show another code page. Every count checked again by a
    second reader.
28. **T28, Midtown Madness 2** (done: below): its text from a pack, by code point, and
    Reluva's text drawn from the pack's `font.ttf` where its own font
    lacks a letter (T27: the game is Reluva's drawing, with no fonts of
    its own).
29. **T29, LEGO Alpha Team** (done: below): the same for its text files and fonts.
30. **T30, Ultimate Yahtzee** (done: below): a pack as a language beside its own
    English, French and German, its resources read in the pack's code
    page and drawn as T28's, and Reluva's matches of its captions made
    by the string's number.
31. **T31, the Need for Speeds** (done: below): their text files laid over as a
    mod's, and their fonts written with the pack's letters, as T25 does
    for the programs that draw their own; Need for Speed III's titles'
    alphabet patched to the script's capitals.
32. **T32, acceptance with the real games** (done: below): every new game's text seen
    on screen with a made-up pack in each of the three scripts, with
    shots, and every game's translation steps rerun.

Each game gets what the others have: its export, check and merge, the
launcher's Language section, a made-up pack's game-files steps, unit
tests with fonts made in the test, and its record in this page.

Questions for the owner, with what the plan takes if not told
otherwise:

- **Birth of the Federation**: left out. Its engine shows only the main
  menu's screens and a new game's start, and no copy of it is here for
  the real-game steps; with its files uploaded, its menus' text could
  join T31.
- **LEGO Island**: left out; its text is in pictures, which a pack
  can't replace but with pictures of its own.
- **Star Trek: New Worlds**: left out, not yet playable.
- A game whose program or fonts can't show another script is named as
  such, its Latin-script translation done, not forced.
- The earlier phases' gaps (Elite Force's cut-scene lines, Harbinger's
  crew calls and movies, typed text in other scripts) and the
  right-to-left and CJK scripts stay for later phases.

**T27, the audit** (2026-12-27): each of the five games read for where
its text is, how it's read and where its bytes become letters, from
Reluva's code, the real files (string tables, archives and fonts read
by readers written for it) and the programs' disassembly; the hosted
ones run with their text changed in a copy. Every count was checked
again by a second reader with readers of its own; what it corrected is
given as corrected.

| Game | Its text | Where it becomes letters | Another script | Its fonts |
|---|---|---|---|---|
| Midtown Madness 2 | `mmlang.dll`'s string tables (42 tables, 667 strings, 28 of them font names, all ASCII), read as UTF-16; in `mm2core.ar`, the cities' and races' names (`.cinfo`: 2 and 64) and the cars' descriptions and colours (`.info`: 20, and 51 colour names), ASCII; the help (183 topics, Windows-1252); and Reluva's own English. Most of the menus' words are pictures: 388 in `mm2tex.ar`'s `jpg/`, the buttons in `texture/` | Reluva draws the game: its own 5×9 bitmap font, by code point (`font::drawText`) | no code page; letters Reluva's font hasn't, so Cyrillic and Greek become `?` | the game names Gill Sans MT and Arial Bold, Windows' own, which Reluva doesn't use |
| LEGO Alpha Team | six `*_EN.TXT` tables in `Locale_en.pac`, `==key==` then the text (517 keys, about 4,200 words), read by the program as bytes, Windows-1252; the program asks for each loose in the game folder before the archive | the retail program's `LoadComp.dll`, by byte, from its `.DDF` bitmap fonts | a code page, and the fonts with the letters at its bytes; its `isspace` and `toupper` are the emulator's, ASCII | 12 `.DDF` fonts in `Etc.pac`, of 211 letters each: Windows-1252's but `€ Ž ž ¯`, two 256×256 pages; Eurostile Bold the one its layout names (30 styles) |
| Ultimate Yahtzee | each language its own program's resources (English, French, German): 195 lines of string table each, 10 menu items, 46 dialog lines (35 in French and German), 12 combo-box lines English in all three; MFC40's English (338 lines) for all; pictures with words in the language's folder (about 59); the help | the emulator's resources converted to Windows-1252, then drawn in Reluva's 5×9 font by code point (`TextOutA`, `DrawTextA`); the program's fonts' faces and character sets are dropped | the emulator's resource readers and drawing in the pack's code page, and Reluva's font with its letters | none of its own: no face, MS Sans Serif in its dialogs, and `Symbol` once (0x4237b4), drawn by Reluva as Latin |
| Need for Speed III | `FeData\text\text.<lang>`, the language `install.win`'s first line: 1,929 strings, Windows-1252; the 80 menus name them by key, and hold 41 English lines of their own; the cars' `fedata.<lang>` in 17 of the 40 `car.viv`; pictures per language (titles, HUD) | the retail program, by byte, from its `.ffn` fonts (measured: `Àà¨¸Ññ` drawn by their bytes); titles from a fixed alphabet per language (0x5494fc, chosen at 0x4d9401) | a code page, the fonts with its letters, and the titles' alphabet patched to hold the script's capitals | eight `.ffn`, Windows-1252's letters but `€ Ž ž`; `sci20`, the titles', capitals only |
| Need for Speed II SE | `FeData\pc\text\text.<lang>` (1,498 records with each line's place, font and colour, 1,453 lines) and `GameData\DashHud\pc\textsim.<lang>` (15), the language after `install.win`'s first line's three characters, Windows-1252; pictures per language (27) | the retail program, by byte, from its `.ffn` fonts (measured on screen); the race's messages from the HUD's pictures of letters, in capitals | a code page, the fonts with its letters, and the HUD's letters drawn again | six `.ffn` (four of 118 letters past ASCII, `swiss36a` 115, `swiss24` ASCII, `swiss36` 20); the HUD's 70 capitals |

What it means for the rounds:

- **Two of the five Reluva draws in its own font.** Midtown Madness 2
  is Reluva's own drawing, and Ultimate Yahtzee's program draws through
  Reluva's: the 5×9 bitmap font every tool shares, of Latin letters
  only. Neither has fonts of its own to write again: what they need is
  their text drawn from the pack's `font.ttf` where Reluva's font lacks
  a letter, and Midtown Madness 2 needs no code page (its text is
  Unicode from the file to the screen). Its lines are cut and padded by
  bytes in places (`%-30.30s`, `substr(0, 58)`), which UTF-8 would
  split.
- **Three draw their own, by byte**, as Jedi Knight does: Alpha Team,
  and both Need for Speeds. Each takes its text as a file laid over the
  game's (Alpha Team's archive rebuilt from a mod's layer, already
  done; the Need for Speeds' text files over C:), in the pack's code
  page, and fonts written in its own format with the letters at the
  code page's bytes. Reluva reads `.DDF`, `.ffn` and `.fsh` but writes
  none of them yet.
- **Need for Speed III's titles** draw only a fixed alphabet for each
  language, in the program: in English even Windows-1252's accents are
  blanks. Another script needs that alphabet patched to the script's
  capitals, as a program patch; the room for more than about 46 letters
  isn't measured.
- **Yahtzee's matches of its captions.** Reluva knows four of the
  game's lines by their English, French and German words (the CD's
  prompt, the Battle rule, leaving, the players' dialog's title); a
  pack's words would miss them, and the game would leave without
  asking. They are matched by the string's number instead, which the
  comments already give.
- **Text in pictures**: Midtown Madness 2's menus and race cards, the
  Need for Speeds' titles, Yahtzee's scorecards; only pictures of a
  pack's own could replace them, a named gap.
- **Reluva's own English**: Midtown Madness 2's fallbacks and about 26
  lines of its own, and Yahtzee's Save and Load dialog, English in all
  three editions; both want Reluva's own table, as Clue's has.
- **Built into the programs**, not translatable from files: Alpha
  Team's dates (month and day names), and the Need for Speeds' start-up
  messages.
- **The two-byte fonts.** Both Need for Speeds' font drawing has a mode
  for two bytes a letter, chosen by a font's flags or more than 255
  letters, with ASCII mapped to Shift-JIS's full-width letters: for the
  phase of Chinese, Japanese and Korean, later.
- **Docs put right**: Need for Speed III's mods are over the CD too
  (since P7.3a), and Need for Speed II SE's 3dfx program names
  `swiss36a.ffn`.

So the steps that follow: T28, Midtown Madness 2, and T30, Yahtzee,
share a way to draw Reluva's text from a pack's `font.ttf`; T29, Alpha
Team, and T31, the Need for Speeds, are fonts written in their games'
formats, as T25's.

#### T28: Midtown Madness 2 (2026-12-27)

Midtown Madness 2's text from a pack, as
[above](#midtown-madness-2): `mmlang.dll`'s strings, the cities',
races' and cars' names from the tune files, and Reluva's font drawing
the letters it lacks from the pack's `font.ttf`.

- **Shared**: `replacePeStrings` writes a DLL's string tables again in
  a section of its own; Reluva's font takes extra letters
  (`font::setExtraLetters`), built of its own or made of a TrueType
  font (`font::translationLetters`), which every screen it draws then
  has; `font::column` cuts and pads by letter. Yahtzee (T30) draws
  through the same font.
- **The game** gives the pack's text at the start, under a profile and
  in the tools; the menus' and the HUD's columns cut or padded by
  printf's widths or `substr` are cut by letter.
- **Seen with the real game** (`run-copy -gpu`, with a made-up pack in
  each script and DejaVu Sans as its `font.ttf`, which isn't
  committed): the race picker's race, city, time and weather, and the
  garage's car and colour, in Latin letters of Extended-A, Cyrillic and
  Greek, the letters Reluva's font lacks made of the pack's font; the
  check finds no letter it can't draw. Without the font, the Latin pack
  has 395 lines with letters it lacks.
- **Steps**: `age.gamedata.translation` and
  `age.gamedata.translation-play`
  ([TESTING.md](../engines/age/games/mm2/TESTING.md)), the second
  drawing the race picker and the garage without 3D (`age menus`).
  Unit tests: `age.unit.translation` (the lines found, written in, too
  long, the letters made of a font made in the test, the columns), and
  `common.unit.windows_resources`' `string table written`.
- **Left**: Reluva's own English in Midtown Madness 2 (about 26 lines
  and its fallbacks) wants its own table, as Clue's `reluva.txt`; the
  help file; the words in pictures.

#### T29: LEGO Alpha Team (2026-12-27)

LEGO Alpha Team's text from a pack, as [above](#lego-alpha-team): its
six tables written again in the pack's code page, and its 12 `.DDF`
fonts with the pack's letters on their second page.

- **Shared**: an adapter names the marks of a made-up line
  (`madeUpMarks`, brackets unless it says otherwise), as Alpha Team's
  hide what is in brackets.
- **The game** gives a pack's tables and fonts at the start, under a
  profile and in `at-run`, in archives rebuilt as a mod's.
- **Seen with the real game** (`at-run`, from an Adventure saved at
  Mission One, with a made-up pack in each script and DejaVu Sans as
  its `font.ttf`, which isn't committed): the title screen, the main
  menu, the Adventure's mission picker and Mission One's card in Latin,
  Cyrillic and Greek, the letters the fonts lack made of the pack's
  font. In Cyrillic and Greek the check finds no letter it can't draw;
  the Latin pack's letters Windows-1252 lacks (498 lines) are `?`,
  with the font or without it. Without the font the Cyrillic and Greek
  packs' 516 lines all have letters the fonts lack.
- **Not met**: `OCRB.DDF`'s page has no room for 19 of the Cyrillic
  pack's letters, which it draws as nothing (the log says so). The
  check doesn't see it, as it counts the letters a font can be given,
  not the room for them; where the game uses that font isn't known.
- **Steps**: `netimmerse.gamedata.translation` and
  `netimmerse.gamedata.translation-play`
  ([TESTING.md](../engines/netimmerse/games/legoalphateam/TESTING.md)),
  the second playing to the main menu and Mission One's card with the
  made-up pack and with the English as a pack. Unit tests:
  `netimmerse.unit.translation` (the entries found and written in, the
  lines refused, a font made in the test written with a made letter,
  where the files are read from, the archives rebuilt).
- **Found**: the `start`, `mission-one` and `mission-one-1024` steps'
  records (2026-11-07) no longer match, with or without T29: the last
  commit before it gives the same frames and instruction counts as
  T29's build. The runs repeat exactly from one save folder but not
  across folders, so the records hold for the folder they were made in.
  Left as they are, for the owner to look into.
- **Left**: which font draws which line, so that a pack's letters go
  only where they're needed and OCRB's page has room.

#### T30: Ultimate Yahtzee (2026-12-27)

Ultimate Yahtzee's text from a pack, as [above](#ultimate-yahtzee): the
English program's and MFC40.DLL's strings, menus, dialogs and combo
boxes' lines written again, and the program run in the pack's code
page.

- **Shared**: a Windows program's resources read and written again, the
  whole tree in a new section (`common/pe.h`), and the text of its
  menus, dialogs and `DLGINIT` (`common/resource_text.h`); every menu,
  dialog and `DLGINIT` of the three programs and MFC40.DLL comes back
  byte for byte. The translation check compares a game's English with
  the pack's without its CRs, which a table doesn't keep: MFC40.DLL's
  seven lines with CR LF had read as out of date.
- **The emulator** runs a program in a code page: its ANSI code page,
  the conversions to and from Unicode, and its resources' text.
- **Seen with the real game** (`yahtzee retail-check … translation`,
  the English release, a made-up pack in each script and DejaVu Sans as
  its `font.ttf`, which isn't committed): the players' dialog, the
  Options menu, Game Settings and the File menu in Latin, Cyrillic and
  Greek, and leaving's question reaching Reluva in the pack's words.
  The check finds no line it can't draw in Cyrillic or Greek; the Latin
  pack's letters Windows-1252 lacks (700 lines) are `?`, as Alpha
  Team's are.
- **Counted otherwise**: the adapter takes every dialog's text, 147
  lines, where T27's audit counted 46; which of them the game shows
  wasn't looked into.
- **Found**: the menus came out garbled at first: the program reads
  only each unit's low byte (0x40aebb), so they're written as above.
- **Steps**: `yahtzee.gamedata.translation`
  ([TESTING.md](../engines/yahtzee/TESTING.md)): the export, a made-up
  pack's, and the four shots with no pack, the made-up pack and the
  English as a pack: the made-up pack's differ, the English's are the
  game's. Unit tests: `yahtzee.unit.translation` (the lines found, file
  names left out, the strings, menus, dialogs and combo boxes written,
  what's filled in, the programs made from a pack folder, the strings
  and captions in the code page), and `common.unit.windows_resources`
  (the resources and their text written, the code pages).
- **Found**: the `content` step's record no longer matched; the last
  commit before T30 gives the same, so it was written again. The
  `battle-computer` step passes only some runs, with or without T30 (4
  of 6 with the commit before it, 3 of 6 with it): at times the human's
  green-dice notice shows where the step waits for the hand-off to
  Mr. Dumb. Left for the owner to look into.
- **Left**: the pictures' words; the help; Reluva's Save and Load
  dialog; the room in the dialogs, which the check doesn't measure.

#### T31: the Need for Speeds (2026-12-27)

Both Need for Speeds' text from a pack, as
[above](#the-need-for-speeds): their tables, menus and cars' words laid
over the game in the pack's code page, their fonts written with its
letters, and NFS III's titles' alphabet patched.

- **Shared by the two**: `writeTextTable` and `writeFontGlyphs`
  ([text.md](../engines/nfs/formats/text.md),
  [ffn.md](../engines/nfs/formats/ffn.md)); the engine's
  `translationFiles` writes them for a profile's pack, and the host's
  `-translation <folder>` for one run, into a folder of the run's own,
  removed at its end.
- **Seen with the real games** (`nfs host … -translation`, made-up
  packs in each script, DejaVu Sans as the Cyrillic and Greek packs'
  `font.ttf`, which isn't committed): NFS III's main menu, its title,
  the line under it, its buttons and choices, in Cyrillic (*МАІН
  МЁНУ*, 34 letters in the titles' alphabet) and Greek (*ΜΆΙΝ ΜΈΝΈ*,
  33); NFS II SE's menus and *RACE* button in both, the game run on to
  88 s. The Latin pack's letters Windows-1252 lacks are `?`, by design
  (2,238 lines in NFS III, 1,417 in NFS II SE).
- **The checks** with the Cyrillic and Greek packs: 14 lines in NFS III
  and 5 in NFS II SE whose made-up words keep an English letter
  (`ñ é ü ö à`) that Windows-1251 and 1253 lack.
- **Found**, each from what the screen showed: made letters were drawn
  faint, at the font's edge's level (now at its solid level); NFS III's
  small letters from `л` on vanished, past the room in its copy of
  `arial10b` (only the bytes drawn are kept now); titles showed small
  `і ё` and a blank for Greek's `ς`, which the program leaves or puts
  where Windows-1253 has no letter (now drawn as their capitals); NFS II
  SE stopped in its menus with `swiss36` written alone (now as
  `swiss36a`); runs side by side shared one written folder (now one for
  each save folder); and the English as a pack changed NFS III's main
  menu, its tables written again where no line had changed (now kept).
- **Measured, not changed**: NFS II SE's size-24 lines pick no font
  (0x4056e0), so the check names none for them.
- **Steps**: `nfs.gamedata.translation` and
  `nfs.nfs2se.gamedata.translation`
  ([NFS III](../engines/nfs/games/nfs3/TESTING.md),
  [NFS II SE](../engines/nfs/games/nfs2se/TESTING.md)): the export, the
  English as a pack through the check, a made-up pack's counts, and the
  main menu with no pack, the made-up pack and the English as a pack:
  the made-up pack's differs, the English's is the game's. Unit tests:
  `nfs.unit.translation` (tables written again, fonts' glyphs written,
  the titles' alphabet, the copy of `arial10b`'s room, the fonts for a
  pack's text, the install's language, a made install's files written
  for a pack, `swiss36` written as `swiss36a`), with fonts made in the
  test; `nfs.unit.content` now expects the engine's translations.
- **Left**: the words in pictures, NFS II SE's race messages among them
  (`HUD.FSH`); the last six glyphs of the copy of `arial10b`, whose
  room isn't confirmed; the start-up messages; the two-byte fonts.

#### T32: acceptance with the real games (2026-12-27)

Every game's `translation` and `translation-play` steps rerun with the
current build, all 25 passing, each as recorded: no record was
rewritten. And Then There Were None's `translation-play` and `route`
fail with a second copy of its files, which lacks
`Text/Chapter05.act` and has other backgrounds in the dining room's
cuts; they pass with the full install the route was searched on, so
the copy, not the build, is short.

Then the five games of this phase, played with a made-up pack in each
script made again by the current export, and DejaVu Sans as each
pack's `font.ttf` (not committed):

| Game | Run | Seen |
|---|---|---|
| Midtown Madness 2 | `run-copy -gpu`, to the garage | the race picker's race, city, time and weather, and the garage's car and colour, in each script; the letters Reluva's font lacks, Extended-A's among them, made of the pack's font |
| LEGO Alpha Team | `at-run`, from an Adventure saved at Mission One | the main menu and Mission One's card, its destination and its line in the panel below, in Cyrillic (*Дёстінатіон*, *Міссіон Оне*) and Greek (*Δέστινάτιόν*, *Μίσσιόν Όνέ*) |
| Ultimate Yahtzee | `yahtzee retail-check … translation` | the players' dialog, Game Settings, the Options and File menus in each script, and leaving's question in the pack's words |
| Need for Speed III | `nfs host -native`, to the main menu | its title (*МАІН МЁНУ*, *ΜΆΙΝ ΜΈΝΈ*), the line under it, its buttons and choices |
| Need for Speed II SE | `nfs host`, to the main menu | its menu, its *RACE* button and the line beside the map |

In the four games given bytes (all but Midtown Madness 2) the Latin
pack's letters of Extended-A, which Windows-1252 hasn't got, are `?`,
font or no font; Latin-1's letters are drawn. T29's record said
otherwise of Alpha Team, and is corrected above.

Not seen or not done:

- A Latin-script language past Latin-1 (Czech, Polish and the like) in
  the games given bytes: Reluva gives them Windows-1252 for any Latin
  pack, and no Windows-1250.
- Alpha Team's `OCRB.DDF`, which has no room for 19 of the Cyrillic
  pack's letters, and where the game uses it, as in T29.
- Midtown Madness 2's words in pictures (*RACE NAME*, *SELECT
  VEHICLE*), the Need for Speeds' (NFS II SE's race messages in
  `HUD.FSH` among them), and Yahtzee's.
- Yahtzee's help, its Save and Load dialog, and the room its dialogs
  have, as in T30.
- The Need for Speeds' races, past their menus, and their start-up
  messages, as in T31.
- Text typed in by the player in Cyrillic or Greek, in any game.

### The sixth phase: more languages

Planned 2026-12-27, after the fifth phase was accepted, as the owner
chose. Every game with text on screen now takes a pack in Latin,
Cyrillic and Greek, but in the games given bytes a Latin pack is
Windows-1252's, so Czech, Polish, Hungarian and the other languages
written with Latin Extended-A show `?` (T32). And no game yet takes
text the player types in another script. LEGO Island's text is
pictures, and Birth of the Federation and New Worlds have no install
here, so neither is in this phase.

33. **T33, audit** (done: below): for each game given bytes, whether its program and
    fonts can take Windows-1250, measured where it reads and draws the
    text, as T27 did for the others; which of Extended-A's letters each
    Central European language needs; and where the player types in
    each game (names, saves, chat, a console), and how a key becomes a
    letter there: Reluva's own input, the hosted program's
    `WM_CHAR` or DirectInput, or the emulator's. Every count checked
    again by a second reader.
34. **T34, Windows-1250** (done: below): the code page beside the three, a Latin
    pack's chosen by its language (Latin-1's languages Windows-1252,
    Central Europe's Windows-1250); a made-up pack in Central European
    letters; the checks and the launcher's progress counting by it;
    Windows-1250's letters made of parts and from a pack's `font.ttf`
    where a game's font lacks them.
35. **T35, the games given bytes in Windows-1250** (done: below): the games Reluva
    draws (Orient Express, And Then There Were None, Generations, Clue,
    Harbinger), and the hosted and emulated ones (Jedi Knight,
    Mysteries of the Sith, Elite Force, Alpha Team, Yahtzee, the Need
    for Speeds), each with its fonts written as for Cyrillic and Greek.
36. **T36, typed text** (done: below): what the player types reaches the game in the
    pack's script and code page, by a keyboard layout for the pack's
    language (Cyrillic, Greek, Central European), in each place T33
    finds; what a game can't take (a name it keeps as ASCII, a save
    file's name) is named in the check and the docs.
37. **T37, acceptance with the real games** (done: below): each game's text seen on
    screen with a Central European made-up pack, and typed text in each
    script where the game takes it, with shots; every game's
    translation steps rerun.

Each game keeps what it has: a pack in Latin-1's languages, Cyrillic
and Greek is unchanged, and the English as a pack still leaves the game
as it is.

#### T33: the audit (2026-12-28)

Read from Reluva's code, its docs' measurements and Python's
standard `cp1250` table; measured with the hosted programs where no
earlier run had been. Every finding checked again by a second reader.

**The languages.** Windows-1250 has every letter of Czech (30 past
ASCII, capitals counted), Slovak (34), Polish (18), Hungarian (18),
Slovenian (6), Croatian, Bosnian and Serbian in Latin letters (10
each); Romanian's `Ș ș Ț ț` (comma below) it has only with a cedilla,
`Ş ş Ţ ţ`, as Windows wrote Romanian; Albanian's four are Latin-1's.
Windows-1252 lacks 14 of Czech's, 16 of Polish's and 4 of Hungarian's
(`Ő ő Ű ű`). In all 48 of Windows-1250's letters past 0x7F aren't
Windows-1252's, and its caron `ˇ` (0xA1): `letterParts` builds 44 of
the letters of a base and a mark; `Ł ł Đ đ` it can't, nor the caron,
so they come from a pack's `font.ttf` or the game's own (`Đ` has the
shape of Latin-1's `Ð`, at the same byte, though nothing in Reluva
draws one for the other). Five bytes are
unused (0x81, 0x83, 0x88, 0x90, 0x98); every other byte it uses
Windows-1251 uses too.

**What a fourth code page changes in Reluva:**

- **The choice.** `translationCodePage` gives a Latin pack
  Windows-1252 whatever its language (`translation.cpp`); the language
  has to say which (`cs`, `sk`, `pl`, `hu`, `sl`, `hr`, `bs`, `ro`,
  `sr-latn`; `sq` fits Windows-1252). `translationCodePage` takes a
  script, not a language, and so does every engine's
  `gameCodePage(TranslationScript)`: the choice changes that interface
  (`translation_files.h`). Of these languages `translationScript`
  gives `sr` alone Cyrillic.
- **The tables.** `text::CodePage` has ASCII, 1252, 1251, 1253 and
  Unicode; the translation's conversions and checks go through
  `codePageCodePoint`, `codePageByte` and `codePageHas`, so one table
  more serves them. Some places read or write Windows-1252 whatever the
  pack: the emulated `MultiByteToWideChar` and `WideCharToMultiByte`
  take it as Latin-1, Yahtzee's Save and Load dialog and the AWE games'
  saves convert to it, and The Fallen reads its files as it.
- **The emulated Windows' code page** (`windowsCodePage`, `GetACP`,
  `IsValidCodePage`) is 1252 for any code page but 1251 and 1253, and
  only Yahtzee's host sets it from the pack: Jedi Knight's, Mysteries of
  the Sith's, the Need for Speeds', Alpha Team's and Elite Force's
  programs are told 1252 whatever the pack, as they were with Cyrillic
  and Greek, and drew them.
- **The engines.** Clue, Generations, Harbinger, Jedi Knight,
  Mysteries of the Sith, Elite Force, Alpha Team, Yahtzee and the Need
  for Speeds take the adapter's code page, so a choice by language
  reaches them. Orient Express, And Then There Were None and Midtown
  Madness 2 take Unicode already: Arial and the pack's `font.ttf` draw
  Extended-A now. The Fallen gives a Latin pack Windows-1252, as its
  files are read (`unreal/translation.cpp`), and Unicode only to
  Cyrillic and Greek: a Central European pack needs it too.
- **Case.** `toUpperLetter` knows Greek, Cyrillic, Latin-1 and of
  Extended-A only `œ š ž` (and `ÿ`'s `Ÿ`); it serves NFS III's titles (a small
  letter's capital at its byte), Elite Force's fonts that draw a small
  letter as its capital, and The Fallen's `Caps`. Each would leave
  `č ř ł ő` small. Generations' font draws a missing small letter as
  its capital for `a` to `z` only, as for Cyrillic. Windows-1250's
  case pairs mostly lie 0x20 apart, but `š ś ť ž ź` lie 0x10 from
  their capitals, `ł ą ş ľ ż` at 0x10, 0x14, 0x10, 0x02 and 0x10, and
  `µ` and `ß` have none. NFS III's program itself raises only `a` to `z`
  and bytes from 0xE0, so `š ś ť ž ź ł ą ş ľ ż` stay small in its titles
  unless `sci20` has their capitals at their bytes, as `њ` to `џ` did.
  `toLowerWesternUtf8`, Latin-1's only, is the help viewer's search
  (Yahtzee's Index): `Č` won't find `č`, nor Cyrillic's or Greek's case.
  The made-up packs' Latin alphabet (`devtools/translation.cpp`) pairs
  Extended-A by twos from U+0100, which from `ĸ` to `ſ` pairs a capital
  with the next small letter (`Ł` with `ń`).
- **The emulated Windows** knows no letter past 0x7F in
  `GetStringType` or `LCMapString`, whatever the code page, and
  `CompareString`'s case only by Latin-1's rule (bytes 0xE0 to 0xFE
  less 0x20), so not `š ł ą`; the emulated C library's `toupper`,
  `_stricmp` and the like are ASCII only; the NFS host's `CharUpperA` and
  `CharUpperBuffA` change ASCII only. Up to their main menus NFS III
  puts 91 strings in capitals with them and NFS II SE 6, all file paths
  or single letters, none of a pack's text (logged in a run with the
  Cyrillic pack below).

**Measured with the hosted programs.** The Cyrillic packs of T22 to
T32 had sent the programs bytes 0x8A and 0x9A of the range 0x80 to
0x9F, but never 0x8C to 0x8F and 0x9C to 0x9F, where Windows-1250 has
`Ś Ť Ž Ź ś ť ž ź`, nor `„ “ – ”` (0x84, 0x93, 0x96, 0x94). A Cyrillic
pack with every line `ЊЌЋЏ њќћџ „“–”`, the same bytes in Windows-1251,
was shown by each:

| Game | Run | Seen |
|---|---|---|
| Jedi Knight, Mysteries of the Sith | `sith host -translation -png`, to New Player | all twelve, in every font of the screen |
| Need for Speed III | `nfs host -native`, to the main menu | all twelve in the buttons and choices; the title in capitals, its alphabet of 9 (the quotes and the dash aren't letters, so not in it) |
| Need for Speed II SE | `nfs host`, to the main menu | all twelve, the *RACE* button's size-36 font too |
| LEGO Alpha Team | `at-run`, the main menu and Mission One's card | all twelve; `OCRB.DDF` again had no room for 19 bytes, its page full of its own glyphs past 0x7F, as T29 found with Cyrillic's |
| Ultimate Yahtzee | `yahtzee retail-check … translation` | all twelve in the dialogs, the menus, the combo boxes and leaving's question |
| Elite Force | `ui-run -v`, Holomatch's menus | the text drawn from the pack's lines, its fonts written with the letters (a draw list, not looked at) |

So no program here treats those bytes as anything but letters, and a
Central European pack needs no change to them, only its fonts written.

**Typed text.** The platform gives an engine what's typed as UTF-8,
through the keyboard's layout and dead keys (SDL's text input,
`EventType::kTextInput`); every limit is further on:

| Game | Where typed | How a key becomes a letter | What it keeps |
|---|---|---|---|
| Orient Express, And Then There Were None | a save's name | key events, not text | `A` to `Z` as capitals, digits, space; the save's `DESC` is UTF-16 in Orient Express, Windows-1252 bytes in And Then There Were None |
| Star Trek Generations, Harbinger | a save's name | text input | one byte of 32 to 126: ASCII |
| Clue | the player's name, saves, the network's names, the lobby's chat, the notes | text input | U+0020 to U+00FF as a byte: Latin-1 (not Windows-1252: `Š Œ €` lost); names and chat go to the network as bytes |
| Midtown Madness 2 | a driver's name, a replay's, the network's fields, chat | text input | UTF-8 as typed, its lengths counted in bytes, and Backspace taking a byte, so a letter can be cut in two |
| The Fallen | nowhere: the console gets keys but no typed letters, and saves are named for the level | | |
| Elite Force | the menus' fields (the player's name), the console and chat | text input, to the hosted interface module as a character | U+0020 to U+00FF: Latin-1 |
| Jedi Knight, Mysteries of the Sith | New Player's name (its folder's and file's), the chat and console line, a save's name | keys, as a US keyboard's, to the emulated `TranslateMessage` | `WM_CHAR` of `a` to `z`, digits and US marks, unshifted: no capitals |
| Ultimate Yahtzee | the players' names (an editable combo box), the Save and Load dialog's name, the help's Index | keys through `TranslateMessage` for the names; text input for the others | the names as the US table gives them; the dialog's Windows-1252; the help's UTF-8 |
| Need for Speed III, II SE | the player's name, chat, the address | key names, `WM_CHAR` of their ASCII letter, unshifted | ASCII |
| LEGO Island | the register's name, spelled with letters on screen | keys | not known |
| LEGO Alpha Team | none found | | |

The emulated Windows stands in for no `ToAscii`, `ToUnicode`,
`MapVirtualKey`, `GetKeyboardLayout` or `VkKeyScan`, and its `edit`
class is `DefWindowProcA` alone, taking no typing; its editable combo box takes `WM_CHAR` bytes 32 to 255.

**For the rounds:**

- T34's code page is one table, a choice by language through the
  adapters, `toUpperLetter` and the help's search taught Extended-A, and
  the made-up alphabet paired by Unicode's cases; T35's games need only their fonts
  written, with The Fallen given UTF-8 for a Central European pack.
- Typed text has three kinds of game: Reluva's own code with text input
  (Generations, Harbinger, Clue, Midtown Madness 2, Elite Force,
  Yahtzee's dialog), which keeps ASCII or Latin-1 by a filter Reluva
  can widen to the pack's code page; key events taken as letters (the
  AWE games' saves); and the hosted programs, which get `WM_CHAR` from
  a US keyboard's keys, where the pack's code page's bytes would have to
  be made from the typed text, with the shift.
- **Not settled without the programs**: whether Jedi Knight's chat and
  console read `WM_CHAR` or DirectInput, and what a byte past 0x7F does
  in its player folder's name; how the emulated `CreateFileA` names a
  file with such bytes; whether the Need for Speeds' name fields take
  `WM_CHAR` or DirectInput, and whether their network passes the bytes;
  whether Elite Force's module draws a typed byte past 0x7F and its
  server keeps it; whether LEGO Island's register takes the keyboard;
  whether Generations' and Harbinger's saves keep a byte past 0x7F;
  and which keys SDL gives a Cyrillic or Greek keyboard's events.

#### T34: Windows-1250 (2026-12-28)

**What changed.** `text::CodePage` has Windows-1250, its table the
Unicode Consortium's (as Python's `cp1250` gives it), and the emulated
Windows answers 1250 for it. `translationCodePage(language)` chooses a
Latin pack's code page by its language, as above; the adapter keeps it
(`TranslationAdapter::packCodePage`, set by `forPack` from the pack's
manifest and by `forLanguage`), and an engine's `gameCodePage` now
takes that code page rather than the script. The Fallen gives any code
page but Windows-1252 UTF-8, so a Central European pack's files are
written as Cyrillic's and Greek's are. The check, `translation-check`
and the launcher's progress count letters by it. Messages name the
letters "Central European Latin".

**Case.** `toUpperLetter` raises Latin Extended-A's letters and
Romanian's `ș ț` (the capital at an even code point from `Ā` and from
`Ŋ`, odd from `Ĺ` and from `Ź`; `ĸ ŉ ſ` kept, `ı` as `I`), so NFS III's
titles, Elite Force's fonts that draw a small letter as its capital and
The Fallen's `Caps` raise `č ř ł ő`. The help viewer's search lowers
with `toLowerLettersUtf8`, which knows the same letters and Greek's and
Cyrillic's. The made-up packs' sheet alphabet (`translation-fonts`)
pairs Extended-A by its cases.

**Letters.** Of Windows-1250's 48 letters Windows-1252 lacks, 44 are
built of a base and an accent where a font lacks them, as before. `Đ`
is now the font's `Ð`, the same shape. `đ`, `Ł` and `ł` (a stroke) and
the caron itself come from the pack's `font.ttf` only.

**With the real games.** A made-up `qps-ce` pack of each game
(`translation-export -language qps-ce -made-up`), checked without a
`font.ttf` and with DejaVu Sans as it:

| Game | Given in | Lines | Its fonts lack, without font.ttf | With font.ttf |
|---|---|---|---|---|
| Orient Express | Unicode | 4610 | 0 (3791 drawn in Arial) | |
| And Then There Were None | Unicode | 2379 | 0 (279 in Arial) | |
| Midtown Madness 2 | Unicode | 812 | 440 | 0 |
| The Fallen | Unicode | 4808 | 4602 | 0 |
| Clue | Windows-1250 | 4508 | 4316 | 0 |
| Generations | Windows-1250 | 2732 | 2714 | 0 |
| Harbinger | Windows-1250 | 1900 | 1380 | 0 |
| Jedi Knight | Windows-1250 | 1452 | 1362 | 0 |
| Mysteries of the Sith | Windows-1250 | 2243 | 2183 | 0 |
| Elite Force | Windows-1250 | 2855 | 2151 | 1: the English `à` of *à la*, which Windows-1250 hasn't got |
| LEGO Alpha Team | Windows-1250 | 516 | 413 | 0 |
| Ultimate Yahtzee | Windows-1250 | 731 | 503 | 0 |
| Need for Speed III | Windows-1250 | 2465 | 1278 | 10: the English `ñ` of *Niña* |
| Need for Speed II SE | Windows-1250 | 1468 | 821 | 5: the English `à` |

The made-up pack keeps the English text's own letters past ASCII, so
`à` and `ñ`, Windows-1252's, are `?` in Windows-1250, as they'd be in a
real pack that kept them. The check's other problems, with `font.ttf`,
are lines too long for where they're drawn, as many as the Cyrillic
packs of T22 have with the same font (Clue 3893 to Cyrillic's 4043,
Generations 373 to 421, Harbinger 158 to 159, The Fallen 1948 both,
Jedi Knight 7 both, Mysteries of the Sith 1 both). The sheets of
Generations' fonts with `font.ttf` show each capital beside its own
small letter.

The game-data tests with these copies: the 25 translation steps pass,
as at T32. Of the others, 21 differ from their records with these media
copies (CD audio missing from the Jedi Knight and Mysteries of the Sith
copies, other copies of Orient Express, And Then There Were None, Midtown
Madness 2, Alpha Team, The Fallen and the Need for Speeds than the
records were made with). For 18 of them the commit before this change
gives the same output but for run times and a save's date, so none
comes of it. The other three are And Then There Were None's
`route-search`, `route` and `endings`, which read a route an earlier
search found with this copy (2103 actions to the record's 2162). On the
earlier build the search starts afresh, and it was stopped after 40
minutes, so those three weren't compared. Yahtzee's `battle-computer`,
already known to be flaky, failed once and passed twice on rerunning.

Left for T35: each byte game seen drawing Windows-1250's letters on
screen, with its fonts written with them. Only Yahtzee's emulated
Windows is told the pack's code page; the other hosted programs are
told 1252, as they were for Cyrillic and Greek, which they drew.

#### T35: Windows-1250 on screen (2026-12-28)

Every game was played with T34's made-up Central European pack, its
`font.ttf` DejaVu Sans, by the runs of T24 to T32, and its screens
looked at:

| Game | Run | Seen |
|---|---|---|
| Star Trek Generations | `stgenerations play`, the credits and *EnterpriseDestroyed* | every letter, built of parts (`ě č ř ő ů Ă`), `ą`'s ogonek a pixel under the line; `Ł đ` made of `font.ttf`, thinner than the font's own |
| Harbinger | `stharbinger shots` | the new-game question and the credits in the pack's letters |
| Clue | `game-run -shots`, and `-subtitles speaker` | the menus, player choice and setup in its capitals' font, `Ł Ě Ň Ő` among them |
| The Fallen | `unreal play` M04_KiraL1 | the subtitle *[Ćőmpůťěř...~~~]* in UTF-8, as T34 gives it |
| Orient Express | the route's first 20 actions, the inventory and journal | the journal's books in Arial |
| Jedi Knight | `sith host -png`, to New Player | the title and buttons |
| Mysteries of the Sith | `sith host -png`, its CD dialog | `ł ů đ` missing, below; then every letter |
| Elite Force | `ui-run -v`, Holomatch | *[HÔŁÔMĂŤČH~~~]* in its capitals' fonts |
| LEGO Alpha Team | `at-run`, the menu and Mission One's card | every letter |
| Ultimate Yahtzee | `retail-check … translation` | the dialogs, menus and leaving's question |
| Need for Speed III | `nfs host -native`, the main menu | its title in capitals (`MĂÎŇ MĚŇŮ`) and the buttons |
| Need for Speed II SE | `nfs host`, to a race | the menus; the race's messages blank, HUD.FSH's, as before |
| Midtown Madness 2 | `run-copy`, the race and car screens | the fields in Reluva's font; the descriptions Reluva's own English |

And Then There Were None's shots fell between its lines, as at T24.
The line at the bottom of The Fallen's shots, with `?` for the level's
title, is Reluva's own play line (`LevelView::drawPlayHud`) in its
ASCII font, not the game's.

**Made letters in an outlined font.** Mysteries of the Sith's CD
dialog drew `ł ů đ` as nothing: they are made of `font.ttf`, and its
font, `msgfont16`, outlines each letter in dark colours around a bright
inside. A made letter took the outline's colour on its own edge (T25),
so a stroke a pixel wide was all outline, dark on a dark box. The
Cyrillic pack's dialog had the same fault since T25: all its made
letters but the font's own `[ , 2` near invisible. Now a font whose
letters are outlined (`BitmapFontMeasure::outlined`) has its made
letters' ink in the inside's colour and the outline drawn around it, on
the clear pixels across and down from it, its H fitted two rows shorter
between the outline's. A font is outlined where under a tenth of its
letters' edge pixels are their inside's colour, and their insides are
at least a quarter as many as their edges: grey levels shading a solid
letter put its colour on the edges wherever a stroke ends on a pixel's
side (Generations' `CREDITS.FNT`), and strokes a pixel wide have hardly
any inside (Elite Force's tiny font, 65 inside pixels to 1150 on the
edge). `translation-fonts` says *outlined* of such a font.

Of the fonts written for the Central European and Cyrillic packs, those
that change are Jedi Knight's 11 and Mysteries of the Sith's 13 outlined
ones: their made letters filled where they were hollow, and the dialog
and New Player's title bright in both scripts. Generations', Harbinger's,
Clue's and Elite Force's fonts and sheets are the same, byte for byte, as
before.

Left: none of the byte games needed its code page told: the hosted
programs are still told 1252 but Yahtzee, and draw the pack's bytes from
the fonts written for them.

#### T36: typed text (2026-12-28)

What the player types, with a translation, now comes from the text the
keyboard types (`EventType::kTextInput`), so the player's own layout
gives the pack's letters, capitals and marks; each letter goes to the
game as its byte in the pack's code page (`text::typedByte`), and a
letter the code page lacks is dropped. Romanian's ș and ț, typed with
the comma below, become ş and ţ where the code page has only those
(Windows-1250's 0xBA and 0xFE, with no comma-below forms).
Without a translation each game types as before.

| Game | Where typed | What reaches the game | What it keeps |
|---|---|---|---|
| Orient Express, And Then There Were None | a save's name | key events, as before | the game's own rule: `A` to `Z` as capitals, digits, space; no pack's letter. And Then There Were None's `DESC` stays Windows-1252 |
| Star Trek Generations, Harbinger | a save's name | the pack's code page's byte (`setTypedCodePage`) | the bytes, in the save |
| Clue | the player's name, saves, the notes, the network's names, the lobby's chat | the pack's byte (`Fonts::textCodePage`) | the bytes; names and chat go to other players as bytes, read in their own code page |
| Midtown Madness 2 | a driver's name, a replay's, the network's fields, chat | UTF-8, as before | lengths now counted in letters (20, 40, 31, 100; a chat line at most the 120 bytes `NetSession::say` sends), and Backspace takes a whole letter |
| The Fallen | nowhere | | |
| Elite Force | the menus' fields, the console, chat | the pack's byte, to the interface module (`typedChars`) | the menus' fields draw nothing past 0x7F (T37, below); the console draws its lines in the pack's code page |
| Jedi Knight, Mysteries of the Sith | New Player's name, a save's name, chat and the console | `WM_CHAR` of the pack's byte (`Win32Process::typed`); the keys' own only for Enter, Backspace, Tab and Escape | New Player's name: printable ASCII and the Latin-1 letters of the European releases alone (below) |
| Ultimate Yahtzee | the players' names, the Save and Load dialog's name | `WM_CHAR` of the pack's byte; the dialog's in the pack's code page | the bytes; a save's file named with them |
| Need for Speed III, II SE | the player's name, chat, the address | `WM_CHAR` of the pack's byte (`GameHost::queueText`), the keys' own only for Enter and Backspace | not seen |
| LEGO Island, LEGO Alpha Team | no translation, nowhere found | | |

Each game's line is in the check (`translation-check`), as `typed:`.

**Seen in the real games** (`sith host -keys "...,12:type:<text>"`, the
made-up packs):

- Jedi Knight's New Player, typed *Плаёр* with the Cyrillic pack, shows
  it in the field, in the made letters. Pressed OK, the game refuses it,
  *This player name has invalid characters* (`ERR_BAD_PLAYER_NAME`). Its
  check (0x405980, called at 0x410a6a on the name's 16-bit characters at
  0x555d28) takes 0x20 to 0x7E, then of the rest only ¡, ¿ to Ä, Ç, È,
  Ê, Í, Ñ, Ò, Ô to Ö, Ú, Ü, ß to ä, ç to ï, ñ to ö and ù to ü, and
  never `\ / : * ? " < . > |`: the Latin-1 letters of the game's
  European releases. A pack's letter passes only where its byte is one
  of those: *Plé* with the Central European pack makes the folder
  `player/Pl\xe9` (é is 0xE9 in both), *Pléř* is refused (ř is 0xF8).
  Mysteries of the Sith's check wasn't measured.
- *Plaer* typed makes `player/Plaer`: with typed text, capitals reach
  the game, which a US keyboard's keys unshifted didn't give.
- The host's files are named with the program's bytes as they are, so a
  name past ASCII is the pack's code page's bytes on the disk, not
  UTF-8: as Windows named them in that code page, and read back the
  same by the game.

**Left for T37**: the Need for Speeds' name fields (their menus to the
network's name screen weren't reached by keys here), Yahtzee's names,
Elite Force's name with a pack, and Generations', Harbinger's, Clue's
and Midtown Madness 2's fields, each typed in the real game with shots.

#### T37: acceptance with the real games (2026-12-28)

Every game's translation steps (`ctest -R gamedata.translation`, 25
steps) were rerun with the build at the end of T37, the Central
European, Cyrillic and Greek made-up packs among them: each matched its
record. And Then There Were None's play step matches with the copy its
record was made from (the imported install); with the second release's
copy (`rel2`) it differs, as since T32, and nothing here changed it.
The Central European text each game shows is in those steps' shots, as
T35 left them; nothing drawn changed but what's below.

Then a name typed in each game that takes one, with each pack: *Pláňček*
or *Plážěk* (Windows-1250), *Плаёр* (1251), *Πλάψερ* (1253). Each tool
that types takes `-type`, sending each letter as the keyboard's text, as
the player's layout would give it; without `-type` each does as before,
and its step's record is unchanged.

| Game | How typed | What's shown | Saved |
|---|---|---|---|
| Jedi Knight | `sith host -keys ...,type:<name>` in New Player | the name, each pack's letters, in the field | *Plé* only: the rest refused (T36) |
| Mysteries of the Sith | the same, with its install, its CD and Jedi Knight's second CD in one folder: with the install alone it asks for its CD | the name in the field | refused, *invalid characters*, for each pack's name; *Plé* taken. The check's address wasn't measured |
| Star Trek Generations | `stg-tool shots ... -type` in Save | Central European in the font's small capitals, as its letters are drawn; Cyrillic and Greek in the made small letters | the save holds the pack's code page's bytes |
| Harbinger | `harbinger files shots ... -type` in Save | the name in the bar; a built capital's accent now kept in the bar (below) | not saved by the tool |
| Clue | `clue play -type` at the player's name | Cyrillic and Greek as typed; *Pláňček* all in capitals, accents kept: the font's own capitals | the save's name read back as typed |
| Midtown Madness 2 | `age menus -type`: Create New Driver | the name in the field, each pack's letters; the dialog's own words stay English, as the packs have none for them | not saved by the tool |
| Elite Force | `holomatch ui-run -click ... -type` at Player's Name | nothing past 0x7F (below) | `name` empty |
| Ultimate Yahtzee | `yahtzee retail-check --type` at Player One | the name in Player One's box | as T36 |
| Need for Speed III | `nfs host -keys ...,type:<name>` at Player 1 Name | not reached (below) | |
| Need for Speed II SE | | not tried: its name screen wasn't found by keys | |

What the shots showed wrong, and what was done:

- **Generations' typing** sent a letter's UTF-8 as one text event per
  byte, so a letter past ASCII came as two bytes of nothing; the tool now
  sends a letter per event, as SDL does.
- **Harbinger** took the tool's typed events only in its own loop, which
  the tool doesn't run: `Game::takeEvents` handles the platform's waiting
  events as the loop does between steps. A built capital's accent (*Č*)
  was drawn over the Save bar's frame, above the line the bar draws at;
  the bar's text now moves down by what of its ink is above the bar
  (`Font::inkAbove`), so ASCII stays where the game draws it.
- **Clue's** name is shown for half a second, and the tool shoots once a
  second: with `-type` it waits a second and a half.
- **Yahtzee's** shot was taken before the program had drawn the last
  letters: the tool waits half a second more after typing.
- **Elite Force's console** drew a line's bytes as Latin-1; it now draws
  them in the pack's code page, else Windows-1252, the fonts' own. Not
  shot.

What's left as it is:

- **Elite Force's menu fields** draw with `gfx/2d/charsgrid_med`, a
  16 by 16 grid of Latin-1. T38 measured why a byte past 0x7F drew
  nothing in Holomatch, and T39 draws them: see
  [T39](#t39-elite-forces-fields-2026-12-29).
- **Need for Speed III's Player 1 Name**: clicked, the field shows a
  cursor before *Player1*, but neither the pack's letters as `WM_CHAR`
  nor keys (`x`, `y`) changed it. The game reads its mouse through
  DirectInput and makes no keyboard device; its 9 `TranslateMessage`
  and 11 `GetMessageA` calls in the run say it takes few messages. How
  its name entry reads letters wasn't found.
- Generations' and Clue's capitals for the Central European name are
  their fonts' own look, as their English shows.

### The seventh phase: closing the gaps

Planned 2026-12-28, after the sixth phase was accepted, as the owner
chose: what the earlier phases left in the games already here, rather
than new engines (whose files aren't here) or new scripts. Two of its
rounds are the content system's (Phase 9 carried them forward), done
here so that one phase closes what's open.

38. **T38, audit** (done: below): each gap measured again with the current build,
    where it is read, typed or drawn, and how sure it is: Elite Force's
    menu fields (does its own interface module draw a byte past 0x7F,
    and why the `name` it sets reads back empty); Need for Speed III's
    name entry (where its program takes the letters, by disassembly);
    the letters Mysteries of the Sith's name refuses; Clue's typing in
    Latin-1; Midtown Madness 2's Backspace taking one byte of a letter;
    the room in Alpha Team's `OCRB.DDF` and the last six glyphs of
    NFS's copy of `arial10b`; NFS II SE's race messages in `HUD.FSH`;
    the room in Yahtzee's dialogs; what it takes for a patch to reach
    Alpha Team's `Bhvr.pac` DLLs and Yahtzee's RenderWare DLLs, from
    P9.5's research. Every count checked again by a second reader.
39. **T39, Elite Force's fields**: `charsgrid_med` written with the
    pack's letters at the bytes of its code page, as `fonts.dat` is;
    a field's letters past 0x7F drawn and its `name` kept, as far as
    T38 finds the original program allows; the menus' typed name in
    the pack's code page, not Latin-1. Done: [T39](#t39-elite-forces-fields-2026-12-29).
40. **T40, typed text**: done (2026-12-29). What T38 found instead of
    the plan's first list: Need for Speed III's fonts keeping every
    letter the pack can type; Midtown Madness 2's network names cut on
    a letter, replays named with their letters and drivers' names
    compared in any case; the Sith games' name check taking the 40
    letters it refused. Clue's typing and Midtown Madness 2's
    Backspace were already right since T36.
41. **T41, fonts without room**: done (2026-12-29). NFS's `arial10b`
    given the room the program's own rows leave; NFS II SE's race
    messages, `HUD.FSH`'s capitals written with a pack's letters;
    Yahtzee's dialogs made larger where a pack's words don't fit.
    Alpha Team's `OCRB.DDF` is never asked for, so it was left as it is.
    Done: [T41](#t41-fonts-without-room-2026-12-29).
42. **T42, Reluva's own English and the help**: done (2026-12-29).
    Midtown Madness 2's own lines in a table of their own, as Clue's
    `reluva.txt`, and its rewards' messages; its help and Yahtzee's,
    with the help viewer's labels, and Yahtzee's Save and Load dialog.
    Done: [T42](#t42-reluvas-own-english-and-the-help-2026-12-29).
43. **T43, code patches below the top**: done (2026-12-29). A mod's
    patch to Alpha Team's `Bhvr.pac` DLLs, applied as the game's own
    loader loads them, and to Yahtzee's RenderWare and C runtime DLLs,
    with the same consent and checks as the patcher's (P6.7); `content`
    steps with the real games. Done:
    [T43](#t43-code-patches-below-the-top-2026-12-29).
44. **T44, acceptance with the real games**: done (2026-12-29). Each
    fix seen on screen or typed with a made-up pack in each script, with
    shots; every game's translation and content steps rerun; the known
    faults in the records looked at as the reruns go (Yahtzee's flaky
    `battle-computer`, And Then There Were None's dialogue box never
    caught in a shot, The Fallen's records). Done:
    [T44](#t44-acceptance-with-the-real-games-2026-12-29).

Not in this phase: the four engines main added (Mummy, Crystal Key,
Scooby-Doo, SimAnt), whose files aren't here; right-to-left and
two-byte scripts; words in pictures; Birth of the Federation and New
Worlds; two machines and macOS.

#### T38: the audit (2026-12-28)

Measured with the current build, the real games and T37's made-up
packs; disassembly of the games' own programs where Reluva's code
couldn't say. A second reader checked every load-bearing claim again
(its own runs, parsers and disassembly) and agreed with all of them
but four small points, corrected here. Working files are local.

**Elite Force's menu fields.**

- Holomatch runs `vm/ui.qvm` (pak2); single player runs `efuix86.dll`.
  `charsgrid_med` has no shader text, so it gets the implicit 2D
  shader, clamped and without mipmaps (`render/shader_cache.cpp`),
  drawn `CLAMP_TO_EDGE` (`sdl_gpu.cpp`). Confirmed.
- ui.qvm's character routine (the function at instruction 4981) loads
  the byte and sign-extends it (`SEX8`) before `RSHI 4` for the row:
  bytes 0x80 to 0xFF give rows -8 to -1, and the clamped picture's top
  edge, alpha 0, draws nothing. Confirmed in the bytecode and the draw
  list (*á* at t -0.125, *ž* at -0.4375). `efuix86.dll` masks the byte
  (`and esi,0xff` at 0x4000554a) first: single player reaches every
  cell.
- The original `stvoyHM.exe` gives a picture without mipmaps GL_CLAMP
  (wrap 0x2900 + (mip != 0), 0x465dde to 0x465dfd; the no-mipmap entry
  0x4685f0 passes mip 0): its Holomatch most likely draws nothing past
  0x7F either. From disassembly; not run.
- Were the picture repeated in t, each byte would land on its own cell.
- The `name` reading back empty isn't the letters': an ASCII name
  reads back empty too. ui.qvm sets the cvar only on Escape, key 179 or
  the menu's buttons, which `ui-run` sends none of after typing; the
  field holds the bytes (`50 6c e1 9e ec 72`). Reluva filters no high
  bytes on that path. Confirmed.
- `charsgrid_med`: a 256×256 TGA, a fixed 16 by 16 grid with the byte
  as its cell, only each cell's left 8 by 16 drawn; inked at 0x21 to
  0x7F, 0x9F, 0xA1, 0xA9, 0xAE, 0xBF and 0xC0 to 0xFF. 0x80 to 0x9E are
  empty cells, which Windows-1250's *Š Ś Ť Ž Ź* could fill. An accent
  over a capital has 1 or 2 pixels.

**Need for Speed III's name entry.** The window procedure (0x4cd2d0)
gives `WM_CHAR` to 0x4ccfc0, which queues the letter in a ring buffer
(0x7f6fe0) the menus read; `WM_KEYDOWN` queues only arrows and
function keys. Reluva posts `WM_CHAR` for typed text
(`host/game_host.cpp`), but drops a key's own letter under a
translation (`queueKey`), which is why T37's keys changed nothing.
Clicking the row opens *Please enter your name*: with the Central
European pack `abčé` is taken and shown, and `Łódźé` is kept, all five
bytes, but drawn *Łdźé*: the font written for the pack empties the
glyphs the pack's text doesn't use, *ó* among them. Confirmed, by both
readers. T37's failure wasn't reproduced; most likely its letters came
before the dialog was open (unconfirmed).

**NFS's copy of `arial10b`.** The program (0x4d9240) gives a row the
height of its tallest glyph, not the line's; the glyph that breaks a
row counts toward the row it leaves; and the running height isn't
cleared between the titles and `arial10b`, so the titles' last row
carries over. By that, the retail font's last six glyphs (0xFA to
0xFF) fit, ending at row 247. Reluva's `pastGlyphCache` uses the line
height for every row, so it was unsure of them. With the Central
European pack the carried height is 36, and the titles' last row (y
132 to 168) overlaps `arial10b`'s place from 128: from code and
positions, not seen on screen.

**NFS II SE's race messages.** `HUD.FSH`'s letter pictures are named
`f` and the byte in decimal; the program looks up `f%03d` for each
byte 0x20 to 0xFF at load (0x468520 to 0x46893b) into one table, 100
records (99 usable, T41 found: the 100th leads into a loop that never
ends), 70 used: A to Z, digits, punctuation, `¿ ¡ °`, and *Á É Í Ó Ú
Ñ Ü Ç Ä Å Ö*. Drawing first maps small letters, the accented ones
among them, to capitals (0x4675f0); a byte without a picture advances
10 pixels and draws nothing. So T27's Cyrillic drew *с* as *Ñ*. A
pack's capitals fit: Windows-1251's need 21 new pictures, 91 of 100.
Reluva would need an FSH writer, and the pack's race lines in
capitals.

**Typed text** in the other games:

- **Clue** has typed in the pack's code page since T36
  (`ui/ui.cpp`, `game/play.cpp`): `Šł€ů` saved as `8a b3 80 f9` with
  the Central European pack, both readers. A save or a network name
  carries no code page, so another pack shows its bytes in its own.
- **Midtown Madness 2** counts letters and Backspace takes a whole one
  since T36 (`common/text.cpp`). New, from code: the host cuts a
  network name at 40 bytes (`net_session.cpp`), which can split a
  letter; a replay's file name has `_` for each byte past 0x7F, so
  *Šárka* overwrites *Žárka* (`formats/replay.cpp`); and a driver's
  name is compared without case for ASCII only (`record.cpp`).
- **Mysteries of the Sith and Jedi Knight's** New Player name passes
  two of the game's own filters. The field drops a letter its font has
  no range for (0x439700 in MotS, 0x4355b0 in Jedi Knight); with a
  pack's `font.ttf` nothing is dropped. Then the name check (0x4061e0
  in MotS, 0x405980 in Jedi Knight, the same code but a call's address)
  takes 0x20 to 0x7E but `\ / : * ? " < . > |`, refuses a name that ends
  in a space, and past 0x7F takes only the bytes of Windows-1252
  letters it knows (A1, BF to C4, C7, C8, CA, CD, D1, D2, D4 to D6, DA,
  DC, DF to E4, E7 to EF, F1 to F6, F9 to FC). In Windows-1250 that's
  43 letters taken and 40 refused (*Š Ž Ł ł ř ý* among them). Measured
  in over 60 runs; the set re-derived from the disassembly by the
  second reader. *ł ů đ* missing from T37's CD dialog was the
  outlined fonts' drawing, fixed in T35, not typing.

**Alpha Team's `OCRB.DDF`.** Two 256×256 pages, characters 33 to 255;
page 1's 128 places hold 117 of the game's glyphs, filled to row 251.
With T32's Cyrillic pack 19 bytes have no room (the shared punctuation,
packed last, and *ы ь э ю я*); the Latin, Greek and Central European
packs fit. But no `[font]` tag in the game's files names OCRB: all 31
name Eurostile Bold, and a run from Mission One loaded only that. OCRB
is very likely never drawn (not every screen was run). The game's
loader (LoadComp.dll) takes any number of pages up to 1024 pixels,
though Reluva's reader wants two.

**Ultimate Yahtzee.**

- Its help is WinHelp (`YAHTZEE.HLP`, 29 topics, ASCII), shown by
  Reluva's viewer, which takes only the finder and quit and decodes
  topics as Windows-1252 (`common/winhelp.cpp`); its labels are in
  English, French and German. A pack can't reach it.
- Save and Load is the common dialog, drawn by Reluva's own
  `chooseGameFile` (`gdi.cpp`), with 11 English lines; it ignores the
  title and filter the program gives. Whether the program's title is
  the pack's *Save As* wasn't traced.
- Of the program's 147 dialog lines, 103 are owner-drawn buttons'
  names, never drawn as text; 44 are labels, 10 too long with the
  made-up packs (5 need only a wider control, 1 has to move, 4 a
  larger control or dialog, the players' prompt at the dialog's edge).
  The second reader counted the 147 and 44 but not the 10, which need
  Reluva's font metrics.

**Midtown Madness 2's own text.** Reluva's own lines in its menus and
races are 74 pieces at 47 places, besides about 10 assigned and drawn
later and 26 key names, by the second reader's count (the first's was
about 60): T27's *about 26* was low. Its fallbacks, used only where
`mmlang.dll` lacks a line, are 31 to 44. Clue's `own_text` table and
`reluva.txt` are the way to follow. Its help (`MM2HELP.HLP`, 183
topics) is shown as Windows-1252, out of a pack's reach. (T42 did all
three: [T42](#t42-reluvas-own-english-and-the-help-2026-12-29).)

**Code patches below the top.**

- Alpha Team's 74 `Bhvr.pac` DLLs are mapped by the game's own loader
  (DDPackedDirFileLib.dll): it tries a loose `<name>.dll` first, then
  the archive member through `MapViewOfFile`; `VirtualAlloc` at
  0x10004d72, sections copied (0x10005230), imports and relocations
  (0x10005320), the DLL's start-up called at 0x10004e31. All ask for
  0x10000000, so all are moved. A patch can be applied after 0x10005320
  and before 0x10004e31, by a call of Reluva's own in the loader for
  this one release of it, the target named by the member's name and
  checked against its bytes' SHA-256.
- Yahtzee's RenderWare drivers come in through RWX20's own
  `LoadLibraryA` and `loadFromDisk` (`win32.cpp`), between whose
  `load()` and `attach()` there's no patch step; the top DLLs already
  have one.
- Both reach the review the same way: the review's base gets Bhvr.pac's
  members and Yahtzee's `DLLS` folders, so consent and checks stay as
  they are.
- A byte changed in each showed in a trace: `lmiintro.avi` in
  `PE0300.DLL` (0x1007acbb, `o` to `z`, the intro asked for as
  `lmiintrz.avi`), and `KERNEL32` in `RWDX8D20.DLL` (0x1004b61f, `2` to
  `3`, `LoadLibraryA [KERNEL33]`). Neither is under a relocation.

**For the rounds after:**

- T39 has a choice: Holomatch's fields draw no letter past 0x7F, very
  likely as the original's; reaching them means repeating the picture
  in t, where the original clamps. Single player's fields can have the
  pack's letters as they are.
- T40 is now Need for Speed III's fonts keeping every letter the pack
  can type; Midtown Madness 2's network names, replay names and case;
  and a choice for the Sith games: their name check can only take the
  40 refused letters if patched, where the original refuses them.
- T41's `OCRB.DDF` is likely moot; `arial10b`'s layout wants the
  program's rule; `HUD.FSH` wants a writer.
- T42's own text is about three times the plan's; the helps are out of
  a pack's reach unless Reluva's viewer and decoding take one.
- T43 is feasible for both, each with a test patch already measured.

#### T39: Elite Force's fields (2026-12-29)

What the menus' fields draw with, `gfx/2d/charsgrid_med`, written for
a pack, and Holomatch's fields made to reach its letters past 0x7F, by
the owner's choice of 2026-12-29 (*Decisions*).

- **The grid**: with a pack in another code page, or with a
  `font.ttf`, a copy of the game's grid is written with the pack's
  letters at the bytes of its code page, each in its cell's left 8 by
  16, as T38 measured the picture: the game's own glyphs, the letters
  built of parts (T8), or the pack's TrueType (T23). A letter no glyph
  can be had for is left empty and counted (*N of the pack's letters
  have no glyph for the fields*); a pack's own `charsgrid_med` is used
  as it is. With the game's own code page and no `font.ttf`, nothing is
  written.
- **Capitals' accents**: the grid's capitals start at a cell's second
  row, with no room above. A built accented capital takes its small
  letter's accent (or another small letter's with the same accent,
  where the small one carries it after it, as *ť* and *ď*), set two
  rows over the capital in a taller glyph, then squeezed into the cell.
  Seen on the sheet: *Ŕ Ć Č Ě Ď Ń Ň Ő Ř Ů Ű Ť Ž Ź Ś Š* with their
  accents. *Ĺ* stays without one: its acute over the ascender merges
  with the L when squeezed.
- **Holomatch's rows**: `ui.qvm` reads a field's byte as signed (SEX8 at
  5133 to 5137), so a byte past 0x7F is a row from -8 to -1, and a 2D
  picture without a shader is clamped, as `stvoyHM.exe` gives `GL_CLAMP`
  (0x465dde). When a grid is written, a shader script,
  `scripts/reluva_translation.shader`, is written with it: the picture
  with `map`, not `clampmap`, so a row of -1 is the grid's row 15. The
  original very likely draws nothing there. Single player's
  `efuix86.dll` masks the byte (0x4000554a), so it reads the same cells
  in range; its menus run as before.
- **Typed text**: the field holds the pack's code page's bytes since
  T36 (`50 6c e1 9e ec 72` for *Plážěr*).

Checked: `ui-run` with the Central European, Cyrillic and Greek packs
(1.2 Patched, Holomatch's Player Name field): *Plážěr*, *Тест Жук* and
*Τεστ Ωμέ* typed and drawn, in a picture drawn again from `-v`'s list
with the grid repeated in t; `sp-menus` with the Central European pack.
Each run tells one letter without a glyph. The unit test
`idtech3.unit.translation` (*fields' grid*, *translate mounted*) makes
a grid and checks a built capital's accent and the row between, the
game's own cells kept, a letter without a glyph emptied, nothing
changed without a pack, and the shader parsed as one stage, not
clamped.

#### T40: typed text (2026-12-29)

What T38 found typed but lost, kept: in Need for Speed III's font, in
Midtown Madness 2's names, and in the Sith games' name check, the last
by the owner's choice of 2026-12-29 (*Decisions*).

- **Need for Speed III's `arial10b`**: the copy written for a pack
  keeps, besides the letters the pack's text draws, every letter of the
  pack's code page past 0x7F, since the name entry (0x4ccfc0) takes any
  of them. If the font's place hasn't room for them all, the text's
  letters are kept alone, as before, and the log says so (*The font
  arial10b hasn't room for the letters a player can type besides the
  text's*).
- **Midtown Madness 2's network names**: a player's and a car's name
  sent in the session are cut at 40 bytes on a whole letter
  (`text::utf8CutBytes`), so the joined copies read a valid name, one
  letter short, where T38 found the last letter split.
- **Midtown Madness 2's replays**: a replay's file name keeps a letter
  past ASCII that has a case (and *ß*), so *Šárka* and *Žárka* are two
  files; anything else is still `_`. The path is made from UTF-8, so
  Windows doesn't read it in its own code page.
- **Midtown Madness 2's drivers**: a driver's name is compared in any
  case for every letter Reluva's tables know, not ASCII alone, so
  *ŠÁRKA* is *Šárka*.
- **The Sith games' name check**: under a translation, Reluva patches
  the check's first compare past 0x7E (`cmp ax, 0xa1; je`, at
  0x4059b6 in Jedi Knight, 0x406216 in MotS) to `cmp ax, 0x80; jae`,
  so every byte from 0x80 goes on to the rules of a folder's name. The
  refused punctuation, control characters, 0x7F and a name that ends
  in a space are refused as before; without a translation nothing is
  patched. The original program refuses those 40 letters: the name
  is a folder, `player/<name>/<name>.plr`, which Windows takes in any
  code page. Another release's bytes there are left as they are.

Checked: Need for Speed III with the Central European pack, *Łódźé*
typed in *Please enter your name* and drawn whole, where T38 saw
*Łdźé*. MotS with the Central European pack: *PlŠťžŁł* and *PlŘýĆ*
taken (`50 6c 8a 9d 9e a3 b3`, `50 6c d8 fd c6`), *Pl:x* and *Plž *
refused; with the Cyrillic pack *Плаёр* taken (`cf eb e0 b8 f0`).
Jedi Knight with the Central European pack: *PlŠłđ* taken
(`50 6c 8a b3 f0`). Midtown Madness 2's changes by unit tests only,
not with the real game. The unit tests: `common.unit` (the cut),
`age.unit.network` (*net lobby fits*: a 40-byte name ending in *ž*),
`age.unit.game` (replays and the roster), `nfs.unit.translation`
(*translate files*, *cached font's room*) and `sith.unit.content`
(*name letters*: a stand-in program's check before and after, without
a translation, and with another release's bytes).

#### T41: fonts without room (2026-12-29)

Where T38 found a pack's letters with no room to be drawn in:

- **Need for Speed III's copy of `arial10b`**: modelled as the program
  makes it (0x4d9240), not in rows of the line's height. It moves down
  by the tallest glyph since the last row ended and carries the titles'
  last row into `arial10b`'s first (0x564178 isn't cleared between).
  The titles' alphabet is put tallest first after the space and cut
  to its room. Measured in the game's own tables (heights 0x8b763c,
  rows 0x8b774a, columns 0x8b7858) with the retail fonts and three
  packs: 40 more Cyrillic letters can be typed and drawn, and the
  Central European titles no longer run past row 128, where
  `arial10b` is copied over them.
- **NFS II SE's race messages** are `HUD.FSH`'s pictures, one a byte,
  which have only Latin-1's capitals. The lines are written in
  capitals, and `HUD.FSH` with a picture for each letter they draw: the
  game's own, one built of its pictures, or one made of the pack's
  `font.ttf` and outlined as the game's are. The program takes 99
  pictures: past 100 records its loader runs into a fill that never
  ends (0x46892f to 0x4685ad), and the race crashed at 0x4685b9 with
  100 ([text.md](../engines/nfs/formats/text.md#nfs-ii-ses-race-messages)).
  Seen in a race with T32's Cyrillic pack: `(ПОС~)`, `(ЛАП~)`,
  `(РЁЦОРД~~)`.
- **Alpha Team's `OCRB.DDF`**: left as it is. Nothing names it: of the
  install's files and every member of its 8 `.pac` archives, only the
  font itself and `Etc.pac`'s directory hold the name OCRB. The
  game's loader (LoadComp.dll) checks `FNT2` (0x1005e3d0) and takes any
  page count over 0 (0x1005e56e), each page's arrays its own
  (0x1005e5d6 to 0x1005e617), and names a page by its number: none for
  a font of one page, `_%d` for others (0x1005f360, its string at
  0x10081570). So a font with a third page would be read, if one were
  ever asked for.
- **Ultimate Yahtzee's dialogs**: a label too long for its control is
  given room as *A dialog's room* above says. With the made-up packs
  exported by the current build (`translation-export … -made-up`),
  T38's 10 labels that didn't fit are now 4 with the Latin and Central
  European packs, 1 with the Cyrillic and none with the Greek. The 4
  are a radio button in Game Settings, hemmed in by its group box
  (*Short Loop Music (no CD required)*), and three of MFC40's: print
  preview's two buttons in their row and a property sheet's name
  beside its field; the Cyrillic pack's one is the radio button. A
  radio button isn't moved left, out of line with the two above it.
  Seen in Game Settings: the Greek pack's radio button whole, the
  Cyrillic and Central European packs' cut at the group box, as the
  check says. The About box, whose labels move most, wasn't shown in a
  run: by the unit tests only.

The check first measured a pack's Cyrillic and Greek as the stand-ins
Reluva's font draws without the pack's letters: with T32's Cyrillic
pack it found the radio button too long where the screen showed it
whole. It measures with the pack's letters now, as the game is given
them.

Checked: `nfs.unit.translation` and `nfs.unit.formats` (above, and the
TESTING pages), `yahtzee.unit.translation` (*dialog labels*: beside a
button, centred, a check box hemmed in, wrapping, right-aligned, in a
group box, a lone label widening its dialog and one too long for
600 pixels), `common.unit.windows_resources` (*dialog layout*: a
template's places read and written, as the emulator lays it out) and
`common.unit` (*font*: measured with given letters).

#### T42: Reluva's own English and the help (2026-12-29)

**Midtown Madness 2's own lines.** Reluva's English in its menus,
races, network screens and keys' names is in one list, `age/own_text.h`
(`kOwnText`, 145 lines by screen), each place naming its line by its
English (`OwnLine`, which won't compile for a line not in the list) and
drawing it through `GameStrings::say`, with `%1` to `%9` filled in
(`text::withArgs`, shared with Clue's). The adapter lists the lines
from `reluva.txt`, a file Reluva gives among the game's (and a mod's in
its place), fills it, and `GameStrings::load` reads it. The rewards'
messages (`race/<city>/<city>_rewards.csv`, what a race opens, shown
on its results) are the game's own text, which T38 found missing from
the tables: now `rewards.tsv`.

The fallbacks, said where `mmlang.dll` lacks a line, aren't in the
table: the retail `mmlang.dll` has every string number and range Reluva
asks for, measured against its string tables, so they're never shown
with the game's files. Left in English, by choice: errors and the log;
the screen saying 3D can't be started; the race screen's own menu
(`RaceScreen::drawMenu`, drawn only without the game's front end);
widgets' names (`menuName`), which aren't shown; and *TCP/IP*, *UPnP*
and *NAT-PMP*, which are names. Two faults found on the way: the
lesson's message was given to `printf` as its format, so a `%` in a
translation could read what isn't there (now its `%.0f` is put in by
hand); and the unlock messages were wrapped by byte (now by letter,
`font::length`).

**The helps.** Both games' helps are Windows help files, which
Reluva's viewer (`graphics/help_viewer.h`) shows. A pack gives their
words in `help.tsv`, through `reluva-help.txt`, which the engine gives
among the game's files where the game has its help
(`common/help_translation.h`):

- Each topic's title and each paragraph (split where the topic's text
  has a blank line) is a line; so are the contents' lines (`.cnt`) and
  the index's words. A paragraph without words, a picture alone, isn't.
- A picture and a link are written `{picture 21}` and
  `{link 3}words{/link}`. A translation keeps the same ones, in any
  order, each link closed and none inside another, or the line is
  shown in English and the check says so. A cell's tabs are a table's
  columns and kept. A made-up pack keeps the marks as it keeps a
  `printf` conversion.
- Filled, the file has a heading saying it's a translation's, and only
  the lines that fit. As the viewer loads the help it puts the words in
  place (`translateHelp`) and sorts the index by them, so search and
  the index go by the pack's words.
- The viewer's own labels (its tabs, buttons, hints and print
  messages, 17 in English: `HelpViewer::ownText`) are in each game's
  `reluva.txt`, drawn through `setSay`. A localized edition's labels
  (Yahtzee's French and German) aren't changed by a pack, which is shown
  over the English edition.

**Ultimate Yahtzee's Save and Load dialog** is Reluva's (`gdi.cpp`,
`kFileDialogText`): its 11 lines, the help's title and its two
messages are in the game's `reluva.txt`, beside the help viewer's.
They're filled in UTF-8, not the pack's code page, as Reluva draws
them in UTF-8; the save's name typed in it is still in the code page
(T36).

Seen with a made-up pack, against the game's English: Midtown Madness
2's help contents (`reluva-tool age menus … -png`, a third screen),
and Yahtzee's Save dialog and help browser (the `translation` step's
two new shots). With the English as a pack, each is drawn as the game
draws it. A made-up pack's letters not in Reluva's font are drawn `?`
without a `font.ttf`, as the check says.

Checked: `common.unit.translation` (*help*: lines, marks, fit, the file
both ways, the topics and index in a pack's words; *own text*; *made
up*: marks kept), `common.unit.windows_resources` (the viewer searching
a pack's words, its labels through `setSay`), `age.unit.translation`
(*own table*, *own text*, *fill own text*, *fill help*, *fill
rewards*, *say*) and `yahtzee.unit.translation` (*own text*: listed,
filled in UTF-8, the check, the folder's files with and without a
help, *programs*), and the game-data steps `age.gamedata.translation`,
`translation-play` and `yahtzee.gamedata.translation`.

#### T43: code patches below the top (2026-12-29)

**Reviewed as the others.** A patch is still a file at a mod's top,
named for its program; what's new is where the review finds the
programs. `reviewFolderPatches` takes, besides the release's top, the
programs the game loads from below it, each by the name at its own top
(`below`), under the top's, as a loader that looks there first finds
them. Alpha Team gives `Bhvr.pac`'s members (`PE0300.DLL`, as
`pe0300.dll.rpatch`), which `PacArchive` now reads for the review
(`openReader`, a member read whole); Yahtzee its `DLLS/RWWIN` and
`DLLS/WIN95`, and `isProgram` names their five DLLs. A patch made for
other bytes than the member's or file's is refused, as before, and
nothing else about consent changed: the player agrees to each.

**Yahtzee's driver.** `RWX20.DLL` loads its driver for the screen's
depth (`RWDX8D20.DLL` or `RWDX6D20.DLL`) itself, by `LoadLibraryA`.
`Win32Process::onLibraryLoaded` is told of each DLL that maps from a
file, with the file's bytes, between its load and its start-up, and the
host's (`addRetailDrives`) applies the patches there; one that can't be
applied fails the `LoadLibraryA`, saying why. The C runtime's and
`RWX20.DLL` itself the host loads, and they were patched by name
already; now they can be reviewed.

**Alpha Team's behaviours.** `DDPackedDirFileLib.dll` maps a
behaviour itself, and calls its start-up (at 0x10004e27: `mov edx,
[ecx+28h]; push 0; push 1; push eax; add edx, eax; call edx`) once its
sections, imports and relocations are in place (0x10004d72, 0x10005230,
0x10005320). When a patch to a member was agreed to, the host makes
those 12 bytes call Reluva with the same three arguments: it knows the
member by its headers, which the loader copies whole (0x10004ddc,
0x10004ded), applies its patches, and then calls the start-up as the
loader would have. The archive itself is untouched, so a patch's bytes
are compared as loaded, as with every other program, and an edit over
a relocation is moved with it. It's this release's library alone: a
`DDPackedDirFileLib.dll` without those bytes fails the start, saying
the patches to `Bhvr.pac` can't be applied, rather than running
without them. (P9.5d leaned to rewriting the archive instead; the hook
was chosen in T38 because it keeps the one rule of the patcher, that
the bytes before are the loaded ones.)

Seen with the real games, in their `content` steps: the test mod
patches `PE0300.DLL` (0x1007acbb, the intro's `lmiintro.avi` asked for
as `lmiintrz.avi`) and `RWDX8D20.DLL` (0x1004b61f, `KERNEL32` asked
for as `KERNEL33`); each run says the patch applied as the game loaded
the DLL, and the name asked for shows its effect. The behaviour's was
the first measure of the header match in the real loader.

Checked: `common.unit.content_folders` (*patches*: a library below the
top refused without the folder, reviewed with it, the top's program
keeping its name), `yahtzee.unit.content` (*driver patch*: the five
DLLs named, the driver's patch reviewed, applied through
`LoadLibraryA`, and refused for other bytes), `netimmerse.unit.content`
(*behaviour patch*: a member's patch reviewed, one for other bytes
refused), `netimmerse.unit.formats` (a member's reader), and the
game-data steps `netimmerse.gamedata.content` and
`yahtzee.gamedata.content`. Not tested apart: the loader's hook, which
needs the release's own library, and is shown by the Alpha Team step.

#### T44: acceptance with the real games (2026-12-29)

**The reruns.** Every game's `translation`, `translation-play` and
`content` steps (40) were run with the build at the end of T43. 36
matched their records at once. The other four:

- Need for Speed III's and NFS II SE's `translation`: their records
  were last written in T36, and T40 and T41 changed what they measure
  without writing them again. NFS III's main menu with the made-up
  pack is drawn with T40's and T41's `arial10b` copy; NFS II SE's check
  counts 1418 lines its fonts can't draw where it counted 1417, as T41
  judges the race's messages by `HUD.FSH`'s capitals, the program's own
  pictures for them, and a line in capitals can want a capital the code
  page lacks. Both written again.
- And Then There Were None's `content` and `translation-play`: run with
  the second release's copy (`rel2`), which lacks one file of the
  imported install, `Text/Chapter05.act`. Without it the route stops at
  act 05a (`no SPOT@0,0 to click in choppedinhalf_07.ac1`), and the
  install is 5864 files, not 5865. With the imported install, which the
  records were made from (as T37 found for the play step), both match.
  The records weren't changed.

ATTWN's `route` step, not one of these, passes every check with the
imported install but no longer matches its record of 2026-11-16; it
gave the same as now on 2026-12-28, so nothing since T37 changed it.
Left for the owner, as its record is older than this branch's work.

**T42's fixes in each script.** T39 to T41 had been checked with the
Central European, Cyrillic and Greek packs; T42's (Midtown Madness 2's
help, Yahtzee's Save dialog and help browser) only with the Latin one.
With each made-up pack (`-language qps-ce`, `qps-cyrl`, `qps-grek`):
the help contents and the Save dialog drawn in the pack's letters,
Cyrillic and Greek with a `font.ttf` in the pack (DejaVu Sans, not
kept); without one, Reluva's font draws their letters `?`, as the check
says. The game's own text in Yahtzee's dialogs and its status bar takes
the pack's letters the same way.

**The known faults:**

- *And Then There Were None's dialogue box*, never caught by a shot
  between actions (T24), is caught a second into a line
  (`awe game-run … -3d -shot <n>l<k>`, with `SDL_VIDEODRIVER=offscreen`
  for the renderer without a display): 10 of the 17 first lines of the
  route's first 45 actions shot show it, in each script, the line
  wrapped in the box as the English is.
- *The Fallen's records*: `bindings` and `packages` had been unchanged
  since 2026-12-10 and 2026-11-20, and main has the same. Each run gives
  the same output, every action bound as the game binds it (56 of 56)
  and every texture decoded (4029, none failed). `bindings` lists the
  keypad, mouse and joystick buttons main added on 2026-12-15 (e0045e759,
  8fb88fd54); what changed in `packages`' listing isn't pinned to a
  commit, its counts being the same. Both written again.
- *Yahtzee's `battle-computer`* failed 1 run of 6 through ctest, and 1
  of 8 alone. The failed runs' screens show the human's notice "Player
  One must now choose a scoring option (using green dice)" still open
  with the green dice unscored: the green turn's click on Chance can come
  before the game takes the roll, is lost, and the game asks again, which
  the check doesn't answer. Not fixed: two tries at answering it from
  the screen alone (closing the notice and clicking Chance again) also
  closed the computer's own notices in runs that would have passed, so a
  fix wants the check to know whose notice it is, by its text, as it
  knows the computer's scoring prompt. Left open with this cause.

**The engines main added** (Sherlock Holmes: The Mystery of the Mummy
in `phoenixvr`, The Crystal Key in `ishell`, Scooby-Doo! Jinx at the
Sphinx in `scoobydoo`, SimAnt in `simant`), read from their code and
pages, none of their files being here: none sets the content or
translation hooks of `MetaEngine` (`contentSupport`, `officialFiles`,
`contentLayout`, `translationFiles` and the rest), so the launcher shows
each as taking no mods and no translation, and none has a `content` or
`translation` step. What each would take:

- *Mummy*: the simplest. Its words are numbered lines in plain text
  files (`data/EN/*.txt`, and each level's `msgs.txt`), spoken as they
  show, so they are its subtitles; its letters are one bitmap font
  (`Courier8_14.tga`) and some pictures.
- *The Crystal Key*: its strings are quoted in the 68 `.k` documents
  inside `Content/MEDIADB.DBB`, drawn in a TrueType face, so an adapter
  reads and writes that archive; words in its pictures and films stay.
- *Scooby-Doo* and *SimAnt* run their own programs, so mods need the
  program patch review the hosted games have (`isProgram`,
  `reviewPatches`). Scooby-Doo's words are nearly all spoken, with no
  subtitles on file, so it would want Reluva's own subtitles; SimAnt's
  are its program's Win16 resources and its WinHelp file.

The launcher checklist (`docs/launcher-integration.md`) has no item for
content or translation, which is how a new engine comes without them.

### The eighth phase: the new engines

Planned 2026-12-29, after the seventh phase, as the owner chose; T45 to
T51 done and accepted 2026-12-30. Mods and translations for the four
engines main added, which T44 found take
neither. What each needs below is from their code and pages, read
without their files; T45 measures it with the real games before any
round builds on it. Each round is a content round and a translation
round at once, as T43 was.

45. **T45, audit**: done (2026-12-29). With each game's files, measured with the current
    build and checked again by a second reader: the files each release
    installs, for its `officialFiles` and the layout a mod's files go
    in; where each reads its words (The Mystery of the Mummy's numbered
    `data/EN` lines, The Crystal Key's quoted strings in the `.k`
    documents of `MEDIADB.DBB`, SimAnt's Win16 resources and
    `SIMANT.HLP`, Scooby-Doo's spoken lines and the pictures of its
    letters), how many there are and in which code page; each font's
    letters and room; what the two programs that run, `Scooby.exe` and
    `SIMANTW.EXE`, load and from where, for patches; and whether
    SimAnt's `LANGUAGE.DAT`, `FONT5` and `FONT6` are a way in for
    another language.
46. **T46, the launcher checklist**: done (2026-12-29). Content and
    translation items in `docs/launcher-integration.md`, each with its
    hook and its test, so a new engine can't come without them
    unnoticed; and a test that fails for an engine that names neither
    its support nor that it has none. Needs no game files, so it can go
    first. Done: [T46](#t46-the-launcher-checklist-2026-12-29).
47. **T47, The Mystery of the Mummy**: mods over its folders, with its
    release files, layout and choices, and a `content` step; an adapter
    for its numbered lines, keeping each line's place and its `&n`
    count; its messages, which are spoken as they show, as subtitles;
    `Courier8_14.tga` written with a pack's letters, and its five-line
    frame checked for a pack's longer lines. Done:
    [T47](#t47-the-mystery-of-the-mummy-2026-12-29).
48. **T48, The Crystal Key**: mods over `MEDIADB.DBB` as over And Then
    There Were None's archive; an adapter for the `.k` documents'
    strings, with their byte escapes, written back into the archive;
    its TrueType face, so the letters are there; saved games' names
    typed in the pack's code page. Done:
    [T48](#t48-the-crystal-key-2026-12-29).
49. **T49, Scooby-Doo! Jinx at the Sphinx**: mods on its drives, with
    the review of patches to its program and DLLs that the hosted games
    have (P6.7, T43); its spoken lines as subtitles drawn by Reluva, as
    Clue's butler's are (T16 to T18); the letters of its own bitmap
    fonts, where T45 finds words drawn with them. Done:
    [T49](#t49-scooby-doo-jinx-at-the-sphinx-2026-12-29).
50. **T50, SimAnt**: mods on its drive and patches to its program,
    which is Win16 (NE), not PE: T45 says what the patcher needs for
    it; its menus, dialogs and strings read and written as T30 does for
    PE resources, and its help file's text; its typed text in the
    pack's code page. Done: [T50](#t50-simant-2026-12-30).
51. **T51, acceptance with the real games**: each round seen on screen
    with the made-up packs in each script, with shots; each engine's
    `content`, `translation` and `translation-play` steps, and every
    game's steps rerun. Done:
    [T51](#t51-acceptance-with-the-real-games-2026-12-30).

Not in this phase: words in pictures and films, and new recordings of
spoken lines; right-to-left and two-byte scripts; Birth of the
Federation and New Worlds; Yahtzee's flaky `battle-computer`, whose
cause T44 found (it can come in any round that touches Yahtzee).

#### T51: acceptance with the real games (2026-12-30)

**The reruns.** Every engine's `content`, `translation` and
`translation-play` steps (52) were run with the build at the end of
T50. 51 matched their records at once. LEGO Island's `content` opened 1
of its files: the run was given the game's installed folder, not its
import, which the record was made from; with the import it matches.
SimAnt's two were run again after this round's patch (below), and
`translation-play`'s record written again with it.

Then the other 170 game-files steps. 128 matched; 12 weren't run: New
Worlds' eight and LEGO Island's `act2` and `act3`, whose files and
saves weren't here, and Elite Force's `expansion` and Yahtzee's
installer, whose files were but weren't named to the steps (T52). The
30 others:

- *Orient Express's and And Then There Were None's `import`*: the CD
  folders, whose names are in the record, were named otherwise in the
  run. Named as recorded, both match.
- *18 whose records main's work had left behind*: a build of main
  (`8ff2360a1`) gives each the same output byte for byte, so the
  records are as stale on main. LEGO Island's five (`island`,
  `turning`, `build`, `elevator`, `players`) differ only in the state
  hash, and `players`' quit by 120 instructions, every frame and save
  as recorded; Alpha Team's three (`start`, `mission-one`,
  `mission-one-1024`) in their instruction counts and some frames;
  Harbinger's `conversations` plays 832 menus where it played 903, as
  main's merge (`cf4cc184d`) draws the tool's picks from
  `random::below`, not `std::rand`, all 210 played and none stuck; and
  Midtown Madness 2's `viewer`, Orient Express's `files` and `scripts`,
  And Then There Were None's `scripts`, NFS III's `survey`, `formats`,
  `host` and `host_glide`, and Mysteries of the Sith's `movies` in their
  hashes alone. All 18 written again (`cd37db9d1`).
- *Jedi Knight's and Mysteries of the Sith's `release`, and Yahtzee's
  disc `import`*: this copy of each CD has its files and not its music
  (0 audio tracks; none of Yahtzee's `track02.wav` to `track07.wav`).
  Not checked; the records weren't changed.
- *And Then There Were None's `route-search`, `route` and `endings`*:
  the route on file isn't the record's, as T44 found; left for the
  owner, as T44 did.
- *NFS II SE's `survey`*: as main gives, but this copy has 1808 files
  where the record counts 1809. Not written again.
- *NFS II SE's `host`, `host_glide` and `drive`*: this branch's. Their
  records are of 2026-11-27, before `91f93e663` made a program's
  deletes and moves in its writable folder work as Windows does. The
  game deletes `fedata\pc\config\config.dat` and
  `gamedata\tmptrk\temp.mus` before writing them again; the deletes
  used to fail and now succeed, which a bisect of the branch over the
  `drive` step confirms. The files left are the same, but the runs
  differ from there: two fewer `GetLastError` calls, another end state,
  and the road driver's laps at 99502 and 152939 ms where they were at
  98330 and 150299, still third of nine. Why that makes the laps slower
  isn't traced. All three written again.

**On screen with the made-up packs.** For each of this phase's four
games, the made-up Central European, Cyrillic and Greek packs:

- *Scooby-Doo! Jinx at the Sphinx*: the subtitles at 83 and 113
  seconds into the game, each line drawn whole in the pack's letters.
- *The Mystery of the Mummy*: the first two messages of level 1. In
  Greek and Cyrillic with DejaVu Sans Mono as the pack's `font.ttf`,
  every letter drawn. In Central European without one, the letters
  built of parts drawn, but `ł` showed as `³` and `đ` as `ð`: a byte
  with no letter kept the release's Latin-1 cell. It now gets the
  release's box, as the check says (279 it can't draw), and the shot
  again shows the box. The check also tells messages 13, 24 and 52
  past the five-line frame in the made-up packs, which are longer than
  the English.
- *SimAnt*: the tutorial in the four packs (T50), and typed names in
  Save As (below).
- *The Crystal Key*: T48's shots covered each script.

**SimAnt's typed names.** T50 had typed `zéq` into Save As and seen
`Z_Q.ANT` saved. Typed in Cyrillic and Greek, `ж` saved `Z_Q.ANT` but
`λ` saved `ZλQ.ANT`. The program's loop at `3:9b1a` makes each byte
the C runtime's table doesn't call a letter or a digit a `_`, but
sign-extends the byte first (`cbw`, `3:9b1c`), so a byte past `0x7F`
reads the program's data before the table. With a pack, the program is
written with a `nop` for the `cbw`, and every such byte is a `_`. The
`translation-play` step now types `λ` with a Greek pack and expects
`Z_Q.ANT` ([translation.md](../engines/simant/systems/translation.md)).

#### T50: SimAnt (2026-12-30)

- **Mods:** `SIMANTW.EXE`, a 16-bit Windows program, reads its files
  from its folder, which reads the profile's layers over the game's
  copy. A mod's patches to it are addressed by segment and offset, kept
  inside their segment, and applied as it loads once the player has
  agreed. Its release files, layout and choices come with it, with a
  `content` step ([content.md](../engines/simant/systems/content.md)).
- **Text:** the `SHARED` database's lists, texts and menus, read and
  written as the program reads them, a packed record packed again as
  literals; the program's 49 words in its data segment, written in
  place in the English's bytes; its two dialogs, Windows 3 templates,
  written at the file's end with their resource entry moved; and its
  help's words, as the other games' helps. That is 2,409 lines.
- **Letters:** every word is in the pack's code page. The game's four
  Mac fonts are written with the pack's letters to `0xFF`, each a
  letter of their own, built, or made from `font.ttf`, else a copy of
  the missing glyph, since the program draws a missing glyph past 255
  wrongly. What Windows draws is drawn in Reluva's font past ASCII, with
  letters from `font.ttf`. The check tells the letters that can't be
  drawn for each.
- **Typed:** the file dialogs' name is typed in the pack's code page,
  but the program asks for a file with `_` for a letter past ASCII
  (traced in [T51](#t51-acceptance-with-the-real-games-2026-12-30)).
- **Checked:** unit tests; the `translation` step exports a pack,
  checks it and the English; the `translation-play` step plays the
  tutorial and saves with a made-up pack and with the English, whose
  shots are the game's, and types `zéq` into Save As; made-up packs in
  Latin, Central European, Cyrillic and Greek letters seen by hand
  ([translation.md](../engines/simant/systems/translation.md)). Not
  covered: "Click here to continue" and the window titles in the
  `WINGANT` and `MWINNT` window records, whose layout isn't known, and
  words in pictures.

#### T49: Scooby-Doo! Jinx at the Sphinx (2026-12-29)

- **Mods:** `Scooby.exe` finds its files through its two drives: C:
  reads the profile's layers over the game's folder, and D: their `cd`
  folders over the CD's. `driveLayers`, which did this for Ultimate
  Yahtzee's disc, is now shared. A mod's patches to `Scooby.exe`, the
  only code the game loads of its own, are applied as it loads once the
  player has agreed. Its 13 release files, layout and choices come with
  it, with a `content` step
  ([content.md](../engines/scoobydoo/games/jinx/systems/content.md)).
- **Subtitles:** the game shows no words for what it says, and its files
  hold no text but in pictures, so a pack translates it as subtitles
  drawn by Reluva. There is a place for each of the 1,614 sounds with
  lips, keyed by its file and name, with no English, since the words
  aren't on file. The program's one call that starts a sound
  (`0x41b320`) is hooked, so a line shows as its sound starts, for the
  sound's length. The films' speech, the other 198 sounds and a line
  cut short by a click are not covered.
- **Letters:** the game's bitmap fonts draw only a player's name on the
  Sign In screen, of a to z, 0 to 9 and spaces. No words of the game
  are drawn with them, so a pack has none to change; the check says the
  name can't take a pack's other letters.
- **Checked:** unit tests; the `translation` and `translation-play`
  steps with the English CD, the second seeing a made-up pack's lines
  come and go on the difficulty screen and at the dig site, drawn in
  its shots
  ([translation.md](../engines/scoobydoo/games/jinx/systems/translation.md)).

#### T48: The Crystal Key (2026-12-29)

- **Mods:** the runtime finds every file through the profile's layers,
  and reads a document loose in a layer's `Content` in place of
  `MEDIADB.DBB`'s, which holds them all in the release. Its 1,068
  release files, layout and choices come with it, with a `content` step
  ([content.md](../engines/ishell/games/crystalkey/systems/content.md)).
- **Text:** what the fields show: their `Text`, and the `Value` a
  `cFieldTextCommand` writes into one, which T45 missed. That is 9 texts,
  each keyed by its English, as a file of Reluva's own. `<Empty>`, the
  free slots' text, is left out, as the restore page's script and the
  saved games' table compare with it.
- **Written back:** each document that shows a translated text is
  written loose, with the string replaced in its place and the rest
  kept byte for byte. The text is in the pack's code page, with the
  documents' own `\$XX` escapes for each byte past ASCII. The archive
  itself is left as it is.
- **Letters:** the fields' bytes are drawn as the code page's letters in
  Liberation Sans and Serif, which have all four code pages' letters.
  A letter they lack is built of parts, or taken from the pack's
  `font.ttf`.
- **Typed:** the save page's name is typed in the pack's code page, and
  the launcher lists saved games' names in it.
- **The check:** each text is measured in the field it is shown in,
  wrapped as the field wraps.
- **Checked:** unit tests, with 11 of 12 hand mutants killed (the twelfth,
  a letter built of parts, is equivalent: the built-in faces have every
  letter of the four code pages); the
  `translation` and `translation-play` steps with the English 1.1
  release, the whole game played with a made-up pack; made-up Cyrillic,
  Central European and Greek packs checked
  ([translation.md](../engines/ishell/games/crystalkey/systems/translation.md)).

#### T47: The Mystery of the Mummy (2026-12-29)

- **Mods:** the game finds every file through a layered folder
  (`Folder`), so a mod's file of any name, a level's included, is read
  in place of the release's. Its 1,406 release files, layout and
  choices come with it, with a `content` step
  ([content.md](../engines/phoenixvr/games/shmummy/systems/content.md)).
- **Text:** `items.txt`, `winmsgs.txt` and the five levels' `msgs.txt`
  by the game's own numbers (363 lines), and the program's 13 tips as a
  file of Reluva's own. Each line keeps its place, its end and a
  message's `&n` times. An `&` in a message is shown as `+`, and a line
  the game would take for a comment starts with a space.
- **Subtitles:** the game shows a message in its frame as its voice
  plays, so the translated message is the subtitle. Reluva draws none
  of its own over it, and the engine doesn't name subtitles in its
  support.
- **The font:** `Courier8_14.tga`'s cells from 0x80 to 0xFF are written
  with the pack's code page's letters: its own, those built of parts,
  or those made from `font.ttf`. Its 0x7F to 0x9F box is not taken for
  a letter.
- **The check:** the frame holds five lines from (24, 42), the box seven
  and a thing's label four, measured as the game wraps. The English has
  two messages of six lines, which the check names.
- **Checked:** unit tests, with 12 hand mutants all killed; the
  `translation` and `translation-play` steps with the English CD's game
  folder, the whole game played with a made-up pack; shots of made-up
  Cyrillic and Central European packs in the frame
  ([translation.md](../engines/phoenixvr/games/shmummy/systems/translation.md)).

#### T46: the launcher checklist (2026-12-29)

- **The hook:** `MetaEngine::contentNotYet()`, why an engine takes no
  mods or translations yet. The Mods window adds it to the line it shows
  for a game whose engine loads no mods.
- **The test:** *every engine says* (`engines.unit.content`) fails an
  engine whose `contentSupport` names nothing and that gives no reason,
  and one that names some and gives a reason. With The Crystal Key's
  reason taken out, it fails naming `ishell`.
- **The reasons given:** the four new engines', that their mods and
  translations are planned and not yet built; Birth of the Federation's
  and New Worlds', that they don't start a game yet, so what they read
  hasn't been audited (P7.8); the testbed's, that it plays no game of
  its own.
- **The checklist:** *Mods and translations*, under *Offer or explain*,
  with a section naming each hook and game-files step, and the
  acceptance checks a flag waits for.

When a round of this phase gives an engine support, it removes the
engine's reason, or the test fails.

#### T45: the audit (2026-12-29)

Measured with each game's files and the current build. Every count was
measured again, with their own scripts, by a second reader, who
confirmed 20 of 21 claims and corrected one: The Crystal Key's shown
strings, below. All 31 game-data steps pass: Mummy's 6, The Crystal
Key's 4, Scooby-Doo's 11 and SimAnt's 10.

**The Mystery of the Mummy** (the install: 1,365 files, 620 MB)

- **Words:** 352 entries, about 2,536 words. `items.txt` has 92,
  `tips.txt` 2 and `winmsgs.txt` 3, and `data/EN/msgs.txt` is empty.
  The levels' `msgs.txt` hold 45, 60, 47, 66 and 37, so 255 messages.
  36 lines end in `&n`, 18 in level 3 and 18 in level 4. The only bytes
  past ASCII are four 0xA0 (no-break spaces) in levels 3 and 4.
- **Voices:** 250 `voice/<n>.wav` files for the 255 messages.
- **Fonts:** `Courier8_14.tga` and `Courier9_17.tga` have cells from `!`
  to 255. In both, 0x7F to 0x9F are one placeholder box, 0xA0 is blank
  and 0xA1 to 0xFF are Latin-1. Windows-1252's own letters are missing:
  the euro sign, Œ, Š, Ž and the curly quotes.
- **The frame:** 34 cells of 8 pixels across (327, less 24 on each
  side), five lines of text. Wrapped as [messages.md](../engines/phoenixvr/games/shmummy/systems/messages.md) says, 2 messages
  need a sixth line: level 1's line 13 and level 2's line 73.
- **The program:** `game.exe` imports only system DLLs (DDRAW, DSOUND,
  GDI32, GLU32, KERNEL32, MSVCRT, OPENGL32, SHELL32, USER32, WINMM).
- **Pictures of words:** `data/EN/Sprites/Letters` holds 35 pictures of
  documents. Words in pictures are outside the phase.

**The Crystal Key** (imported from the install and both discs)

- **Words:** of the 13,696 quoted strings in the 68 documents, almost
  all are names of cookies, tokens and elements, or URLs. What is shown:
  - the `Text` property's 78 strings, 18 different, 64 words;
  - 13 values that `cFieldTextCommand` puts into the CD prompt's field
    as the game runs, which bring 2 more strings.

  That makes 20 different strings in all. None has an escape or a byte
  past ASCII. Every field's `FontName` is Helvetica, which Windows
  draws as Arial.
- **Other text:** `Content/Media`'s 12 `.txt` files are movement and
  hotspot tables. The `Text` strings in `Scripts/*.k` are labels for the
  authoring tool.
- **Saved names:** they are typed into the save page's field and kept as
  `tDesc` in `gmsv.tab`. Reluva's controls now drop typed bytes from
  0x7F up (`src/engines/ishell/controls.cpp`).

**Scooby-Doo! Jinx at the Sphinx** (an import of the disc: 13 files, 494 MB)

- **Words:** no written text. `Mummy.mms` has no sentences and names no
  code page. `Scooby.exe`'s one string table holds a single sentence a
  player sees: the warning that it needs more than 256 colours.
- **Speech:** 1,614 of the 1,812 sounds have lips (flags 69 or 77),
  about 1.55 hours in all. Nothing on file gives their words, so a pack's
  subtitles have to be written by a person from the sounds.
- **Letters:** two sets in `cd/Mummy.MMP`, `SignInScrollFont` and
  `SignInScrollFontHL`. Each has 37 pictures: a to z, 0 to 9 and space.
- **The program:** `Scooby.exe` imports WINMM, KERNEL32, USER32, GDI32
  and MSVFW32. It loads only system DLLs by name, so a patch has only
  `Scooby.exe` to change.
- **Files:** saves are `<name>.sav` in My Documents. `Scooby.ini`, which
  the release doesn't come with, is read from beside the program.

**SimAnt** (version 1.34: 19 files and `SOUND`)

- **Resources:** `SIMANTW.EXE` (NE, Windows 3.0) holds 8 cursors, 11
  icons and their groups, 2 dialogs and 1 accelerator table. It has no
  menu or string table resources. Its own messages are in data
  segments 8 and 10, about 240 strings. The game's lines are in the
  database `SHARED` (`.DAT` and `.NDX`).
- **The database:** `.NDX` records are 8 bytes: a 16-bit id, two type
  bytes and a 32-bit offset. Many `.DAT` records are packed, a flag byte
  every few bytes, so their text and code page can't be read until the
  packing is decoded.
- **`LANGUAGE.DAT`, a way in:** if `language.dat` opens (`_lopen`,
  2:04e3), the program opens the database `language` (7:81ac) before
  `shared` (2:0504). A lookup (7:823e) asks each open database in turn
  and stops at the first that has the entry. So a `LANGUAGE.DAT` and
  `.NDX` give their entries in place of `SHARED`'s. Writing one needs
  the packing decoded. `FONT5` and `FONT6` are named after `font1` to
  `font4`. The English release has none of the three.
- **Fonts:** `FONT1` to `FONT4` are Mac `FONT` records, 10, 10, 15 and
  11 pixels high. Their upper half is in Mac Roman order (0x80 is Ä).
  `FONTRES.FON` holds Gaia8x8 and Gaia8x14, characters 32 to 255, whose
  upper half is Latin-1.
- **Help:** `SIMANT.HLP` has 344 topics, 1,580 lines for a pack's
  `help.tsv`, and about 14,700 words, read with Reluva's WinHelp reader.
- **Patches:** a patch's edits are flat addresses, mapped into a PE
  module by its base. An NE program's code is in segments, given
  selectors as it loads, so SimAnt's patches need a segment and an
  offset.

**Found along the way:** T46's test failed CI's *new engine from the
template* job. The template's engine gave neither support nor a reason,
so the template now gives a reason.

### The ninth phase: the owner's files

Planned 2026-12-30, after the eighth phase was accepted, as the owner
chose; T52 to T58 done and accepted 2026-12-31. What was waiting for
files, and what T51 left for the owner, now that the owner's folder
holds every supported game's files, the
Jedi Knight and Mysteries of the Sith CDs as images with their music,
and the saves LEGO Island's tests use. Each game's records change
only where the run says what the game does, and the cause of each
change is recorded, as T44 and T51 did.

52. **T52, audit**: done (2026-12-30). The folder's copies measured with the current
    build against what the steps read, and checked again by a second
    reader: the CD images' tracks (Jedi Knight's two, Mysteries of the
    Sith's, The Crystal Key's two) and Elite Force's `VEF.iso`, its
    Expansion Pack, the saves in LEGO Island's `Act2.zip` and
    `Act3.zip`, Ultimate Yahtzee's setup archives and music, NFS II
    SE's files against its survey's 1809, and And Then There Were
    None's route on file against its record. And for Birth of the
    Federation and New Worlds, as T45 did for the four engines: the
    files each release installs, for its `officialFiles` and the
    layout a mod's files go in; where each reads its words, how many,
    in which code page; each font's letters and room. Done:
    [T52](#t52-the-audit-2026-12-30).
53. **T53, the steps that waited for files**: the game-files settings
    name every copy T52 used, so each rerun has them; LEGO Island's
    `act2` and `act3` from the saves, checked against main's build;
    Jedi Knight's and Mysteries of the Sith's `release` with the music
    their images hold; NFS II SE's `survey`, whose record is a whole
    Windows install's. Each passes, or its record is written again with
    the cause. Done: [T53](#t53-the-steps-that-waited-2026-12-30).
54. **T54, And Then There Were None's route**: `route-search` run to
    its end with no time limit, and `route` and `endings` written from
    the route it finds, or what keeps the route on file from the
    record's found and recorded. Done:
    [T54](#t54-and-then-there-were-nones-route-2026-12-30).
55. **T55, Yahtzee's `battle-computer`**: the check tells the
    computer's own notices from the one it closes by their text, as it
    knows the computer's scoring prompt (the cause T44 found); the
    step run twenty times without a failure. Done:
    [T55](#t55-yahtzees-battle-computer-2026-12-31).
56. **T56, Birth of the Federation**: mods over its files, with its
    release files, layout and choices, and a `content` step; an adapter
    for its words where T52 finds them; its fonts' letters; both by
    the launcher checklist (T46). Only what the engine plays now: the
    main menu, its screens and the start of a new game. Done:
    [T56](#t56-birth-of-the-federation-2026-12-31).
57. **T57, New Worlds**: the same for New Worlds: mods, release files,
    layout, choices and a `content` step; its words and fonts' letters
    in the campaign and tutorials the engine plays. Done:
    [T57](#t57-new-worlds-2026-12-31).
58. **T58, acceptance with the real games**: each round seen on screen
    with the made-up packs in each script, with shots; each engine's
    `content`, `translation` and `translation-play` steps, and every
    game's steps rerun. Done:
    [T58](#t58-acceptance-with-the-real-games-2026-12-31).

Not in this phase: two machines and macOS, which wait for the owner's
hardware; words in pictures and films, and new recordings of spoken
lines; right-to-left and two-byte scripts; the parts of games the
engines don't play yet, such as Birth of the Federation past a new
game's start and New Worlds' multiplayer.

#### T52: the audit (2026-12-30)

Measured with the owner's folder and the current build. The surveys of
Birth of the Federation and New Worlds were measured again by a second
reader with scripts of its own, who confirmed 18 of 20 claims and
corrected two, below.

**The steps that waited for files**

- *Elite Force's `expansion`*: its files were here all along, in the
  Expansion Pack's install and in an import that keeps it in
  `expansion/`; T51 named only the 1.2 install to the steps. Against
  each, `release` and `expansion` pass as recorded
  (`1.2-expansion-pack-expansion-code-only` and `1.2-expansion-pack`).
- *Yahtzee's installer*: the disc's `SETUP` folder holds the six
  archives the step reads; named to it (`RELUVA_YAHTZEE_SETUP`), it
  passes.
- *LEGO Island's `act2` and `act3`*: `Act2.zip` and `Act3.zip` hold
  `G0.GS`, `History.gsi` and `Players.gsi`, the same files the records
  were made from (their hashes in the records). Both acts run to the
  frame the step stops at, every frame, save and instruction count as
  recorded; only the state hash differs, as in LEGO Island's five steps
  T51 found main's build gives the same.
- *New Worlds' eight*: all pass as recorded with the folder's install.
- *The CDs' music*: `reluva-tool cue-rip` reads Jedi Knight's images'
  7 and 11 audio tracks and Mysteries of the Sith's 13, the counts
  their `release` records hold. The Crystal Key's two images and Elite
  Force's `VEF.iso` hold only data. Ultimate Yahtzee's image, added to
  the folder after the audit, holds its six music tracks (2 to 7): its
  disc steps, `import` and the French and German matches, pass as
  recorded.
- *NFS II SE's `survey`*: the folder's install holds the same 871 files
  as this copy and two more, `patch.7z.001` and `.002`, an archive of a
  patch rather than the game's files. The record's 1809 is a whole
  Windows install's, with the `patch.exe` that the CD's setup copies
  from `UTILITY\patch.bin` (`4ff6933a3`); neither copy has it, so both
  give 1808.
- *And Then There Were None's route*: the record keeps the route's hash
  and "all passed". The route the steps read is from a search of
  2026-12-24, an older build's. A search with the current build was
  started with no time limit, for T54.

**Birth of the Federation** (English retail: the install's 49 files,
155 MB; the disc's 446, 603 MB)

- **Files:** 47 of the install's files are the release's byte for byte
  (35 from `data1.cab`, 12 from the disc); `Stbof.ini` and `Uninst.isu`
  are written by the installer. The 12 empty files, saves among them,
  are the cab's own. `Stbof.ini` has no `Version`, so the main menu
  shows none.
- **Where a mod's files go:** `stbof.res` is a zip of 6,013 members, the
  game's pictures, fonts, layouts and tables; the engine reads them by
  name, and finds only whole files in the folders (`GameFiles::find`).
  A mod's member needs the engine to look for it before the archive.
- **Words:** `lexicon.dic`'s 1,460 entries (about 10,900 words) and the
  22 `.tdb` tables' 3,394 strings (about 47,500) are most of them; the
  descriptions, names and credits bring about 85,000 words in all. The
  English has no byte past 0x7F; the German release's text is
  Windows-1252 (0x91 and 0x92 among its bytes). The screens Reluva
  plays show 47 lexicon entries (the second reader's count: one of the
  43 named numbers is used by no screen, with 270 to 274).
- **Fonts:** 21 `.fnt` files, each 120 glyphs in a fixed order: ASCII
  and 26 others (`äâàêèéïîöôüñÇçÄÖÜß®©™…—¿¡–`). They lack 56 of
  Windows-1252's 74 letters past ASCII, and every Cyrillic and Greek
  one; the 28-point sets of four races have no lower case.
- **The program:** `Trek.icd` is encrypted behind SafeDisc's loader and
  Reluva runs none of it, so code patches don't apply.

**New Worlds** (the install's 658 files, 281 MB; the disc's 33, 696 MB)

- **Files:** the engine reads the 24 `.cat` archives in the folder's
  root, `STNW.exe` (as data: its dialogs, 36 pictures and text),
  `kapla.rse`, `level.dat`, the sounds by name and the disc's movies.
  It finds the archives' members by name and by number (the archive's
  number in the top byte), so a mod's member needs an overlay in the
  archive reader that keeps both; sounds and movies are loose files.
- **Words:** 47 string tables (UTF-16) hold 909 strings, about 8,300
  words (the second reader's count: a second copy of `frend.stb` in
  `glblgui.cat` had been counted too). Past ASCII only é once and the
  curly quotes seven times. The tables the engine shows hold 850
  strings, about 7,800 words; the mission lists' 32 entries are in
  `kapla.rse`. Reluva's own lines in its mission scripts, 559
  different, are its English, in the repository.
- **Voices:** the three races' 372 briefing clips, about 1.76 hours;
  their words are very likely the tables' pages (inferred: the program's
  records pair a clip with a string).
- **Fonts:** 12 `.fif` fonts; the engine draws with three. `fe8pt` and
  `fe5pt` have Latin-1 but for 127 to 160, lacking 9 of Windows-1252's
  letters and all but one Cyrillic and Greek; `fepnttle` has ASCII
  only, no `@`.
- **The program:** Reluva runs none of `STNW.exe`'s code.

Corrected here: New Worlds' reason for taking no mods said it starts no
game; it now gives T52's (the archives' members found by number). Its
`gamedata.cmake` no longer says it has no records.

#### T53: the steps that waited (2026-12-30)

With the copies T52 named, each step that had waited for files was run.

- *Elite Force's `expansion`, Yahtzee's installer and disc steps, New
  Worlds' eight*: pass as recorded (T52).
- *LEGO Island's `act2` and `act3`*: a build of main (`8ff2360a1`) gives
  the same output byte for byte, so the records are as stale on main,
  as T51 found for LEGO Island's other five. Every frame, instruction
  count and save is as recorded; only the state hash, and so the
  summary's, differs. Both written again.
- *Jedi Knight's `release`*: passes with each CD's image beside its
  files (7 and 11 music tracks).
- *Mysteries of the Sith's `release`*: its CD's 13 tracks as recorded.
  The CD 2 it finds is Jedi Knight's, which the game asks for once; the
  record was made when that copy had only its files, so its music was
  0 tracks. With Jedi Knight's image it is that disc's 11, and the
  record is written again so.
- *NFS II SE's `survey`*: the folder's `patch.7z` holds the `patch.exe`
  (455,680 bytes) the CD's setup copies into a whole install. With it
  in the install, the survey gives the record's 1809 files and its
  hash: the record is a whole install's, as `4ff6933a3` said, and is
  unchanged.

#### T54: And Then There Were None's route (2026-12-30)

The search was run on from where T52's stopped, the start of act 10B
after 1950 actions, and three faults in it were found and fixed
(`awe game-run -solve`; [acts.md](../engines/awe/games/motoe/systems/acts.md)).

- *A dead end climbed to again*: at a dead end it kept the last state
  tried, not the root's story, so from the root before it climbed to
  the same root, nine times over. It now keeps the root's.
- *A run going on from a root it couldn't leave*: the way kept for the
  next run was the deepest root, which has no roots before it to go
  back to. It is now kept only at an act's start.
- *The ending skipped, and never reached*: the projector's script reads
  the screen's tag in code, not in a condition, so the projector tried
  with the screen up was remembered as changing nothing, and skipped
  with it down. The machines now tell the watcher the tags they read.
  And the screen let down takes a story tag away: that state scored
  lower and had nothing new to its scene, so it waited behind all the
  rest. For a game with its own inventory, a tag taken away is no step
  back and a story new to its scene is new there.

With these the search reached the credits from act 10B's start in
under ten minutes: 2009 actions, kept as the build's route (the
step's way: each run goes on from the act the last stopped in, and
the acts before 10B are those T52's run found). `route` passes all
four ways, `endings` reaches the credits with each coda (2009 and
2010 actions), and `route-search`, `route`, `endings` and
`translation-play` (1386 lines said, all the pack's) are written
again. The records had followed different routes before: the first
three a route of 2162 actions, `translation-play` the 2103 of the
route on file, each from another build's search. The rest of the
game's steps pass as recorded. The machine was restarted during the
search; the way to act 10B's start, kept in scratch, was what the
search went on from.

#### T55: Yahtzee's `battle-computer` (2026-12-31)

T44 found the failing runs left with the human's notice "Player One must
now choose a scoring option (using green dice)" open. The failure
frames say more: the notice comes in Mr. Dumb's turn, once his red dice
are rolled, so it was never seen by the green turn's own attempts. The
human's click on Chance had come before the game took the roll, and was
lost; the game asks for it again then.

- *Whose notice it is*: the check now reads a notice's words, drawn in
  the dialog font and held up to the screen, as it read the hand-off's
  (`textIn`, from `turnNotice`). A label's drawing need not end in a
  blank column (this one ends in ")"), so the width compared is its
  ink's.
- *The answer*: in the hand-off, the human's notice is closed and Chance
  clicked again; the computer's own notices are left to it, as before.
  Answered so, Mr. Dumb scores his red dice at once, without the
  scoring prompt the check waited for, and hands back ("Player One is
  up"), which then ends the check the same as the prompt does. Its
  output, and so its record, is the same either way.

The step passed 20 runs of 20 through ctest, and 12 of 12 run alone,
7 of those by the lost click. Every Yahtzee game step passes as
recorded.

#### T56: Birth of the Federation (2026-12-31)

Measured with an import of the English retail release (the install, the
CD's `music.snd` and its `ENGLISH` folder's movies and narration) and the
current build. Its four game-files steps pass as recorded
([TESTING.md](../engines/botf/TESTING.md)).

- *Mods* ([content.md](../engines/botf/systems/content.md)): a mod's
  files are found before the game's, and a file loose at a mod's top is
  read in place of `stbof.res`'s member of its name (`StbofArchive`).
  The release's 59 files are signed; its saved games, `Stbof.ini` and
  `Uninst.isu` are the player's own. The content check passes: the
  same 76 files with an empty profile as with none, a test mod's
  `mnbkgrnd.tga` opened by the main menu, a rival's `sfx.snd` taken
  from the release.
- *A choice can't name a member of `stbof.res`*: the content system's
  choices are made against the release's files, and `stbof.res` is one
  file to it. The first content check chose against `mcquit1.tga`, and
  failed so; between two mods' loose members, the profile's order
  decides. The check's rival is `sfx.snd`.
- *Words* ([translation.md](../engines/botf/systems/translation.md)):
  `lexicon.dic`'s 1,460 entries in `lexicon.tsv`, by number, written
  back into a copy of the file in the pack's code page. The `.tdb`
  tables are left out: no screen Reluva plays shows them. The main
  menu's and the screens' buttons are pictures of words.
- *Letters*: each font, as it is loaded, gets the pack's letters it
  lacks, built of its own or made from the pack's `font.ttf`, in cells
  below its sheet. The check holds a line against every font the
  screens draw with, and Options' title, the one line in `human28.fnt`
  (which has no small letters), against that alone. A space has no
  glyph in these fonts, and is given a blank one for the check.
- *Drawn*: `reluva-tool botf screens` draws each screen Reluva plays as
  it opens. With a made-up pack every line, Options, game setup and
  empire selection are drawn otherwise. The other four draw no lexicon
  line on a fresh install. With the English as its own translation,
  all seven are the game's.
- *By hand*: the made-up Cyrillic pack, with DejaVu Sans as its
  `font.ttf`, checks with nothing to report, and Options draws it in
  Cyrillic. Without a `font.ttf` its letters can't be built. The Latin
  made-up pack's letters past Windows-1252 can't be written in its code
  page, and its `Å` can't be built, as no glyph has a ring to lend; the
  check names each line.
- *Not done*: lines aren't measured against their boxes (a made-up
  setting runs into its arrows on Options); no game is saved, so a
  typed description isn't written.

#### T57: New Worlds (2026-12-31)

Measured with the English retail install, the CD's six movies in its
`MOVIES` folder, and the current build. Its 11 game-files steps pass as
recorded ([TESTING.md](../engines/newworlds/TESTING.md)).

- *Mods* ([content.md](../engines/newworlds/systems/content.md)): a mod's
  files are found before the game's, a layer's `.cat` archives are
  opened with the game's, and a file at a member's name is read in place
  of the member, by name and by number (`CatArchive::setFiles`). The
  release's 661 files are signed; `game.ini`, `Uninst.isu` and
  `SHRINKER.ERR` are the player's own. The content check passes: the
  same 658 files with an empty profile as with none, a test mod's
  `fnt/fe8pt.fif` opened by the front end, a rival's `level.dat` taken
  from the release.
- *Words* ([translation.md](../engines/newworlds/systems/translation.md)):
  1,510 lines in three tables: the 44 mission string tables' 858
  strings, by id, written back as UTF-16; the 50 titles of `level.dat`
  and `kapla.rse`, written into copies of the lists; and the 602 lines
  of Reluva's own mission scripts, the messages and their senders. The
  game's text is UTF-16, so any pack's letters go in as they are. The
  panels' labels and `STNW.exe`'s words stay English; the briefings'
  voices have their pages on screen, so no subtitles.
- *Letters*: each font, as it is loaded, gets the pack's letters it
  lacks, built of its own or made from the pack's `font.ttf`, in rows
  below its image. `fe5pt`'s cells hold 1 where nothing is drawn: with
  0 taken as their clear, the letters made for it came out with no ink.
  Its clear is now its cells' commonest value.
- *Made-up lines*: a briefing page's `~HEADING~` is read only where it
  opens its string, so New Worlds' made-up lines open with no bracket;
  with one, F1's pages weren't drawn.
- *Drawn*: `game-run` over C4 and F1. With the English as its own
  translation, every point is the game's. With a made-up pack, C4's
  message and F1's briefing pages are drawn made up. By hand,
  `briefing-shots -p` with the made-up Cyrillic pack and DejaVu Sans as
  its `font.ttf` draws F1's pages in Cyrillic, and the check finds
  nothing to report. The Latin made-up pack's 1,358 lines with Latin
  Extended-A letters can't be built of the fonts' own, as no glyph has
  a breve or a stroke to lend.
- *Not done*: lines aren't measured against where they're drawn; the
  made-up padding runs past a page's edge, having no spaces to wrap at.
  Nothing Reluva plays takes typed text.

#### T58: acceptance with the real games (2026-12-31)

**The reruns.** All 229 game-files steps were run with the build at
the end of T57, two at a time, while `clang-tidy` ran on the same four
cores. 225 matched their records. Elite Force's `expansion` waited for
its own folders (below). The three others:

- *NFS II SE's `content`*: the install held 872 files where the record
  has 871. T53 put the owner's `patch.exe` into it, which made `survey`
  match its whole-install record; `content` wasn't run again then. Its
  count of the game's files went from 2,413 to 2,414, still 0
  problems. Written again.
- *Jedi Knight's `wide1610` and Mysteries of the Sith's `widesw`*: each
  runs for 45 seconds of wall clock, and under that load opened 3 and
  4 files fewer before it stopped. Run alone, all four widescreen steps
  of both games match; not written again.

The 58 `content`, `translation` and `translation-play` steps among them
matched but for NFS II SE's `content`. Birth of the Federation's and
New Worlds' 15 steps were run again with this round's fix: all match.

Elite Force's 14 steps, with the Expansion Pack's install and then
with the import that keeps it in `expansion/`, as T52 named them:

- `translation-play` with each: its records were made in T19
  (`bf732235d`), before `3ae65f337` changed the made-up packs and wrote
  the 1.2 record again; these two weren't run then. The new ones have the 1.2 record's
  made-up Holomatch and single-player hashes, and every English hash
  as before. Written again.
- `content` with the import had no record. Its run: 0 problems, the
  test mod's patch taken, the same files in safe mode. Kept.

**On screen with the made-up packs.** For this phase's two games, the
made-up Latin, Central European, Cyrillic and Greek packs, the Latin
and Central European ones with DejaVu Sans as their `font.ttf`:

- *Birth of the Federation*: the Options screen. Central European,
  Cyrillic and Greek are drawn whole. Latin draws `?` for the letters
  past Windows-1252, which the game's text can't hold (T56); in
  Options' title, set in `human28`, they're gaps. The buttons are
  pictures of their words.
- *New Worlds*: F1's primary objective (briefing page 9) and C4's
  message. Every pack is drawn, but the letters made for `fe5pt` came
  out small and squeezed: Latin `ğ` a solid block, the Greek small
  letters blots. `fe5pt` draws its small letters as its capitals
  ("Test HHxx" draws `TEST HHXX`), and a letter made small had five
  rows. Its made small letters are now made as their capitals
  ([translation.md](../engines/newworlds/systems/translation.md)), and
  the shots show `Ğ`, `Ł` and the Greek and Cyrillic capitals. `fe8pt`,
  the front end's, has small letters of its own and keeps them.

**Font sheets.** `translation-fonts` said "no bitmap fonts known" for
both games; it now draws their fonts with the made letters: New
Worlds' `fe5pt` and `fe8pt`, and Birth of the Federation's fonts the
played screens' widgets use (`human15`, `human20`, `human28`).

**The checks**, with the made-up packs (problems):

| Pack | Birth of the Federation | New Worlds |
|---|---|---|
| Latin | 1,439; 1,431 with a `font.ttf`, the letters Windows-1252 can't hold | 1,358; 0 with a `font.ttf` |
| Central European | 1,186; 0 with a `font.ttf` | 1,403; 0 with a `font.ttf` |
| Cyrillic, Greek, each with a `font.ttf` | 0 | 0 |

*Not done*: the made-up padding still runs past a page's or a box's
edge in both games, as no line is measured against where it's drawn.

### The tenth phase: closing the gaps again

Planned 2026-12-31, after the ninth phase was accepted, as the owner
chose; T59 to T66 done and accepted 2027-01-01. What the earlier
phases left that needs no new hardware and no new scope. In
translations, lines held against where they're drawn in the games whose
checks don't yet, and the made-up packs' padding given places to wrap;
in the content system, the two items carried since Phase 6. Two machines and macOS still wait for the owner's hardware.
As in the earlier phases, a game's records change only where the run
says what the game does, with the cause recorded.

59. **T59, audit**: for every game, where its check holds a line
    against the room it's drawn in, and where it draws text the check
    doesn't hold: Birth of the Federation, New Worlds and Scooby-Doo
    have no `overlong` at all, and the others' may leave places out.
    What the made-up padding does in each game that wraps: where it
    runs past a page because it has no space to break at. And for the
    content system: what `dedupContentStores` was checked with (XFS
    and synthetic files, P6.5) against the real games' stores, and
    which real mods, installers or signed packages are to be had. A
    second reader checks every count. Done:
    [T59](#t59-the-audit-2026-12-31).
60. **T60, the made-up padding**: made-up lines padded with words
    rather than one run of letters, so a game that wraps a line wraps
    the made-up one as it would a translation's; each game's
    `translation-play` record written again with the cause. Where a
    check already measures a line, its count is held to the new
    padding. Done: [T60](#t60-the-made-up-padding-2026-12-31).
61. **T61, Birth of the Federation**: each line held against its
    widget's box in the screens Reluva plays, in the widget's font, as
    the game draws it (one line or wrapped, which T59 finds); the
    Options title against `human28`'s room. Done:
    [T61](#t61-birth-of-the-federations-boxes-2026-12-31).
62. **T62, New Worlds**: an objective or a message held against its
    row, and a briefing page's text, wrapped as the game wraps it,
    against the page's rows, in `fe5pt` and `fe8pt` as each is drawn.
    Done: [T62](#t62-new-worlds-rows-and-pages-2026-12-31); all of it
    is drawn in `fe5pt`.
63. **T63, the rest T59 finds**: the places in the other games' checks
    T59 finds unmeasured, Scooby-Doo's included, each where the room is
    known from the program or the game's own data; what can't be known
    is named in the game's page. Done:
    [T63](#t63-the-rest-of-the-places-2027-01-01).
64. **T64, shared identical files with the real stores**: `Share
    Identical Files` run on a disk that clones (XFS with `reflink=1`,
    and Btrfs), over the stores of the real games' imports and their
    profiles: what it shares, that each game plays as before with
    every content step's record, and that writing one file leaves its
    twin. Windows' ReFS stays not asked. Done:
    [T64](#t64-shared-identical-files-with-the-real-stores-2027-01-01).
65. **T65, a real mod**: a real mod's installer or signed package
    brought in through the content system end to end, for a game that
    has one to hand: from the owner's files, or one its author
    publishes for free. Its files found, kept as a mod, played under a
    profile with the game's content step. If none is to be had, T59
    says so and this round is left for the owner. Done:
    [T65](#t65-a-real-mod-2027-01-01), with two of Need for Speed III's
    cars.
66. **T66, acceptance with the real games**: every game's steps rerun,
    the check's counts for each made-up pack per game, and shots of the
    places T60 to T63 measure, with a line too long for its room
    reported by the check. Done:
    [T66](#t66-acceptance-with-the-real-games-2027-01-01).

Not in this phase: two machines and macOS, which wait for the owner's
hardware; words in pictures and films, new recordings of spoken
lines, and right-to-left and two-byte scripts, which the owner left
for later; the parts of games the engines don't play yet.

#### T59: the audit (2026-12-31)

Each game's adapter, layout code and game-files records were read by
three readers and checked, claim by claim, by a fourth. Everything
here is from the code unless it says otherwise. The second reader
corrected three details, which are given as corrected: Jedi Knight's
room is 254 bytes less what comes before the text on its line, less
one; MM2's network messages draw only four rows, so the rest is cut;
and the subtitle overlay keeps only the last two rows when several
lines show at once.

**What the counts mean.** A game's `translation` record checks the
pack the export made. Where the step doesn't fill each line with its
English first, nothing is applied and the count can only be 0. Orient
Express, And Then There Were None, Generations, Harbinger, Jedi
Knight, Mysteries of the Sith and Scooby-Doo don't fill it. So
Generations' 96 subtitles too long, given above, were a check by hand,
not the record's. Every `translation-play` record checks a made-up
pack.

**What each check measures**, and what it leaves out:

| Game | Measured | Not measured |
| --- | --- | --- |
| Orient Express | dialogue and films as rows wrapped in the dialogue font, against the most rows of any English line; exits in pixels, against the widest English exit | journal, items, interface (the placard among them) |
| And Then There Were None | dialogue, as Orient Express's | items, journal, interface |
| Clue | ticker in pixels against the larger of 558 and its English; notepad against the widest English line; dialog labels to 255 bytes, then wrapped width and, where the dialog doesn't scroll, rows; a label with no box to the first button across its row (T66) | How to Play, credits, Reluva's own lines |
| Generations | mission subtitles 630 pixels, bridge's `kWidth-8`, combat 110 letters, ending texts and credits 640 pixels | scans |
| Harbinger | labels to 24 bytes; menu and Reluva's lines in `SHORT.FNT` against 358 and 325 pixels; credits in `HAN.FNT` against 380 | the subtitles: `overlong` is given `text()` only |
| Jedi Knight, Mysteries of the Sith | bytes past the line the reader takes, `%` arguments, `"` | every width |
| The Fallen | a spoken line that begins with `[` | every length |
| Elite Force | printf conversions, `"`, 1,024 bytes a string, each file's reader's limit | every width, in each of its three fonts |
| Midtown Madness 2 | syntax only: tunes' and rewards' line ends, `\|` in a list, trailing commas, tabs in `reluva.txt`, help markup | every line from `mmlang.dll`, and every width |
| LEGO Alpha Team | syntax only: blank lines, `#`, `==`, carriage returns, `[` | every width |
| Ultimate Yahtzee | dialog labels in pixels of Reluva's dialog font, after the control is widened; menu items to 99 bytes; printf conversions | the 532 strings of the string tables, the combo boxes' lines |
| NFS III | the title font's 46 letters | every width, and the cars' table |
| NFS II SE | nothing: `overlong` returns when `fedata/text/text.eng` isn't there | everything |
| Birth of the Federation | no `overlong` | everything |
| New Worlds | no `overlong` | everything |
| Scooby-Doo | no `overlong`; its only words are spoken lines | the overlay wraps and pages; when several lines show at once it keeps the last two rows |
| The Mystery of the Mummy | rows taken in the game's own wrap: messages against the frame (5), questions (7), items (4); `&` in a message | the tips, one line as wide as its text |
| SimAnt | program words against the English's byte room, `%` codes, list strings to 255 bytes, the help's markup | every width the hosted program draws |
| The Crystal Key | rows wrapped in the field's width against its height | a single word wider than its field |

The tenth phase's plan named only three games with no `overlong`. NFS
II SE has one that does nothing, and Midtown Madness 2, Alpha Team,
Elite Force, Jedi Knight and Mysteries of the Sith measure no width.

**The made-up counts.**

- The Fallen's 1,948 is every spoken line. The made-up mark opens each
  with `[` (Unreal keeps the default marks; only Alpha Team and New
  Worlds have their own). So every made-up subtitle counts as a note,
  and the game's dialog code doesn't show it
  (`src/engines/unreal/vm/vm_dialog.cpp`). The made-up pack shows no
  subtitle at all in The Fallen. The `[` rule itself isn't traced to
  the original, as the game's UNCONFIRMED page says.
- Orient Express's 59 is as many as its exits (59 in the export of
  2026-12-31), so each exit label is probably too wide (inferred: the
  record gives no names).
- Clue 64 (2.0 and CD), 65 (UK) and 197 (2.2); Generations 87;
  Harbinger 161; Jedi Knight 7 and Mysteries of the Sith 1; Elite
  Force 11 (1.0 and 1.2) and 27 (Expansion). Why Clue 2.2 has so many
  more than 2.0 is not known.
- Every other game's made-up count is 0, because nothing in it is
  measured.

**Where a game wraps, and what the padding does.** `madeUpWith` puts
its run of `~` right after the line's last letter, with no space. So
in a game that wraps at spaces, the run stays with the last word.

- *Cut at the edge or by bytes*, so the run is cut: Generations'
  subtitles, Harbinger's labels.
- *Broken inside a word*, so the run is broken across rows and counted
  in full: the Mummy's `drawText`; Yahtzee's labels.
- *Wrapped at spaces and cut below the room*, so a long run can push
  the line's end out of sight: New Worlds' briefing pages (160 by 108),
  messages (232 by 46) and objectives (244 wide, rows 42 high); Birth
  of the Federation's empire description, its only wrapped text; MM2's
  network messages (38 letters, four rows).
- *Wrapped at spaces and never cut*, so a run that doesn't fit takes a
  row of its own and runs past the right edge: the shared subtitle
  overlay, which serves Scooby-Doo; Clue's How to Play and credits;
  MM2's unlock message (44 letters).
- *Wrapped at spaces and clipped to the field*, so the run is cut at
  the field's edge: The Crystal Key.
- *Not wrapped*, so the line runs past its box: Birth of the
  Federation's single lines (Options, setup, Fame, Load Game, the
  version line); New Worlds' headings, senders, the mission title and
  the front end's list.
- *Not known*: Elite Force, Alpha Team, NFS III and II SE, Jedi Knight
  and Mysteries of the Sith, SimAnt, where the original program draws.
  Clue's ticker and Jedi Knight's large fonts have no `~`, so there the
  run may draw as nothing (seen, not traced).

**The docs that disagree with the code**, corrected with their rounds:

- New Worlds' page says an objective or a message too long for its row
  runs past it. The code cuts both; what runs past are the unwrapped
  headings, senders and titles. For T62.
- SimAnt's page says the check tells "the help's lines that don't
  fit". It checks only the help's markup. For T63.
- Midtown Madness 2's lines above call its syntax checks "too long for
  where it's drawn" and give the menus' cuts in letters (30, 24 to 26,
  12, 20), which the check doesn't hold lines to. For T63.

**The content system.** `dedupContentStores` is run only by the Mods
window's Share Identical Files, over `managedStores()`: the packages,
add-ons, captures and official layers. A player's install and mods in
their own folders are never touched. No `reluva-tool` command runs it,
so T64 needs one to run it over the real stores headless. A 1 GB XFS
disk with `reflink=1` and a 1 GB Btrfs disk, each on a loop device in
this container, both clone. The unit test's real-clones case passes
on each with `RELUVA_TEST_CLONE_DIR`. Without it, the case says it
wasn't checked, as on CI.

Among the real games, the identical files are Elite Force's `pak1.pk3`
(6,492,912 bytes) and `pak2.pk3` (12,408,486 bytes), the same in the
Expansion's install and the patched 1.2 install. The P9.2 layers keep
them twice: in `patch-1.2`, and in the copy of 1.2 under
`expansion-pack`. That they are shared there is inferred, for T64 to
measure. `pak0.pk3` (566,234,769 bytes) is in all three installs,
which aren't stores.

The owner's files hold the games and their official patches only: no
third-party mod, installer or signed package. The owner chose to stay
offline, so T65 waits for the owner to bring one.

#### T60: the made-up padding (2026-12-31)

`madeUpWith` pads a line of words with words of up to five `~`, each
after a space, as many `~` as before (a third of the letters). A line
of one word keeps one run, as a one-word label stays one word
translated. So a game that wraps at spaces wraps a made-up line as it
would a translation's, rather than carrying the run with the last
word. *Monsieur Poirot!* is now *[Mőńśíëůř Pőířőť! ~~~~~]*.

The Fallen's made-up lines open with nothing, as New Worlds' do. A
spoken line opening with `[` is a note the game hides, so every
made-up subtitle was hidden, and counted too long. Now the made-up
pack's subtitles are shown, and its screen is another
(`5b90e8636b4bcfad`).

Every game's `translation` and `translation-play` steps were run
again, each release of Clue and Elite Force among them. The made-up
lines changed, so each made-up record's hashes did. The counts of
lines too long for where they're drawn:

| Game | Before | After | Why |
| --- | --- | --- | --- |
| Orient Express | 59 | 74 | the dialogue's lines take more rows, wrapped at the padding's spaces |
| And Then There Were None | 0 | 6 | as Orient Express |
| Clue 2.0, CD, UK | 64, 64, 65 | 71, 71, 72 | dialog labels wrap to more lines |
| Clue 2.2 | 197 | 359 | as 2.0, in more of 2.2's dialogs |
| Generations | 87 | 100 | the spaces are pixels too |
| Harbinger | 161 | 296 | the spaces are bytes: more labels pass 24 |
| Jedi Knight, Mysteries of the Sith | 7, 1 | 13, 2 | more lines pass the reader's bytes |
| Elite Force 1.0 and 1.2, Expansion | 11, 27 | 16, 41 | more strings pass their limits |
| The Fallen | 1,948 | 0 | no made-up line opens with `[` |

The rest stay 0, as T59 found nothing in them measured. NFS III's and
NFS II SE's `translation` records and Yahtzee's change only in the
made-up screen or line they keep. The unit tests show both paddings,
and a line of six words padded with two.

#### T61: Birth of the Federation's boxes (2026-12-31)

Birth of the Federation's check now holds each lexicon entry the
screens Reluva plays draw against the text box each draws it in: 33
boxes on Options, game setup and Empire Selection, with the widget's
first font and the pack's letters added. A single line is held to the
box's width; the empire's description is wrapped as
`LayoutScreen::drawTextAt` wraps it (a word fits with the space after
it) and counted in rows against the box's height. A level is measured
after its number, and setup's timers' None in capitals. Options' title
is held to its box, 160 pixels, in `human28.fnt`
(docs/engines/botf/systems/translation.md).

The English held up as its own translation fits everywhere. The
made-up pack has 11 lines too long: the title (176 pixels), both
timers' labels, IMPOSSIBLE, DOMINATION and level 3 a few pixels past
their boxes, and the five descriptions at 17 to 19 rows where the box
holds 14. The `translation-play` step now checks the made-up pack and
keeps its counts, as New Worlds' does; `record_codes` moved to the
shared helpers for it. A save's description isn't measured: it is the
player's, and no game is saved yet. The places are listed in the
adapter from the three screens' code, which a change to a screen has
to follow.

#### T62: New Worlds' rows and pages (2026-12-31)

New Worlds' check now holds each line to the room where the game cuts
it, in `fe5pt` with the pack's letters, wrapped as the HUD wraps it: a
briefing page's heading and text (160 by 108), an objective's row on
COMMAND (244 by 42), and a script's message and its sender on
COMMUNICATIONS (232 by 46). The rooms, the wrap, the objective's row
and the briefing's pages are now shared by the screens and the check,
so the two can't drift apart; the screens' checksums are unchanged
(docs/engines/newworlds/systems/translation.md).

At first the English didn't fit: 15 pages too long, all of them a
table's messages and objectives after its last heading, run together
into a page no briefing step shows, so only the pages the steps show
are now measured. Five of Reluva's own messages (C1's, two of C9's and
two of C11's) took five lines where COMMUNICATIONS draws four, so Reluva
cut their last line; they're now worded to fit. The English, held up as
its own translation, then fits everywhere. The made-up pack has 104
lines too long: 82 messages, 6 senders, 13 objectives and 3 pages. A
made-up line makes up its fill-ins too (`{site:...}`), so they aren't
filled in as played; a real translation keeps them. The mission's
report grows to fit, and the headings, titles and senders drawn
elsewhere aren't cut, so they aren't measured.

#### T63: the rest of the places (2027-01-01)

Each place T59 found unmeasured, whose room the program or the game's
data gives, is now held to it, in the font it's drawn in, wrapped as
it's drawn (from the code; each game's section above gives the rooms
and addresses):

- Generations' scans, in the scanner's box of 153 pixels, now shared
  with the bridge;
- Clue's How to Play and credits, in their dialogs' boxes;
- Jedi Knight's and Mysteries of the Sith's cut scenes, in their area
  of 620 by 120 in `subtitlefont.sft`; `fontTextWidth` and
  `subtitleLines` moved from the viewer's pages to `formats/font.h`
  for it;
- the Mummy's tips, against the screen's 640;
- the Crystal Key's words, against their fields' widths;
- Orient Express's item bar and scrapbook pages, And Then There Were
  None's item row, journal entries and sub-headings;
- Yahtzee's combo boxes' lines, against the field each shows them in
  (the dialogs' controls now carry their ids);
- SimAnt's dialogs, in Reluva's system font, which its Win16 draws
  them in (`readWin3DialogLayout`, `Win16Gdi::systemFontWidth`);
- MM2's race names and unlock messages, against Reluva's own cuts,
  now shared with the screens;
- every game's subtitles, in the shared overlay's band, at 640 by 480.

The English held up as its own translation fits everywhere it's
measured; where a game's English is a little past a box in Reluva's
font (two of SimAnt's labels, by a pixel), the English's room is the
room. The `translation-play` records, rerun with every game's steps,
now have 11 race names too long in MM2 (0 before), 19 lines in And
Then There Were None (6: item descriptions past 265) and 75 in Orient
Express (74: an item's description 64 pixels high in a bar of 48).
By hand, the made-up packs have 4 of SimAnt's dialog lines and 4 of
Yahtzee's combo lines too long, which their records don't count. The
new subtitles line is 0 for Clue, Scooby-Doo and Harbinger, in this
machine's system font; its checksums changed with the line.

What can't be known is named in each game's section, and the two docs
T59 found wrong are corrected: SimAnt's check tells the help's markup,
not its fit, and MM2's "too long" lines are those it can't write. NFS
III's three text boxes and NFS II SE's screen edges could be measured
from their data, but aren't yet.

#### T64: shared identical files with the real stores (2027-01-01)

Two disks that clone, made for it: XFS with `reflink=1` and Btrfs,
each an 8 GB file mounted on this machine (Linux 6.18). Three things
were added to run it without the launcher's window: `reluva-tool
share-files <folder>...` does what *Share Identical Files* does over
the folders named; a content check shares its own stores before each
start when `RELUVA_CONTENT_SHARE` names a file, and writes there what
it shared; and `run-copy -kept` starts again from the content system
an earlier run kept, with its layers and profiles as they are
([content-system.md](content-system.md)).

**The real stores.** Elite Force is the game whose real add-ons give
the stores twins: the Expansion Pack's `pak3.pk3` and DLLs are the
same in the layer it makes over a 1.0 install and over a 1.2 one.
`run-copy` kept the Expansion Pack (`-expansion`) over the 1.0 install
(as `patch-1.2` and `expansion-pack`) and over the 1.2 one (as
`expansion-pack`), in two content systems, each with its Empty and
Modded profiles, and started each with no profile, playing its
layers. Then `share-files` over the two systems' stores:

| | XFS | Btrfs |
| --- | --- | --- |
| files looked at (64 KiB or more) | 8 | 8 |
| shared | 3: `pak3.pk3`, `efgamex86.dll`, `efuix86.dll` | the same 3 |
| bytes | 90,344,034 | 90,344,034 |
| the disk's used space | 671,236,096 → 580,882,432 | 315,723,776 → 225,206,272 |
| a second run | the same 3 told again, nothing changed | the same |

The space freed is the three files' size within the disks' own
rounding. `pak1.pk3` and `pak2.pk3` have no twin here: the 1.2
install's are its own folder's, not a store's, which sharing never
touches. `filefrag -v` shows each of the six files with a shared
extent afterwards, one name each (the readers' one-name rule holds).
Every store file's SHA-256 was the same before and after. Each system
started again from its shared stores (`-kept`) played the same game,
layers and game files as before, to the end of its ten seconds. Then
one byte was written into the 1.2 system's `pak3.pk3`: its twin's
SHA-256 didn't change, the written one's did, and the 1.0 system
still played. `common.unit.content_dedup` with `RELUVA_TEST_CLONE_DIR`
on each disk passed its real-clone case (shared, and writing one left
the other).

**Every content step.** The 21 content steps, with the game-files
folder on the disk and `RELUVA_CONTENT_SHARE` set, each passed with
its record unchanged, on XFS and on Btrfs. Their stores hold nothing
of 64 KiB: their made-up mods are a few bytes, and a game's release is
read from its own folder. So sharing looked at nothing there, and they
show only that a start which shares first plays as it did.

Not done: Windows' ReFS, still not asked; the Clue and NFS III add-ons
have one layer each, so they make no twins.

#### T65: a real mod (2027-01-01)

The owner gave two of Need for Speed III's car mods, kept outside the
folder as the games are:

- `kitt2.zip` (908,663 bytes): a fan's KITT, by Creepyboy40, a
  `car.viv` and a readme saying to put it in `gamedata\carmodel\kitt`;
- `456g_e.exe` (1,732,459 bytes): EA's Ferrari 456M GT, one of the
  game's downloadable cars, in EA's own self-extracting installer,
  which Reluva couldn't read.

**EA's installer** was worked out from its own program, which is
small: a table at 0xf600 of what it installs, the car's serial number
and its files' sizes and names, then the files, as they are, end to
end, which it copies into a new folder of `gamedata\carmodel`, or into
the folder of the car with that serial number ([ea-car-installer.md](ea-car-installer.md),
from the code). Reluva now reads it as a package (`common/ea_car_installer.*`):
found by that table, right after the program's sections, its sizes
coming to the file's end; its bytes checked against their SHA-256 when
unpacked; a showcase's installer refused with a message, as which car
it adds to is told only by that number. The Ferrari's has three
files, `car.viv`, `CAR3D.BNK` and `ocar3D.bnk`, and serial number 25,
which its `car.viv`'s `fedata.eng` has too.

**End to end.** `reluva-tool nfs content-check` now takes a player's
packages (`-package <file> <name>`), imported as *Add Mod Package*
does, laid out by the game's layout as a new car named `<name>`, and
enabled in the modded profile above its test mod. With the Classics
install and its CD, and both: KITT became `GameData/CarModel/kitt`,
its readme kept in the mod's `Readme` folder; the Ferrari
`GameData/CarModel/456g`, its three files. The game, run under the
profile to its instruction limit at its menus, read both `car.viv`
files from their mods, among the test mod's files, with no message
(KITT's serial number is 4, the Ferrari's 25, none of the game's
own); the install, CD and mods unchanged; 0 problems. Neither car was
raced or shown in the car list here: the game reads every car's
archive at its start, and that's what was checked. The content
step's record is unchanged, as it runs without packages.

Tests: `common.unit.ea_car_installer`, with installers made as EA's
are; each check was shown to fail with the code it guards broken.
Not done: the showcases, and EA's other cars' installers, not to hand.

#### T66: acceptance with the real games (2027-01-01)

**The reruns.** All 229 game-files steps were run with the build at
the end of T65, two at a time. 226 matched their records; Elite Force's
`expansion` waits for its own folders, as in T58. The two others:

- *Orient Express's `patch`*: it checks a made-up pack with Patch 1
  as an official layer, and its record still had 59 lines too long.
  T60's padding made it 74 and T63's item bar 75, as the
  `translation-play` record already says; this one wasn't written
  again then. Written again.
- *Clue's `translation-play`*: its records, of 2.0, the CD (each set)
  and 2.2, hadn't been written again since T63 added the subtitles'
  word line to the check, and this round's shots found a place not
  measured (below). Written again for each release, each run again
  and matching.

**The checks**, with each made-up pack (problems, without and with
DejaVu Sans as the pack's `font.ttf`; a count with a `font.ttf` is
higher where the letters it brings are now drawn, and measured):

| Game | Latin | Central European | Cyrillic | Greek |
|---|---|---|---|---|
| Orient Express | 75 / 75 | 75 / 75 | 80 / 80 | 77 / 77 |
| And Then There Were None | 19 / 19 | 20 / 20 | 35 / 35 | 31 / 31 |
| Clue 2.0 | 4,574 / 8,284 | 4,477 / 4,020 | 4,510 / 4,068 | 4,510 / 4,068 |
| Elite Force 1.2 | 2,702 / 2,702 | 2,167 / 17 | 2,838 / 22 | 2,838 / 22 |
| Jedi Knight | 1,460 / 1,386 | 1,375 / 13 | 1,465 / 13 | 1,465 / 13 |
| Mysteries of the Sith | 2,245 / 2,140 | 2,185 / 2 | 2,245 / 2 | 2,245 / 2 |
| Generations | 2,831 / 3,172 | 2,809 / 414 | 2,744 / 656 | 2,744 / 784 |
| Harbinger | 2,192 / 2,195 | 1,672 / 293 | 2,185 / 294 | 2,185 / 295 |
| The Fallen | 4,805 / 4,737 | 4,602 / 0 | 4,602 / 0 | 4,602 / 0 |
| Midtown Madness 2 | 3,108 / 11 | 3,233 / 11 | 4,272 / 11 | 4,272 / 11 |
| Alpha Team | 498 / 498 | 413 / 0 | 516 / 0 | 516 / 0 |
| Yahtzee | 1,257 / 1,257 | 954 / 11 | 1,285 / 4 | 1,285 / 5 |
| Need for Speed III | 2,238 / 2,238 | 1,278 / 10 | 2,322 / 14 | 2,322 / 14 |
| Need for Speed II SE | 1,418 / 1,417 | 836 / 5 | 1,436 / 5 | 1,436 / 5 |
| The Crystal Key | 11 / 11 | 2 / 2 | 2 / 2 | 2 / 2 |
| Scooby-Doo | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| The Mummy | 367 / 367 | 290 / 11 | 374 / 11 | 374 / 11 |
| SimAnt | 2,437 / 2,437 | 724 / 56 | 868 / 56 | 867 / 55 |
| New Worlds | 1,462 / 107 | 1,507 / 107 | 1,557 / 75 | 1,557 / 91 |
| Birth of the Federation | 1,450 / 1,444 | 1,201 / 17 | 1,458 / 26 | 1,458 / 25 |

LEGO Island can't show a translation yet, so has no pack. Without a
`font.ttf` most of a count is letters the game's font can't draw; the
Latin pack's stay with one where the game's text is Windows-1252, as
the letters past it can't be held. Clue's with one is mostly its
ticker: 3,865 of 3,978 sentences past its 558 pixels, where without a
`font.ttf` their letters can't be drawn and so weren't measured. Its
English, held up as its own translation, fits everywhere in DejaVu
Sans as in the game's fonts, so it's the padding, a third longer.

**On screen**, with the Central European pack and a `font.ttf`:

- *Birth of the Federation*, Options: both timers' labels run into
  their *None*, the check's boxes 8116 and 8120 (184 and 181 pixels,
  which have 131).
- *New Worlds*, F2's briefing: the third primary objective takes 13
  rows, as the check says, the 13th on the page's frame below its 12.
- *Clue*, choosing the players: *You now have enough players to
  begin* runs under Start Game, and the check didn't say so. The label
  has no box of its own (the game's data gives none), so it wasn't
  measured. It is now held to the room across its row to the first
  button or field, or the screen's edge, and the English to its own
  ([Clue](#clue)); the check reports it, 408 pixels where 299 fit,
  with five others in each release. Breaking
  the new measure fails 2.0's step. A centred label with no box isn't
  measured: none is past its English, so the records don't show that
  guard.

*Not done*: shots of the rest of T63's places (Generations' scans,
the Sith cut scenes, SimAnt's and Yahtzee's dialogs and the others),
which need each game steered there; their counts are in the table.

### The eleventh phase: the places still unmeasured and unseen

Planned 2027-01-01, after the tenth phase was accepted, as the owner
chose, from what T63 and T66 left that needs nothing from the owner:
the places whose room is known from the game's data but isn't held,
Reluva's own lines, and the places the checks measure but no one has
seen on screen. T66 showed why the last matters: Clue's shot found a
label the check didn't measure. As before, a game's records change
only where the run says what the game does, with the cause recorded.

67. **T67, audit**: for every game, each place the check measures
    that no shot has shown, and how a script or key file reaches it;
    each place whose room the game's data gives but the check doesn't
    hold (Need for Speed III's three boxes in `instcar.mnu`, NFS II
    SE's screen edges, Clue's centred labels with no box); and each of
    Reluva's own lines, with the room it's drawn in and its fill-ins
    (`%1` to `%9`) at their longest. A second reader checks every
    count. Done: [T67](#t67-the-audit-2027-01-01).
68. **T68, the Need for Speeds**: NFS III's three text boxes held
    against their widths in `instcar.mnu`, and NFS II SE's lines
    against the screen's edge from `text.eng`'s x, style and font; the
    lines placed by code, or in size 24, named as not known. Done:
    [T68](#t68-the-need-for-speeds-2027-01-01).
69. **T69, Reluva's own lines and Clue's centred labels**: each of
    Reluva's own lines held against where it's drawn, with its fill-ins
    at the longest the game gives them; a centred Clue label with no
    box held to the room on both sides across its row. And, as the
    owner chose after T67, the other rooms T67 found the code or data
    gives: Orient Express's and And Then There Were None's interface,
    Harbinger's reply labels, Midtown Madness 2's columns, SimAnt's
    dialog captions, the Mummy's notebook, New Worlds' mission titles
    and Birth of the Federation's save description. Done:
    [T69](#t69-reluvas-own-lines-and-the-other-rooms-2027-01-01).
70. **T70, shots of the places**: each place T67 lists reached in the
    real game with a made-up pack and a `font.ttf`, in each game that
    has one; where a shot shows a line past its room and the check
    doesn't say so, the check is made to, as with Clue's label in T66.
    Done: [T70](#t70-shots-of-the-places-2027-01-02).
71. **T71, acceptance with the real games**: every game's steps rerun,
    the check's counts for each made-up pack per game, and the shots of
    T70 each matched to what the check reports. Done:
    [T71](#t71-acceptance-with-the-real-games-2027-01-02).

Not in this phase: two machines and macOS, the showcases and other
real mods, Elite Force's expansion folders and Windows' ReFS, which
wait for the owner; LEGO Island, whose text is in pictures, with
words in pictures and films, new recordings of spoken lines, and
right-to-left and two-byte scripts, which the owner left for later;
the parts of games the engines don't play yet. The made-up padding
past a page in Birth of the Federation and New Worlds is a fault of
the padding, a third longer than English, and the checks report it.

#### T67: the audit (2027-01-01)

Three readers read each game's adapter, drawing code, tools and
records; a fourth checked their 35 claims against the code. 33 held,
two were corrected (line numbers only: Midtown Madness 2's own table
runs to `own_text.h`'s line 182; the Mummy's play verbs are parsed in
`move()`), and none was refuted. What's here is from the code unless
it says otherwise. T59's table of what each check measures is as it
was then, and T61 to T63 and T66 have added to most of its rows. This
is where each game stands now.

**Measured and not seen.** Each place the check measures that no
record shows on screen with a made-up pack, and what reaches it:

| Game | Measured, never seen | What reaches it |
| --- | --- | --- |
| Orient Express | the item bar's 74 over-tall lines; the scrapbook's pages; the exits, which Reluva never draws, so can't be seen | `awe game-run -play` with `key` and `point` lines in the playthrough: `point` over an item gives the bar |
| And Then There Were None | the 6 item descriptions past 265; journal entries and sub-headings | the same, along the found route |
| Clue | How to Play, the credits, the network dialogs' labels | nothing: `clue game-run` plays one fixed script; it needs a file of clicks |
| Generations | the bridge's subtitles (632, the first row drawn); scans since T63; the other ending | `stgenerations play` with `--click`, `--key` and `--shot`; the scan button's place and the other ending's story are still to find |
| Harbinger | the load and delete questions and the autosave names | nothing: the `shots` tool makes no save and reaches no load menu |
| Jedi Knight | the cut scenes since T63 (seen before it) | `sith host -keys` as the `new_game` step, with `fullsubtitles 1` |
| Mysteries of the Sith | the same | the same, with Jedi Knight's CD 2 beside its own |
| Elite Force | nothing over a byte limit, as no width is measured | `holomatch ui-run`, `sp-menus` |
| Midtown Madness 2 | the records table's race names (11 too long); unlock messages | `run-copy -keysfile`; an unlock needs a driver's save a race short of one, not made yet |
| Ultimate Yahtzee | the 4 combo lines in the players' dialog; the About box | `yahtzee retail-check … translation` shows the players' dialog |
| The Mystery of the Mummy | questions, item labels, tips; messages past the frame (13, 24 and 52 in T51) | `phoenixvr play` with `shot`, `hold`, `pointer` and `screen` in a playthrough; none has shots yet |
| The Crystal Key | the two lines of 3 rows in a field of 2 | `ishell play` with `shot` lines added to its playthrough |
| SimAnt | every dialog past its control | Save As is `save.txt`; Load is `quit.txt`, which `translation-play` doesn't run |
| Birth of the Federation | game setup and Empire Selection (5 descriptions of 17 to 19 rows where 14 fit) | `run-copy -keysfile`, with a key file not yet written; `botf screens` takes no pictures |
| New Worlds | COMMAND's objective rows (244 by 42); a message or sender past its room | nothing yet: `game-run` clicks the panels at random, and COMMAND opens only from COMMUNICATIONS' MISSION |
| Scooby-Doo | a word too wide for the subtitles' band (0 in the made-up pack, which has no English to pad) | `scoobydoo play` with a pack line holding one |

The Fallen's one measure, a spoken line opening with `[`, can't be met
by a made-up pack: its marks are `""` and `]`, and English lines
opening with `[` are left out. NFS III's title letters and Alpha
Team's `[` were seen (T32, T35).

**Known room, not held.** Places the code or the game's data gives a
room for, which the check doesn't hold:

- *Orient Express*: the combine messages, in the item bar's 420 by 48
  in font 6; the map's labels, in font 6 between its bar's ends (75,
  250, 422, 595, 771, 950, 1024); the fingerprint card, font 12 in 115
  by 136; the clippings (the date in font 11, 352 by 16; the headline
  in 9 or 10, 372 by 56; the sub-headline in 10, 200 by 82; the
  caption in 11, 136 by 40); the placard, centred on `placard.tga`'s
  width (0x415511), which the game's page calls untraced; the options'
  labels, centred over `sliderbar.jpg`, and its check boxes' labels.
- *And Then There Were None*: the journal's tabs (the shown one in
  font 5, the others in 4, in boxes 76, 66, 64 and 61 wide); a tab's
  name as the page's title, font 5 centred in 200; the contents'
  sub-headings, font 4 on one row from x 115; the options' labels, font
  7 centred in 200 from 512, and the box labels right-aligned to 645;
  the yes-or-no question in font 8.
- *Harbinger*: the reply labels in pixels, beside the speaker's
  hotspot or left of it, clamped at 0, so known per conversation.
- *Midtown Madness 2*: the results' names (30 letters, with
  `mmlang.dll`'s "Opponent" strings 13 to 20); the lobby's car (19
  letters with teams, 29 without) and team (9); the chat and notices
  (58); the network message box (38 by 4); replay names (24); the
  sessions list (16 and 15); the drivers table's name (26) and "who"
  (12) columns; the CD display (12).
- *SimAnt*: the dialogs' captions, against the template's width, and
  controls of other classes than statics and push buttons.
- *The Mystery of the Mummy*: the notebook, where each message is
  written again after a "[m/d/y h:m] " stamp on a page of 200 by 400
  (25 letters by 28 rows); one that fits the frame probably fits here
  (inferred).
- *Birth of the Federation*: the save screen's description, made of
  the empires' names, the galaxy's size and shape and *Galaxy*, in
  `loadsave.wdf`'s box; Save Game needs a game being played, which
  Reluva doesn't yet reach.
- *New Worlds*: the 50 missions' titles in the front end's list, in
  `fe8pt`, the dialog's width less 2 (less 16 with a scroll bar); the
  title on COMMAND from x + 55 in a panel of 320.
- *NFS III*: the three text boxes of `instcar.mnu`, read in the real
  install: 300 by 32 with 2 rows at (220, 178), and two of 160 by 75
  with 5 rows at (394, 230) and (187, 328), each `nLines=3`. Their
  words are `text.eng`'s, which get only the title's letters checked.
  `hud.mnu` has two widths of 320, and `loadsave.mnu` one of 180 in a
  `[Rect]`, not text boxes.
- *NFS II SE*: every line of `text.eng` against the screen's edge
  from its x, style and font (13, 14, 16, 18 or 36; size 24, 5 records,
  picks none); the check returns before it, as it looks for NFS III's
  path. Its race messages, `textsim.eng`, aren't checked at all.

Not known, as before: Jedi Knight's and Mysteries of the Sith's menus,
HUD and credits, and the latter's `cogstrings` subtitles' bottom;
Elite Force's fields; Alpha Team's windows; Yahtzee's string tables,
placed at run time; The Fallen's, set by the HUD's scripts as it
draws; the Crystal Key's fields the game resizes.

**Reluva's own lines.**

| Game | Lines | Where drawn | Fill-ins | Measured |
| --- | --- | --- | --- | --- |
| Clue | 28 | controls of the dialogs (11, 12, 13, 27) and seats, whose boxes the data gives | a player's name (to the field's length, up to 255 bytes from another player); the host's game name (255 bytes); an address (21 letters); the port (always 23398); a digit; the system's error text (no bound) | letters only |
| Midtown Madness 2 | 145, 34 with fill-ins, and 17 help labels | the chat (58), the message box (38 by 4), menus | a network name (31 typed, 40 sent), a driver (20), a replay (40), a server or host (31) | tabs and line ends only |
| Ultimate Yahtzee | 31: the Save and Load dialog's 11, the help's 3, the viewer's 17 | the dialog of 394 by 222: title 374, labels 370, buttons 78 | none | tabs and line ends only |
| Harbinger | 2 | the confirm box | none | against 358 |
| The Mystery of the Mummy | 13 tips, the program's English | one row | none | against 640 |
| New Worlds | 602 (20 senders, 582 messages) | COMMUNICATIONS | `{a}`, `{b}` as 000; `{site:}` as `<000:000>`; `{1}`, a script's name for a side or a unit in English | yes, but `{1}` as its three letters |
| Birth of the Federation | the save description, of lexicon words | the save screen | the empires, the galaxy | no, and not reached |

Elite Force's start page, The Fallen's play line and objectives, and
NFS's and the Sith games' pages have English of Reluva's no pack can
change, as no table holds it. So do two of Clue's: *… has left the
game.* on the ticker, built of the name and the words, and *The Saved
Game|Is Damaged*. Four of Midtown Madness 2's own English lines are
past the chat's 58 letters before any fill-in: *The host plays other
files…* (84), *%1 plays other files…* (76), *%1: for players on the
Internet…* (73), *The router passes…* (63); the chat cuts each
(inferred from the cut at `net_menus.cpp`'s line 1131; not seen).

**What it means for the phase.** T68 takes NFS III's three boxes,
`textsim.eng`, and NFS II SE's lines. T69 takes the own lines above,
with their fill-ins at their longest, the lines no table holds, and
Clue's centred labels. T70's list is the first table's, with what has
to be written first: a file of clicks for `clue game-run`, a key file
for Birth of the Federation, a way to COMMAND in New Worlds' run, a
save for Harbinger's load menu and for Midtown Madness 2's unlock,
and shots in the Mummy's, the Crystal Key's and Orient Express's
playthroughs. The other known rooms above (Orient Express's and And
Then There Were None's interfaces, Harbinger's labels, Midtown Madness
2's columns, SimAnt's captions, the Mummy's notebook, New Worlds'
titles) are in no item of this phase's plan; the owner chose to add
them to T69.

#### T68: the Need for Speeds (2027-01-01)

**NFS II SE.** The check now holds `text.eng`'s lines against the
screen's edge and `textsim.eng`'s against its width, as
[the Need for Speeds](#the-need-for-speeds) says; before, it returned
before either, looking for NFS III's path. Of the 1,453 lines with
words, 620 are placed by their record and measured, 828 are placed by
the program and 5 are in size 24, which aren't. With T66's made-up
packs and DejaVu Sans as `font.ttf`:

| Pack | Too long | Front end | Race messages |
| --- | --- | --- | --- |
| Latin (`qps`) | 34 | 31 | 3 |
| Central European | 34 | 31 | 3 |
| Cyrillic | 80 | 78 | 2 |
| Greek | 81 | 79 | 2 |

The English as its own translation is 0 too long, with the game's
fonts and with `font.ttf`, and still 0 with no floor of the English's
own width, so the rooms are as the game draws the English. The
game-files step's record changes with this, and only in this:
*too long for where it's drawn* 0 to 34 for its Latin pack.

A shot of the main menu with the Central European pack
(`nfs host … -keys 6000:enter -translation`) shows the menu's items,
right-aligned at x 168, inside the screen, as the check says; and
*single race*, placed by the program at the top right, past the edge
and cut there, which the check doesn't measure (above).

**NFS III's three boxes.** `nfs3.exe` reads `[TextBx]` (record 0x1e,
its methods at 0x557900) with its text, `nLines`, `width`, `height`,
`nLinesVisible` and `nFirstVisible`, and draws it (0x455e30) in
`arial10b`, wrapped at a space or tab to `width` less 1 (0x451cd0),
rows 14 pixels apart, `nLinesVisible` of them from `nFirstVisible`;
the arrows beside it scroll the rest (0x456020), so a line past the
rows isn't lost. But `instcar.mnu`'s boxes are never shown: no menu
names `instcar` as the next, the program has no `instcar`, and none of
the screen's links (`DownloadSelect`, `textbx0` …) is in it. Their
words, `kMenuINSTCARHiwithex001` to `003`, are in neither the
program's table of names nor any `text` file, so there's no English
for a pack to change. The download a player reaches is *Download Car*
on the car screens, a Yes/No dialog (lines 448 to 450). Nothing is
added to NFS III's check.

T67 put `textsim.eng` under NFS III; it's NFS II SE's race messages,
now corrected there.

**Confidence.** The rooms from the records are confirmed from the
code ([text.md](../engines/nfs/formats/text.md#nfs-ii-ses-front-end))
and the shot; the race messages'
width is confirmed from the code for the pictures, but not where a
message starts; `[TextBx]`'s reading and drawing are confirmed from
the code, its font inferred from the font's number; that the screen is
never shown is inferred from what the program and the menus don't
name.

#### T69: Reluva's own lines and the other rooms (2027-01-01)

Each of Reluva's own lines is held where it's drawn, with what fills
its `%1` to `%9` at its longest, and so are the other places T67 found
a room for. A line is told once, for the first room it's past; where a
game's own English is already past a room, the English's width is the
room, so a translation is told only for what it adds. The counts are of
*too long for where it's drawn* with T66's made-up packs, before this
round's code and after it. The English held up as its own translation
is 0 too long in every game below but the Mummy (two lines, as before).

**Clue.** Its own lines are held in the dialog controls they're drawn
in ([Clue](#clue)). Centred labels with no box: none, as the code
draws such a label from its left.

| Pack | Before | Now | Own lines told |
| --- | --- | --- | --- |
| Latin (`qps`) | 3,796 | 3,805 | 9 |
| Central European | 4,020 | 4,030 | 10 |
| Cyrillic | 4,068 | 4,079 | 11 |
| Greek | 4,068 | 4,079 | 11 |

The 2.0 game-files step's record: *too long* 77 to 85, the made-up
pack's 8 own lines (the three levels in a seat, *is|%1*, *%1 Game*,
both *%1: %2/%3* and *%1 has joined*).

**Midtown Madness 2.** Its own lines are held in their boxes, columns,
rows and places ([Midtown Madness 2](#midtown-madness-2)). Each pack's
count goes from 11 to 62, the same 51 own lines in each; the centred
gold message is over by more in the scripts whose letters take two
bytes, as it's placed by its bytes. The game-files step's record:
*too long* 11 to 62.

**Ultimate Yahtzee.** Its own lines are held in the Save and Load
dialog and the help viewer ([Ultimate Yahtzee](#ultimate-yahtzee)).
Each pack has 2 more: *Save for Print* (126 pixels in 116) and
*Tab/Enter: follow link* (198 in 135). Latin and Central European 11 to
13, Cyrillic 4 to 6, Greek 5 to 7. The records don't change.

**Harbinger.** The reply labels are held beside their hotspots
([Harbinger](#harbinger)). Each pack has 2 more, the labels of `com070`
and `quarkx1`, at the hotspots that span the screen: Latin 299 to 301,
Central European 293 to 295, Cyrillic 294 to 296, Greek 295 to 297. The
game-files step's record: *too long* 296 to 298.

**New Worlds.** A message's `{1}` is now measured as each name its
event gives it (`fillInNames`): for *built*, every building's and
vehicle's name, the economy's and the yard's (bees left out); for
*hub-destroyed* and *side-failed*, each race with a colony hub. The
name taking the most lines is told with the detail, for instance
*3 lines … with {1} as Construction yard advanced*. A mission's title
is held where it's drawn: in `fe8pt` in the front end's lists, as
STNW.exe's two dialogs size them (the narrower, its box's inner width
from x + 3, less the scroll bar's 16 where that list has more missions
than it shows), in each list it's in (C in the tutorial's; J with F, K
or R in a side's; J and D in the multiplayer list; the others aren't
listed); and in capitals in `fe5pt` on COMMAND, for a mission with a
script, in the 265 from x + 55 to the panel's right edge. A line is
told once, so a title too wide for both is told for the list.

| Pack | Too long, before | Now | Titles |
| --- | --- | --- | --- |
| Latin (`qps`) | 107 | 110 | C9, C10, C11 in the list |
| Central European | 107 | 110 | the same |
| Cyrillic | 75 | 78 | the same |
| Greek | 91 | 94 | the same |

(The before counts are from the code before this round, built again for
them; T66's saved checks are from an older build.) None of the
made-up `{1}` lines takes a line more than as written. The English as
its own translation is 0 too long. The game-files step's record:
*too long* 104 to 107, the three titles.

**Orient Express and And Then There Were None.** The interface's
places their program gives are held
([Orient Express](#orient-express),
[And Then There Were None](#and-then-there-were-none)).

| Pack | Orient Express, before | Now | ATTWN, before | Now |
| --- | --- | --- | --- | --- |
| Latin (`qps`) | 75 | 80 | 19 | 22 |
| Central European | 75 | 80 | 20 | 23 |
| Cyrillic | 80 | 91 | 35 | 40 |
| Greek | 77 | 88 | 31 | 36 |

Orient Express's new findings are `map5` and clippings' captions and
sub-headlines; And Then There Were None's the tabs and, in Cyrillic and
Greek, `options2`. No line found before is lost. The game-files steps'
records: *too long* 75 to 80 and 19 to 22, the rest of each record,
the route's play, the same.

**Birth of the Federation.** Save Game's description of a game, as
`saveDescription` puts it together (*Ferengi 0 Medium Ring Galaxy*: the
empire, the turn, the galaxy's size and shape, then *Galaxy*), is held
in the slot's description field on `loadsave.wdf` (box 9530, one line,
370 in `human15.fnt`) and to the save's 50 letters
(`LoadSaveScreen::kMaxDescription`, the 51 bytes of `gameInfo`'s field).
The widest of the 60 descriptions by pixels, and the longest by
letters, are each measured, and each entry the pack gave it is told.
Save Game is dimmed until a game can be played, so no step shows it
yet.

| Pack | Too long, before | Now | Told for the description |
| --- | --- | --- | --- |
| Latin (`qps`) | 13 | 17 | 4, 56 letters |
| Central European | 17 | 20 | 3, 55 letters |
| Cyrillic | 26 | 28 | 2, 451 pixels |
| Greek | 25 | 27 | 2, 473 pixels |

(The before counts are from the code before this round, built again for
them; T66's saved checks, from an older build, were 11, 15, 6 and 6.) The English as its own translation is 0.
The game-files step's record: *too long* 11 to 15.

**SimAnt.** A dialog's caption, `dialog OPEN.0` and `dialog SAVEAS.0`,
is held in its caption bar, as Reluva's Win16 draws it
(`Win16User::drawCaption`): centred, and cut where it would run into
the system menu's box, so the room is the dialog's width less the
box's 18 and the 2 after it, 280 for both; its ampersands are drawn as
they are. Only a dialog with a caption bar is held. Neither made-up
caption is over (*[Łőáď Åńť Híłł ~~~~]* is the longer), so the counts
don't change: 53 for each pack; a caption of 60 Ws is told, 420 in
280. The records don't change.

**The Mystery of the Mummy.** The notebook needs no check of its own:
an entry is its message after `[m/d/y h:m] ` (at most 19 cells), on a
page of 25 cells across and 28 lines, and an entry mustn't reach the
last line (0x42cd28), so it has 27. A message is held to the frame's 5
lines of 34 cells, 170 letters, which is at most 189 with the time, and
even broken a line per word that is under 27 lines of 25. A message
the frame holds is always on a page. The English as its own
translation is 2 too long, as before: messages 13 of level 1 and 73 of
level 2 take 6 of the frame's 5 lines in the game's own words.

#### T70: shots of the places (2027-01-02)

Each place T67 listed as measured and never seen, and each T69 held,
was reached in the real game with T66's made-up packs, DejaVu Sans as
each one's `font.ttf`, and the shot looked at against what the check
says of the lines on it: a line told is past its room on screen, a line
that fits is whole. The shots and what reached each are in the round's
scratch, not the repository. Where a shot showed a line past its room
that the check passed, or told one that fits, the check was changed,
with a unit test that fits and one over and a mutant caught.

| Game | Reached with | Agrees | Changed |
| --- | --- | --- | --- |
| Orient Express | `awe game-run -play` with `key`, `point` and `run` lines after the route | map names, item bar, clippings, scrapbook pages, options' sliders | a clipping's photograph isn't a line |
| And Then There Were None | the same | item descriptions, journal entries, titles and tabs, options' sliders | the journal contents' rows held to 241 |
| Clue | `run-copy -release -keysfile` (How to Play, credits, Host and Join, the lobby on one address) | menus, How to Play, credits, Start Game, the network dialogs, seats, Load Game | titles held to the plate under the logo; labels to the one below |
| Ultimate Yahtzee | `run-copy -release -keysfile` | the players' combos, About, Save and Load, help | nothing |
| Birth of the Federation | `run-copy -release -keysfile` | game setup, Empire Selection (cut at 14 rows) | lines measured as `fill` gives them, in the code page |
| New Worlds | `run-copy -release -keysfile`, to COMMAND by MISSION | COMMAND's objectives, COMMUNICATIONS' messages | commented-out missions' titles not told |
| Midtown Madness 2 | `run-copy -release -gpu -keysfile`, the lobby on one address | records table, lobby headings and chat | the lobby's car and team columns held |
| Harbinger | `stharbinger shots -saves` (new: the game's five automatic saves) | Load and Delete questions, the saves' names | the description bar holds 326 |
| Star Trek Generations | `stgenerations play --story --click --shot` | bridge subtitles, scans, both endings | nothing |
| Jedi Knight | `sith host -keys` from the Cutscenes list, `fullsubtitles 1` | every cut scene's lines, the 254 bytes a line is read to | nothing |
| Mysteries of the Sith | the same, New Game, with Jedi Knight's CD 2 beside it | | its cut-scene lines held, 620 by 5 rows |
| Elite Force | `idtech3 ui-run`, `sp-menus` | the byte limits | nothing: no width is measured |
| The Mystery of the Mummy | `phoenixvr play` with `shot` lines | messages, items | questions held above the buttons; tips by their button |
| The Crystal Key | `ishell play` with `shot` lines, a full game saved | the two lines of 3 rows in 2 | a field cut where an opaque field covers it |
| SimAnt | `simant play` with `save.txt` and `quit.txt` | Save As, Load, captions | nothing |
| Scooby-Doo | `scoobydoo play -fixed-clock`, a pack line with a long word | a word too wide, a word that fits | nothing |

*Too long for where it's drawn*, T69's count and now, where it changed:

| Game | Latin | Central European | Cyrillic | Greek |
| --- | --- | --- | --- | --- |
| And Then There Were None | 22 to 28 | 23 to 31 | 40 to 52 | 36 to 48 |
| Clue | 3,805 to 3,809 | 4,030 to 4,035 | 4,079 to 4,086 | 4,079 to 4,085 |
| Birth of the Federation | 17 to 20 | 20 | 28 | 27 |
| New Worlds | 110 to 107 | 110 to 107 | 78 to 75 | 94 to 91 |
| Midtown Madness 2 | 62 to 78 | 62 to 78 | 62 to 78 | 62 to 78 |
| Harbinger | 301 to 300 | 295 | 296 | 297 |

The others are as T69 left them: Orient Express 80, 80, 91, 88;
Yahtzee 13, 13, 6, 7; Jedi Knight 13 and Mysteries of the Sith 2 in
each; the Mummy 11 and the Crystal Key 2 in each; Generations 446, 414,
655, 783. The made-up packs' own lines weren't past the new rooms of
Mysteries of the Sith, the Mummy and the Crystal Key: the shots of
those used copies with a line made too long. The English as its own
translation is 0 too long in each, the Mummy's two messages apart.

**The records.** The game-files steps' records: And Then There Were
None's *too long* 22 to 28, the contents' rows; Clue's 2.0 85 to 88,
the titles and the picker's names (the 2.0 CD's and 2.2's, whose files
aren't here, weren't rerun); Birth of the Federation's 15 to 18;
New Worlds' 107 to 104; Midtown Madness 2's 62 to 78; Harbinger's
298 to 297. Orient Express's export: 4,610 lines to 4,595.

**What each change is.**

- *Orient Express*: a clipping's fourth row is its photograph's file
  (`taylor.jpg`), which the scrapbook loads by that name; the made-up
  pack translated it and the picture was gone. It's no longer a line
  ([Orient Express](#orient-express)).
- *And Then There Were None*: the journal contents' rows ran off the
  paper and the screen, untold; they're held to the paper's edge
  ([And Then There Were None](#and-then-there-were-none)).
- *Clue*: Connection Options', Preferences' and How to Play's titles
  have the screen for their box but are drawn on the logo's plate, and
  the picker's names wrap onto the seats' *is* below them
  ([Clue](#clue)).
- *Birth of the Federation*: *Irregular*, *Elliptical* and *BEGINNING*
  in the Latin pack ran past their fields: the check had measured a
  letter Windows-1252 lacks as the font's space, where the game is
  given a `?`
  ([translation.md](../engines/botf/systems/translation.md)).
- *New Worlds*: C9 to C11 are `//` lines in `level.dat`, which the
  front end leaves out; their titles were told where nothing draws
  them.
- *Midtown Madness 2*: the lobby cuts a car's name at 19 letters with
  teams (29 without) and a team's at 9; none was told
  ([Midtown Madness 2](#midtown-madness-2)).
- *Harbinger*: *Holosuite Simulation: Citadel Run* was told at 326 in
  325, its ink ending on the bar's last black column
  ([Harbinger](#harbinger)).
- *Mysteries of the Sith*: its cut-scene lines weren't measured, as it
  has no `cutstrings.uni`; a wide one ran off both sides and a tall
  one was cut by the screen's bottom
  ([Jedi Knight and Mysteries of the Sith](#jedi-knight-and-mysteries-of-the-sith)).
- *The Mummy*: OK and Cancel cover a question's rows 5 to 7, and the
  loading menu's Back tip, centred at x 561, was cut at the screen's
  edge; both were passed
  ([translation.md](../engines/phoenixvr/games/shmummy/systems/translation.md)).
- *The Crystal Key*: the save page's prompt past 3 rows goes under the
  saved game's name box, drawn after it
  ([translation.md](../engines/ishell/games/crystalkey/systems/translation.md)).

**Not reached.** Orient Express's placard, shown for 1.5 seconds after
F2's quick save, as `game-run`'s `key` takes a byte and `page-shot`,
which presses F2, takes no pack; And Then There Were None's quit
question, which the settling after a click closes; Midtown Madness
2's unlock messages, as no tool finishes a race; Birth of the
Federation's save description, as Save Game is dimmed until a game is
in progress; New Worlds' senders past their room, later in missions no
script plays; Clue's *%1 Game* with the longest name and the Save
dialog's filled slot. The check calls each of these fitting in every
pack but the placard's and the quit question's, which it holds too.
Orient Express's exits are never drawn.

**Told, never drawn.** Harbinger's reply labels of `com070` and
`quarkx1` (T69): COM070 offers no choice and QUARKX1's one comes after
an EXIT; leaving them out needs the check to know which choices a
conversation offers. Orient Express's `hardmanscard`, which no scene
or table gives the player. Mysteries of the Sith's 11 cut-scene keys
no cut scene names.

**Seen and not the check's.**

- Elite Force: the copyright lines run off both sides of Holomatch's
  first screen, *INPUT KEY LATER* past its button, single player's
  captions and labels past their frames and over the version, the
  crew's data lines off the screen's edge; the crew biographies are
  cut by their box of 12 rows, Tuvok's (932 bytes) and Kim's (902) as
  well, which the byte limit passes. Its fields' widths and rows
  aren't measured.
- Jedi Knight: a line wider than the screen leaves its ends outside
  the cut scene's area for the rest of the scene, and for 0.1 to 0.2
  seconds, as it first shows, part of its row is the font's letters in
  order.
- The Mummy: a question's fifth row short enough to end left of OK is
  seen, yet told.
- Scooby-Doo: a row a pixel past the 568 is told but whole, as the
  band grows with its row; letters are lost past about 632.
- Clue: *Please Enter the Address of the Host*, Reluva's own, wraps
  onto the address field in English too; its English needs rewording.
- Ultimate Yahtzee: the About box draws *Version 1.05* as *105* with no
  pack, outside the translation.

#### T71: acceptance with the real games (2027-01-02)

**The reruns.** All 229 game-files steps were run with the build at
the end of T70, two at a time, in 67 minutes. 227 matched their records;
Elite Force's `expansion` waits for its own folders, as in T58. The
other:

- *Orient Express's `patch`*: it checks a made-up pack with Patch 1 as
  an official layer, and its record was T66's: 4,610 lines, 75 too
  long. T70 left the clippings' photographs out (4,595 lines), and
  this phase's places made it 80; neither round ran this step. Written
  again.

The game-files steps find Clue's release from `RELUVA_CLUE`, so the
run above checked 2.0 only. Its other releases' translation steps were
run by hand: the CD's (both sets) and 2.2's *too long* were 11 short
of now in each, as 2.0's record has from T69's places and T70's (the
CD's 77 to 88 and 78 to 89, 2.2's 365 to 376). Their English steps
lacked the check's line for subtitles with a word too wide for the
band, 0 in each. Written again, and each run again and matching.

**The checks**, with each made-up pack: problems without and with
DejaVu Sans as the pack's `font.ttf`, and in brackets, of those with
it, *too long for where it's drawn*:

| Game | Latin | Central European | Cyrillic | Greek |
|---|---|---|---|---|
| Orient Express | 95 / 95 (80) | 95 / 95 (80) | 106 / 106 (91) | 103 / 103 (88) |
| And Then There Were None | 28 / 28 (28) | 31 / 31 (31) | 52 / 52 (52) | 48 / 48 (48) |
| Clue 2.0 | 4,585 / 8,297 (3,809) | 4,489 / 4,035 (4,035) | 4,512 / 4,086 (4,086) | 4,512 / 4,085 (4,085) |
| Elite Force 1.2 | 2,702 / 2,702 (16) | 2,167 / 17 (16) | 2,838 / 22 (16) | 2,838 / 22 (16) |
| Jedi Knight | 1,460 / 1,386 (13) | 1,375 / 13 (13) | 1,465 / 13 (13) | 1,465 / 13 (13) |
| Mysteries of the Sith | 2,245 / 2,140 (2) | 2,185 / 2 (2) | 2,245 / 2 (2) | 2,245 / 2 (2) |
| Generations | 2,831 / 3,172 (446) | 2,809 / 414 (414) | 2,744 / 656 (655) | 2,744 / 784 (783) |
| Harbinger | 2,193 / 2,196 (300) | 1,674 / 295 (295) | 2,187 / 296 (296) | 2,187 / 297 (297) |
| The Fallen | 4,805 / 4,737 (0) | 4,602 / 0 (0) | 4,602 / 0 (0) | 4,602 / 0 (0) |
| Midtown Madness 2 | 3,175 / 78 (78) | 3,300 / 78 (78) | 4,339 / 78 (78) | 4,339 / 78 (78) |
| Alpha Team | 498 / 498 (0) | 413 / 0 (0) | 516 / 0 (0) | 516 / 0 (0) |
| Yahtzee | 1,259 / 1,259 (13) | 956 / 13 (13) | 1,287 / 6 (6) | 1,287 / 7 (7) |
| Need for Speed III | 2,238 / 2,238 (0) | 1,278 / 10 (0) | 2,322 / 14 (0) | 2,322 / 14 (0) |
| Need for Speed II SE | 1,452 / 1,451 (34) | 866 / 39 (34) | 1,464 / 85 (80) | 1,466 / 86 (81) |
| The Crystal Key | 11 / 11 (2) | 2 / 2 (2) | 2 / 2 (2) | 2 / 2 (2) |
| Scooby-Doo | 0 / 0 (0) | 0 / 0 (0) | 0 / 0 (0) | 0 / 0 (0) |
| The Mummy | 367 / 367 (11) | 290 / 11 (11) | 374 / 11 (11) | 374 / 11 (11) |
| SimAnt | 2,437 / 2,437 (53) | 724 / 56 (53) | 868 / 56 (53) | 867 / 55 (53) |
| New Worlds | 1,462 / 107 (107) | 1,507 / 107 (107) | 1,557 / 75 (75) | 1,557 / 91 (91) |
| Birth of the Federation | 1,457 / 1,451 (20) | 1,204 / 20 (20) | 1,462 / 28 (28) | 1,462 / 27 (27) |

Against T66's, the changes are this phase's places: Orient Express,
And Then There Were None, Clue, Harbinger, Yahtzee, Midtown Madness 2
and Birth of the Federation, held by T69 and T70, and Need for Speed II
SE's, by T68 (*too long* 34, 34, 80 and 81; III's places have none).
The other games' counts are T66's. Elite Force's *too long*, 16 in
each, are 15 strings of `sp_normaltext.dat` past the 1,024 bytes the
game reads of one, and the file past the 54,999 its reader takes. LEGO
Island, which can't show a translation yet, has no pack.

**T70's shots against the check.** Each line a shot of T70 showed,
with what the shot showed of it, was looked up in the current check's
list with the pack it was shot with: 72 lines (in Orient Express, And
Then There Were None, Birth of the Federation, New Worlds, Midtown
Madness 2, Harbinger, Generations, Jedi Knight, the Mummy, the Crystal
Key, SimAnt, Yahtzee and Clue), with T66's packs but for Jedi Knight's
three, shot with T70's own. The 51 past their room on screen are told,
and the 21 that fitted aren't. The copies T70
made with a line too long agree too: Jedi Knight's (*CUT_4* and
*CUT_10* past 620, *CUT_19* 4 bytes and *CUT_81* 11 past the 254),
Mysteries of the Sith's (*COG_71102* 1,398 pixels, *COG_71105* 6 rows
in 5), the Mummy's three (the questions above their buttons, item 8's
5 lines in 4), the Crystal Key's (the save page's prompt, 4 lines in 3
above the name box), SimAnt's (*SAVEAS.0*, 298 in 280) and Scooby-Doo's
(the 712-pixel word, and the 569 one past 568, in the subtitles'
list). None differs. Elite Force's shots show fields whose widths
and rows the check doesn't measure (T70).

**What's left** is as T70 says: told but never drawn, Harbinger's
two reply labels, Orient Express's `hardmanscard` and Mysteries of the
Sith's 11 keys no cut scene names; seen and not the check's, Elite
Force's fields, Jedi Knight's wide line's ends, the Mummy's short fifth
row, Scooby-Doo's row a pixel past its band, Clue's own *Please Enter
the Address of the Host* and Yahtzee's *Version 1.05*.

### The twelfth phase: the gaps the shots left

Planned 2027-01-02, after the eleventh phase was accepted, as the owner
chose: what T70 and T71 left that needs nothing of the owner's. These
are the lines the check reports that the game never draws, and what
the shots showed that the check doesn't report. They also include the
places no shot has reached, and Reluva's own English that no pack can
change. As before, a game's records change only where the run says
what the game does, with the cause recorded.

72. **T72, audit**: for each gap, what the game's code or data decides:
    - which reply choices a Harbinger conversation offers;
    - which of Orient Express's texts a scene or table gives;
    - which of Mysteries of the Sith's keys a cut scene names;
    - Elite Force's fields' widths and rows, and its biographies' 12
      rows;
    - where Jedi Knight's cut scene draws a line wider than the screen;
    - the Mummy's fifth row beside OK;
    - how Scooby-Doo's band grows with its row;
    - Yahtzee's *Version 1.05* drawn as *105*.

    For each place no shot has reached, it records how a script could
    reach it. A second reader checks every finding. Done:
    [T72](#t72-the-audit-2027-01-02).
73. **T73, never drawn**: the lines the game never shows are left out
    of the count and listed apart: Harbinger's reply labels after an
    EXIT or where no choice is offered, Orient Express's
    `hardmanscard` and Mysteries of the Sith's unnamed keys.
74. **T74, what the shots showed**: Elite Force's fields and
    biographies held to their widths and rows; Jedi Knight's wide line
    and the Mummy's fifth row held as the game draws them; Scooby-Doo's
    row held to where letters are lost, not to the band's 568. Yahtzee's
    *105* is fixed where it's Reluva's and recorded where it's the
    game's.
75. **T75, Reluva's own English**: the Need for Speeds' and the Sith
    games' pages, Clue's *… has left the game.* and *The Saved
    Game|Is Damaged*, in tables a pack translates. Clue's host prompt
    and Midtown Madness 2's four chat lines past 58 letters are
    reworded to fit in English.
76. **T76, shots of the places not reached**: the tools taught the
    steps T72 finds, then each place shot with a made-up pack and a
    `font.ttf` and matched to the check:
    - Orient Express's placard;
    - And Then There Were None's quit question;
    - Midtown Madness 2's unlock messages;
    - Birth of the Federation's save description;
    - New Worlds' later senders;
    - Clue's *%1 Game*, its filled Save slot, How to Play, credits
      and network dialogs;
    - Harbinger's load and delete questions;
    - Generations' scans and its other ending.

    A place no tool can be made to reach is named, with why.
77. **T77, acceptance with the real games**: every game's steps rerun,
    Clue's three releases each, the check's counts for each made-up
    pack per game, and T76's shots matched to what the check reports.

Not in this phase, as in the eleventh: what waits for the owner (two
machines and macOS, the showcases and other real mods, Elite Force's
expansion folders, Windows' ReFS), and what the owner left for later
(LEGO Island, words in pictures and films, new recordings,
right-to-left and two-byte scripts, the parts of games the engines
don't play yet).

#### T72: the audit (2027-01-02)

Four readers audited one part each, reading the games' programs and
data and Reluva's code, and running the tools. Two second readers
then recounted and re-disassembled each finding. None was overturned.
Their corrections are taken in below. No code changed in this round.

**Told, never drawn.**

- *Harbinger*: confirmed in `DEEP.EXE`. With no choice left the
  conversation ends (0x16D00). With one choice the game says and runs
  it without building the menu (0x16D44); the menu is built only from
  0x16DB2. Reluva does the same (`game_dialogue.cpp`).
  - Of the 1,717 reply labels, 63 are never drawn: 12 no choice item
    uses, and 51 whose group never holds two items, hooks counted.
  - Of the labels the check tells, 3 are among them, not the 2 T70
    named: `com070`'s, `quarkx1`'s, and `syr010`'s choice 87, alone in
    its group.
  - The menu's side is worked from the widest label of the whole
    conversation (0x178F1), so the labels never drawn still count for
    it.
- *Orient Express*: every scene, `Text/` table, event file and the 15
  saves the developers shipped were read.
  - Two items are given by none of them, `hardmanscard` and
    `passratchett`. Only the first is told.
  - Of the 80 lines told, 17 more are exit labels never shown in
    ordinary play. Seven have no hotspot at all.
  - Ten belong only to the main menu's hotspots whose condition is
    `!master`. That switch (0x48b084) is 1 from the start and is
    cleared only by F12 and the code `semagewa` (0x4166ef, 0x432d05).
  - Leaving out all 18 makes the count 62. Counting the ten the code
    reaches as drawn makes it 72.
- *Mysteries of the Sith*: the 23 cut scenes on its first disc name
  148 strings in their `TRES` chunks. Of the 161 keys of the shape the
  check holds to the cut scene's area, 13 are named by none, not 11:
  *COG_75301*, *COG_75401* to *75404*, *COG_82401* and *COG_95401* to
  *95407*.
  - They aren't unshown: level scripts in `JKM.GOO` print them with
    `jkPrintUNIString` (`s5l2_endlevel.cog`, `s5l4_voice.cog`,
    `s2l4_csrancor2.cog`). Holding them to the cut scene's area is
    wrong.
  - None is told with the made-up pack. A game folder may hold no
    films, so the films' list needs a fallback or a table of the 148.
- *New Worlds*: 16 of the 91 messages and senders told in the Latin
  pack are said only in missions C9 to C11. `level.dat` leaves those
  missions out (lines 44 to 46). The check counts every script's
  messages.

**What the shots showed.**

- *Elite Force*: no `.menu` file is in its archives. The screens'
  items are set by code, in `ui.qvm` for Holomatch and in
  `efuix86.dll` for single player.
  - Both measure a string alike. The width is the sum of each byte's
    `length` in `fonts.dat`, plus a gap between letters (tiny 1,
    medium 2, big 3), at a scale of 1. `style & 7` centres (1) or
    sets right (2). Nothing wraps or is cut.
  - This model gives the shots' widths to the pixel: 583 and 559 for
    the English copyright lines, 976 and 946 for the pack's.
  - The rooms, by field:
    - the copyright lines, centred on 320: 640;
    - *INPUT KEY LATER*: 145;
    - single player's buttons: 125;
    - the crew's squad buttons: 110;
    - the crew's data lines, from x 382: 258.
  - The caption at the bottom right, set right at 611, reaches the
    version's letters past 193 pixels in single player and 189 in
    Holomatch. Its bar is drawn |w − 238| wide and is mirrored below
    238.
  - The crew biographies (0x4000eb10) are split into 12 rows, y 287
    and 12 apart. A row breaks where a running sum of each letter's
    width plus 1 reaches 360 (0x4000eb76), back at the last space.
    - The English fits: Chell's takes exactly 12 rows. In the pack
      Tuvok's and Kim's take 13, and most take 14 or 15.
    - A 13th row is written past the rows' buffer (`cmp ebx,0x1800`),
      over another menu item's memory. That is likely; its effect on
      screen wasn't looked for.
- *Jedi Knight*: both faults are `JK.EXE`'s own.
  - On each new subtitle it clears only (10, 360, 620, 120) (0x421275
    to 0x4212a0). It then draws with 0x4349d0, which doesn't cut left
    or right, so ink past either edge is never cleared.
  - Its letter copy skips a letter left of the screen only when its
    right edge is exactly 0 (0x424ede, 0x42478a). A letter wholly off
    the left is clamped and copied the screen's width from the font's
    picture, whose letters are in order.
  - The check already tells such lines (*CUT_4* 1,208 pixels, *CUT_10*
    1,216).
  - That the flash lasts 0.1 to 0.2 seconds is likely Reluva's: it
    shows the screen at each blit to it, and its letter loop is slow.
- *The Mummy*: the question box (`window1.tga`, 263 by 139) is drawn
  centred, at (189, 171). Rows are 14 apart, from box y 28, and 7
  fit.
  - OK and Cancel (34 by 27, 0x42b680) cover box x 80 to 113 and 148
    to 181, y 83 to 109. So they hide rows 5 and 6 only beneath them;
    row 7 is below them.
  - A fifth row fits if its ink ends left of x 80. T70's *qřśť* ends
    at 79.
- *Scooby-Doo*: Reluva's band (`subtitle_overlay.cpp`) wraps at spaces
  to 568 (640 × 9 / 10 less its margins of 4). It grows with the row,
  so a word only spills past 632, where the band meets both edges.
  - The check should tell rows past 632, not 568. As rows wrap at
    568, only a single word can be longer. The rule is shared with
    every game with subtitles.
- *Ultimate Yahtzee*: *105* is Reluva's fault. The resource reads
  *Yahtzee Version 1.05* (`YAHTZEE.EXE`, 0x2fb86).
  - `rasterAdvance` rounds a letter's step of 4 down to 3, while
    `RasterFont::draw` rounds its ink of 3 up to 3. So the dot touches
    the 1. Every letter 3 pixels wide loses its gap: `1 ( ) [ ] { } "`.
  - The box's © is drawn as `?`, as the font has none.
- *Clue*: *%1 Game* is held to 483 pixels, the dialog's. The frame
  drawn is about 202, from x 218 to 420. A name between the two runs
  past it and isn't told.

**Reluva's own English.**

- *The Need for Speeds*: the network notice (`content_exchange.cpp`)
  and the status page (`play_page.cpp`) have no table. The page's
  title says *Need for Speed III* for II SE too.
- *Jedi Knight and Mysteries of the Sith*: the notice band shows
  English built in the shared DirectPlay code (`dplay.cpp`). It would
  need to pass the engine a kind and an address, not words.
- *Clue*: *… has left the game.* (`play.cpp`) and *The Saved Game|Is
  Damaged* (`frontend.cpp`) can join `ownText()`. The second fits,
  123 and 83 pixels in 201.
  - *Please Enter the Address of the Host* is 252 pixels in a box 200
    wide over the address field. It takes 2 rows, the second on the
    field. *Enter the Host Address* is 159.
  - *No such address. Please Enter the Address of the Host* is 366
    pixels, 3 rows. *No Such Address. Try Again* is 175.
- *Midtown Madness 2*: its lines are in its table, but the chat cuts
  each at 58 letters (`net_menus.cpp`).
  - Five lines are past it before their fill-ins, one more than T67
    found: *The host plays only with players who have its files…*,
    85. Two more are past it with theirs at their longest.
  - Shorter English for each, at most 57 with its fill-ins, was
    measured. The UDP port line needs two rows, as its fill-in alone
    can be 40 letters.
  - That fill-in, *The router didn't answer UPnP or NAT-PMP*
    (`portmap.cpp`), is English no pack can change.

**Places not reached, and how.**

- *Reached with the tools as they are*:
  - Clue's *%1 Game*, with a 32-letter name (Host, the name, OK, then
    Host again), and its Save dialog's filled slot, which fits.
  - Harbinger's load and delete questions and its saves' names
    (`stharbinger shots -saves`); the two told lines run past as the
    check says.
  - Generations' other ending (`--story EnterpriseWonPicardDead`) and
    a scan (`--story Amargosa1`, the scan button at `bridge.cpp`).
    Both fit.
- *Reached in English only*: Orient Express's placard and And Then
  There Were None's quit question, with `awe page-shot` (`f2`, `esc`).
  - `game-run` can't reach them. Its `key` sends a byte, it settles
    for 3 seconds after each step, and its settling closes a yes/no
    box.
  - A `-translation` option on the shot command would take a pack.
- *Not reached without a tool*:
  - Midtown Madness 2's unlock messages: no tool holds a key down, and
    a race needs every checkpoint. The unlock drawing could be called
    from `age menus`. It also has no row limit, so past the check's 6
    rows run off the screen.
  - Birth of the Federation's save description: the engine never
    starts a game, so Save Game stays dimmed. The screens tool could
    draw that page.
  - New Worlds' two drawable senders, Randall and the High Council:
    Ctrl+Shift+X steps the walkthrough, and no tool sends it. A
    `--walk` option on `game-run` would.

**The owner's choices**, made after the audit: Orient Express's ten
exit labels behind the developers' code are left out with the other
eight, so its count is to be 62. Birth of the Federation's save page
is drawn by its screens tool, and Save Game stays dimmed, as the
engine can't play a game yet.

### Decisions

| Date | Decision | Why |
|---|---|---|
| 2026-12-23 | Orient Express first; Latin-script languages first | The owner's choice. Its text is in tables made for translation, Reluva draws it with TrueType fonts, and it already has subtitles |
| 2026-12-23 | Fill the tables' Translation columns, not replace the tables | The game reads those columns itself. The other columns are its scripts, which a mod may change; a pack that replaced whole tables would undo the mod's changes |
| 2026-12-23 | Packs as a kind of mod | Profiles, order, provenance, signatures and sharing come with it |
| 2026-12-23 | A pack's tables are tab-separated UTF-8 with the English beside each line | A spreadsheet or text editor opens them; the English shows the translator what to translate and the check what changed |
| 2026-12-23 | An out-of-date line isn't shown | Its English changed, so what it says may be wrong; the game's English is the safer thing to show until the translator looks |
| 2026-12-23 | A line with letters its font lacks is shown | The player chose the language; T6 gives such letters a font |
| 2026-12-24 | A pack's font is one of the game's by file name, not a new row of `fonts.txt` | Every row names Calisto MT, Arial or Arial Narrow: a file of that name takes the font's place everywhere it's used, with no table changed |
| 2026-12-24 | The first phase (T1 to T7) accepted | Orient Express shows a pack's text in Latin-script languages, played through to the credits with one |
| 2026-12-24 | A print card's Flipped Description isn't a line | It names the card it matches, which the magnifier compares: translated, the card never matches and act 6b can't end |
| 2026-12-24 | The second phase started with the plan's defaults | The owner said *Start T8* to the five questions the plan listed |
| 2026-12-24 | An engine gives an adapter; reading, checking, the tools and progress are shared | Every game's pack is a pack of the same tables; only where a game keeps its text and how it draws it differ |
| 2026-12-24 | A bitmap font's missing letter built of its own base letter and an accent from its own glyphs | Its pixels and colours are the font's, which no other font's letter would match; a capital's accent may overlap its top, as a cell has no room above it |
| 2026-12-24 | TrueType's composing still for Extended-A only | Orient Express's fonts have Latin-1; which of And Then There Were None's need it is T9's to see |
| 2026-12-24 | And Then There Were None's line written over its English | No column of its the game reads is a translation's; the cell shown is the one the game's code and its mods' scripts don't name |
| 2026-12-24 | A journal heading translated once for all its rows | The journal groups entries by their heading's text: translated row by row, one heading could become two |
| 2026-12-24 | TrueType's composing for Latin-1 as well | RulyRG, the journal's font, has 58 of Latin-1's letters, and the grave, diaeresis and acute accents |
| 2026-12-24 | A missing letter made of the font's own letter and accent before Arial | Calisto MT has every spacing accent: the letter keeps its style; Arial's sans-serif letters stand out beside it |
| 2026-12-24 | Generations' `STATES.INI` `SetText` lines translated, their commands kept | They are scans the story sets; untranslated, a translated scan would turn English when the story changes it |
| 2026-12-24 | Generations' credits written to a section added to the program read | They are strings in `sgens.exe`; a new section leaves the game's own bytes where they are, and the file in its folder unchanged |
| 2026-12-24 | An ending text's line keeps the English's middle | The game draws its lines from the left, centred by the spaces before them |
| 2026-12-24 | Generations' subtitles too long by where they're drawn | The game cuts a line at its panel's edge or its 110 letters, so the room is known; 96 of its own are already cut |
| 2026-12-24 | Clue's text files keyed by line, blank lines kept | The ticker finds a sentence by its line (a suspect's 663); a line moved would be another sentence |
| 2026-12-24 | Reluva's own English in Clue translated as it's shown, by its pattern | A network game's host sends its messages in its own English; matched where they're shown, they are the player's language whoever sent them |
| 2026-12-24 | Reluva's own lines in Clue's ticker font written without an apostrophe or brackets | The font has neither, nor anything to build them of: *Please Enter the Address of the Host*, *Den: 2/4* |
| 2026-12-24 | A Clue label too long only past its box and its English | Some of the game's own are over their boxes; the English is what its boxes were made to hold |
| 2026-12-24 | The translator's tools take `-game` | Clue's CD holds the US set and the UK set, whose English differs; a pack is the set's |
| 2026-12-24 | The Fallen's scripts' strings UTF-8, their natives counting letters | A translation's letters are past ASCII; the game's English is ASCII once its curly quotes and dashes are the fonts' own, so it reads as it did |
| 2026-12-24 | The Fallen's letters checked as capitals, in every font of a group | The HUD draws all its text through `Caps`, in the size its screen picks |
| 2026-12-24 | A Fallen spoken line that begins with `[` isn't a line | The game shows no such line: they are notes of what's heard |
| 2026-12-24 | The Fallen's built letters drawn with room above, raised | Its small fonts' capitals start at their glyphs' top row: an accent drawn there would cover the letter |
| 2026-12-24 | A pack's Unreal fonts in a package of their own, by the game's names | A font is an object in `Engine.u`; a package beside it, read with the game's, replaces one without the game's package changed |
| 2026-12-24 | Harbinger's labels keyed by their choice number, `CCR.ALL` written again | The menu reads a label by its choice: a label's place in its entry is what names it, and the game reads the archive's entries by its `.LST` |
| 2026-12-24 | Harbinger's menu lines and credits as text files in the pack's layer | They are strings in `DEEP.EXE`, which Reluva doesn't run; the game reads them at its start, as Generations' credits are read from a section of their own |
| 2026-12-24 | Harbinger's labels too long past 24 bytes | The game copies a label into a 25-byte buffer: its menu shows no more |
| 2026-12-24 | `HAN.FNT`'s `` @ ^ _ ` { \| } ~ `` not letters | They are other shapes (™, ©, underlined letters): a circumflex built of its `^` would be a blank |
| 2026-12-24 | T14's shots taken with the made-up pack written in each font's letters | A letter no font has, nor its parts, is the check's to name; drawn, it is a blank, which hides whether the rest is the pack's |
| 2026-12-25 | The second phase (T8 to T14) accepted | Each of the five other games shows a pack's text in Latin-script languages, seen on screen with a made-up pack; ATTWN played to each coda with one |
| 2026-12-23 | Orient Express's packs fill the tables' Translation cells as the game reads them | The game's own reading shows them, as the original program's does; no table replaced, so the mods' other changes stand |
| 2026-12-23 | A line keyed by its row's naming cells and its place among rows that share them | No column names a dialogue row alone; the place among a thread's lines changes only if lines are added to that thread |
| 2026-12-23 | A shared profile's translation is one of its mods' slots | Matching, locating and drafts are the mods'; a section of its own, a required feature, keeps an older Reluva from enabling it |
| 2026-12-23 | The launcher's progress is the release's, not the profile's | A mod's change to the text would make it the profile's; the start's log says what the profile's mods leave |
| 2026-12-23 | A pack brought up to the game keeps every line it has | An out-of-date or unknown line is the translator's work; the check names it, and deleting it is theirs to choose |
| 2026-12-23 | Too long means longer than the game's own longest English | Where the original program cuts or overflows a box isn't traced; its English is what its boxes were made to fit |
| 2026-12-23 | Exits' labels left for a later round | The original reads them (`0x416ae3`), Reluva draws none yet: a gap in the game, not in the translation |
| 2026-12-23 | The language is the profile's own choice, not one of its mods | One language at a time, never mounted as files, and above whatever the mods change |
| 2026-12-25 | T16 started with the plan's defaults | The owner said *Start T16* to the questions the plan listed |
| 2026-12-25 | Subtitles in a pack's own `subtitles.tsv`, keyed by the sound | A sound is what an engine knows as a line is said; one table of six columns keeps a line, its span and who says it together, apart from the text tables' keys |
| 2026-12-25 | A line is up at least a second and 60 ms a letter | About 17 letters a second, near the most readers are asked to keep up with; a short sound's long line would otherwise be gone before it's read |
| 2026-12-25 | Drawn over the picture by the backend, not into the game's surface | The game's own pictures, and their checksums, stay as they were, a paletted game's too; and the letters are drawn at the picture's size in every game alike |
| 2026-12-25 | A sound stopped short takes its lines | A skipped line or a scene left shouldn't leave words on screen that are no longer heard |
| 2026-12-25 | Harbinger's lines keyed by dialogue and line, not by clip | Its clips' names aren't unique (153 are used more than once), and its voice is read by the line's number; `COM02Y` has one clip more than lines |
| 2026-12-25 | The game's own lines shown with no pack, when asked | Harbinger had no subtitles: off by the game's way, unless the pack holds them; *On* shows its English |
| 2026-12-25 | A pack's line for a sound the game has no words for is shown | Where the engine can't read the words (Harbinger's two lines in broken notes), a pack fills the gap |
| 2026-12-25 | Harbinger's subtitles on its own clock | Its tools step the game without the System's clock; the overlay reads the game's milliseconds |
| 2026-12-25 | A line with no words in `subtitles.tsv` is a place, not an error | The export writes one for each sound whose words aren't on file, for a person to fill in; a table of places must read back |
| 2026-12-25 | Clue's six turn lines left out of the subtitles | The ticker shows *..., it is your turn.* as it's said, in the pack's language too: shown twice otherwise |
| 2026-12-25 | An English pack of the subtitles alone (`-spoken-only`) | An English pack has nothing to do with the game's text; its tables would only be the English again |
| 2026-12-25 | Made-up lines for sounds with no words are the sound's name | Never anyone's words: no listening, no transcribing, as the plan holds |
| 2026-12-25 | Jedi Knight's and Mysteries of the Sith's tables written at C:'s top | The program asks for a loose table there before its `resource` folder, its CD and its archives (measured): a copy there is found first, the archives and mods below unchanged |
| 2026-12-25 | A Sith string's comment dropped when it's translated | Never shown, and the line the game reads is at most 254 bytes: its room is the translation's |
| 2026-12-25 | A Sith translation with other printf arguments shown in English | The game fills them in itself; a `%s` it hasn't got reads what isn't there |
| 2026-12-25 | MotS's leading `\|` kept out of the English and written back | It is the game's mark for a line always shown, not text: a translation without it would show only with full subtitles |
| 2026-12-25 | The made-up translation keeps printf conversions | Accented, a conversion is another one, so every line with one would be refused, and the made-up pack would show none of them |
| 2026-12-26 | Elite Force's copies made in memory, over everything it mounts | The game reads its text through Reluva's own file system: nothing to write on disk, and above mods and downloads the pack's text is the one read |
| 2026-12-26 | An Elite Force file kept under its reader's size, the last lines left in English | A larger file isn't read, or stops the game: some lines in English beat none translated |
| 2026-12-26 | The lower of the two DLLs' sizes for `sp_buttontext` | With the Expansion installed both single players read the one file |
| 2026-12-26 | A `%` before no conversion is text | The PADDs' `75%/n` and `100% accurate` aren't the game's to fill in: counted, they refused a translation that kept them |
| 2026-12-26 | The third phase (T15 to T20) accepted | Clue's and Harbinger's spoken lines shown over the game from a pack, and Jedi Knight's, Mysteries of the Sith's and Elite Force's own text a pack's, each seen on screen with a made-up pack |
| 2026-12-27 | The fourth phase (T21 to T26) accepted | Every game shows a pack's text in Cyrillic and Greek, in its code page and the letters its fonts lack made of the pack's `font.ttf`, each seen on screen with a made-up pack in both scripts |
| 2026-12-27 | Midtown Madness 2's `mmlang.dll` written again with its tables in a section of their own | The new tables can be larger than the old; at the file's end they move nothing the other sections point to, and the program as loaded finds them by the resource directory, as Windows' own lookups do |
| 2026-12-27 | Reluva's font draws a pack's letters for every screen while a game runs | It is one font, drawn by code point from every screen; the letters it lacks are built or made once and kept, and taken back at the game's end |
| 2026-12-27 | A tune file's list item with a `\|` shown in English | The game splits the list by `\|`: the translation would become two names and shift the rest |
| 2026-12-27 | Alpha Team's translation with a `[` shown in English, its made-up lines in `«»` | The game hides what follows a `[` up to a `]` (measured): the line would show in part, or not at all |
| 2026-12-27 | Every Alpha Team font given every letter a pack needs | Which font draws which line isn't known: a letter one font lacks would be drawn as nothing wherever that font draws it |
| 2026-12-27 | Alpha Team's fonts' page 1 written again, page 0 kept | The code page's other letters are its bytes from 128, all on page 1; page 0's ASCII is every code page's |
| 2026-12-27 | Yahtzee's pack over its English program, in the pack's code page | Its three editions differ only in their resources; a pack is a language beside them, and the English's are the ones a pack's table names |
| 2026-12-27 | Yahtzee's menus written as code-page bytes in UTF-16 units | Its program builds its menus from the template by keeping each unit's low byte (0x40aebb) |
| 2026-12-27 | Yahtzee's file-name strings left out of a pack | They name the program's files: a translation of one would lose the file |
| 2027-01-02 | A clipping's photograph in Orient Express isn't a line | It names the picture the scrapbook loads: translated, the clipping shows none |

| 2026-12-27 | The Need for Speeds' text written into a folder of its own, over the game as a mod's layer | The programs read their files from disk; a layer above the mods is read first, and the install and mods aren't changed |
| 2026-12-27 | NFS III's titles' alphabet the pack's capitals, the least used left out past 45 | The program makes the titles' glyphs from that one string into a table of 46 (0x4d9484); a letter left out is a space, which the host names |
| 2026-12-27 | NFS III's copy of `arial10b` given only the bytes the text draws past 0x7F | The program copies its glyphs into a texture with room for about 218 of them (0x4d92ad): a letter past it isn't drawn |
| 2026-12-27 | A font's own glyph kept where the pack has no letter for its byte | NFS II SE stopped in its menus with `swiss36`'s `Ö` emptied |
| 2026-12-27 | NFS II SE's `swiss36` written as `swiss36a` | Its 20 glyphs are `swiss36a`'s, the same: written alone, it hasn't the letters a pack's size-36 lines need |
| 2026-12-27 | A Need for Speed table kept as the game's where no line changes | Written again it isn't byte for byte the game's, which changed NFS III's main menu with the English as a pack |
| 2026-12-27 | The fifth phase (T27 to T32) accepted | Midtown Madness 2, LEGO Alpha Team, Ultimate Yahtzee and both Need for Speeds show a pack's text in Latin, Cyrillic and Greek, each seen on screen with a made-up pack in each script |
| 2026-12-27 | The sixth phase: more languages (T33 to T37) | The owner's choice: Central European languages through Windows-1250 in the games given bytes, where T32 found their letters `?`, and text the player types in each script |
| 2026-12-28 | The sixth phase (T33 to T37) accepted | The games given bytes show a Central European pack's letters through Windows-1250, and eight games take a name typed in the pack's letters; what's left (Elite Force's menu fields past 0x7F, Mysteries of the Sith's name, the Need for Speeds' name entry) is recorded in T37 |
| 2026-12-28 | The seventh phase: closing the gaps (T38 to T44) | The owner's choice: what earlier phases left in the games here, two of the content system's carried items among them, before new engines or scripts |
| 2026-12-29 | Holomatch's fields draw a pack's letters past 0x7F, and the Sith games' name check takes the letters T38 found refused | The owner's choice, where the original programs very likely draw nothing and refuse them: the picture repeated in t for those fields (T39), and the check patched by Reluva, keeping what a folder's name can't hold and the trailing space (T40) |
| 2026-12-30 | The eighth phase (T45 to T51) accepted | Scooby-Doo, The Mystery of the Mummy, SimAnt and The Crystal Key take mods and show a pack's text, each seen on screen with a made-up pack in each script; T51 reran every game's steps and recorded what each mismatch came from |
| 2026-12-30 | The ninth phase: the owner's files (T52 to T58) | The owner's choice, with every supported game's files in one folder: the steps that waited for files, what T51 left for the owner, and Birth of the Federation and New Worlds |
| 2026-12-31 | The ninth phase (T52 to T58) accepted | The steps that waited for the owner's files run against them, And Then There Were None's route found again, and Birth of the Federation and New Worlds take mods and show a pack's text, each seen on screen with a made-up pack in each script; T58 reran every game's steps and recorded what each mismatch came from |
| 2026-12-31 | The tenth phase: closing the gaps again (T59 to T66) | The owner's choice, of four: lines held against their room where the checks don't yet, and the content system's two items carried since Phase 6, before words in pictures and films, new scripts or new recordings |
| 2027-01-01 | The tenth phase (T59 to T66) accepted | Lines held against the room they're drawn in, in Birth of the Federation, New Worlds and the places T59 found unmeasured, with the made-up padding wrapping as a translation would; identical files shared on disks that clone; a real mod's installer (EA's NFS III car) brought in end to end; T66 reran every game's steps and recorded what each mismatch came from |
| 2027-01-01 | The eleventh phase: the places still unmeasured and unseen (T67 to T71) | The owner's choice, from what needs nothing of the owner's: the rooms the games' data gives but the checks don't hold, Reluva's own lines, and every measured place seen on screen, as T66's shot of Clue found a label the check missed |
| 2027-01-01 | T69 takes the other rooms T67 found | The owner's choice: the rooms the code or data gives in eight games, in no item of the plan, held in T69 with Reluva's own lines, as they're measured the same way |
| 2027-01-02 | The eleventh phase (T67 to T71) accepted | The rooms the games' code and data give held, the Need for Speeds' among them, and Reluva's own lines measured; each measured place of the shots' games seen on screen, and each shot matched to what the check reports; T71 reran every game's steps and recorded what each mismatch came from |
| 2027-01-02 | The twelfth phase: the gaps the shots left (T72 to T77) | The owner's choice, from what needs nothing of the owner's: lines told but never drawn, what the shots showed that the check doesn't say, the places no shot reached, and Reluva's own English |
| 2027-01-02 | Orient Express's exit labels behind the developers' code are left out, as not drawn | The owner's choice (T72): no player sees them without F12 and the code; they're listed apart with the other lines never shown |
| 2027-01-02 | Birth of the Federation's save page drawn by its screens tool, Save Game still dimmed | The owner's choice (T72): the engine can't play a game yet, so the menu doesn't offer to save one |

## Sources and checks

- **Confidence:** confirmed, for what the files hold (read from the
  English 1.0 install), and from the code, for what Reluva does with
  them; what the original program does with the Translation columns
  but the title's is inferred.

### What Orient Express has

Read from the English 1.0 install on 2026-12-23, with the format as
[motoe/formats/text.md](../engines/awe/games/motoe/formats/text.md)
gives it.

**The game was made to be translated.** Its text is in UTF-16 tables
under `Text/`, and each column of text has a *Translation* column beside
it, `0` throughout the English release. The columns not to translate are
headed *Do Not Translate*. Where a Translation cell isn't `0`, Reluva
shows it in place of the English (`translated` in
`game/scene_interface.cpp`, `DialogueTables::translation`). So does the
original program: each table's reader compares the cell with `L"0"`
(at `0x48b0a0`) before taking it, in those of `interface.txt`
(`0x4018be`, `0x402234`, `0x402298`, `0x416a46`), `navigation.txt`
(`0x416b9a`), the journal (`0x41edea` for `challenge.txt`), `itemlist.txt`
(`0x420b7d`, `0x420c07`, `0x420c6e`) and the act dialogue (`0x422615`).
Seven more such checks (`0x439635` to `0x439802`) aren't matched to a
table yet, likely the other journal tables. `navigation.txt`'s reader
takes a Translation only longer than one letter.
Filling those columns is enough for a translation, without replacing
whole tables, whose other columns are the game's scripts.

| Where | What | Translation column read by Reluva |
|---|---|---|
| `Text/Dialogue/` (17 tables) and `Text/Movies/` (23) | 3,405 spoken lines, 44,122 words: the dialogue box and the movies' subtitles | yes (*Line Translation*) |
| `Text/itemlist.txt` | 150 items: a description, an examined one and a flipped one | yes |
| `Text/Scrapbook/` (9 tables) | the journal: suspects, clippings, timetable, instructions | yes |
| `Text/interface.txt` | 57 strings of the menus and boxes, the window's title | yes |
| `Text/navigation.txt` | 60 exits' labels (*To Salon Car*) | filled, but not shown: Reluva doesn't draw exits' labels yet ([motoe's known differences](../engines/awe/games/motoe/KNOWN_DIFFERENCES.md#exits-labels)) |
| `Text/Dialogue/Events/` (561 files) | script events, no text | — |

**The letters.** The English lines already hold `àäçèéíñü‘…`. The text
is drawn in the game's own TrueType fonts, Calisto MT for nearly all of
it (dialogue, journal, menus, items), Arial and Arial Narrow for a
little, Times New Roman for the clippings:

| Font | Western European (Latin-1, 96) | Central European (Latin Extended-A, 128) |
|---|---|---|
| Calisto MT (`CALIST.TTF`) | 95 | 6 |
| Arial, Arial Narrow | 96 | 128 |

So French, German, Spanish, Italian, Portuguese, Dutch and the Nordic
languages need nothing more. Polish, Czech, Hungarian, Romanian,
Croatian and Turkish need the rest, which Reluva makes of Calisto MT's
own letters and accents, or draws in Arial, unless the pack brings a
font ([Letters the font lacks](#letters-the-font-lacks)). The one
Latin-1 letter Calisto MT lacks is `·`, which no English line has.

## Used by

The `awe` engine's
[Murder on the Orient Express](../engines/awe/games/motoe/README.md)
and [And Then There Were None](../engines/awe/games/attwn/README.md):
its start (`awe/translation.h`) and the shared tools
(`reluva-tool translation-export`, `translation-check`). The
`stgenerations` engine's
[Star Trek Generations](../engines/stgenerations/README.md): its start
(`stgenerations/translation.h`) and `play --translation`. The `clue`
engine's [Clue](../engines/clue/README.md): its start
(`clue/translation.h`), Reluva's own English (`clue/own_text.h`) and
`game-run -translation`. The `unreal` engine's
[The Fallen](../engines/unreal/games/ds9fallen/README.md): its start
(`unreal/translation.h`), its canvas's letters (`formats/font.h`) and
`unreal play ... translation`. Subtitles over the game: the shared
`common/subtitles.h` and `graphics/subtitle_overlay.h`, the SDL
backend's overlay, the launcher's Subtitles list, and Clue's butler
(`clue/game/play.cpp`, `game-run -subtitles`).
