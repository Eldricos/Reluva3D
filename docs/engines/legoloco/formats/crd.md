# LEGO Loco: postcards (`.crd`)

> **Status:** decoded · **Code:** `src/engines/legoloco/formats/postcard.cpp` · **Checked on:** the CD's 549 `Easter` cards and 99 reply lists in its nine languages, and cards made and sent in the game, version 1.0.18.2 (December 2026) · **Confidence:** from the code unless marked

## Overview

A postcard is a file of 920 bytes: the game's card record, written
straight from memory (`0x442ae0`, read back by `0x442b50`), so bytes it
never set keep what the memory held: `0xCD`, the fill of Visual C++'s
debug heap, in the CD's cards. It holds who the card is to and from, a
message, a stamp, a background, and up to 128 stickers, each a clip art
picture placed on the card.

Where cards are kept, under `art-res\PostBag`:

| Folder | Cards |
|---|---|
| `Easter\<language>` | the CD's, by language (`Eng`, `Dan`...), named from `0910000.crd`, and the [replies](#replies) to cards posted to its characters |
| `Sort\Out` | posted, waiting for a mail train to collect them |
| `Sort\In` | received, numbered from 10000 *(seen, not traced)* |
| `Album` | filed in the album, with an index in `AlbIndex` |
| `Att_Out`, `Att_In` | on their way to and from another player: the files the game sends and asks for |

A file is named by its card's number, seven digits (`%07d.crd`).

## Layout

Numbers little-endian.

| Offset | Size | Value |
|---|---|---|
| `0x00` | 2 | `0x66`: the game refuses a card without it |
| `0x04` | 4 | the number of the player who made it: a profile's own number (its `+0x18`, `0x442880`), given from `LEGO.INI`'s `[CLIENT]` `NextId` when the profile is made, 1 again past 999 (`0x452f19`), and the first three digits of its album's and cards' files (`%03d%04d`, `0x453334`) *(from the code)*; `0x5d` in the CD's cards |
| `0x08` | 4 | the card's number, as its file is named |
| `0x0c` | 21 | the addressee's name, ending in 0: `Anyone`, or a player of a network game |
| `0x21` | 21 | the sender's name, ending in 0 |
| `0x36` | 2 | set on a card that came with its own file in `Att_In`: filing it deletes that file and clears this (`0x42d931`) *(from the code)* |
| `0x38` | 4 | 0 when the card's attachment (`0x36`) is a sound, a `.wav`, which the editor loads as one (`0x419ed4`, `0x419f02`); 1 otherwise, and on a new card (`0x442876`) *(from the code)* |
| `0x3c` | 3 | the card's colour, red, green and blue: the editor's colour buttons set it (`0x4183ec`), and the card is filled with it, under its background and stickers (`0x4438bf`) *(from the code)*; `57 63 d5`, a blue, on one of the CD's cards, 0 on the others |
| `0x3f` | 80 | the message, ending in 0; `...?` when none was written |
| `0x8f` | 1 | the stamp: clip art `S0nnn`'s number; 0 for none |
| `0x90` | 1 | the background: clip art `Rdnnn`'s number; 0 for none |
| `0x91` | 1 | the background's digit `d`, plus one |
| `0x92` | 768 | 128 stickers of 6 bytes |

### A sticker

| Offset | Value |
|---|---|
| 0 | its set: the clip art's category (high five bits) and digit (low three) |
| 1 | its number in the set, from 1; 0 for a slot not used |
| 2 | its centre's x, halved |
| 3 | its width, in pixels |
| 4 | its centre's y, halved |
| 5 | its height, in pixels |

The editor fills the slots in order, and when one's removed the rest
move down (`0x442e00`): the used ones come first, but every slot is
looked at (`0x442d30`, finding the sticker at a point, the last first).
The width and height are the picture's, as placed (`0x41c3c7`).

### The clip art's names

A sticker's set and number, a stamp and a background name a picture in
`art-res\Clipart` or the resource file's `CLIPART` folder (`0x445700`),
by the category `c` and digit `d` of the set and the number `n`:

| Category | Name | Example |
|---|---|---|
| 0 to 15 | `c` as a hex digit, `d`, `n` in three digits | 13, 1, 4: `d1004.bmp` |
| 16 to 25 | the letter `c` + `0x58`, `d`, `n` | 16, 0, 10: `h0010.bmp` |
| 26 to 29 | the letter `c` + `0x5a`, `d`, `n` | |
| 30 (backgrounds) | `R`, `d`, `n` | 30, 0, 2: `R0002.bmp` |
| 31 (stamps) | `S0`, `n` | 31, 30: `S0030.bmp` |

The files' own names on the CD mix cases (`D1004.BMP`, `00002.bmp`); the
game's are as the table writes them.

## Behaviour

