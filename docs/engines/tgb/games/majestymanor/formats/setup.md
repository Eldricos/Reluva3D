# The Haunting of Majesty Manor: the CD (`setup.exe`)

> **Status:** partial · **Code:** none yet · **Checked on:** the CD's image, every file unpacked · **Confidence:** confirmed unless marked

## Overview

The CD holds one program, `setup.exe` (89,342,774 bytes), and four small
files beside it: `AUTORUN.INF`, two icons and a link to the publisher's
site. Everything the game needs is inside `setup.exe`, and nothing is read
from the CD once it's installed.

## Layout

`setup.exe` is an installer made with NSIS 2.28: a program, a list of what
to do, then the files, each packed on its own with LZMA (a dictionary of
2^23 bytes).

It holds 2,323 files:

| Files | What | Needed |
|---|---|---|
| 2,166 | `common/` and `ghost_hunter/` | Yes |
| 5 | `GHOST Hunters.exe`, `main.cs`, and three libraries for sound and drawing | The first two |
| The rest | The publisher's browser toolbar, the installer's own parts, an uninstaller | No |

Installing adds two files that aren't among them: a link to the game's
site, and the uninstaller, which the installer makes from parts of itself.

### The releases' files

One release has been seen. These tell it, by size and the MD5 of the
first 5,000 bytes:

| File | Size | MD5 |
|---|---|---|
| `GHOST Hunters.exe` | 3,207,168 | `7ea94be3666c5b3138bf010fe3546773` |
| `ghost_hunter/main.cs.dso` | 536 | `07dbc8fa08a3032ea6ee0e93a5d0ac78` |
| `setup.exe` | 89,342,774 | `2e07b3c6f4f5ba08a597bd537d75e5db` |

## In Reluva

Not imported yet. Reluva's reader for these installers takes all 2,171
files out; [the plan](../PLAN.md#phases) says where it is, and has
importing the game in phase 3.

## Sources and checks

- **Where the facts come from:** the CD's image, unpacked with 7-Zip run
  as a program, and with Reluva's reader. The version is in the program's
  own manifest.
- **How it was checked:** the 2,171 files the game needs, or that are
  beside them, are the same byte for byte from both. A folder the game was
  installed to has the same names, and the two files that installing adds.
  200 of the 2,171 were compared with the folder's own and are the same;
  the encrypted pictures and the sounds were matched by name only.

## Open questions

- **Other releases:** the game was also sold as a download *(inferred,
  from its trial check)*. None has been seen.
