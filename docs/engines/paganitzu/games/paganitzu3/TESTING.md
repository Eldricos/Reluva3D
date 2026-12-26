# Paganitzu Part 3: testing

## Automated checks

The unit tests, the engine test and the game-files test are the same as Part
1's: [its TESTING.md](../paganitzu1/TESTING.md#automated-checks). The game-files
test of this part:

```bash
RELUVA_PAGANITZU3=/path/to/part3 ctest --test-dir build -R paganitzu3.gamedata
```

Its `run` step goes through the story, the title and its pages; what's said in
room 1, the pause, the menu's pages, saving and *Continue Game*; room 13's other
world, there and back; room 20's moving walls, and a life given up; *Quit*, a
name typed for the high scores, the whole ending, and the file of scores it
leaves.

### Against the original

By scripts that aren't in the repository, with 1.02 running in DOSBox at 8,000
cycles, in the same way as for
[Part 1](../paganitzu1/TESTING.md#against-the-original).

**Saved games,** made by the same keys in both, had to be the same file, but for
the words [the program doesn't use](../../formats/saves.md#layout).

| What was tried | Runs | The same |
|---|---|---|
| Each of rooms 1 to 19, started again and left alone | 19 | 19 |
| Al against each thing he can meet: boulders, ooze, balls, passages from each side, statues pushed and broken, worms that push him | 18 | 18 |
| The way out, points and lives; the other world won, given up and lost to a devil; the curse; the events of rooms 6, 8, 13, 14, 19 and 20 | 28 | 25 |

The other three:

- **The curse, twice:** all the same but when it struck, which is by chance.
- **Into room 13's other world:** its keys could have fallen in too many ways to
  try them all. Reluva led there by another way had every cell and creature the
  same after as many half steps. What differed is what each had from before: the
  score, the lives, and the ends of lists.

Room 20 isn't among the first, as its walls move by chance: it was compared in
its second half and as that begins. Five more runs gave nothing to compare, as
the script's keys fell so that no game was saved; two of them were done again.

**Films.** DOSBox recorded the original's screen, and a script looked for each
picture of it that stays for some frames among Reluva's:

| Film | Pictures | The same | The others |
|---|---|---|---|
| The ending, its first 738 seconds | 2,261 | 2,245 | Three pages that a key cut short at another moment, and steps in the middle of a change |
| The ending, its last 300 seconds | 1,967 | 1,949 | The two fires, whose flicker goes by the clock |
| The story | 27 | 23 | Taken in the middle of drawing |

The two films overlap by a minute, and the pages after "The End" were filmed
once more, one after another. The title, its pages, the scores and a name typed
were compared too, or where they stand still. What differs is the gleam, which
comes by chance, moments of a change, and the [letters of a
name](KNOWN_DIFFERENCES.md#by-choice).

**The sounds and small things** were compared as for [Part
1](../paganitzu1/TESTING.md#against-the-original): the sounds of every scene
filmed for them and of the ending; two arrows held at once, the points for the
other world and room 20 with the code and without, the score going past 999,999,
each code, the joystick, the flicker on CGA, where chance puts room 15's way out
and room 20's walls, and how a speaking statue glints. Besides what's told
there, three mistakes of Reluva's came out, since put right:

- The codes were taken as 100 higher than the original's.
- A speaking statue glinted five times too slowly.
- In the ending the god's hum began 2 seconds after the stroke, not at once.

**The whole game.** A script searched each room for a way through, by the rules
alone, and wrote it down as keys
(`tests/engines/paganitzu/data/part3-keys.txt`). With the same moves, Reluva was
played from its start: the 20 rooms one after another without losing a life, and
the ending. The original wasn't played through: its rules were compared as
above.

### What the automated checks don't cover

- A known release's hashes, which only the game's own files match.
- How it sounds to a person, and how it feels to play in a window.

## A playthrough by hand

What's in [Part 1's list](../paganitzu1/TESTING.md#a-playthrough-by-hand) but
for its creatures and rooms, and with a copy of this part:

- [ ] The rooms from 1 to 20 can be solved, each leading to the next.
- [ ] A red ball takes a cell of ooze away, and a blue one turns a one-way
  passage; each shows on the panel until it's used.
- [ ] A loose statue without its ball can be pushed, and breaks beside another.
- [ ] A worm pushes Al, and doesn't harm him; a shooter that sees him kills him.
- [ ] With the way out's statue broken, its cell leads to the other world; all
  its gems win three lives and the next room; a devil or F6 leads back.
- [ ] In room 14, going at the sleeping statue three times brings the curse,
  which comes and goes in the rooms after.
- [ ] In room 20 the walls move, and once the way out is open there's a second
  half.
- [ ] After room 20 the ending plays, some sixteen minutes of it, and the high
  scores follow.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 25 December 2026 | 1.02 | Linux, in a window (Xvfb) | `reluva-tool detect`; *Add Game...*, listed with its name |
| 25 December 2026 | 1.02 | Linux | Every file against the table of releases; a copy with its rooms file changed is taken for an unknown release |
| 25 December 2026 | 1.02 | Linux | Its 26 rooms against the original's in DOSBox, two of them in CGA too; the game-files test |
| 25 December 2026 | 1.02 | Linux | [Saved games and films](#against-the-original) against the original in DOSBox |
| 25 December 2026 | 1.02 | Linux | [The whole game](#against-the-original), by script |
| 25 December 2026 | 1.02 | Linux | On CGA, [films](#against-the-original) of the story, the title, play and the ending against the original in DOSBox |
| 26 December 2026 | 1.02 | Linux, in a window (Xvfb) | On CGA, from the launcher: *Continue Game*, without vertical sync. By script, not by a person |
| 26 December 2026 | 1.02 | Linux | [The sounds and small things](#against-the-original) against the original in DOSBox |
