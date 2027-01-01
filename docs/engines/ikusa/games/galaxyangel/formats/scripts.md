# Galaxy Angel: scripts (`.scn`)

> **Status:** partial · **Code:** `src/engines/ikusa/galaxyangel/formats/script.cpp` · **Checked on:** version 1.00, all 318 scripts · **Confidence:** layout confirmed; meanings inferred unless marked

## Overview

The story: what is said, by whom, with which picture, voice and music, the
choices, and what they change. 318 text files in `gadat001`
([archives.md](archives.md)), 1,924,541 characters in all, of which 36,774
lines are shown to the player.

They are found by name: `0000.scn` is the first one read
*(seen, not traced)*. 282 have four digits for a name; the rest have a
letter among them, `11a1.scn`.

## Layout

Text in Shift-JIS, a statement to a line, each line ending in CR and LF.

### Blocks and jumps

| Line | Meaning |
|---|---|
| `IDS0101:{` | a block starts; its name is its own among all the scripts |
| `}/` | the block ends |
| `:L1010001` | a label |
| `>L1010001` | go to a label |
| `>0101->IDS0102` | go to a block, in the script `0101.scn` |
| `<9999->IDS2000` | run a block of the script `9999.scn`, then go on from the next line |
| `<L1010001`, `<0101->L1010001` | the same, with a label |
| `/` | the end of what a label was run for |

There are 786 blocks. A script has one (246 of them) or several. All 1,238
jumps with a script's name lead to a block or label which that script
has *(confirmed)*. A line with `>` is always the last before an end or a
label, but for three; a line with `<` mostly isn't. That is what tells
going from running.

### Variables and conditions

`w` and three digits, and `flg` and three or four, are variables. A line sets one,
with `=`, `+=`, `-=`, `*=` or `/=`, to a number, which can be negative, to
another variable or to two of them (`w001 = w002 + w003`). The program knows
others that no script uses: `b2`, `b4` and `b8`, 40 of each, of two, four and
eight bits *(from the code)*. A [saved game](saves.md#a-saved-game) keeps all
but the first few.

| Variables | What they hold |
|---|---|
| `flg0000` to `flg2047` | a bit each |
| `w027` to `w095` | [the pilots](saves.md#a-pilot) |
| `w096`, `w097` | the time of the story's clock, in minutes, and its day |
| `w098`, `w102` | the chapter, and the part of it |
| `w101` | the scene to go on with |

A condition is a test (`==`, `>=`, `<=`, `<`) or several, one to a line, in
square brackets, then in braces what is done if they hold:

```text
[
w001 >= 10
]{
>L1010001
}
```

### Text and choices

| Lines | Meaning |
|---|---|
| `@1(`, lines of text, `@@)` | what the last `\Speaker` says: 17,977 of them. No line is over 23 characters |
| `@0(`, lines of text, `@@)` | text shown another way: 29 |
| `@(ss`, `\SelStart(0)`, lines of text, `@)ss` | a choice, a line to each answer: 257. The conditions after it test `flg0000` for the first, `flg0001` for the second, and so on |

### Commands

A command starts with `\`, in any mix of capitals. `GA.exe` has a list of
37 (0x4e152c), 26 of which the scripts use *(confirmed)*:

| Command | Uses | Values | What it's for |
|---|---|---|---|
| `\Face` | 18,287 | 4 | portraits |
| `\Speaker` | 18,010 | 1 | who speaks |
| `\Voice` | 10,280 | 2 | a voice: the first is its file's name in `gadat011`, without `.wav` |
| `\Se`, `\SeStateChg` | 1,576; 1,467 | 4; 1 | sound effects |
| `\Bgm` | 1,424 | 5 | music |
| `\SceneChg` | 1,306 | 7 | the picture behind |
| `\gCut` | 1,028 | 1 | changes the picture at once |
| `\gFade` | 615 | 3 | fades it |
| `\gFlash`, `\gShakeStart`, `\gShakeOff` | 72; 73; 66 | 3; 4; none | flashes and shakes it |
| `\RatShow`, `\RatClear`, `\RatWait` | 614; 613; 46 | 3; 2; 2 | pictures over it, from a `RAT ` file |
| `\Wait` | 784 | 1 | waits, in seconds |
| `\SelStart` | 257 | 1 | a choice |
| `\TimeSet`, `\TimeAdd`, `\TimeCheck` | 37; 176; 13 | 1; 1; 2 | the story's clock (`00:05`) |
| `\Movie` | 38 | 1 | a [movie](movies.md) |
| `\Chapter` | 15 | 1 | a chapter's title |
| `\Exit` | 107 | 1 | leaves the scripts |
| `\ParamWin` | 2 | none | a window of figures |
| `\RandJump` | 1 | 3 | goes to one of several places by chance |
| `\▽` | 56 | none | waits for the player |

Not used by any script: `\bMove`, `\CalcForm`, `\SelNum`, `\FontColor`,
`\FontSize`, `\SaveLabel`, `\GetRand`, `\ItemWin`, `\ICatch`, `\FontClear`,
`\SaveEnable`.

### A scene's number

The map, and the program when it goes on with the story, know a block by a
number *(from the code)*. The section of `id.tbl` with that number has its
script and its name; `s_offset.tbl` then has where the block starts in the
script, 0 if it hasn't got the name (`GA.exe`, 0x41bd5a). So the five
scripts whose first block isn't named as `id.tbl` says, `0454.scn`'s
`ID0454001` for 431 among them, are still started from their first line.

### Leaving the scripts

`\Exit` hands over to another [screen](../systems/running.md#the-screens).
Before it, `w101` is set to the number of the scene to go on with afterwards.

| `\Exit` | Uses | Goes to |
|---|---|---|
| 1 | 26 | the map: `w098` is [its table](tables.md#the-map-tbi_01tbl-to-tbi_10tbl) |
| 2 | 25 | a battle: `w004` is its number, 273 (0x111) for [`mp01_1_1.tbl`](tables.md#a-battle-mp01_1_1tbl) |
| 4 | 2 | the title screen: the end |
| 5 | 53 | the page between two parts of a chapter, where the game can be saved. `w102` is the part that's next |

### Scenes

Going by the jumps, the numbers in `w101` and the map's tables, something
leads to every block but 45. Four of those are one-line notes the makers
left (in `1043.scn`, `11a3.scn`, `11a4.scn` and `11a5.scn`), and the other
41 say nothing: they set variables, in `9996.scn`, `9998.scn` and
`9999.scn`.

### Characters

1,730 different ones, 1,512 of them kanji. None is a half-width katakana or
one of NEC's or IBM's additions to Shift-JIS *(confirmed)*. The second
byte of eleven is `\`, 0x5c, 502 times in all, so a reader that looks for
`\` byte by byte takes text for a command
([text.md](../systems/text.md)).

## In Reluva

The game's own code plays them. Reluva's reader is for the
[data viewer](../TESTING.md#the-data-viewer) and `reluva-tool ikusa`, whose
`scenes` lists every block, with what it shows, says and leads to.

## Sources and checks

- **Where the facts come from:** the scripts, and `GA.exe`, at the
  addresses given.
- **How it was checked:** Reluva's reader takes all 318 with no line it
  doesn't know. A script of our own counted each kind of line, command and
  value. 144 of the 10,224 voices named
  aren't in `gadat011`. The game goes on without them: four scenes that
  name one (210, 224, 310 and 322) were played.

## Open questions

- What each command's values mean.
- What the variables stand for, and which the program sets by itself.
