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
| `familyfeud.unit.screen` | Boxes, letters, the board and its windows, crosses and marks, families, names on the desk, the face-off, Fast Money's board and players, and the banners: each in its place, and what puts it back |
| `familyfeud.unit.round_screens` | Whole rounds by a scripted player: what's heard in turn and who gets the points, for a cleared board, a steal, families in turn, answers used and too late, double and triple; and against the computer, whatever the clock says |
| `familyfeud.unit.ending` | What follows the rounds by a scripted player: Fast Money with and without the big prize, an answer used and one too late; the computer's three excuses; the champions and their file, with a champion returning, and lost to the computer; the sound's key where a tune goes on; leaving |
| `familyfeud.unit.show` | Names and champions, taken ones too; one game after another; sound off, and switched on; leaving at any moment |
| `familyfeud.unit.controls` | The game's keys from the player's, as bound; typing; keys pressed too soon, held, or on a controller |
| `familyfeud.unit.platform` | The clock and waits, tunes that loop, stop and take each other's place, what a pause shows, asking before leaving, and the 4:3 frame |
| `familyfeud.unit.record_files` | Which folder the champions and the questions asked are read from and written to |
| `familyfeud.unit.program` | The tables, tunes and words in a made-up `menu.exe`; each table spoilt is told by name; damage |
| `familyfeud.unit.game_data` | A made-up folder opened whole, the people going on from one file to the next, and each file missing or cut short |
| `familyfeud.unit.answers` | Typing, with Backspace and stray spaces; what each mark in a pattern does; each way an answer is respelt, in its order; the oddities kept |
| `familyfeud.unit.question_choice` | The random numbers; which set is chosen, new, used once, all used up, and with files missing |
| `familyfeud.unit.rounds` | Who wins a face-off, both wrong, play and pass, whose turn it is, strikes, the steal, points; what the computer's family does, and who rings first |
| `familyfeud.unit.game` | Fast Money; whole games against the computer and of two families, won and lost; the champions' list, full and not |

The fonts are shared: `common.unit.esi_font`.

### The basic engine test

`familyfeud.engine` (`tests/engines/familyfeud/engine.cpp`), without the
game's files: a made-up folder is found, two families play a whole game in it
by timed keys, win Fast Money's big prize and start another, and the data viewer goes
through all its pages. Every screen is held against its record
(`data/engine-record.txt`).

### The game-files test

Point `RELUVA_FAMILYFEUD` at the game's folder, the one holding `menu.exe`,
and run the steps labelled `gamedata`
(`tests/engines/familyfeud/gamedata.cmake`):

    RELUVA_FAMILYFEUD=/path/to/feud ctest --test-dir build -L gamedata -R familyfeud

On Windows: `set RELUVA_FAMILYFEUD=C:\Games\Feud`, then
`ctest --test-dir build -C Release -L gamedata -R familyfeud`. Without the
variable the steps show as skipped.

| Step | What it runs |
|---|---|
| `familyfeud.gamedata.release` | What the game is (`detect`) |
| `familyfeud.gamedata.files` | Every file read to its end (`familyfeud check --without-records`), and every note of the tunes (`familyfeud tunes`) |
| `familyfeud.gamedata.answers` | Every answer to all 760 questions typed, each wording of it, right and with each letter left out, doubled or changed over with the next: which answer it counts as, and how it's left spelt (`familyfeud answers`) |
| `familyfeud.gamedata.games` | 92 whole games with nobody at them, as below (`familyfeud game-run`) |
| `familyfeud.gamedata.viewer` | The data viewer without a window: every picture, question, font, tune and word, a key at a time, then Esc (`familyfeud viewer-run`) |

`reluva-tool familyfeud game-run <game folder> [<games> [<seed>]]` plays the
game's own screens with a player that isn't there: what's typed, how fast, and
what the clock says all come from a seed, so every run is the same. It answers
well or badly by turns, misspells, gives an answer twice, rings too late and
lets the time run out; sittings are of one family and of two, one in four
without sound and one in five drawn for a monochrome screen. A set of
questions is asked once before any comes again, so 92 games ask all there are
in the rounds, and enough of them reach Fast Money to ask all of its 60. It
prints each picture's checksum with how long it's shown, the tunes, what's
typed, and the champions at the end.

