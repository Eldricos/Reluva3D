# Battlegammon: testing

## Automated checks

### Unit tests

`tests/engines/director/unit/`, a file per topic, each a suite
`director.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `director.unit.detection` | Recognising the game, an unknown release of it, and no game in an empty folder |
| `director.unit.import` | Importing from the CD, its image and an install; what is asked for; what is left behind; Verify Game Files |
| `director.unit.members` | The members of a cast and what belongs to each; pictures of 1, 8, 16 and 32 bits, packed and plain; the two palettes; sounds; fields and fonts; each whole, cut short and damaged |
| `director.unit.movie_file` | The map of a movie's or a cast's file, whole, cut short and damaged |
| `director.unit.score` | A score's frames, tempos, waits, spans, behaviours and labels; a movie with the casts it links, and with one missing |
| `director.unit.script` | Scripts as their instructions, and that one naming what isn't there is refused |
| `director.unit.stage` | Each ink, blending, stretching and film loops drawn; the dissolve; a score played, with the time of each frame and each kind of wait |

The CD they import is made up in `tests/engines/director/install.h`, and
its movies and casts by `tests/engines/director/movie_writer.h`.
Reading the installer's archive is tested with the shared code, in
`common.unit.archives`.

### The basic engine test

`director.engine` (`tests/engines/director/engine.cpp`), without the
game's files. It plays a small movie on a made-up CD to its frame
`Start`, then goes through the data viewer: every member of the movie, a film loop, the frames of its score and its
script. Counts and checksums of the screens are compared with its record
(`data/engine-record.txt`).

### The game-files test

With the game as Reluva imports it:

```bash
RELUVA_BATTLEGAMMON=<the game's folder> ctest --test-dir build -L gamedata -R director
```

| Step | What it checks |
|---|---|
| `release` | The release is recognised |
| `files` | Every member, frame and script of the 15 movies and casts read to its end (`reluva-tool director check`), with a checksum of what each file holds |
| `opening` | The logos and the opening film played to the menu (`reluva-tool director play`): when each frame comes, and a checksum of all it shows |

The records are in `tests/engines/director/data/gamedata/english/`:
checksums and counts, nothing of the game's. The files name 27 things that
aren't there, which the record counts: they are the game's own slips
([score.md](../../formats/score.md#sources-and-checks),
[cast-members.md](../../formats/cast-members.md#film-loops)).

### What the automated checks don't cover

Importing the real CD, and whether what is read looks and sounds right:
a checksum only says it hasn't changed. Those checks, made by hand, are
below and on the pages of what they checked. The opening's sound isn't
checked at all: only when it starts and ends.

## A playthrough by hand

To be written once there is something to play. What a recording of the
original should show is in the [plan](PLAN.md#risks).

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 31 December 2026 | English | Linux | Imported from the CD's image and from a copy of it, every file compared with the CD's; Verify Game Files on the import, then with files missing, cut short and overwritten, each named; the icon, details and *Start*'s message in the launcher |
| 31 December 2026 | English | Linux | All 15 movies and casts read, from an import of the CD's image and one of a copy, with the same checksums; every picture looked at, small; the viewer's three pages on the game |
| 31 December 2026 | English | Linux | The opening played in a window from *Start* to the menu, without sound: both logos dissolving in and out, the film, the menu; the boards and film loops in the viewer |
