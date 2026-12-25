# Star Wars Battlefront: films (`shell.mvs`)

> **Status:** decoded · **Code:** `src/engines/zero/formats/packs.cpp`, `src/engines/zero/media/film_player.cpp` · **Checked on:** English 1.0, `shell.mvs` · **Confidence:** confirmed unless marked

## Overview

`Movies/shell.mvs` (843 MB) holds the game's 55 films end to end. They are
[Bink](../../../../../common/video/bink.md) films, version `i`:

- 32 without sound: 16 of 800×600, 15 of 720×480 and one of 640×480;
- 23 of 800×600 with a 48,000 Hz soundtrack.

## Layout

A [`ucfb` file](ucfb.md) of one chunk, 0x2f1f7060, holding another,
0xf9f40518, whose names aren't known; in that are `Info` and `Data`, the
films. `Info`'s fields are laid out as [a bank's](sounds.md#a-bank):

| Field | Value |
|---|---|
| `Name` | Hash of `shell` |
| `NumSegments` | 55 |
| `SegmentInfo`, then `Segment` to `SegmentEnd`, one a film | `Name` (hashed), `Length` in bytes, `Padding` |

The first film starts at 0x800. Each next one starts after the one
before's length and padding, at a multiple of 0x800. The last one's
padding isn't all in the file.

### What plays (`mcfg`)

The scripts play films by names that `mcfg` chunks give, laid out as
[settings](worlds.md#settings-sky_-prp_-bnd_). Each is a
`MovieProperties`:

| Setting | Meaning |
|---|---|
| `Name` | What the scripts call it, hashed |
| `Inherit` | Another, whose settings it starts from |
| `Movie` | The file: `shell` |
| `FadeInTime`, `FadeOutTime` | Seconds |
| 0x4d5af670 | 1: the films go in order; otherwise it's one by chance |
| `SegmentList` | Its `Segment`s: a film's hashed name, how likely it is, and -1 to play it over and over |

## Behaviour

`ScriptCB_PlayMovie` takes two names: the first plays once, such as the way
from one menu to the next, and the second after it. While one starts, the
one before fades out over its own `FadeOutTime` and the new one in over its
`FadeInTime` (0x610720).

## In Reluva

`FilmPlayer` plays them behind the menus, with Reluva's
[Bink decoder](../../../../../common/video/bink.md), their sound through
the bus the scripts name.

## Sources and checks

- **Where the facts come from:** the file, and the films' own headers.
- **How it was checked:** the menus' and logos' films watched in Reluva; the 55 lengths and paddings followed from 0x800
  to the file's end: a Bink header at each, whose own size agrees.

## Open questions

- The films' names: only their hashes are known.
- What the setting 0x4d5af670 is called.
