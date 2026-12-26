# TerraGlyph: the language file (`SCOOBY.ENG`)

> **Status:** decoded · **Code:** `src/engines/terraglyph/formats/strings.cpp` · **Checked on:** the English GSP CD's file (December 2026) · **Confidence:** the layout inferred from the file's own comments; what the program does with it from the code

## Overview

`SCOOBY.ENG`, in the CD's `scooby` folder, holds the program's ten
messages for when something fails, and the window's caption. It's text,
2,823 bytes with Windows line ends. Its ending is the system's language
([game-files.md](../systems/game-files.md#finding-the-cd)); the CD
has only the English file.

The game's other words are in its pictures and its voices: what the
characters say is spoken, and what's written is drawn.

## Layout

The file describes its layout in its own comments at the top:

- `^` starts a comment, to the line's end.
- `[` ends a message, and starts its number; `]` ends the number, and
  the message follows it. The file's end ends the last message.
- A message's lines, and the message, lose the spaces at their ends,
  empty lines included.

```text
[0010]	^ This message is reported when a memory, window or other system resource allocation fails.

The program ran out of memory or system resources.
Try closing other programs before running this program.
```

The numbers are taken as decimal: they run `0001`, then `0010` to
`0018` *(inferred)*.

| Number | What it says |
|---|---|
| 1 | The program's name, `Scooby`, for the window's caption and printing |
| 10 | It ran out of memory or resources |
| 11 | It couldn't start the display (DirectDraw) |
| 12 | It couldn't start the sound card (DirectSound) |
| 13 | It couldn't read the CD |
| 14 | It couldn't read the hard drive |
| 15 | It couldn't write to the hard drive |
| 16 | It couldn't reach other hardware |
| 17 | A function the program's library doesn't have on this system |
| 18 | It did something it shouldn't have |

## Behaviour

The program opens the file as it starts, and reads at most 4 bytes of
it (0x43cfd0), into the buffer that holds the file's name, then reads
the messages from those (0x43d120) *(from the code)*. No message fits
in 4 bytes, so none is taken, and the program uses its own: the same
ten messages built into it, which differ from the file's in a few
words. The caption it then takes from the program's name, `Scooby`,
which is the file's too. The program's own log says this, as "No
caption string in language file"; Reluva doesn't show that log.

## In Reluva

`parseLanguageFile` (`src/engines/terraglyph/formats/strings.h`) reads
the messages, by the file's own rules. The hosted game reads the file
as the original does. `reluva-tool terraglyph eng-strings <file>` lists
the messages.

## Sources and checks

- **Where the facts come from:** the file and its comments; `Scooby.exe`'s
  code at the addresses given, and its own messages.
- **How it was checked:** `eng-strings` reads the file's ten messages,
  which match the program's built-in ones but for a stray quote and two
  small changes of words. `terraglyph.unit.text` checks the reader on
  the file's own example.

## Open questions

- Whether a release in another language has a file of its own, and
  whether the 4-byte read is the same there.
