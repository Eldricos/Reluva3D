# Parker Brothers Classic Card Games: research notes

Working notes, kept as they were written: they don't follow the page
templates, and they may hold guesses since settled or corrected. What the
engine relies on is on its pages in [formats/](../formats/), each with
its source.

The notes come from the English CD and an install of it. Offsets are in
hex, from the start of the file; addresses are in `ClassicCard.exe`
(image base `0x400000`, MD5 `0efda4de9de6041dadf020dcef5764c5`). They use
no marks of their own.

| File | Contents |
|---|---|
| [files.md](files.md) | What's on the CD and in the install: sizes, hashes, the installer's cabinets and what it writes to the registry |
| [program.md](program.md) | `ClassicCard.exe`: what it's built from, the libraries it calls, its settings, how it looks for its files and its CD, and the board games' code in it |
| [trial.md](trial.md) | The program run in the x86 emulator by a throwaway host: how far it got, what the emulator lacked, and the clicks that start each game |
| [recordings.md](recordings.md) | Nine recordings of the original compared with Reluva: speed, pictures and sound |
