# Paganitzu Part 2: testing

## Automated checks

The unit tests, the engine test and the game-files test are the same as Part
1's: [its TESTING.md](../paganitzu1/TESTING.md#automated-checks). The game-files
test of this part:

```bash
RELUVA_PAGANITZU2=/path/to/part2 ctest --test-dir build -R paganitzu2.gamedata
```

Its `run` step goes through the story, the title and its pages; an amulet, the
pause, the menu's pages, saving and *Continue Game*; a room's hint, and a life
given up; the scene after room 10, to room 11; Al's dream; and the last room's
way out, *Quit*, a name typed for the high scores, the ending from its start to
its question, and the file of scores it leaves.

### Against the original

By scripts that aren't in the repository, with 1.02 running in DOSBox at 8,000
cycles, in the same way as for
[Part 1](../paganitzu1/TESTING.md#against-the-original).

**Saved games,** made by the same keys in both, had to be the same file, but for
the words [the program doesn't use](../../formats/saves.md#layout).

| What was tried | Runs | The same |
|---|---|---|
| Each of the 20 rooms, started again and left alone | 20 | 20 |
| Al against each thing he can meet, walls and what's in them, boulders, lava, levers, burners, wraiths and crawlers, amulets put down among things, beside each other, at the edge and with a wraith in them | 13 | 13 |
| Deaths by a wraith, a crawler, flames from above and below and an amulet; the way out, open and shut; lives | 8 | 8 |
| The levers of rooms 6, 11, 15, 16 and 17, the hints of rooms 2 and 8, room 3's text, Al's dream | 14 | 14 |
| An amulet, put down with Enter | 1 | 1 |
| Codes | 5 | 5 |

A few more runs gave nothing to compare: the script's keys fell so that Al was
dead or the menu shut before the game was saved.

**Films.** DOSBox recorded the original's screen, and a script looked for each
picture of it that stays for 3 frames, less than a tick of the clock, among
Reluva's:

| Film | Pictures | The same | The others |
|---|---|---|---|
| The ending, whole | 2,104 | 2,103 | Taken in the middle of a letter's drawing |
| The scene after room 10, its first 330 seconds | 4,869 | 4,868 | The same |

The scene's last minute was filmed too, up to room 11; what isn't the same there
is play in that room, not the scene. The logos, the story, the title, its
scores, the makers, the pages about the game and on ordering, a name typed, two
hints, the dream and the 20 rooms' pictures were compared in the same way, or
where they stand still. What differs is random or falls at another moment: which
gem sparkles, where the lava's pattern is, the gleam.

**The sounds and small things** were compared as for [Part
1](../paganitzu1/TESTING.md#against-the-original): the sounds of every scene
filmed for them, the scene after room 10 and the ending; two arrows held at
once, all 20 hints, one of them found by a dead Al, an amulet in his dream, the
score going past 999,999, the points for room 20, each code, and the joystick's
two buttons. What differed is told there.

**The whole game.** A script searched each room for a way through, by the rules
alone, and wrote it down as keys
(`tests/engines/paganitzu/data/part2-keys.txt`). With the same moves, Reluva was
played from its start: the logos and the story, the title, the 20 rooms one
after another without losing a life, with some of the hints, the scene after
room 10 and Al's dream, the ending, a name typed, and the title again. It scored
56,056, a point less than the rules alone with those keys, as it took a pass
more in room 15. The original wasn't played through: its rules were compared as
above.

### What the automated checks don't cover

- A known release's hashes, which only the game's own files match.
- How it sounds to a person, and how it feels to play in a window.

## A playthrough by hand

What's in [Part 1's list](../paganitzu1/TESTING.md#a-playthrough-by-hand) but
for its creatures and rooms, and with a copy of this part:

- [ ] The rooms from 1 to 20 can be solved, each leading to the next.
- [ ] Enter puts down an amulet, which blinks and goes off after two seconds.
- [ ] A wraith, a crawler, a flame and an amulet each kill Al, and Enter starts
  the room again with a life less.
- [ ] Walking into a lever moves it, and its burner lights or goes out.
- [ ] In room 1, the hint is found at the right place, and the skull speaks.
- [ ] After room 10 the skull and Al talk, and the game goes on in room 11 with
  the same score and lives.
- [ ] In room 15, Al slips on the way out and dreams.
- [ ] After room 20 the ending plays, with its lightning seen and heard, and
  asks whether to see it again.

## Last checked

| Date | Release | Platform | What was checked |
|---|---|---|---|
| 25 December 2026 | 1.02 | Linux, in a window (Xvfb) | `reluva-tool detect`; *Add Game...*, listed with its name |
| 25 December 2026 | 1.02 | Linux | Every file against the table of releases; in a copy, a missing file, one cut short and one changed near its start, each named |
| 25 December 2026 | 1.02 | Linux | Its 20 rooms against the original's in DOSBox, two of them in CGA too; the game-files test |
| 25 December 2026 | 1.02 | Linux, in a window (Xvfb) | Started from the launcher's list: the logos, the story, the title, room 1 and the menu; a game saved, *Quit*, back to the launcher, and *Continue Game*. By script, not by a person |
| 25 December 2026 | 1.02 | Linux | [Saved games and films](#against-the-original) against the original in DOSBox |
| 25 December 2026 | 1.02 | Linux | [The whole game](#against-the-original), from the title to the ending, by script |
| 25 December 2026 | 1.02 | Linux | On CGA, [films](#against-the-original) of the story, the title, play and the ending against the original in DOSBox |
| 26 December 2026 | 1.02 | Linux, in a window (Xvfb) | On CGA, from the launcher: *Continue Game*, Pause/Break, with vertical sync. By script, not by a person |
| 26 December 2026 | 1.02 | Linux | [The sounds and small things](#against-the-original) against the original in DOSBox |
