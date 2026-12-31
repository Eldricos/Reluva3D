# Windows Help files (`.hlp`) and Viewer books (`.mvb`)

## What it is

The help files of Windows 3.0 to 98, compiled by Microsoft's help compilers. The books of Microsoft's
Multimedia Viewer are the same with more in them. Read by
`src/common/winhelp.cpp` (`winhelp::readHelp`, `readPicture`);
`src/image/help_html.cpp` (`image::writeHelpHtml`) makes a web page of one.

## What Reluva supports

Help files of Windows 3.0 and later: topic titles, text, links, numbered
pictures (`|bm<n>`), local contents from a companion CNT, keyword targets
from `|KWBTREE` and `|KWDATA`, and the numbers a program asks for topics
by (`|CTXOMAP`). [Windows 3.0's](#windows-30) differ in several ways.
[Viewer books](#viewer-books) are read as text too, their windows left
out but for pictures.
A help file is shown over the game by `HelpViewer`; a document with the
ending `.mvb` opens from the launcher as a web page, as a
[Write one](winwrite.md) does. `reluva-tool help-html` makes the page of
either by hand.
The viewer uses its own fonts and searches decoded topic text.
Windows metafiles that are one whole bitmap give that bitmap; others are
[played](graphics/metafile.md) at the size they ask for. Picture hot spots, font
records and macros remain outside the supported subset.

## The format

### Layout

Little-endian throughout.

**The file** starts with a 16-byte header: magic `3F 5F 03 00`, where
its directory starts, the first free block (-1) and the file's size.

**Internal files.** The file holds a small file system. Each internal
file starts with 9 bytes, the space reserved and used (32-bit each) and
a flags byte, and then its contents. The directory is one of these: a
B+ tree of names (`|SYSTEM`, `|TOPIC`, `|PhrIndex`, `|bm0`...), each
with the offset of its file.

**B+ trees** have a 38-byte header:

| Offset | Contents |
|---|---|
| 0 | magic `0x293B` |
| 4 | page size (1,024 for the directory) |
| 6 | 16 bytes: the key's form (`z4`: a name, then a 32-bit value) |
| 26 | the root page |
| 32 | levels |
| 34 | entries |

Then the pages. An index page starts with 6 bytes: something not
known, its entries and its first child. A leaf page starts with 8
bytes: something not known, its entries, the previous leaf and the
next (-1 at the ends). Reluva goes down the first children to the first
leaf, then along the leaves.

**`|SYSTEM`**: magic `0x036C`, the minor version (33 here: help
compiler 4), major (1), the date compiled and flags. Flags 4 or 8:
the topics are compressed, in 4 KB or 2 KB blocks. Minor 16 and before
is [Windows 3.0's](#windows-30). Then, from Windows 3.1 on, records of a
type and a size (16-bit each) and their data. Type 3 is the topic offset
the contents are at; without one, they're the first topic.

**`|TOPIC`**: blocks, each a 12-byte header (the last topic link, the
first, the last topic header) and then the records. Compressed blocks
are LZ77, unpacked to up to 16 KB. A record's place is its block's
number times 0x4000 plus its offset in the unpacked block, header
counted. The first record is at 12. In a file that isn't compressed a
block is 4 KB long and holds its records as they are, but the places are
still counted by 0x4000 a block.

**`|FONT`** in help compiler 3's form: how many names and fonts, where the
names and the fonts start (16-bit each), the names, each as long as the
others, and the fonts, 11 bytes each, the name's number the fourth. Only
one thing is taken from it: which fonts are Symbol, whose 0xBE is a long
line, and is read as a dash.

**LZ77** (the help compiler's): a flag byte, then eight items, its bits
lowest first. A 0 bit is a byte as it is. A 1 bit is a 16-bit word:
(length - 3) in its top 4 bits, (distance back - 1) in the other 12.

**Records** (topic links) are a 21-byte header:

| Offset | Contents |
|---|---|
| 0 | the record's size |
| 4 | LinkData2's size unpacked |
| 8 | the previous record |
| 12 | the next (-1 at the end) |
| 16 | LinkData1's size, header counted |
| 20 | type: 2 a topic's header, 0x20 text, 0x23 a table |

Then LinkData1 and LinkData2. When LinkData2 is shorter than its
unpacked size it's phrase-compressed.

- **A topic's header** (type 2): LinkData1 holds the topic's numbers.
  Among them, at 16 and 20, are where its non-scrolling region starts
  and where its scrolling part starts. LinkData2 holds its title, up to
  a 0. In this file the non-scrolling region is a row of buttons'
  names (CONTENTS, BACK, NEXT...), which Reluva leaves out.
- **Text** (0x20) and **tables** (0x23): LinkData2 is the words, a 0
  between each piece. LinkData1 is the layout: the topic's size so far
  and this record's (compressed numbers), for a table its columns, and
  then for each paragraph its layout (4 bytes, a 16-bit word saying
  which of spacing, indents, a border and tab stops follow) and its
  commands. The pieces of text and the commands take turns: a piece,
  then a command.

| Command | Meaning | Bytes after |
|---|---|---|
| `0x80` | a font | 2 |
| `0x81` | a line break | |
| `0x82` | the paragraph's end | |
| `0x83` | a tab | |
| `0x86`-`0x88` | a picture (in the line, left, right): a kind (3 a picture, `0x22` one with hot spots, 5 a window a program draws), its size (signed), the hot spots' count for `0x22`; a picture's data is a 16-bit source (0: the file's `\|bm` pictures) and its number | the size |
| `0x89` | a hot spot's end | |
| `0x8B`, `0x8C` | a space, a hyphen, that don't break | |
| `0xC8`, `0xCC` | a macro | a 16-bit size, then it |
| `0xE0`, `0xE1` | Windows 3.0's pop-up and jump: the topic's number | 4 |
| `0xE2`, `0xE3`, `0xE6`, `0xE7` | a pop-up and a jump (the last two without the link's font): the hash of the topic's context name; the link's words run to the next `0x89` | 4 |
| `0xEA`-`0xEF` | to another file | a 16-bit size, then it |
| `0x20`, `0x21` | a field | 4, 2 |
| `0xFF` | the end | |

**Compressed numbers**: the lowest bit of the first byte says which
form. A word is 1 byte (value / 2) or 2 bytes (value / 2). A long is 2
or 4 bytes. The signed forms subtract 0x40, 0x4000 or 0x40000000.

**Hall compression** (`|PhrIndex`, `|PhrImage`): the phrases. `|PhrIndex`
is a 28-byte header (entries at 4; the image's size unpacked and packed
at 12 and 16; a bit count in the low 4 bits of the word at 24) and then
the phrases' lengths in a stream of bits, read from 32-bit words lowest
bit first. Each length is 1, plus `1 << bits` for every 1 bit before a
0, plus then `bits` more bits, each adding 1, 2, 4... `|PhrImage` is the
phrases one after another, LZ77-packed when its two sizes differ. In
LinkData2:

| Byte | Meaning |
|---|---|
| even | phrase byte / 2 |
| low bits `01` | phrase 128 + (byte / 4) x 256 + the next byte |
| low bits `011` | the next byte / 8 + 1 bytes as they are |
| low bits `0111` | byte / 16 + 1 spaces |
| low bits `1111` | byte / 16 + 1 zeros |

**Windows 3.1's own compiler** kept `|Phrases`, packed: how many (16-bit),
`0x0100`, the phrases' size unpacked (32-bit), where each starts and where
the last ends, as in [Windows 3.0's](#windows-30), and then the phrases,
LZ77-packed. LinkData2 uses them as Windows 3.0's does.

**Text.** Reluva decodes the Western Windows-1252 character set into UTF-8
and keeps the accented letters in titles, body text, contents and keywords.
Quotes, dashes, ellipsis, bullets and common marks use ASCII equivalents.

### Links

A jump names its topic by the 32-bit hash of the topic's context name.
Two B+ trees turn that into a topic:

- `|CONTEXT` (key form `L4`): a hash and its topic offset.
- `|TTLBTREE` (`Lz`): each topic's offset and its title, in the topics'
  order.

The topic is the last whose offset is at or before the hash's. All 468
jumps in `MM2HELP.HLP` are found in `|CONTEXT` (167 entries); 465 land
exactly on a topic's start; `|TTLBTREE`'s 183 entries are its 183
topics. Reluva's reader marks a link's words in the topic's text with
the topic it goes to (`winhelp.h`'s marks), and a picture's place with
its number.

### Contents and keyword index

A companion CNT lists headings and topics as `depth label` or
`depth label=context`, with depth starting at 1. Local context names
are folded to the same case and hashed with a multiplier of 43.
Letters A through Z map to 17 through 42, digits 1 through 9 to their
value, zero to 10, period to 12, and underscore to 13. The resulting
32-bit hash resolves through `|CONTEXT`, just like an in-page jump.

The `|KWBTREE` leaves (key form `F24`) store a zero-terminated keyword,
a 16-bit target count and a 32-bit byte offset into `|KWDATA`. Each
target is a 32-bit topic offset, resolved through `|TTLBTREE`. The
English Yahtzee file has 13 keywords and one target per keyword.
The reader accepts multiple topic targets and skips macro references.
The fields and context name hashes were checked against the English
`YAHTZEE.HLP` and `YAHTZEE.CNT` supplied on the disc.

### Numbers for programs

A program asks `WinHelp` for a topic by a number (`HELP_CONTEXT`).
`|CTXOMAP` is how many there are (16-bit), then for each the number and the
topic's offset (32-bit each).

### Windows 3.0

`|SYSTEM`'s minor version is 15. What differs:

- **`|TOPIC`** is in 2 KB blocks and never compressed, whatever the flags
  say. A record's place is simply where it is in the file, and its
  "previous" and "next" are how far back and on those are, any block header
  between them counted.
- **A topic's header** has 12 bytes in LinkData1, with no regions; the
  topics before and after it in a browse sequence are among them, unused
  here.
- **Text** is type 1. Its layout is without the size of its own text.
- **`|Phrases`**, unpacked: how many (16-bit), `0x0100`, where each phrase
  starts and where the last ends (16-bit, counted from the first of these),
  then the phrases. In LinkData2 a byte `b` from 1 to 15, with the one
  after it, gives a number: `(b - 1) * 256` plus the second. Half of it is
  the phrase; if it's odd, a space follows. Every other byte is itself.
- **Links** (`0xE0`, `0xE1`) give a topic's number. `|TOMAP` holds each
  number's topic offset (32-bit): 0 is the contents, 16 the first topic,
  and 1 to 15 hold nothing.
- **Pictures** are named `bm<n>`, without the bar.
- **`|TTLBTREE`** leaves out the topics that have no title, so Reluva
  counts topics by their records.

### Viewer books

Multimedia Viewer 2's, `|SYSTEM`'s minor version 27. What's added:

- **Headings.** A topic is a whole chapter. `|1KWBTREE` and `|1KWDATA`,
  `|2KWBTREE`, `|3KWBTREE` and so on list the headings of each level, in the
  keyword index's form; each target is where in the text the heading is.
  `|0KWBTREE` is the index the reader is shown. Reluva starts a topic of its
  own at each heading, and lists them as the contents.
- **A place inside a topic** is its block's number times 0x8000, plus the
  letters in the block's records before it: each record of text says how
  many it counts for, its LinkData1's second number.
- **Files with names.** The directory holds bitmaps (`.bmp`) and other files
  as they are. `readPicture` numbers these from 0x10000, in the
  directory's order.
- **Windows** in the text (kind 5) are six bytes, 0, and then what to show,
  in words: the DLL that draws it, the window's kind and what that kind is
  told, such as `VERMONT1, DBB001, ...` with a bitmap's name. The bitmap
  is shown if the book holds it. If it doesn't, the text has `[Picture]` in
  its place, and the page says what that means. Any other window is left
  out.

### Pictures

`|bm<n>`: the help compiler's own bitmap files. Each is:

- a magic (`lP`, `0x506C`; or `lp`) and how many pictures it holds, each
  one's offset (32-bit), then each picture:
- a type (5 a device's bitmap, 6 a DIB, 8 a metafile) and a
  packing (0 none, 1 runs, 2 LZ77, 3 LZ77 then runs);
- in compressed numbers (as above): the resolution (two longs), planes
  and bits a pixel (words), width, height, colours used and important,
  the packed data's size and the hot spots' size (longs);
- where the data and the hot spots are (32-bit, from the picture's
  start), and a DIB's colours (BGR and a zero, as many as it uses).

The data unpacks to rows from the bottom, each a whole 4 bytes (2 for a
device's bitmap). Runs: a byte with its top bit set is followed by that
many (less the bit) bytes as they are, else by one byte to repeat that
many times.

For type 8, the wrapper stores the mapping mode as a compressed word,
two 16-bit extents, and the unpacked, packed and hot spot byte counts
as compressed longs. The next two 32-bit fields locate the packed
data and hot spots. In `YAHTZEE.HLP`, the packed data is plain or LZ77.
After unpacking, a Windows metafile has a nine-word header and records
with a 32-bit word count and a 16-bit function. The rule illustrations
carry a `META_STRETCHDIB` (`0x0f43`) record with `SRCCOPY` and RGB
palette entries. Reluva extracts the full bitmap from that record, at
the bitmap's own size. A metafile without one is drawn, 96 pixels to the inch
*(guessed)*, by the function the caller gives (`image::drawHelpMetafile`).
The DIB starts 28 bytes from the record start, with the same palette
and bottom-up rows described above. The WMF header's file size excludes
some trailing bytes in the Yahtzee data.

`MM2HELP.HLP`'s 24 are all type 6 packed with LZ77: 23 at 24 bits (the
help's banner, the cars, the screens and the HUD, 385 x 206 to 640 x 480)
and an arrow at 8 bits. Each was checked by eye.

## Sources and checks

The format is described in public by Manfred Winterhoff's `helpfile.txt`,
the description that comes with his helpdeco decompiler, which Reluva's
reader follows (Reluva has none of helpdeco's code). The description
leaves a few things out, or says them in a way that didn't fit this
file. Those were settled on `MM2HELP.HLP` with a throwaway Python script:
the reader's output had to read as English all the way through, with no
command left unknown, and each of the 2,698 records' "previous" had to
be the record before it (they all are). Those things are:

- A picture's size is a signed number (the compressed 2-byte form less
  0x4000): 19 for the windows embedded in the text, 4 for a picture by
  number (`|bm22`).
- A table cell is its column (-1 ends the row), then three bytes,
  then a paragraph as anywhere else. That was measured on the file's six
  tables.

- **Windows 3.0's** are in the same description. Each was checked on SimAnt's
  `SIMANT.HLP` with a throwaway script. Its 694 records make one unbroken
  chain, each "previous" right; every text unpacks to exactly the length
  its record gives, with no command left unknown; all 380 links are numbers
  within `|TOMAP`; and all 337 numbers in `|CTXOMAP` lead to the topic whose
  title has that number in it. `|TTLBTREE` has 339 of its 344 topics. All 66
  pictures are read, and the 28 pages with any were looked at.

- **Windows 3.1's, not compressed,** was checked on SimFarm's
  `WSIMFARM.HLP`: its 61 topics read as English to their ends, each link
  leads to a topic, and its 47 pictures were looked at.
- **Viewer books,** and the packed `|Phrases`, aren't in that description.
  They were worked out on SimFarm's `SIMFARM.MVB` with throwaway scripts:
  each of its 1,322 records unpacks to exactly the length it gives; all 113
  headings are found at the places given, in the text's own words; and every
  piece of the book's text is in the page made of it, none lost. All
  133 of the page's links lead somewhere. Confirmed on that one file.
- **Confidence:** published unless marked (docs/DOCUMENTATION_STANDARD.md).
- **Yahtzee pictures.** Checked the type 8 wrapper and record bounds
  against the English `YAHTZEE.HLP`. The record fields are documented in
  the [Windows Metafile Format specification](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-wmf/).

## Used by

- **`age`**: Midtown Madness 2's `MM2HELP.HLP` (2.7 MB: 183 topics, 135 with titles, and 24 pictures), shown by the menus' Help button ([menus.md](../engines/age/games/mm2/systems/menus.md#the-navigation-bar-and-quit)).
- **`simant`**: `SIMANT.HLP` (Windows 3.0's: 344 topics, 66 pictures), when the game [asks for it](../engines/simant/systems/help.md).
- **`simfarm`**: `WSIMFARM.HLP` (Windows 3.1's, not compressed: 61 topics, 47 pictures), when the game [asks for it](../engines/simfarm/systems/help.md); and
  `SIMFARM.MVB`, the CD's manual, as a
  [web page](../engines/simfarm/systems/help.md#the-users-manual).
- **`yahtzee`** uses the English `YAHTZEE.HLP` for the game's [Help menu](../engines/yahtzee/systems/help.md).
