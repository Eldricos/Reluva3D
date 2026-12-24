# Star Wars Battlefront: films (`shell.mvs`)

> **Status:** partial · **Code:** none yet · **Checked on:** English 1.0, `shell.mvs` · **Confidence:** confirmed unless marked

## Overview

`Movies/shell.mvs` (843 MB) holds the game's 55 films end to end. They are
[Bink](../../../../../common/video/bink.md) films, version `i`:

- 32 without sound: 16 of 800×600, 15 of 720×480 and one of 640×480;
- 23 of 800×600 with a 48,000 Hz soundtrack.

## Layout

A [`ucfb` file](ucfb.md) of one chunk, with
[hashed names](ucfb.md#hashed-names) for tags, some of them not known. A
field is a tag and a 4-byte value.

| Field | Value |
|---|---|
| `Name` | Hash of `shell` |
| `NumSegments` | 55 |
| `Segment`, one a film | `Name` (hashed), `Length` in bytes, `Padding` |

The first film starts at 0x800. Each next one starts after the one
before's length and padding, at a multiple of 0x800. The last one's
padding isn't all in the file.

## In Reluva

Not read yet: [phase 6](../PLAN.md#phases). Reluva's Bink decoder hasn't
been tried on them.

## Sources and checks

- **Where the facts come from:** the file, and the films' own headers.
- **How it was checked:** the 55 lengths and paddings followed from 0x800
  to the file's end: a Bink header at each, whose own size agrees.

## Open questions

- The films' names, and what plays which.
