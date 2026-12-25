# Wheel of Fortune: testing

## Automated checks

### Unit tests

`tests/engines/wof/unit/`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `wof.unit.controls` | The game's own keys as themselves whatever is asked; Shift, Ctrl and Alt as DOS has them; keys, mouse buttons, the wheel and controllers bound to every control; a button held from one question to the next, or while focus is lost |
| `wof.unit.detection` | Recognising a made-up copy, only with all six files; Verify Game Files naming what's missing or damaged; nothing offered to import |
| `wof.unit.formats` | Each reader on a program, pictures, puzzles and champions made up in `tests/engines/wof/install.cpp`; a program whose tables aren't where the 1987 release's are refused; damaged files refused by name, or read without harm |
| `wof.unit.rules` | Letters, scores, what can be chosen, solving, who wins and the champions' places, without a screen; what the computer does for each number it can draw, and the letters it picks |
| `wof.unit.round` | A round played by keys and the clock: each kind of wedge, letters, vowels, time running out, solving, free spins, only vowels left; the computer playing alone, the same however often it's looked at |
| `wof.unit.game` | What's around the rounds: the title, and cut short; names; the computer's names, never a person's; returning champions; the bonus round won, lost, too late, and shown whole by its letters; whole games, with the puzzles marked, the champion's place, and when each is saved; a tie; a full list; the computer winning; leaving |
| `wof.unit.saves` | The champions and the puzzles used, kept and read again; a copy's own until then; damaged ones refused by name; nowhere to keep them |
| `wof.unit.screen` | The board, ovals, scores, messages and solving text drawn as told; the hostess's walks, and which way she faces as she steps aside, and a spin, their ticks and sounds; what she passes left as it was; the box that asks about leaving; steps played by the clock |

### The basic engine test

`wof.engine` (`tests/engines/wof/engine.cpp`), without the game's files: a
made-up copy is found and checked, then played from its title to leaving, a
wrong answer and a spin in between, and once more with other keys. What's kept
is in Reluva's folder, and nothing is written to the game's; the puzzle is
hidden while paused. A damaged save is refused, and so is a folder without the
files; and its data viewer goes through every page. All of it
is compared with its record (`data/engine-record.txt`).

### The game-files test

```sh
RELUVA_WOF=/path/to/wof ctest --test-dir build -j4 -R '^wof\.gamedata' --output-on-failure
```

It takes a few seconds. **Its records are the original's own:** each game in
`tests/engines/wof/sessions/` was played in the original first, and Reluva's
screens, sounds and times were the same. So a step that fails plays the game
differently from the original.

| Step | What it checks |
|---|---|
| `release` | Recognising the release |
| `program` | The wheels, the tunes' lengths and every text in the program |
| `puzzles` | Every puzzle and its category |
| `pictures` | The wheel, wedges, hostess and heading |
| `tunes` | The sound of each tune |
| `games` | Ten whole games: a bonus round won, lost and run out of time, a tie, the computer winning, free spins kept, names, returning champions, and End pressed everywhere |
| `starts` | Games from a list that's full, with and without a place for the winner, and with all the puzzles used |
| `turns` | Turns taken at random, by one person, two and three |

- **A session** has the keys, how long after which screen each was pressed, and
  the random numbers' seeds. A letter that was right in an answer is a `~`, as
  the puzzles are the game's. It also has the champions it begins with, so any
  copy will do, however much it has been played.
- **What's compared** is a checksum of each screen, when it came, each sound,
  the puzzles marked, and the champions. Each is listed in
  `build/gamedata/wof/`, with the previous run's beside it.

### What the automated checks don't cover

How it sounds through a speaker; the launcher's window; a controller in hand.

### Comparing it with the original

With the tools of [tools/wof-re/](../../../tools/wof-re/README.md) set up. It
takes under a minute, and ends by saying that they're the same, or what
differs first:

```sh
python3 -I tools/wof-re/fresh.py /tmp/wof-copy ADA:2:21450 BEN:1:9000 "CLEO MAY:1:3200"
export WOF_GAME=/tmp/wof-copy
reluva-tool wof font /tmp/font.bin
python3 -I tools/wof-re/screens.py /tmp/wof "$(python3 -I tools/wof-re/wholegame.py)" 400 --font /tmp/font.bin
reluva-tool wof games "$WOF_GAME" /tmp/wof
```

- **`wholegame.py <kind>`** has what can happen around the rounds: a bonus
  round lost, a tie, the computer winning, names, champions, End and more. They
  can be recorded side by side, each in its own folder.
- **`randomgame.py <people> <seed>`** has turns of every kind, by people and
  the computer. A few people and seeds are needed.
- **`fresh.py`** makes a copy whose puzzles are all unused, or all used, with
  the champions it's given.
- **A session for the game-files test** is saved by `reluva-tool wof games`
  when it's given a file's name too, and only if they're the same. Its copy has
  to be one of `fresh.py`'s.
