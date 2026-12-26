# XML documents (`.xml`)

## What it is

The text format of tagged elements, attributes and text that later games
keep their interfaces, string tables and settings in. Read by
`src/common/xml.cpp` (`xml::read`) into a tree: each element's name, its
attributes in order, the elements in it, its text, and the line it
starts on.

## What Reluva supports

- XML 1.0 documents that are well formed, read whole, with no DTD read:
  nothing is validated, and a `<!DOCTYPE>` is passed over, its internal
  subset too.
- **Encodings:** UTF-8 (checked: no overlong forms, no surrogates),
  US-ASCII, ISO-8859-1 and Windows-1252, by any case of their names. All
  come out as UTF-8. A document that names none is UTF-8 unless the
  caller says otherwise (`ReadOptions::defaultEncoding`), as a game's
  files are often in its code page without saying so. A UTF-8 byte order
  mark is passed over.
- **Refused, with the line:** UTF-16 and other encodings; anything not
  well formed: tags that don't match or end, an attribute given twice or
  unquoted, `<` in an attribute, `]]>` in text, a second root or text
  after it, a reference to an entity other than XML's five or to a
  character XML doesn't allow; and elements nested deeper than
  `ReadOptions::maxDepth` (256), so that a hostile file can't exhaust the
  stack.
- **Names:** ASCII letters, digits, `_`, `:`, `-` and `.`, and any byte
  of a UTF-8 sequence: Reluva doesn't check the Recommendation's ranges
  of letters beyond ASCII.
- **Not kept:** comments, processing instructions, and where text fell
  between an element's children: an element's text is all of its own run
  together.

## The format

- A document is an optional declaration (`<?xml version="1.0"
  encoding="..."?>`), comments, processing instructions and white space,
  then one root element, then more of the same but elements.
- An element is `<name attr="value" ...>` content `</name>`, or
  `<name .../>`. Values are in double or single quotes.
- Content is text, elements, comments, processing instructions and
  CDATA sections (`<![CDATA[ ... ]]>`, whose text is taken as it is).
- References: `&lt;`, `&gt;`, `&amp;`, `&quot;`, `&apos;`, and
  characters by number, `&#65;` or `&#x41;`.
- Line ends, CR LF or CR alone, are read as LF. In an attribute's value,
  tabs and line ends are made spaces, but those given by references.

## Sources and checks

- **Where the facts come from:** the W3C's
  [XML 1.0 Recommendation](https://www.w3.org/TR/xml/), fifth edition;
  the encodings' tables as `src/common/text.h` has them.
- **How it was checked:** `common.unit.xml` reads documents made for it:
  each kind of markup, the encodings, line ends and white space in
  attributes, 22 that aren't well formed, a document nested too deep, and
  one cut short at every byte. Star Trek: Legacy's 73 files, and those its
  patches change, all read (`reluva-tool stlegacy xml`, in its game-files
  test).
- **Confidence:** published unless marked.

## Used by

- Star Trek: Legacy's interface, string tables and settings:
  [its XML](../engines/stlegacy/formats/xml.md).
