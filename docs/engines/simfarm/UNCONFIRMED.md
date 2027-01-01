# SimFarm: unconfirmed items

What Reluva does that hasn't been checked against the running original.
It's been compared with pictures of it on Windows 3.1
([REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#sources)), but nobody has
seen it running there. A recording of the DOS version, another program,
has been used for the rules the two share. What isn't known of the game's
files is in each page's open questions.

## Read from the code, not seen running

- **An airplane that comes down high up** over the airport is kept whole, as
  one that's low is: the code doesn't look at its height. The manual asks
  the player to be low ([controls.md](systems/controls.md#the-airplane)).

## Seen running, not traced in the code

- **No farm was lost for good**, only auctioned for its taxes, though the
  manual says that going bankrupt loses the game
  ([running.md](systems/running.md#money)).

## Inferred

- **A byte sent to port 0** by the
  [damaged instruction](systems/running.md#the-damaged-instruction) does
  nothing.

## Guessed

None yet.

## Settled

- **The game's speed** is by the count of Windows' timer, and Reluva's is the
  same as the code's ([running.md](systems/running.md#time)). How much longer
  a computer of the time took isn't known.
- **Prices and sums:** twelve prices in *Buy*, five of the tools' costs, the
  sum of a loan's payments, the town's vote at the end of the year, and the
  messages of a farm that can't pay its taxes are the same in a recording of
  the DOS version.

- **The area behind the inner windows** is white, as in five pictures of the
  original.
- **How a farm looks:** a new farm, and the scenario of one region, were
  compared with pictures of the original, and the *Edit* window's ground is
  the same in every pixel (37,500 and 77,244 of them). So are the date, the
  funds, the land's value and the weather's pictures.
- **The Map** is the same but for its letters, *H* and *T*, in Windows' font.
- **Landing the airplane** at the town's airport keeps it whole: seen, and
  the manual says so.
- **T and V** show the program's version in the message bar: seen.
