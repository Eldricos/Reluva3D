# Wheel of Fortune: playing

> **Status:** not started · **Checked against:** a whole game in the running original, and the code · **Confidence:** from the code unless marked

## Overview

A game for three: one to three people, and the computer in the empty
seats. Three rounds of guessing a phrase by its letters, spinning a wheel
for what each letter pays, then a bonus round for whoever has won most.

## How it works

Addresses are in [the unpacked program](../formats/menu-exe.md). Times are
in ticks, 64 to a second ([sound.md](sound.md#the-timer)).

### A game

From `0x0043`, over and over until the player leaves:

1. **The title** is shown once, as the program starts (`0x1f28`).
2. **The players** (`0x36a7`): how many people, F1, F3 or F5 for one, two
   or three. Then for each, whether they're a returning champion, if the
   list has any ([champions.md](champions.md)), or their name.
3. **The rest are the computer's,** named from its 14 names: a random one,
   then the next ones, passing over any a person has taken (`0x392b`).
4. **Three rounds** (`0x00cc`). Player 1 starts the first, player 2 the
   second, player 3 the third.
5. **The bonus round** (`0x2079`), or none.
6. **Again, or not** (`0x3f1a`): A plays again from the players, E leaves to
   DOS, Space shows the champions.

*(confirmed)*, but for returning champions.

### Names

Up to ten letters; a space can't be the tenth. Backspace, Left and Delete
take the last one back. Return is ignored until there's one (`0x39fb`).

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

The player chooses, within 10 seconds *(confirmed)* (`0x0153`):

| Key | Choice | Offered while |
|---|---|---|
| F1 | Spin | There are consonants left |
| F3 | Buy a vowel, for $250 | There are vowels left, and this round's score is $250 or more |
| F5 | Solve | Always |

- **When neither F1 nor F3 can be offered,** solving starts by itself
  (`0x1b7c`).
- **When time runs out,** the turn is lost: here, for a letter and in
  solving (`0x2da5`).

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
  each time it's in the puzzle. A vowel typed here loses the turn.
- **A vowel** (`0x0363`) costs $250 however often it's there. It's paid
  before the letter is chosen, so running out of time loses it too.
- **A letter already called, or one that isn't there,** loses the turn.
- **When only vowels are left** after a consonant, the players are told
  (`0x3cdb`).

### Solving

`0x0589`. The board's squares are shown again as a text, the letters still
hidden as gaps. The player types those only, within 30 seconds
*(confirmed)*.

- The cursor goes to the next gap by itself; Backspace, Left and Delete go
  back one.
- Return ends it at any time. It's right when every gap's letter is.
- With nothing hidden, it's right at once.
- A wrong answer or no time left loses the turn.

### Scores

- **Solving a round** adds that player's score for the round to their total,
  counting it as $200 if it's less (`0x31e0`) *(confirmed)*. The others'
  scores for the round are lost.
- **Free spins** are kept from round to round, and even into the next game,
  with whoever is in the same seat. Only a bonus round that's won clears
  them (`0x31e0`).

### The bonus round

- **Who plays it** is the one player whose total is more than both others'
  (`0x3d87`). A tie for the most has no winner: the game ends there, and
  nothing is saved.
- **The computer never plays it.** If it wins, one of three excuses is given
  (`0x3e22`).
- **A person** (`0x2079`) *(confirmed)*:
  1. chooses one of four prizes with Up and Down, then Return: worth $8,000,
     $10,500, $9,750 and $11,200;
  2. gets a fourth puzzle, and gives five different consonants, then a vowel.
     They can be taken back until Return;
  3. sees where those are, then has 30 seconds to solve it, once.
- **Winning** adds the prize to their total. Win or lose, they're a champion
  ([champions.md](champions.md)).

### Random numbers

- The generator is Microsoft C's `rand` (`0x9c23`): what `random::msvcRand`
  gives in Reluva ([random.md](../../../common/random.md)).
- A number from `a` to `b` is `a + rand() % (b - a + 1)` (`0x0fe5`).
- **It isn't seeded when the program starts,** so everything random before
  the first turn is the same each time: the board's dots, the computer's
  names, and the first puzzles, which were seen to be.
- **A key pressed as a person chooses in their turn** seeds it (`0x01b1`)
  with how many times the waiting loop has run since the program started,
  in 16 bits: chance, in effect, as it depends on the PC's speed.

### Keys

- Letters are taken in either case.
- **Keys typed ahead are thrown away** between one step and the next
  (`0x240e`) *(confirmed)*.
- **End** among those, or pressed when the game looks for them, asks whether
  to leave: End again leaves, any other key goes on (`0x2f7e`).
- Ctrl+C does nothing (`0x4cba`).

## In Reluva

Not done yet: the game can't be played.

## Sources and checks

- **Where the facts come from:** the program's code, at the addresses given.
- **How it was checked:** a whole game by three people was played in the
  original, run by `tools/wof-re/pc.py`: a letter, three rounds solved, and
  a bonus round won. Two shorter ones had the computer's players in them.
- The steps' lengths were worked out from the formula, and the tables read
  from the file.

## Open questions

- Whether free spins going into the next game was meant. It's what the code
  does; it hasn't been seen.
