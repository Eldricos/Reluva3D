# Windows' code pages

## What it is

Which characters the bytes of a Windows program's text stand for. Programs
of the 1990s mostly kept text a byte to a character, by the *code page* of
the PC they ran on: 1252 in Western Europe and America, 932 in Japan. The
same bytes read by another code page are other characters, so a Japanese
game's names and text look like `‚¨“Ç‚Ý` on a Western PC.

Code page 932 is Shift-JIS with characters NEC and IBM added. It's harder
to handle than a Western one, as a character is **one byte or two**, and
the second byte can be one that means something else by itself: a
backslash (`ソ`, `表`, `能`), a letter (either case), `@`, `[`, `{` or
`|`. Code that looks for a `\` in a path, or changes a text's case, a byte
at a time, breaks such characters.

## What Reluva supports

`src/common/code_page.h` has the two, `text::CodePage::kWestern` and
`kJapanese`:

- `toUtf8` and `fromUtf8` turn whole texts, `?` standing for what the code
  page lacks. Reluva's own text is UTF-8 throughout, so a reader of a
  game's files does this first, before it looks for anything in the text.
- `nextCharacter` goes through text a character at a time, and
  `characterBytes` says how long each is.
- `firstOf`, `lastOf` and `endsWith` look for a character of one byte, and
  `toLower` changes case, without taking a second byte for one.
- `codePointOf` and `codeOf` turn one character given as a number, as
  Windows' calls that draw a character have it: the first of two bytes is
  the high one.

Other code pages aren't there. Korean, Chinese and the rest would each
need a table of their own.

## How it works

**Western** (1252) is Latin-1 but for 0x80 to 0x9f
(`src/common/text.cpp`).

**Japanese** (932):

| First byte | What |
|---|---|
| 0x00–0x7f | ASCII, a byte each. 0x5c is a backslash, though Japanese fonts draw a yen sign there |
| 0x81–0x9f, 0xe0–0xfc | the first of two bytes (a *lead byte*) |
| 0xa1–0xdf | half-width katakana, a byte each |
| 0x80, 0xa0, 0xfd–0xff | nothing in use; U+0080 and U+F8F0 to U+F8F3, as Windows has them |

- **The second byte** is 0x40 to 0xfc but for 0x7f. Windows takes a lead
  byte and whatever follows it as one character, unless that's a NUL, and
  so does Reluva: a pair that stands for nothing is one U+FFFD.
- **Two or three codes for a character.** 396 characters are there more
  than once, in the rows of the standard (JIS X 0208), NEC's and IBM's.
  Reading takes any. Writing gives the first by number, but for the rows
  that start 0xed and 0xee, NEC's copies of IBM's characters, which come
  last.
- **Letters with two cases** are the Latin ones, ASCII and full-width
  (`Ａ`, `ａ`), the Greek, the Cyrillic and the Roman numerals up to ten.
  Each pair is at one distance from the other in Unicode, so there's no
  table (`kLetters`).
- **The user's own characters**, 0xf040 to 0xf9fc, are U+E000 to U+E757,
  in order.
- **Windows' choices.** 0x8160 is U+FF5E (`～`) and 0x817c U+FF0D (`－`),
  where other systems' Shift-JIS has U+301C and U+2212.

The table is Microsoft's, as the Unicode Consortium publishes it
(`third_party/unicode/`), written into the program by the build
(`cmake/EmbedCodePage.cmake`).

**Not covered:** Windows' *best fits*, the look-alikes it writes for some
characters a code page lacks (`c` for `©`): Reluva writes `?`.

## Sources and checks

- **The table:** `CP932.TXT`, version 2.01, by Microsoft.
- **The other codes**, and which of several Windows writes:
  `bestfit932.txt`, Microsoft's table of what Windows itself does, from the
  same place.
- **Confidence:** published, but for the way a pair that stands for nothing
  is stepped over *(inferred)*: Microsoft says a call goes by the lead byte,
  not what it does when the second isn't a character's.
- **How it was checked:** each of the 65,536 codes and code points, both
  ways, against `bestfit932.txt` and, for reading, against Python 3's own
  `cp932`: no differences but the best fits (84 characters).
  `common.unit.code_page` has made-up text around the characters that
  break careless code, the doubled ones, and a count of the whole table.
- **The letters' cases** are Unicode's, by Python 3's `unicodedata`: of all
  the code page's characters only `Å` (the ångström sign) has a small
  letter that isn't in it, and keeps its case.
- **On a disc:** a name on the first CD of Galaxy Angel, a Japanese game,
  reads `お読みください.txt` ("please read").

## Used by

- [Windows stand-ins](x86/windows.md#a-japanese-pc-setlanguage), for a
  Japanese PC's calls and files.
- [CD images](cd-images.md), for the primary volume's names.
- [InstallShield cabinets](installshield.md) and
  [.Z archives](installshield-z.md), for their files' names.
