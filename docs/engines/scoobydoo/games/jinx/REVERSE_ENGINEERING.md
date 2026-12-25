# Scooby-Doo! Jinx at the Sphinx: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The game's files:** the English GSP CD and a full install made from
  it by the game's own installer
  ([research/files.md](research/files.md)).
- **The executable:** `Scooby.exe`, its headers, its import table, and
  its strings, which name the framework's and the game's C++ classes
  (RTTI) and every message it can show.
- **Published write-ups:** none found for MMFW or its files. Listings of
  the game (publisher, year, the *Mystery Adventures* set) come from
  public game databases.

## Methods

- **The executable's tables** read with a short PE reader script: which
  DLLs and functions the game calls, which tells the stand-ins it needs.
- **The program's own readers** read with `reluva-tool pe-disasm`,
  found from the strings they use (the tags `MMFW Pictures`...): what
  each reads, in what order and what it checks. Each fact is then
  checked against every file on the CD, as the checksum was.
- **File layouts** worked out by reading the eight resource files side by
  side with short scripts, as the headers in
  [research/files.md](research/files.md) were: a field is taken as known
  once it agrees with every file (an offset table whose last entry is the
  file's size).

## The tools

`reluva-tool help scoobydoo` lists the engine's commands
(`src/engines/scoobydoo/tools/`).

| Command | What it does |
|---|---|
| `reluva-tool scoobydoo files <game folder>` | Lists the game folder's files |
| `reluva-tool scoobydoo play-files <game folder>` | The files fair play checks, and the release they are ([systems/achievements.md](systems/achievements.md#the-files-that-decide-how-the-game-plays)) |
| `reluva-tool scoobydoo mmfw-list <file>` | A resource file's header and entries |
| `reluva-tool scoobydoo mmfw-extract <file> <folder>` | A resource file's entries, written out as files |
| `reluva-tool scoobydoo mmfw-check <file>...` | Checks resource files' checksums |
| `reluva-tool scoobydoo mms-classes <file>` | The script file's classes, their record sizes, and how many entries each has |
| `reluva-tool scoobydoo mms-animation <file> <entry>...` | The script file's animations as frames: layers, pictures, sounds and events |
| `reluva-tool scoobydoo mms-scene <game folder> <scene> <file.png>` | A scene's still, drawn from the scripts and the pictures, and what it drew |
| `reluva-tool scoobydoo mms-scene-play <game folder> <scene> <folder> [seconds] [frames a second] [sequence \| arrival \| from-<place> \| to-<place> \| click-<what>-<n> \| use-<item>-<what>-<n> \| at-<x>-<y> \| use-<item>-at-<x>-<y>] [flag-<n> \| item-<n> \| variable-<n>-<value>...]` | A scene played for a time from the scripts, as PNG frames, with a sequence run in it (or its first arrival, its entrance from a place, an exit taken to one, or a click or an item used, on a thing or at a point, as its logic statements pick), the speakers' mouths moving, its films shown, its lines' and films' sound in `sound.wav`, and what the sequence did |
| `reluva-tool scoobydoo mmp-picture <file> <entry> <file.png>` | One picture from `HD.MMP` or `Mummy.MMP`, unpacked and drawn |
| `reluva-tool scoobydoo mmp-check <file>...` | Every picture in the files drawn, and any that couldn't be |
| `reluva-tool scoobydoo mma-sound <game folder> <file> <entry> <file.wav>` | One sound as a WAVE file, and its lips |
| `reluva-tool scoobydoo mma-check <game folder> <file>...` | Every sound in the files decoded, and any that couldn't be |
| `reluva-tool scoobydoo mmf-film <game folder> <file> <entry> <folder> [frames a second]` | One film as PNG frames at a steady rate, and its sound as `sound.wav` |
| `reluva-tool scoobydoo mmf-check <game folder> <file>...` | Every film in the files played through, and any that couldn't be |
| `reluva-tool scoobydoo page <game folder> <page> <out.png> [key...]` | One of the data viewer's pages drawn after the keys given, as `reluva-viewer` shows it; `at590,345` clicks there, `move590,345` puts the pointer there |
| `reluva-tool scoobydoo mms-dump <file> [entry...]` | The script file's entries, by name or number, and their records, with references written as the entries they name |

## Working files not included

The scripts that read the headers in
[research/files.md](research/files.md) were one-off reads of the files.
The engine's readers take their place.

EPAC ([formats/epac.md](formats/epac.md)) was worked out with scratch
scripts, not kept: one ran `Scooby.exe`'s decoder on its own under the
Unicorn CPU emulator, with its memory allocation answered by the script,
to give each stage's state and output for any block; another was a
prototype of the decoder, checked stage by stage against it. The angr
decompiler, run on our own copy, gave the functions' first reading.
`reluva-tool scoobydoo mma-check` and the decoder's unit tests take
their place.

The films ([formats/mmf.md](formats/mmf.md#the-entries)) were
worked out with scratch scripts, not kept: a prototype of the frames'
decoding, and counts of every film's chunks and of its sound's runs
against its frames' times. The angr decompiler, run on our own copy,
gave the player's functions' first reading. `reluva-tool scoobydoo
mmf-check`, `mmf-film` and `scoobydoo.unit.films` take their place.
