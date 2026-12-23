# The Crystal Key: documents (`.k`)

> **Status:** decoded · **Code:** `src/engines/ishell/formats/document.cpp` · **Checked on:** version 1.1, its 68 documents · **Confidence:** confirmed unless marked

## Overview

A document is a screen or a part of one: its elements, what each does on
an event, and nothing else. It's text in the language the runtime itself
is written in, kept to describing objects. All of the game's logic is in
its 68 documents, which are in [an archive](mediadb.md).

## Layout

Lines end with CR, or CR LF. `--` starts a comment, to the line's end.

```text
module oRoot1 is cBox
with
    Flags is $00000152;
    release Editor:
        IOWindow is {$000000F6,$000000BF};
    end;
    Width is 640; Height is 480;
    Elements is [ oPicture2 ];
    Events is [
        cOffscreenEvent
        with Commands is [
            cDoCookieCommand
            with CookieName is "exitFlag"; Value is "0"; end
        ]; end
    ];
end;

object oPicture2 is cImage
with
    URL is "Media/picture.pct";
end;
```

### Objects

`module` marks the document's root, `object` the others it names. An
object is a class, then its properties between `with` and `end`. A
property set twice has its last value *(inferred)*. One not set has its
class's default ([commands.md](../systems/commands.md)).

`release Editor:` holds what only the authors' editor uses.

### Values

| Written | What |
|---|---|
| `12`, `-3`, `$1F`, `46.8` | a number |
| `"text"` | a string: `\` keeps the next character as it is, `\$41` is a byte in hexadecimal |
| `true`, `GetSiteURL`, `oRoot1` | a word: yes or no, a mode, or another object |
| `[a, b]` | a list |
| `{$1, $2}` | data, as 32-bit numbers |
| `cBox with ... end` | an object in place |

### Regions

`Region` is an element's shape, a QuickDraw region: 0xffff, then big-endian
16-bit numbers: its size in bytes, its top, left, bottom and right, and,
unless it's a plain rectangle (size 10), its rows. A row is its y, the
places x where the shape begins or ends from there down, and 0x7fff;
0x7fff in place of a y ends it. Some are kept with the halves of each
32-bit number swapped, so that the first is 0x????ffff.

## In Reluva

`parseDocument` (`src/engines/ishell/formats/document.h`) makes a document
of the text. `reluva-tool ishell document` prints one, and `reluva-tool
ishell types` parses them all and counts what they use.

## Sources and checks

- **Where the facts come from:** the documents.
- **How it was checked:** all 68 parse to their end;
  `ishell.unit.documents` does the same with text made in code.
