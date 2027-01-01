# Director: movies and casts (`.dxr`, `.cxt`)

> **Status:** partial · **Code:** `src/engines/director/formats/movie_file.cpp`, `src/engines/director/formats/movie.cpp` · **Checked on:** Battlegammon's 4 movies and 11 casts (Director 6) · **Confidence:** confirmed unless marked

## Overview

A movie or a cast is a RIFF-like file of chunks: the cast members, their
media, the score, the compiled scripts. `.dxr` and `.cxt` are the
"protected" forms of `.dir` and `.cst`: the scripts' text is left out.
Nothing in them is encrypted, or compressed as a whole.

A game's program can hold a movie of its own at its end, in the same
form.

## Layout

### Byte order

A file made on Windows begins `XFIR` and its chunk names are written
backwards, for the file is little-endian: `RIFX` read from the other end.
Only the file's own tables (the chunks' headers, `imap`, `mmap`, `KEY*`)
follow that order. What is inside every other chunk is big-endian.

### Chunks

Each is a four-letter name, a 4-byte size, then that many bytes, padded
to an even length. The size in the first chunk counts that padding even
where the file ends without it: `Battlegammon.dxr` is a byte shorter than
its size says.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `RIFX` |
| 4 | 4 | size of the rest |
| 8 | 4 | what the file is: `MV93` a movie, `MC95` a cast |
| 12 | | the chunk `imap` |

### `imap`: where the map is

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | how many maps: 1 |
| 4 | 4 | the place in the file of `mmap` |
| 8 | 4 | the version: 0x4c7 in Director 6 |

### `mmap`: the map

A 24-byte header, then records of 20 bytes. A chunk is known everywhere
else by its number in this list, from 0.

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | the header's size, 24 |
| 2 | 2 | a record's size, 20 |
| 4 | 4 | records there is room for |
| 8 | 4 | records used |

Each record begins:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | the chunk's name; `free` and `junk` are empty records |
| 4 | 4 | its size |
| 8 | 4 | its place in the file, at its name |

The file has to be read by this map. The bytes between chunks can hold
what looks like others, left from before the file was last saved
*(published)*.

### `KEY*`: what belongs to what

A member's media is found here. The header is two 2-byte sizes (its own
and a record's, both 12), then two 4-byte counts (room, used). Each
record:

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | the chunk |
| 4 | 4 | the chunk it belongs to |
| 8 | 4 | the first one's name |

What belongs to the movie and to no member, as the score, has 1024 for its
owner, which is no chunk.

### `DRCF`: the movie's settings

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | the chunk's size, 84 |
| 2 | 2 | 0x163c in a protected file *(published)* |
| 4 | 8 | the stage: top, left, bottom, right |
| 12 | 2 | the first member's number |
| 14 | 2 | the last member's number |
| 26 | 2 | the stage's colour, by its number in the palette *(inferred)*: 255, black |
| 28 | 2 | the bits a pixel of the screen it was made on *(inferred)*: 16 or 24 |
| 36 | 2 | the version again |

What the rest is isn't worked out.

### `CAS*`: the cast's members

A 4-byte chunk number for each member, from `DRCF`'s first number on; 0
where there is no member. Numbers have gaps.

### `MCsL`: the casts a movie links

In a movie with more than one cast.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | where the list of pieces starts: 12 |
| 4 | 4 | how many casts |
| 8 | 2 | how many pieces for each: 4 |
| 12 | | the pieces |

The pieces are kept as a member's are: how many, where each starts, then
the pieces themselves
([cast-members.md](cast-members.md#the-common-part)). The first is empty.
Then each cast has four:

1. its name, after a length byte;
2. the path its author had it at, the same;
3. 2 bytes, not worked out;
4. its first and last members' numbers, 2 bytes each, then 4 not worked
   out.

A cast's place in the list, from 1, is its number in the score and in
scripts. The first is the movie's own, "Internal", with no path. The
others' files are beside the movie, under the names in the paths.

### Others

| Chunk | What |
|---|---|
| `CASt` | a member ([cast-members.md](cast-members.md)) |
| `BITD`, `STXT`, `SCVW`, `sndH`, `sndS` | its media ([cast-members.md](cast-members.md)) |
| `VWSC`, `VWLB` | the score and its labels ([score.md](score.md)) |
| `Lctx`, `Lnam`, `Lscr` | scripts ([scripts.md](scripts.md)) |
| `VWFI` | the author's name and who last saved it |
| `Fmap`, `FXmp` | the fonts used, and the text of Director's table for changing them between Windows and the Macintosh |
| `ccl ` | the casts that a cast's film loops use ([cast-members.md](cast-members.md#film-loops)) |
| `Cinf`, `Sord` | not needed to play, as far as is known *(inferred)* |

## In Reluva

- `src/engines/director/formats/movie_file.cpp` (`MovieFile`) reads the
  map and `KEY*`, of files made on Windows alone. It checks that each
  chunk is where the map says, under the same name and size, and that the
  file isn't cut short; Verify Game Files uses it.
- `src/engines/director/formats/movie.cpp` (`Movie`) reads a movie with
  its score and labels, and opens the casts it links: by the file name in
  the path, with the ending `.cxt` or `.cst`. A cast that isn't there or
  can't be read is an error that names it.
- `reluva-tool director chunks <file>` lists a file's chunks.

## Sources and checks

- **Where the facts come from:** Battlegammon's files, read with scripts
  of our own. Two published descriptions agree, and are the source of
  what is marked:
  [Tonguetwister's format notes](https://github.com/lham/tonguetwister/tree/master/docs/format-spec)
  (Director 6.5) and Team Earthquake's
  [More Director Movie File Unofficial Documentation](https://docs.google.com/document/d/1jDBXE4Wv1AEga-o1Wi8xtlNZY4K2fHxW2Xs8RgARrqk)
  (Director 8.5). Only their text was read, not the programs beside it.
- **How it was checked:** every chunk of the 15 files found by the map,
  its own name and size the same as there, and every member by `CAS*`:
  3,751 members. The 10 casts of `Battlegammon.dxr` and the one of
  `Purge.dxr` are found by `MCsL`. `director.unit.movie_file` and
  `director.unit.score` read files made in code, whole, cut at each byte
  and damaged.

## Open questions

- The rest of `DRCF` and of `mmap`'s records.