Nothing is written to the folder, and the `champs.lst` and `flags.ff` that play
leaves there aren't read. Each step's output is kept in the build
(`gamedata/familyfeud/<step>/`), the previous run's beside it, and its checksum
and summary line go in the record,
`tests/engines/familyfeud/data/gamedata/<release>/<step>.txt`. The one so far,
made on Linux, is `sharedata-1987`. A copy with changed questions differs from
it in every step but the first. See
[DEVELOPMENT.md](../../DEVELOPMENT.md#engine-tests) for the shared helpers.

- **What it leaves out:** `Platform`, which takes its first random number from
  the time of day, and so never plays the same game twice; the engine test
  covers it, on made-up files. Of the rules and the screens, the lines it
  doesn't reach are those for leaving in the middle and for missing files,
  which unit tests cover.
- **That it notices:** three small changes were tried. An answer's points a
  pixel off in the board's second column, and a returning champion's whole
  winnings shown for the day's, each changed the games; an answer's `+` mark
  ignored as words are looked for changed the answers and the games.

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

The rules are compared so too, with the same keys, answers and clock given to
both:

| What | The original's routine | Compared | Result |
|---|---|---|---|
| Whether an answer counts | `0x411a`, then `0x7b04` | 142,800 answers over all 760 questions, typed key by key, right, wrong and misspelt in the ways it forgives, some with letters taken back: which one it is, and how it's left spelt | The same |
| Whole games | `0x02f9` | 1,140 sittings of one or two games, for one family and for two, with lists of champions and `flags.ff` files new, used up, cut short and missing, and with question files missing. Compared were who rings, whose turn it is, each answer opened, strikes, scores, Fast Money's two players and answers, the computer's excuse, the winner's place, in 240 of them the families' names, and the champions and questions asked at the end: 165,461 steps | The same, with the original's [marks from an earlier game](systems/questions.md#marks-left-from-an-earlier-game) cleared as each game starts |

So are the screens. The original draws them itself, with its own graphics
library, and each picture either one shows is compared whole, with the wait,
key or tune it's shown for:

| What | The original's routine | Compared | Result |
|---|---|---|---|
| Games up to the fourth round's end | `0x02f9` | 600 games, for one family and for two, with sound and without, drawn for colours and for monochrome, with lists of champions and `flags.ff` files as above; answers right, wrong, used, late and misspelt; every one of the 92 sets of the rounds' questions: 2,997,220 pictures | The same, to the pixel |
| Sittings to the end | `0x02f9` | 274 sittings of one or two games, as above, on through Fast Money with the big prize and without, the three excuses, the total, the champions and the question for another game; each of Fast Money's 60 sets drawn: 2,572,199 pictures, and the champions and questions asked at the end | The same, to the pixel |

[The rules' pages](README.md#this-folder) were compared as well, by a model
made from them, which isn't in the repository:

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

- **The listed release, without a copy of it.** The made-up files can't have
  its hashes, so only the game-files test and a playthrough show that it's
  recognised by name, and that a damaged picture or font is told.
- **A controller.** Buttons bound to the game's actions are covered by
  `familyfeud.unit.controls`; no real one has been tried.

## A playthrough by hand

In the launcher, with a real copy:

- **Add Game…** finds *Family Feud (ShareData, 1987)*, in a folder that's
  been played in and in one without `champs.lst` and `flags.ff`.
- The details panel says *Partial*, with a generated icon.
- **Verify Game Files** passes; with a question file taken out, and a
  picture cut short, it names both.
- **Play** shows the credits, and the title with its tune.

Then in the game, once alone and once as two families:

- Names are typed, with letters taken back; with a list of champions, one is
  picked from it by the arrows and Return.
- Ringing in with Space, or `A` and `L`; a right answer opens on the board
  with its tune, and a wrong one brings a cross.
- On the board the clock counts 30 seconds, one tune a second; three strikes
  give the others their chance.
- F1 turns the sound off and on.
- A key, mouse button or controller button added in **Game Controls** does what
  it's set to, and one that spells a letter still types it in a name.
- Pause/Break, once turned on in Settings, stops the clock and the tune. The
  picture is black against the clock, and dimmed where there's no limit. So
  does losing the focus.
- Ctrl+F5 and closing the window ask first, paused or not.
- After the fourth round comes Fast Money: two members with five questions
  each and 15 seconds for each, none of the first's answers taken twice, and
  the answers opened one by one. Against the computer, its family's excuse if
  that has won.
- The total is shown with the banner, and the family joins the champions. They
  are there again the next time the game is started.
- `Y` starts another game with other questions, and `N` goes back to the
  launcher, or ends Reluva if it was started with the game.

With the tools:

- `reluva-tool familyfeud check <folder>` ends with *Every file is read.*
- `reluva-viewer <folder>` shows five pages, Tab going round them: pictures,
  questions, fonts, tunes and words.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | ShareData, 1987 | Linux, on a virtual screen | [The launcher's list](../../launcher-integration.md#checklist), by scripted clicks and screenshots: the details, Game Settings' tabs, a key and a mouse button added in Game Controls and used in the game, a key already taken refused; the window's title with its options; the window losing the focus at an answer without a limit (dimmed) and against the clock (black), silent, the clock going on from the same second; Pause/Break, F12 (nothing taken while paused), resizing; times launched and played; a backup restored over spoilt saves; a file missing and one cut short, told and then repaired; the folder moved and located; and a whole game lost to the computer, no champion written, and `N` going back to the launcher. Not yet: a real display, speakers and controller, fullscreen, the computer's excuse (the scripted keys passed over it), a whole game by a person |
| 2026-12-25 | ShareData, 1987 | Linux, on a virtual screen | Three whole games by scripted keys, with questions made up and Reluva started with the game: two families, and one family that wins and one that loses against the computer. Fast Money with the big prize, a pause in it, F1 with the music, the champions written with the saves and offered in the next game, `Y` and `N` |
| 2026-12-25 | ShareData, 1987 | Linux, on a virtual screen | The game's beginnings, by scripted keys and screenshots: names, face-offs alone and as two families, families in turn, the clock's seconds by the sound written to a file, pausing against the clock and without one, and leaving; with frame caps of 30 and 240, and VSync on and off. Not yet: losing the focus, a real display and speakers, a whole game by a person |
| 2026-12-25 | ShareData, 1987 | Linux, on a virtual screen | The list above, in the launcher, by scripted clicks and screenshots: the played copy, one without the two files play writes, and one with `qs7.ff` taken out and `logo.cut` cut short |
| 2026-12-25 | ShareData, 1987 | Linux | The files against [the original's own code](#against-the-originals-own-code), and the list for the tools, the viewer on a virtual screen |
| 2026-12-25 | ShareData, 1987 | Linux | Reluva's rules against [the original's own code](#against-the-originals-own-code), and every picture of whole games |
| 2026-12-25 | ShareData, 1987 | Linux, the original in DOSBox | The pages' rules against [the original's own code](#against-the-originals-own-code), and one whole game of two families |