Sent between players: a card posted to another player in a network game is collected by a
mail train and arrives in their `Sort\In`
([running.md](../systems/running.md#network-play)). On the way the game
sends a compact form of the record (its fields, then a count and only
the stickers used; read back into a card by `0x4428e0`), and the
receiver asks the sender (message `0x3ed`) for any clip art picture the
card names that it doesn't have (`0x438faa`), which comes in pieces
(message `0x3fc`, `0x439df0`).

### Replies

A card can be posted to one of the game's characters, and one of the
CD's cards comes back from them. Each language's `Easter` folder has
the three files for it, all on the CD; the game only reads them
(`easter.usr` is opened to read, `0x443342`) *(from the code)*:

| File | Holds |
|---|---|
| `easter.usr` | the characters' names, one a line in capitals: `TRAIN DRIVER`, `NESSY`, `THE SKELETON`... in English, eleven in each language. The game keeps 16, each cut at 12 letters (`0x443260`) |
| `<n>.crd` | the cards the nth name answers with, by number: a count in two digits, then a number a line (`06`, `0910010`...) |
| `<n>.rsp` | the messages put on them: a count in two digits, then a message a line |

Lines end in CR LF, and the count's own line is the first four bytes
*(from the code)*.

When a card is posted, the game looks for its addressee in
`easter.usr`, exactly, case and all; at the nth name it reads `<n>.crd`
and `<n>.rsp` (named by `0x445620`, `.crd` or `.rsp` after the number),
picks a line of each at random (`rand() / (32767 / count)`), and loads
the card numbered on it from the same folder (`0x43e900`). The card's
sender becomes the name the card was posted to, its attachment is
cleared and its message is the picked one, with these marks in it
(`0x43ecdf`) *(from the code)*:

| Mark | Becomes |
|---|---|
| `/?` | the player's name, and a space |
| `/n` | a line break |
| `//` | a `/` |

A message that comes to 80 letters or more doesn't fit: the game picks
again, card and message, up to 20 times, and keeps the last, cut at 79
*(from the code)*. Up to three replies are handed to a piece the game
makes for them, one of three picked at random (`0x43e747`) *(from the
code)*; that this happens as the mail train takes the cards away from
the board is *(inferred)* from where it's called (`0x43e588`).

The count, not the number of lines, is what the game picks from. They
differ in three of the CD's files: English `2.rsp` (10, with 9 lines),
Swedish `7.rsp` (9, with 8) and Norwegian `4.rsp` (15, with 16). Where
the count is larger, the extra pick finds no line and the message is
empty *(inferred)*. A name posted to that isn't in `easter.usr` gets no
reply: the files it would name don't exist *(inferred)*.

Every number in the lists names a card in its folder. The lists and the
cards are the same in every language, the cards' own messages in
English, which the reply's replaces; the messages and names are each
language's own *(seen, not traced)*. The English folder also has `2 (2).rsp`,
`2 (3).rsp` and `2 (4).rsp`, copies the game never opens, by the names
it builds *(from the code)*.

### How a card is drawn

The game fills the card with its colour (a solid brush of `+0x3c`'s
three bytes), or with white (the stock white brush) when the caller
says not to, likely for the back, then draws its background and
stickers over it (`0x4438bf`, `0x4438f7`) *(from the code)*. In a
recording of the original at 1280 by 1024, the Postcard Editor's
screen, its colour buttons, a card turned light blue and its back with
the stamps came out as Reluva draws them (the light blue 97, 188, 255
there, 107, 194, 255 in Reluva, the video's compression between) *(seen,
not traced)*.

## In Reluva

- `src/engines/legoloco/formats/postcard.cpp`: `parsePostcard` reads a
  card into `Postcard`, its colour and its stickers the slots used; `clipArtName` names
  a picture by its set and number; `parseReplyList` and
  `parseReplyNames` read the replies' lists and `easter.usr`.
- `reluva-tool legoloco crd <file | game folder>` prints a card, or
  every card in a copy, with its pictures' files, marking any the
  resource file doesn't have; and each reply list with the name it
  answers, its messages, and any card it names that isn't there.

## Sources and checks

- **Where the facts come from:** `loco.exe`'s card class: its saving and
  loading, making a new card, adding, finding and removing a sticker,
  the copy from the compact form, the clip art names, the network
  code that looks for a received card's pictures, and the replies'
  reading of `easter.usr` and the lists. The folders and
  numbers in Sort\In were seen in a network game played in Reluva.
- **How it was checked:** `reluva-tool legoloco crd` reads the CD's
  549 cards in nine languages and a card made, posted and received in
  a network game played in Reluva: every sticker, stamp and background
  names a picture in the resource file. It reads the 99 reply lists, and
  every card they name is there. The install's `Easter` folders hold the
  same files as the CD's, by name. The unit tests (`legoloco.unit.postcards`) read
  a card built in the test, refuse a damaged one, check the names of
  each category, and read reply lists and names made up in the test.

## Open questions

- Which pieces carry the replies (resources `0x1804`, `0x1806` and
  `0x1808`), and whether a reply arrives in the game as the code
  suggests: not yet tried, by posting a card to a character, in the
  original or in Reluva.
