# Star Trek: New Worlds: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository: the mission scripts name the game's
  strings by their id rather than copying them, the front end reads its
  dialogs and art from the player's `STNW.exe` at run time, and the tables
  generated from the executable hold facts only (type ids, figures,
  positions).
- **The names are Reluva's own.** The records, fields and parts these
  pages describe are named for what they do; the only names taken from the
  game are those it shows or stores itself (file names, its strings).
- See [CONTRIBUTING.md](../../../CONTRIBUTING.md) for what may and may not
  be used.

## Sources

- **The release install:** the English retail release, its `STNW.exe`
  (7,143,424 bytes, built 17 Aug 2000), its 24 `.cat` archives, `level.dat`,
  `kapla.rse`, `game.ini`, `Media/` and its `Readme.txt`, and the CD's
  movies. The install's identification:

  | File | Size | MD5 of first 5000 bytes |
  |---|---|---|
  | `STNW.exe` | 7,143,424 | `e7bfa98b3f045471789d84089f4b8eca` |
  | `glblgame.cat` | 6,883,984 | `9b5c322aef388f8e58e72b81bd9a91ad` |
  | `rommisc.cat` | 309,162 | `ed1ff0cd696da786cf19656551647c43` |

- **Recordings of the original being played**, for how the game behaves
  and to check what the code says: published videos of the campaigns, and
  recordings made for this work from November 2026 (each dated in the
  notes) ([research/play.md](research/play.md)).

## Methods

- **The data files** were read from hex dumps and checked by readers that
  test their own layout as they read ([formats/](formats/)): every page
  says what showed its layout.
- **The executable** was read with Reluva's own tools: its tables are the
  constructor calls of its start-up code, followed by a small model of the
  registers and stack ([exe-tables.md](formats/exe-tables.md#how-the-tables-are-built));
  its behaviour was traced function by function, each fact given with its
  address in that build.
- **Recordings** were matched against Reluva's play frame by frame and by
  sound (each clip found in a recording's audio by its waveform), and the
  timings measured from them ([research/](research/README.md)).
- Where the code and a recording disagree the pages say so, and which
  Reluva follows.

## The tools

`reluva-tool help newworlds` lists the engine's commands
(`src/engines/newworlds/tools/`):

| Commands | What they do |
|---|---|
| `cat-probe`, `cat-list`, `cat-extract`, `stb-dump` | Check, list and unpack the archives; print string tables |
| `exe-calls`, `exe-lengths`, `exe-dump`, `exe-check` | Read the executable's constructor calls and tables, and check Reluva's against them |
| `level-info`, `gmf-info`, `gmf-fit`, `gmf-dump` | The mission list and the maps |
| `wav-info`, `wav-decode`, `fif-info` | Sounds and fonts |
| `geo-info`, `geo-faces`, `geo-slots`, `geo-sheet`, `geo-textures`, `geo-survey`, `mdl-info` | Models and model descriptions |
| `lbp-info`, `tex-survey`, `tex-keys`, `ground-textures` | Textures |
| `briefing-shots`, `play-check`, `script-check` | Briefings, play and scripts run headless |

The data viewer (`reluva-viewer`, [README](README.md#using-it)) shows the
same files.

## Working files not included

- **Disassembly and trace notes** of `STNW.exe`: the addresses in these
  pages say where to look again in your own copy.
- **The recordings** themselves (videos of play): only what was measured
  from them is in the notes.
- **The exe's tables as JSON:** make them again with `reluva-tool newworlds
  exe-dump <STNW.exe>`.