- **When something differs,** `reluva-tool wof screens` with the same two
  folders compares each drawing by itself. It doesn't know of End, so a
  recording it was pressed in isn't for it.
- **Whether the stand-in for a PC is right** is checked by `dosbox.py`, which
  plays a recording's keys in DOSBox and compares what's seen and heard.

## A playthrough by hand

- [ ] Add the game's folder: its name, language and details show, with
  *Partial* and a generated icon (the game has none).
- [ ] Verify Game Files passes; with `WHEELS.DAT` changed in a copy, it's
  named.
- [ ] Start it. The title's tune plays while the name is turned over; any key
  goes on, and the tune ends.
- [ ] A game by one person and the computer: a spin sounds and slows down as a
  wheel does, a letter found dings, a turn lost and a round solved have their
  tunes. The time to choose in feels like ten seconds.
- [ ] Win it, play the bonus round, and see your name in the champions list;
  then A, and pick yourself from it.
- [ ] End, while the wheel turns, asks whether to leave once it stops; another
  key goes on, End again goes back to the launcher.
- [ ] Start it again: the champion is still on the list, and the puzzles are
  others.
- [ ] Click another window during a turn: the screen goes black and the seconds
  stop, and go on when it's back. The same with Pause/Break, once *Manual
  Pause* is on; while a tune plays, it stops and goes on where it was.
- [ ] In Game Controls, give Spin another key, a mouse button and a
  controller's button: each spins, and F1, once it's removed, doesn't.
- [ ] `reluva-viewer <game folder>`: on the Round page a round can be played
  to its end, by one person against the computer and by three; a letter called
  lights up with a ding and the hostess turns it; on the Wheel page the wedge
  drawn is the one marked in the list, in all three rounds; the tunes sound
  right; the puzzles read as phrases.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 2026-12-25 | The 1987 release | Linux, on a virtual display | The launcher's three, by an AI tool with a script: the entry was written in `reluva.ini`, not made with **Add Game…** |
| 2026-12-25 | The 1987 release | Linux, on a virtual display | Every page of the data viewer, by an AI tool with a script. The tunes were played, but not heard |
| 2026-12-25 | The 1987 release | Linux | The screen compared with the original's, by an AI tool: ten runs, 11,125 screens, none differing |
| 2026-12-25 | The 1987 release | Linux, on a virtual display | The viewer's Screen page: a spin, a letter called and the rest shown, by an AI tool with a script. Not heard |
| 2026-12-25 | The 1987 release | Linux | Rounds compared with the original's, by an AI tool: `wholegame.py`, `randomgame.py` for seven seeds, and three with keys typed at set times. 15 rounds, 17,534 screens and 11,420 sounds, none differing or a tick off; nor did 8 rounds with two free spins held |
| 2026-12-25 | The 1987 release | Linux, on a virtual display | The viewer's Round page: an answer typed and refused, turns taken by the computer, and a round by the computer alone, by an AI tool with a script. Not heard |
| 2026-12-25 | The 1987 release | Linux | Whole games compared with the original's, by an AI tool: every kind of `wholegame.py`, `spins` at three gaps, `randomgame.py` for seven seeds, a full list with and without a place, and no puzzles left. 22 runs, 31,713 screens and 16,534 sounds, none differing or a tick off |
| 2026-12-25 | The 1987 release | Linux, on a virtual display | Started from an entry in `reluva.ini`: the title cut short, names, a champion picked, an answer begun, and left with End, by an AI tool with a script. The game's files were as before. Not heard |
| 2026-12-25 | The 1987 release | Linux, on a virtual display | By an AI tool with a script, not heard: Game Controls lists every control; a key and a mouse button were bound there, and keys bound to Spin, Solve, Finish and Leave did those in the game. Pause/Break for 11 seconds, and another window in front, each hid the puzzle and stopped the seconds. A second start took the next puzzle. The same at 30 frames a second, without VSync. Verify Game Files passed, and the game's files were as before. No controller was there to try |
| 2026-12-25 | The 1987 release | Linux | Whole games compared with the original's, by an AI tool, from copies made by `fresh.py`: every kind of `wholegame.py`, `randomgame.py` for six seeds, a full list with and without a place, and no puzzles left. 19 runs, 24,252 screens and 11,497 sounds. Which way the hostess faced as she stepped aside with nothing to turn differed in two, and was put right; none differs since, nor do 19 runs from before |
| 2026-12-25 | The 1987 release | Linux, on a virtual display | The original itself, in DOSBox 0.74, by an AI tool with a script: four whole games and a spin compared with the stand-in's recordings, and Shift, Ctrl, Alt, the locks, F11 and F12 pressed |
| 2026-12-25 | The 1987 release | Linux | The game-files test, by an AI tool: all eight steps |
