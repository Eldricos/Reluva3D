# Windows Write documents (`.wri`)

## What it is

The documents of Write, the word processor that came with Windows 3.x and
before: many games' readmes. `src/common/winwrite.cpp`
(`winwrite::readDocument`) reads them, and `src/image/write_html.cpp`
(`image::writeDocumentHtml`) makes a web page of one, since few computers
have a program that opens them.

## What Reluva supports

- **The launcher** shows a game's `.wri` in the player's browser, as a
  page it makes in the `documents` folder with Reluva's settings
  (`maintenance::documentToOpen`). `reluva-tool wri-html` makes one by hand.
- **Text:** fonts, sizes, bold, italic, underlined, raised and lowered.
- **Paragraphs:** alignment, indents, line spacing, page breaks.
- **Pictures:** metafiles, bitmaps of one bit a pixel, and OLE objects that
  show themselves as a metafile or a DIB, at the size they were given.

**Left out or changed on the page:** a header and footer are there once, at
the top and end, without the page's number; tabs stop every half inch, not
where the document sets them; the paper's size and margins, but for the
text's width. A bitmap with colours has the original display's, which
aren't in the file: it's named as a picture that can't be shown, and so is
an object that's shown any other way.

## The format

Little-endian, in pages of 128 bytes. Lengths are in twips (1,440 to the
inch).

**The header**, by its 16-bit words:

| Word | Contents |
|---|---|
| 0 | `0xBE31`, or `0xBE32` with OLE objects |
| 1 | 0 |
| 2 | `0xAB00` |
| 7, 8 | where the text ends in the file |
| 9 | the page the paragraphs' formatting starts at |
| 10 | the page after it |
| 11, 12 | the section's page, and its table's: the same if there's none |
| 14 | the fonts' page |
| 48 | the pages in the file; 0 in Word's files |

**The text** starts at byte 128, in Windows' characters: 13, 10 ends a
paragraph, 12 a page, and 9 is a tab.

**Formatting** is in pages, the characters' from the first after the text,
then the paragraphs'. Each has the place its first stretch starts, then for
each stretch its end (32 bits) and where its properties are, counted from
byte 4 (`0xFFFF`: the usual ones); the last byte is how many there are.
Properties are a length and that many bytes, laid over the usual ones:

| Characters' byte | Contents | Usual |
|---|---|---|
| 1 | bit 0 bold, 1 italic, the rest the font's low six bits | 0 |
| 2 | size in half points | 24 |
| 3 | bit 0 underlined, bit 6 the page's number | 0 |
| 4 | the font's three high bits | 0 |
| 5 | half points raised, or lowered if negative | 0 |

| Paragraphs' byte | Contents | Usual |
|---|---|---|
| 1 | left, centred, right or both (0 to 3) | 0 |
| 4, 6, 8 | right indent, left, and the first line's from the left one | 0 |
| 10 | line spacing | 240 |
| 16 | bits 1 and 2 a header or footer, bit 0 which; bit 4 a picture | 0 |
| 22 | tabs | none |

**The fonts:** how many, then each one's length, family (Windows' `FF_`
numbers) and name. A length of `0xFFFF` goes on to the next page.

**The section:** its length, and at 15 the text's width, usually 8,640.

**A picture** is a paragraph: a header of 40 bytes, then its data.

| Byte | Contents |
|---|---|
| 0 | `0xE3` a bitmap's bits, `0xE4` an OLE object, else a metafile's mapping mode |
| 2, 4 | a metafile's size, in hundredths of a millimetre |
| 8 | its distance from the margin |
| 10, 12 | its size |
| 14 | the data's length in older files |
| 16 | a bitmap's `BITMAP`; for an object, the data's length (32 bits) |
| 30 | the header's length |
| 32 | the data's length (32 bits), but for an object |
| 36, 38 | how much it's scaled, in thousandths |

**An object** is as OLE 1 saves one: the version, a form (1 linked, 2
embedded, 3 only shown), its class. Linked and embedded ones go on with
their topic, item and own data, then a second version, form and class.
Then come a size, the length and the bytes of what shows it: for the class
`METAFILEPICT`, 8 bytes and a metafile.

**Pictures there twice.** In SimAnt's readme each picture is a metafile
with no size (bytes 10 and 12 are 0, mode `0x88`), then the same one as an
object. The text speaks of one, so Write must show only the object, and the
other is for Write 3.0 *(inferred)*. A metafile with no size is left out
just before an object, and otherwise shown at its own.

## Sources and checks

- **Where the facts come from:** Microsoft's *Windows 3.1 Programmer's
  Reference, Volume 4: Resources*, chapter 8, "Write File Format"; for
  objects, its
  [Object Linking and Embedding (OLE) Data Structures](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-oleds/).
- **How it was checked:** `common.unit.old_documents` reads a document made
  in the test, with every kind of formatting and picture above, then cut
  short and with each byte damaged. By hand, SimAnt's `README.WRI` (143 KB:
  149 paragraphs, two of them pictures) was read whole, and its page looked at in
  a browser. Embedded and linked objects, headers, footers and bitmaps
  haven't been tried from a real document.
- **Confidence:** published unless marked.

## Used by

- **`simant`**: its `README.WRI`, from the launcher.
