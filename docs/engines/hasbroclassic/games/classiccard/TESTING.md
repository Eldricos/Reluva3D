# Parker Brothers Classic Card Games: testing

## Automated checks

### Unit tests

`tests/engines/hasbroclassic/unit/`, a file per topic, each a suite
`hasbroclassic.unit.<topic>`, on data built in the tests (never the game's
files):

| Suite | What it checks |
|---|---|
| `hasbroclassic.unit.carrying` | The slip in Mille Bornes as a card is carried: what the code does as it is, put right, and another release's code left alone |
| `hasbroclassic.unit.detection` | An unknown release is recognised by its files' names, and an empty folder and the CD's root aren't; *Missing Content* tells of the movies and the music; Verify Game Files, of a whole install, a movie cut short, and another release |
| `hasbroclassic.unit.import` | The game imported from a CD, its image, an install, an install with the CD added or beside it, and an earlier import; a CD with a damaged cabinet; the board games' CD refused |
| `hasbroclassic.unit.leaving` | The slip in the program's leaving code: what it does as it is, put right, and another release's code left alone |
| `hasbroclassic.unit.menus` | A script with its files' menus and parts, one cut short, and one whose file isn't there; which pictures a menu uses; a text's lines; the characters' voices |
| `hasbroclassic.unit.opening_movies` | The two functions that play the opening movies made to return at once, and another release's code left alone |
| `hasbroclassic.unit.pictures` | The palette; a picture's runs, an empty one, and ones that run off; a font's map, measuring and drawing with it |
| `hasbroclassic.unit.resuming` | A made-up program taken to a saved game: each step in turn, only from its main loop; one still dealing, and one waiting for a first decision; a player who isn't there, a load refused, and a game that never comes to the player |
| `hasbroclassic.unit.saves` | A saved game's fields; ones changed in one place, damaged or cut short at every length, refused; the players' names, and the games they've played and won; which saves are offered, in what order, and opened |
| `hasbroclassic.unit.saying_go` | *Go* in Cribbage, not said for a player at another computer: what the code does as it is, put right, and another release's code left alone |
| `hasbroclassic.unit.second_chance` | A special card chosen for a *Second Chance* card in Free Parking, by a player at another computer: what the code does as it is, put right, and another release's code left alone |
| `hasbroclassic.unit.sounds` | The sounds' entries, a sound unpacked, one that's a file of its own, and a file cut short |

Reading the cabinets themselves is `common.unit.archives`' *installshield
5* and *import source*.

### The basic engine test

`hasbroclassic.engine` (`tests/engines/hasbroclassic/engine.cpp`), without the
game's files, against its record (`data/engine-record.txt`): a made-up CD
is imported, the result recognised and verified, then broken and verified
again.

### The game-files test

