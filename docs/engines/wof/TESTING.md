# Wheel of Fortune: testing

## Automated checks

### Unit tests

`tests/engines/wof/unit/`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `wof.unit.detection` | Recognising a made-up copy, only with all six files; Verify Game Files naming what's missing or damaged; nothing offered to import |
| `wof.unit.formats` | Each reader on a program, pictures, puzzles and champions made up in `tests/engines/wof/install.cpp`; a program whose tables aren't where the 1987 release's are refused; damaged files refused by name, or read without harm |
| `wof.unit.rules` | Letters, scores, what can be chosen, solving, who wins and the champions' places, without a screen; what the computer does for each number it can draw, and the letters it picks |
| `wof.unit.round` | A round played by keys and the clock: each kind of wedge, letters, vowels, time running out, solving, free spins, only vowels left; the computer playing alone, the same however often it's looked at |
| `wof.unit.game` | What's around the rounds: the title, and cut short; names; the computer's names, never a person's; returning champions; the bonus round won, lost, too late, and shown whole by its letters; whole games, with the puzzles marked and the champion's place; a tie; a full list; the computer winning; leaving |
| `wof.unit.screen` | The board, ovals, scores, messages and solving text drawn as told; the hostess's walks and a spin, their ticks and sounds; what she passes left as it was; the box that asks about leaving; steps played by the clock |

### The basic engine test

`wof.engine` (`tests/engines/wof/engine.cpp`), without the game's files: a
made-up copy is found and checked, then played from its title to leaving, a
wrong answer and a spin in between, with nothing written; a folder without
the files is refused; and its data viewer goes through every page. All of it
is compared with its record (`data/engine-record.txt`).

### The game-files test

Not yet.

### What the automated checks don't cover

The 1987 release itself: that its own files are recognised and read, that
one that's damaged is named, that the screen is as the original draws it, and
that games go as the original's do. All need the game.

### Comparing it with the original

With the tools of [tools/wof-re/](../../../tools/wof-re/README.md) set up. It
takes under a minute, and ends by saying that they're the same, or what
differs first:

```sh
reluva-tool wof font /tmp/font.bin
python3 -I tools/wof-re/screens.py /tmp/wof "$(python3 -I tools/wof-re/wholegame.py)" 400 --font /tmp/font.bin
reluva-tool wof games "$WOF_GAME" /tmp/wof
```

- **`wholegame.py <kind>`** has what can happen around the rounds: a bonus
  round lost, a tie, the computer winning, names, champions, End and more. They
  can be recorded side by side, each in its own folder.
- **`randomgame.py <people> <seed>`** has turns of every kind, by people and
  the computer. A few people and seeds are needed.
- **A full champions list, and no puzzles left,** need a copy whose
  `CLIST.DAT` or `ANSWERS.DAT` has been changed to say so.
- **When something differs,** `reluva-tool wof screens` with the same two
  folders compares each drawing by itself. It doesn't know of End, so a
  recording it was pressed in isn't for it.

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
- [ ] Click another window during a turn: the seconds stop, and go on when
  it's back.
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
