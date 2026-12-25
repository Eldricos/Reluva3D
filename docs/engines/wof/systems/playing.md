# Wheel of Fortune: playing

> **Status:** done · **Checked against:** the running original, whole games to the tick, and the code · **Confidence:** confirmed unless marked

## Overview

A game for three: one to three people, and the computer in the empty
seats. Three rounds of guessing a phrase by its letters, spinning a wheel
for what each letter pays, then a bonus round for whoever has won most.

## How it works

Addresses are in [the unpacked program](../formats/menu-exe.md). Times are
in ticks, 64 to a second ([sound.md](sound.md#the-timer)).

### A game

From `0x0043`, over and over until the player leaves:

1. **The title** is shown once, as the program starts (`0x1f28`): the hostess
   turns the game's name over on the board, then any key begins. One pressed
   before that ends it, once she has turned the letter she's at and left.
2. **The players** (`0x36a7`): how many people, F1, F3 or F5 for one, two
   or three. Then for each, whether they're a returning champion, F1 or F3,
   if the list has any ([champions.md](champions.md)), or their name.
3. **The rest are the computer's,** named from its 14 names: a random one,
   then the next ones, passing over any a person has taken (`0x392b`).
4. **Three rounds** (`0x00cc`). Player 1 starts the first, player 2 the
   second, player 3 the third.
5. **The bonus round** (`0x2079`), or none.
6. **Again, or not** (`0x3f1a`): A plays again from the players, E leaves to
   DOS, Space shows the champions, once.

### Names

Up to ten letters and spaces; the tenth can't be a space, the first can.
Backspace, Left and Delete take the last one back. Return is ignored until
there's one (`0x39fb`). Two people can have the same name.

### A round

- The puzzle is put on the board and its consonants and vowels counted
  (`0x1003`). A `-` or `'` is shown from the start, and isn't counted.
- The wheel's highest value and special wedges are listed, and any key
  starts the round (`0x0b77`). The wheel shown there is always in its first
  position; the first spin goes on from where the last one stopped.
- Players take turns until it's solved (`0x00cc`). A player goes on until
  they lose the turn. Then, if they have a free spin and the round isn't
  over, they're asked whether to use it (`0x33b8`): using it is another
  turn.

### A turn

The player chooses, within 10 seconds (`0x0153`):

| Key | Choice | Offered while |
|---|---|---|
| F1 | Spin | There are consonants left |
| F3 | Buy a vowel, for $250 | There are vowels left, and this round's score is $250 or more |
| F5 | Solve | Always |

- **When neither F1 nor F3 can be offered,** solving starts by itself
  (`0x1b7c`).
- **When time runs out,** the turn is lost: here, for a letter and in
  solving (`0x2da5`).
- **The time a question is asked** starts its clock, and keys pressed before
  then are lost ([Keys](#keys)).

### The wheel

- **It has 24 wedges,** different in each round, in
  [the program's data](../formats/menu-exe.md). A wedge is a sum, or one of
  three marks: 1 is Bankrupt, 2 is Lose A Turn, 3 is Free Spin (`0x02eb`).
- **A spin** (`0x0bd4`) turns it through a table of 72 steps, starting at a
  random one from 0 to 24 and going on to the end. It moves 48 to 72 of
  its 48 pictures, two to a wedge, so it goes round once to one and a half
  times, in 6.5 to 7.8 seconds.
- **The steps get longer:** step `i` lasts 24 to the power of
  `(i + 50) / 143` ticks, rounded down: 3 at first, 14 at the end
  (`0x2432`).
- **Bankrupt** takes this round's score, not earlier ones', and the turn.
  Free spins are kept (`0x09d4`).
- **Free Spin** gives one to keep, and the turn goes on (`0x0a34`).

### Letters

- **A consonant** (`0x0878`), within 10 seconds, pays the wedge's sum for
  each time it's in the puzzle. A vowel typed here loses the turn, and isn't
  called.
- **A vowel** (`0x0363`) costs $250 however often it's there. It's paid
  before the letter is chosen, so running out of time loses it too.
- **A letter already called, or one that isn't there,** loses the turn.
- **When only vowels are left** after a consonant, the players are told
  (`0x3cdb`).

### Solving

`0x0589`. The board's squares are shown again as a text, the letters still
hidden as gaps. The player types those only, within 30 seconds.

- The cursor goes to the next gap by itself; Backspace, Left and Delete go
  back one.
- Return ends it at any time. It's right when every gap's letter is.
- With nothing hidden, it's right without typing.
- A wrong answer or no time left loses the turn.

### Waits

What's drawn stands for a while before the game goes on, in ticks:

| After | Ticks |
|---|---|
| The key that starts a round | 64 |
| Bankrupt; a letter that isn't there, was called, or is a vowel in a consonant's place; a wrong answer; time running out | 200 |
| Then, after a wrong answer, the scores drawn again | 100 |
| Lose A Turn, Free Spin | 100 |
| A letter typed that was called already, before it's said | 32 |
| Buy Vowel chosen | 32 |
| Told that only vowels are left | 80, a ding every 16 |
| Solve chosen, before the answer is asked for | 128 |
| Yes or No to a free spin | 100 |
| A round solved with every letter already shown | 320 |
| The bonus round's answer wrong, after the letters left are shown | 100 |

- **The 200 are two pauses of 100** (`0x1cc3`), and each starts the game's
  count of ticks again. Solve's 128 are counted from wherever that count last
  began, not from the choice. So when a player can only solve, right after
  another lost the turn, just 28 are left to wait; and a person who took two
  seconds to choose waits no more.
- **An answer given within its first second** waits until 32 ticks of it are
  over (`0x075a`).
- The computer's own waits are in
  [computer-players.md](computer-players.md#pauses), and the hostess's and the
  wheel's in [screen.md](screen.md).

### Scores

- **Solving a round** adds that player's score for the round to their total,
  counting it as $200 if it's less (`0x31e0`). The others'
  scores for the round are lost.
- **Free spins** are kept from round to round, and even into the next game,
  with whoever is in the same seat. Only a bonus round that's won clears
  them (`0x31e0`).

### The bonus round

- **Who plays it** is the one player whose total is more than both others'
  (`0x3d87`). A tie for the most has no winner: the players are told, any key
  starts another game, and nothing is saved.
- **The computer never plays it.** If it wins, one of three excuses is given,
  at random, and the round's scores are cleared (`0x3e22`).
- **A person** (`0x2079`):
  1. chooses one of four prizes with Up and Down, then Return: worth $8,000,
     $10,500, $9,750 and $11,200;
  2. gets a fourth puzzle, and gives five different consonants, then a vowel.
     A consonant is taken back as in a name; for the vowel, another takes
     its place, and only Backspace takes it away. Return goes on, once
     they're all there;
  3. sees where those are, then has 30 seconds to solve it, once. If they
     were all the puzzle's letters, it's solved: in this file four games
     have such a puzzle.
- **Winning** adds the prize to their total. Win or lose, they're a champion
  ([champions.md](champions.md)).

### Random numbers

- The generator is Microsoft C's `rand` (`0x9c23`): what `random::msvcRand`
  gives in Reluva ([random.md](../../../common/random.md)).
- A number from `a` to `b` is `a + rand() % (b - a + 1)` (`0x0fe5`).
- **It isn't seeded when the program starts,** so everything random before
  the first turn is the same each time: the board's dots, the computer's
  names, and the first puzzles, which were seen to be.
- **Any key pressed as a person chooses in their turn** seeds it (`0x01b1`),
  one that chooses nothing too,
  with how many times the waiting loop has run since the program started,
  in 16 bits: chance, in effect, as it depends on the PC's speed.

### Keys

Which key does what is on [controls.md](controls.md).

- Letters are taken in either case.
- **Keys typed ahead are thrown away** between one step and the next
  (`0x240e`), and always before a question *(confirmed)*.
- **End** among those asks whether to leave: End again leaves, any other
  key goes on (`0x2f7e`). It ends the tune that's playing. So End works while
  something is shown, once that's over; at a question it's a key like any
  other.
- Two waits don't look for End themselves: before an answer is asked for and
  before a right one is applauded, what's said comes first, then the
  question.
- Ctrl+C does nothing (`0x4cba`).

## In Reluva

All of it, in `src/engines/wof/game/`:

- `game.cpp` goes from the title to leaving, game after game. Its parts are
  `new_players.cpp`, `round_play.cpp` and `bonus_play.cpp`; `solving.cpp` is
  the answer, for the last two.
- `flow.cpp` is what they're all played by: they show something for some
  ticks and say what follows, or ask something and say what's done with a
  key. It's looked at as often as the program likes: it goes on from when each
  wait was over, not from when that was noticed. End is there too.
- `rules.cpp` has the rules, with no screen and no clock: whose turn it is,
  what can be chosen, what a letter does, scores, the champions' places.
  `answer.cpp` is what's typed to solve a puzzle.
- `screen.cpp` and `panels.cpp` draw ([screen.md](screen.md#in-reluva)).
- `chance.h` has the random numbers. They're seeded at the same moments, but
  from how long people have taken to choose, in milliseconds
  ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md#by-choice)).
- **The puzzles used** are saved as they're picked, in Reluva's own folder
  for the game ([answers.md](../formats/answers.md#in-reluva)).

## Sources and checks

- **Where the facts come from:** the program's code, at the addresses given.
- **How it was checked:** games were played in the original, run by
  `tools/wof-re/screens.py`, and again in Reluva by `reluva-tool wof games`,
  with the same keys, typed at the same times, and the same seeds
  ([TESTING.md](../TESTING.md#comparing-it-with-the-original)). In 41 runs,
  every screen, sound and time was the same: 55,965 screens and 28,031 sounds.
  So were the puzzles marked as used and the champions saved. 27 of the runs
  go from the title to leaving, the others are turns taken at random.
- **16 of them are played again** by the
  [game-files test](../TESTING.md#the-game-files-test).
- **Between them** they have a bonus round won, lost and run out of time; a
  tie; the computer winning; names typed in every way; returning champions; a
  list with and without a place for the winner; all the puzzles used; free
  spins kept into the next game, after a bonus round that was lost; and End
  pressed during the title, a spin, a letter called, an answer right and
  wrong, time running out, a round's start and end, and the bonus round.
- 62 rounds were compared by themselves before that. In three of them, keys
  were typed at set times, during the waits too: of 1,881, the original took 73
  and Reluva does the same with them.
- The steps' lengths were worked out from the formula, and the tables read
  from the file.

## Open questions

- Whether free spins going into the next game was meant. It's what the
  original does.
