# Family Feud: testing

## Automated checks

### Unit tests

`tests/engines/familyfeud/unit/`, a file per topic, each a suite
`familyfeud.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `familyfeud.unit.detection` | Recognising a new copy and a played one, by names in small letters or capitals; not taking another `menu.exe` for the game; Verify Game Files on a whole, a damaged and a short copy |
| `familyfeud.unit.questions` | Question files: what's read, how much of a long line is kept, and what's refused; damaged and cut at every length |
| `familyfeud.unit.player_files` | `champs.lst` and `flags.ff`, read and written, with the odd ones the original's reader was tried on |
| `familyfeud.unit.pictures` | The order of a picture's rows and pixels, its bounds, and that the pictures placed by the code fill their files |
| `familyfeud.unit.program` | The tables, tunes and words in a made-up `menu.exe`; each table spoilt is told by name; damage |
| `familyfeud.unit.game_data` | A made-up folder opened whole, the people going on from one file to the next, and each file missing or cut short |

The fonts are shared: `common.unit.esi_font`.

### The basic engine test

`familyfeud.engine` (`tests/engines/familyfeud/engine.cpp`), without the
game's files: a made-up folder is found, starting the game says it can't be
played yet, and the data viewer goes through all its pages, against its
record (`data/engine-record.txt`).

### The game-files test

Not yet: it comes with the game itself ([PLAN.md](PLAN.md#phases)).

### Against the original's own code

Done by hand, with a copy of the game: the original's routines are run by
themselves ([how](REVERSE_ENGINEERING.md#methods)), and what they make of
the game's files is compared with what `reluva-tool familyfeud` does.

| What | The original's routine | Compared | Result |
|---|---|---|---|
| Questions | `0x2dae` | All 152 sets, 760 questions | The same |
| Pictures | `0x38a8`, `0x3914`, `0x3ab3`, `0x3c17`, `0x3ca8`, `0x3da2`, `0x3f12`, `0x3fc0`, `0x4008` | 882 drawings, of 137 different pictures | The same, to the pixel |
| Tunes | `0x79ed`, `0x7a4b` | All 21, note by note, in pitch and ticks | The same |
| Fonts | `0x84d5` | Every character of both fonts | The same |
| Champions | `0x47d2` | 19 files: the one at hand, and odd ones made up | The same |

The rules aren't in Reluva yet, so what's compared for them is a model of
[their pages](README.md#this-folder), written for this and not in the
repository:

| What | The original's routine | Compared | Result |
|---|---|---|---|
| Whether an answer counts | `0x7b04` | 28,560 answers over all 760 questions, right, wrong and misspelt in every way it forgives: which one it is, and what's left of what was typed | The same |
| Typing | `0x411a`, `0x439d` | 480 answers, with and without a clock, keys at random | The same |
| Whole games | `0x02f9` | 900 sittings of one or two games, for one family and for two, with sound and without, with lists of champions and `flags.ff` files new, used up, cut short and missing, and with question files missing: 615,514 steps, and the files written | The same. In four of them the original hangs ([why](systems/questions.md#marks-left-from-an-earlier-game)), and the model does at the same step |

The pictures are compared with the running game: three screenshots from DOSBox,
of the title and of each family at its desk, are the same as the pictures
laid out in their places, in all 103,296 pixels that a picture covers,
colours included.

One game of two families was played to its end in DOSBox, by scripted keys,
with its questions chosen through `flags.ff`. Its scores, worked out before
from the question files and the rules, came as expected: 92, 95, 194 and 282
in the rounds, 251 in Fast Money, and $10,914 in the champions' list.

### What the automated checks don't cover

- **The listed release.** The made-up files can't have its hashes, so only a
  real copy shows that it's recognised by name, and that a damaged picture
  or font is told.

## A playthrough by hand

The game can't be played yet. In the launcher, with a real copy:

- **Add Game…** finds *Family Feud (ShareData, 1987)*, in a folder that's
  been played in and in one without `champs.lst` and `flags.ff`.
- The details panel says *Detection only*, with a generated icon.
- **Verify Game Files** passes; with a question file taken out, and a
  picture cut short, it names both.
- **Play** says the game can't be played yet, and the launcher goes on.

With the tools:

- `reluva-tool familyfeud check <folder>` ends with *Every file is read.*
- `reluva-viewer <folder>` shows five pages, Tab going round them: pictures,
  questions, fonts, tunes and words.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | ShareData, 1987 | Linux, on a virtual screen | The list above, in the launcher, by scripted clicks and screenshots: the played copy, one without the two files play writes, and one with `qs7.ff` taken out and `logo.cut` cut short |
| 2026-12-25 | ShareData, 1987 | Linux | The files against [the original's own code](#against-the-originals-own-code), and the list for the tools, the viewer on a virtual screen |
| 2026-12-25 | ShareData, 1987 | Linux, the original in DOSBox | The pages' rules against [the original's own code](#against-the-originals-own-code), and one whole game of two families |
