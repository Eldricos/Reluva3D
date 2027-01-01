# Parker Brothers Classic Card Games: notes from recordings

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

January 2027. Nine recordings of the original being played, one for each
game, three hours and twenty minutes in all, compared with Reluva playing the
same things. They're a player's videos from YouTube: 640 by 480, 30
frames a second, their sound at 44.1 kHz. They aren't kept in the
repository. The desktop shows once, of Windows 98 or one like it. What
machine it was, or whether it was a virtual one, can't be told.

Reluva was run by `reluva-tool hasbroclassic play` at its usual speed,
from an import, its screen recorded and its sound kept with `-wav`.

## Speed

A card is dealt every so many seconds:

| Game | The original | Reluva |
|---|---|---|
| Mille Bornes | 0.40 | 0.40 |
| Cribbage, Free Parking | 0.30 | 0.30 |
| Rook | 0.25 | 0.25 |
| Spades, Gin Rummy | 0.20 | 0.20 |
| Hearts, Solitaire | 0.10 | 0.10 |

Solitaire's 28 cards take 2.73 and 2.77 s in the recording, 2.70 in
Reluva. In Rack-O a card is carried for 0.63 s in both, and the next sets
off 1.53 s after it did.

The arrows by whoever's turn it is move in a cycle of 12 steps of the
program's counter. In the recordings it takes 316 to 321 ms (Gin Rummy,
Cribbage, Spades, Hearts), in Reluva 320 to 323. So a step took the
original 26 to 27 ms, as in Reluva.

Computer players wait as long before they play: in Hearts and Rook mostly
0.5 to 0.6 and 1.0 s in both.

## Pictures

The nine tables, the choice of game, the opening movies and Ace's are in
the same places, to the pixel of the recording, with colours within a few
parts in a hundred. Two things differed, from one cause:

- Reluva left about four black pixels at the right and bottom edges;
- of Ace's movie before the choice of game only what moved was drawn, and
  not the ring around him.

The program maximizes its window, and takes the inside of it for its
screen's size. Reluva's window kept its frame on the screen, and so had
796 by 596 inside. It's now as Windows makes it, and both are gone.

## Sound

| | The original | Reluva |
|---|---|---|
| Music, against the tune's file | -10 to -13 dB | -10 dB |
| A card put down, against its file | -11 dB (-14 once) | -12 dB |
| The movies' pitch and length | the same | the same |

The recordings' loud moments are turned down the most, in every movie, as
a recorder's limiter does, so their levels are no exact measure.

The tunes follow each other in one order, whichever is first: Ricos Rhumba,
Boogie Man, Descarga, Sharky's Blues, You Got Rhythm, Swingin' Time.
In nine minutes of Reluva five of them came in that order, each about
1.6 s after the one before had ended.

The recordings' sound comes late: a card's is heard 0.2 s after it's
seen, and a movie's 0.3 s after its picture. In Reluva they come together,
to 0.05 s, as in the movies' own files. Whether the lateness is the
recorder's or the machine's can't be told.

## What else they show

- Mille Bornes is played for over 15 minutes, past 5,000 points, and
  doesn't stop.
- The last asks *Really quit this program?*, and ends there: what
  quitting does isn't seen.
- High scores, saving and loading, the credits, Hot Seat and the other
  eight tutorials weren't compared.