`hasbroclassic.gamedata.<step>` (`tests/engines/hasbroclassic/gamedata.cmake`),
with the game's own files
([DEVELOPMENT.md](../../../../DEVELOPMENT.md#the-game-files-test-with-your-own-copy-of-the-game)):

```sh
RELUVA_CLASSICCARD=<an install> RELUVA_CLASSICCARD_CD=<a copy of the CD, or its image's folder> ctest --test-dir build -L gamedata
```

| Step | What it runs |
|---|---|
| `release` | What the game is |
| `files` | Verify Game Files |
| `import` | The game imported from the CD, each file compared with the install's; its movies and music read, and one movie played for three seconds in the data viewer; a tutorial, twelve seconds in; Ace's movie, which fills the screen |
| `data` | Every picture and sound unpacked, and every menu, font and character's voice read |
| `viewer` | The data viewer's other pages, each after a few keys, and the pictures they make |
| `games` | The program run once for each of the nine games: a player signed in, the game dealt, and the picture kept |
| `saving` | Gin Rummy saved, the program quit from its own menu, then another deal and the saved game loaded |
| `resume` | Gin Rummy, Free Parking, Rack-O, Mille Bornes and Solitaire, each saved and then gone on with from the start, with a picture before and after |
| `resume_decided` | The same for Spades, Rook, Hearts and Cribbage, saved after the player's first decision |
| `whole_<game>` | A whole game of each, to its end: Gin Rummy at Master, Free Parking at Average, Hearts at Expert and the rest at Beginner; Rack-O's Bonus and Rook's Regular, with three players. Cribbage goes on to the high scores, the preferences and the credits; Solitaire is given up, then won |
| `whole_hot_seat` | Cribbage to its end by two people |
| `network` | Two copies at one table of Gin Rummy: hosted, found and joined, chat both ways, dealt, and the host's copy stopped; the other goes on as the host |
| `whole_network` | Cribbage to its end between two copies, both clicking *Go* whoever's turn it is |

From `games` on they run on a fixed clock and date. These and the two
before them go without the CD's files, so that a run repeats exactly, from
an install or an import.

In a whole game every place a card or a button may be is clicked over and
over, without looking at the cards, so the player mostly loses. The step
stops when the program has counted the game as played
([systems/scores.md](systems/scores.md#high-scores)): in Mille Bornes
that's the first hand somebody finishes, not the game's end. They take from ten seconds to three minutes (Spades)
each; `-j` runs several at once.

The records (`data/gamedata/english/`) were made on Linux from the English
CD's image and an install made from it.

### What the automated checks don't cover

The sound, most of the movies and the speed; each game at every level; the
window, its pause and the way back to the launcher; *Continue Game* and
the options from the launcher's own window. The launcher's own checks of
the game, in `gui.unit.library_maintenance`, take its details, its icon,
its name, its controls' group and its reasons for what it doesn't offer.

## A playthrough by hand

From the launcher, with an import from the CD:

1. **Start:** the two movies play with their sound, in step with it, and
   Escape skips each.
2. **Sign in:** type a name with a capital, choose OK and a character, and
   go on. Ace's movie plays before the choice of game.
3. **Each of the nine games:** it deals, the voices and effects are heard,
   and the music plays on without a gap. Play each to its end, and look at
   *High Scores* after it. Do so at each of the four levels, and in each
   variation of Rook, Rack-O and Solitaire.
4. **Speed:** the cards are dealt, and the characters move, as in a
   recording of the original ([research/recordings.md](research/recordings.md#speed)).
5. **The nine tutorials,** and the **?** menu's credits to their end.
   Escape or a click leaves a tutorial.
6. **Leave the window** during a deal, and come back: the deal waits, and
   so does the sound.
7. **Save** from the **?** menu, quit from it, and start again: the player
   is there, and the saved game loads.
8. **Continue Game** after that: the table as it was saved, with its sound,
   and the game plays on.
9. **Hot Seat:** sign in two players, and play a game taking turns. Each
   sees only their own cards.
10. **Over a network,** with two computers on one network: one hosts and
    the other joins ([README.md](README.md#using-it)); the same table at
    both, chat each way, the window left without the game stopping, and
    then one leaves. Again with the host's address typed.
11. **Pause/Break,** with *Manual Pause* on: the game and its sound stop,
    and go on from there. Try it with a card held, during a deal and in a
    movie, and quit while paused.

## Last checked

1 January 2027, on Linux:

- The game-files test's twenty-one steps, with the same records.
- All eight games between two copies on one computer, and longer games of
  each ([systems/network.md](systems/network.md#sources-and-checks)).
- Reluva's play, from an import, against recordings of the original: the
  speed, the pictures and the sound, by measuring them
  ([research/recordings.md](research/recordings.md)).

31 December 2026, on Linux, with the English CD's image and an install
made from it:

- The game-files test's nineteen steps, twice over, with the same records.
  `data`, `viewer`, `games` and `saving` had the same ones from the install
  and from an import.
- With `reluva-tool hasbroclassic play -resume`, each game's save gone on
  with at five speeds of the clock, so after five different deals: the
  same cards each time. A card or more was then played in each of the
  nine, and the computer's players answered.
- With `reluva-tool hasbroclassic play -hurry`, whole games beyond those
  of the test: Rack-O, Rook and Solitaire in each of their variations,
  Mille Bornes to 5,000 points, Hearts at two levels, Cribbage at two, Gin
  Rummy at two, and *Play again?* answered both ways. Rook and Cribbage
  were won, the others lost, but Solitaire, which was won by working out
  each deal from its save.
- From an import, the nine tutorials, each for nine seconds and then left
  with a click.
- `reluva-viewer` in a window, on an import: a menu, the sounds and a
  movie shown, the pages gone through with Tab, and left with Escape.
- With `reluva-tool hasbroclassic play`, from an import: the movies, the
  music, Ace's movie and Gin Rummy's tutorial, by their pictures and their
  sound's length. Nobody has listened to the sound.
- In the launcher, with the install: Gin Rummy started, a name typed, the
  window left during the deal and come back to, and the program quit from
  its own menu. The other eight games were started by `reluva-tool` only.
- In the launcher, *Saved Games...* with five saves, newest first, and
  *Continue Game* with a save of Spades: shown within a second, and played
  on. Pause/Break in play and as a save was loading: the
  program took no processor time, clicks meanwhile did nothing, and it
  went on from there. Quit while paused, by its question.
