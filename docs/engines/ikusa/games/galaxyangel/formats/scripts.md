# Galaxy Angel: scripts (`.scn`)

> **Status:** partial · **Code:** none yet · **Checked on:** version 1.00, all 318 scripts · **Confidence:** layout confirmed; meanings inferred unless marked

## Overview

The story: what is said, by whom, with which picture, voice and music, the
choices, and what they change. 318 text files in `gadat001`
([archives.md](archives.md)), 1,924,541 characters in all, of which 36,774
lines are shown to the player.

They are found by name: `0000.scn` is the first one read
*(seen, not traced)*. 282 have four digits for a name.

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

A script has one block (246 of them) or several, up to seven. All 1,238
jumps with a script's name lead to a block or label which that script
has *(confirmed)*. A line with `>` is always the last before an end or a
label, but for three; a line with `<` mostly isn't. That is what tells
going from running.

### Variables and conditions

`w` and three digits, and `flg` and four, are variables. A line sets one,
with `=`, `+=`, `-=`, `*=` or `/=`, to a number, to another variable or to
two of them (`w001 = w002 + w003`).

A condition is a test (`==`, `>=`, `<=`, `<`) in square brackets, then in
braces what is done if it holds:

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

### Characters

1,730 different ones, 1,512 of them kanji. None is a half-width katakana or
one of NEC's or IBM's additions to Shift-JIS *(confirmed)*. The second
byte of eleven is `\`, 0x5c, 502 times in all, so a reader that looks for
`\` byte by byte takes text for a command
([text.md](../systems/text.md)).

## In Reluva

Not read yet.

## Sources and checks

- **Where the facts come from:** the scripts, and `GA.exe`'s list of
  commands.
- **How it was checked:** a script of our own read all 318, and counted
  each kind of line, command and value. 144 of the 10,224 voices named
  aren't in `gadat011`; whether the game goes without them hasn't been
  seen.

## Open questions

- What each command's values mean.
- What the variables stand for, and which the program sets by itself.
