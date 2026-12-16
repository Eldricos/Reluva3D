# Wheel of Fortune 2003: a game, as it plays

> **Status:** partial · **Code:** the game's own, run (`src/engines/artech/host/`) · **Checked against:** runs of the English release on the fixed clock, their frames looked at; the puzzle draw in `Wheel3.exe`'s code · **Confidence:** seen, not traced, unless marked

## Overview

What a Normal Game goes through and the input it takes, as runs of the
game's own program showed it: the set-up, the rounds, solving, the Question, and the Bonus Round; and how the puzzles are drawn.
Reluva doesn't rebuild any of it; the game's program does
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
it is. On the person's turn SPIN and SOLVE are offered (about (400, 337)
and (557, 382)), and BUY A VOWEL (250, 380) too once the player has money
in the round. A clock shows after about 10 seconds without a choice, and
the turn is lost when it runs out, about 16 seconds in, with a movie of
Vanna. The computer players spin, call letters, buy vowels and solve on
their own, by the same buttons.

A spin takes about 11 seconds to land. A dollar wedge then waits for a
consonant, typed: a click on the letter strip below the board wasn't
taken, and the recordings' player typed theirs too, the pointer still.
A key pressed while the wedge's tag is still coming in is lost (one a
second after it landed was; one 4 seconds after was taken). Each of the letter's squares
is turned by Vanna and pays the wedge's value: two Ns on $500 paid
$1,000. BUY A VOWEL shows the five vowels about 3 seconds after the
click; one typed costs $250, and a vowel typed before they show isn't
taken. Called letters are taken off the strip. LOSE A TURN passes the
turn on, Vanna shown over the wheel. A computer player landed on PRIZE
and called a letter in the puzzle; what that wins isn't seen yet.

The first round starts with the person; after that the turn order moves
on. A round's money is kept only by the one who solves it, and no less
than $500 for it: rounds solved by the person with $0 in them paid $500;
one with $750 in it ($1,000 from the Ns, less $250 for an A) paid $750.
Before some rounds a prize is shown, won with the puzzle *(inferred)*:
a trip ($4,600), a sailing trip ($8,655), skiing ($4,150). The third
round was a Jackpot round, a movie of the jackpot before it.

### Solving

SOLVE, then the answer typed: each letter goes into the board's next
empty square, in reading order, flying in as it's typed; squares already
showing are passed over, as are spaces and punctuation, so typing only
the missing letters solves it as well as typing it all. A DONE button
shows until the board is full; Enter, or DONE, gives the answer. The
turn's clock goes on while it's typed: SOLVE at once and the letters at
a key each 0.35 seconds gave 21 keys (18 letters and the spaces) in
time.

### The Bonus Question

A puzzle of one of the Bonus Question's categories (Fill in the blank,
Fill in the number, Who is it?, Who said it?, Next line please, Where
are we?, Slogan, Clue) solved brings a question: after Vanna and the
board, a panel slides up over the bottom of the screen with three
answers, the puzzle's own three from `Regular.bin`
([puzzles.md](../formats/puzzles.md)), in boxes A, B and C at about
(400, 378), (400, 453) and (400, 528). The pointer over one lights it;
a click on it gives that answer and the panel goes. The recordings'
player clicked theirs, C (COCKTAIL, after "? PARTY ? LOUNGE ?
WIENERS"). In Reluva's match, Tom solved HEY DIDDLE DIDDLE THE CAT AND
THE FIDDLE, Next line please, and clicked A, THE COW JUMPED OVER THE
MOON, the right one: Vanna spoke to it, and Tom's total went from
$2,250 to $5,750 with the round's $500, so the answer paid $3,000
*(inferred)*. A wrong answer isn't run yet.

### After the last round

The scores are shown, largest first, and the winner goes to the Bonus
Round: a wheel of prizes, which went on to the puzzle with no click,
then a puzzle with R, S, T, L, N and E shown. Three consonants and a
vowel are typed (G, B, M, A here; keys 0.35 seconds apart lost the M,
typed while the B was still going in *(inferred)*, and 1.5 seconds apart
lost none), shown where they are, then the rest is typed as in a round,
Enter to give it (TOKYO here, with none of G, B, M and A: O, K, Y and O
typed after the T). Enter before then gives up: the answer is shown,
the prize lost. Won, the prize's movie plays (a cruise, $80,000), its
value added to the winnings; then WINNER with the total ($85,750), and
the main menu.

### How the puzzles are drawn

*(from the code)* Each round's puzzle is drawn as the round starts
(0x41cd30): the C library's `rand()` (0x4259cd, Microsoft's: the seed
times 214013 plus 2531011, bits 16 to 30 returned), taken modulo the
number of puzzles, 2,499 in `Regular.bin`, or 501 in `Bonus.bin` for the
Bonus Round (by a flag at 0x4a521c). From the one drawn it goes on to
the next not yet used this game (flags at 0x4a266c) and not on a list of
13 it never uses (0x41ceb0: 108, 403, 550, 931, 1201, 1231, 1244, 1259,
1916, 2125, 2271, 2383, 2433); the one taken is read from the file
(0x41d080). The seed is the clock's time in seconds: on the fixed clock
(1 October 2002, noon UTC) 1033473600, and the match's six puzzles are
those the draws give from it (*confirmed*, against a count of the calls
to `rand()`).

The draws share `rand()` with everything else random: the computer
players' moves, each spin (calls to it as the wheel starts), and a pick
from a list (0x423aa0) about every 6 seconds while the person's turn
waits, and at most events. So a
round's puzzle moves with all that went before it, and how long the
person takes moves it too: in the match, round 4's answer given before
the next pick, not after, made round 5's draw land on a Bonus Question
puzzle.

### What it keeps

When a game ends the game writes its records into `wheel.ini` in its
folder (in Reluva, the save folder): a section for each player by name,
and the places played. After one 5-round game won with $5,750 and the
Bonus Round's $80,000, in Hawaii:

```ini
[Player 1]
Name=tom
Winnings By Format=0 0 0 0 0 85750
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
- The puzzle draw: `Wheel3.exe`'s code at the addresses given, and a
  count of the calls to `rand()` in a run (a local change to `run`, not
  kept), each draw's puzzle worked out from the seed and checked against
  the board shown: Regular.bin's 43, 2186, 1472, 951 and 576, Bonus.bin's
  61.
- The Bonus Question: the Hawaii recording (the panel, the answers, the
  click), and the match's run.
- Nothing else here is from the program's code yet, nor checked against
  the original running on Windows.

## Open questions

- How the computer players choose their moves, and how a spin's
  landing is worked out (both from `rand()`).
- What the list picked from on the person's turn holds: Vanna's lines,
  perhaps.
- What a wrong Bonus Question answer does, and what the answer is worth
  in other rounds.
- How long the solve's clock runs, if it has one of its own.
- Which of `wheel.ini`'s six numbers is which game length (the 5-round
  game's went in the sixth), and which place each of the ten is.
