# Wheel of Fortune 2003: a game, as it plays

> **Status:** partial · **Code:** the game's own, run (`src/engines/artech/host/`) · **Checked against:** runs of the English release on the fixed clock, their frames looked at · **Confidence:** seen, not traced, unless marked

## Overview

What a Normal Game goes through and the input it takes, as runs of the
game's own program showed it: the set-up, the rounds, solving, and the
Bonus Round. Reluva doesn't rebuild any of it; the game's program does
it all. This is what the game-files test's match
([TESTING.md](../TESTING.md#the-game-files-test)) relies on, and what
its frames should show.

## How it works

### The set-up

From the main menu, Normal Game asks how many people play (one, here),
then the game's length: a choice cycled by the arrows either side of it,
at (250, 275) and (555, 275) on the 800 by 600 screen. Left from
Standard 15 Minute Game goes Short 10 Minute Game, 5 Round Game, then
4 Round Game; right from it, Extended 20 Minute Game first. Done
(400, 430) takes the one shown. Then each player's name, typed, Enter;
then the place (Hawaii), Done. With one person, two computer players
make up the three.

### A round

The board, its category above it, is shown blank; the letter strip
below; the wheel; the three players' scores, red (the person), yellow
and blue. The wheel's pointer takes the colour of the player whose turn
it is. On the person's turn SPIN and SOLVE are offered (about (395, 342)
and (560, 382)), and BUY A VOWEL too when the player has money in the
round (seen on a computer player's turn). A clock shows after about 12
seconds without a choice, and the turn is lost when it runs out. The
computer players spin, call letters and solve on their own, by the same
buttons.

The first round starts with the person; after that the turn order moves
on. A round's money is kept only by the one who solves it, and no less
than $500 for it: each of the five rounds, solved by the person with $0
in the round, paid $500. Before some rounds a prize is shown, won with
the puzzle *(inferred)* (a trip, $8,655, before the second); the third
was a Jackpot round.

### Solving

SOLVE, then the answer typed: each letter goes into the board's next
empty square, in reading order, flying in as it's typed; squares already
showing are passed over, as are spaces and punctuation, so typing only
the missing letters solves it as well as typing it all. A DONE button
shows until the board is full; Enter, or DONE, gives the answer.

### After the last round

The scores are shown, largest first, and the winner goes to the Bonus
Round: a wheel of prizes, which went on to the puzzle with no click,
then a puzzle with R, S, T, L, N and E shown. Three consonants and a
vowel are typed (G, B, M, A here; M, typed while the B was still going
in, wasn't taken *(inferred)*), shown where they are, then the rest is
typed as in a round, Enter to give it. Enter before then gives up: the
answer is shown, the prize lost. Won, the prize's movie plays (a cruise,
$80,000), its value added to the winnings; then WINNER with the total
($82,500), and the main menu.

### What it keeps

When a game ends the game writes its records into `wheel.ini` in its
folder (in Reluva, the save folder): a section for each player by name,
and the places played. After one 5-round game won with $2,500, in
Hawaii:

```ini
[Player 1]
Name=tom
Winnings By Format=0 0 0 0 0 2500
Games Completed By Format=0 0 0 0 0 1
[Themes Played]
Themes Played=0 0 0 0 0 0 1 0 0 0
```

A number for each of six game lengths, and for each of ten places
*(inferred)*; which is which isn't known yet.

## In Reluva

Nothing of this is Reluva's: the game's program runs it all
([hosting.md](hosting.md)). `reluva-tool artech run` gives it input at
set times (`-click`, `-key`, `-type`), and on the fixed clock a run
repeats exactly, so the same input plays the same game:
the game-files test's `match` step.

## Sources and checks

- Runs of `reluva-tool artech run -fixed-clock 80000`, their frames
  looked at, a second apart; the puzzles found in `Regular.bin` and
  `Bonus.bin` by their categories and words' lengths.
- Nothing here is from the program's code yet, nor checked against the
  original running on Windows.

## Open questions

- How the game picks its puzzles and the computer players' moves: the
  same input gave the same puzzles each time, but the menu's length
  didn't change the first five; perhaps they're drawn at the start.
- How long the turn's clock runs, and the solve's.
- Which of `wheel.ini`'s six numbers is which game length (the 5-round
  game's went in the sixth), and which place each of the ten is.
