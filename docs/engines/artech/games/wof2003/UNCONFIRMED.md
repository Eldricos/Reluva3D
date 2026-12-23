# Wheel of Fortune 2003: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **A typed name already kept loses its record:** in Reluva tom's
  $22,050 was gone once a Solo Game for "tom" had been set up, and the
  code says why (0x4175b2, 0x4110a6); it would hold for the original
  too, but isn't checked there, nor whether its set-up offers past
  players another way ([play.md](systems/play.md#what-it-keeps)).

- **A computer player keeps none of a right Bonus Question answer:**
  its $3,000 goes into the round's money (0x401349) after that has been
  banked, and the next round clears it (0x41bb58); a computer player
  hasn't been seen answering right
  ([play.md](systems/play.md#the-bonus-question)).
- **What a computer player's level above 1 does:** the code takes 1 to
  10 and asks for less of the board shown before solving as it rises,
  but only 1 has been seen given
  ([play.md](systems/play.md#the-computer-players)).

## Seen running, not traced in the code

- **Vanna's voice is heard where it should be:** the audio compression
  manager converts her lines' GSM 6.10, 1,651 blocks by the first
  puzzle's board, on a decoder that matches libgsm on every one of
  them; that the game then plays them, and when, isn't checked by ear
  ([hosting.md](systems/hosting.md#its-sounds)).
- **Indeo's first message 0x5001 can be ignored:** its fields changed
  nothing on Intel's codec but one, 0x28, which stretches the colours;
  the game was seen to send it 0, but not on every movie
  ([hosting.md](systems/hosting.md#what-it-uses-of-windows)).
- **A Solo Game out of free spins shows no answer:** the help says the
  puzzle's answer is shown when they're used up; in Reluva the board
  stayed blank before WINNER. The original isn't run to that point
  ([play.md](systems/play.md#solo-game)).
- **The lost Bonus Round's movie is dark:** its frame opens for about 4
  seconds with nothing in it in Reluva; what the original shows there
  isn't known ([play.md](systems/play.md#after-the-last-round)).

- **A paused window is black:** with the focus taken away, `reluva` on
  a virtual display showed the window black, not the game's last frame
  dimmed as the launcher draws it; whether that's the virtual display's
  or the engine's hasn't been looked into.

## Inferred

- **The Options aren't kept:** `wheel.ini` has no key for them and the
  program sets them once as it starts; a run's save had nothing new
  after they were changed. Whether a second start has them back at 10
  seconds until Options is opened, and on, isn't run
  ([play.md](systems/play.md#options)).
- **A turn gets 10 seconds until Options is opened:** the game's index
  lies past the data the file holds, so it starts at 0 on Windows as in
  Reluva; not checked on the original
  ([play.md](systems/play.md#options)).
- **The Contestant Exam's introduction is Charlie's:** a voice line,
  `menus.dat`'s entry 1862, played over its title; a man's voice by its
  pitch, and the help says Charlie introduces it; a speech recogniser's
  words for it fit the exam. Not heard against the original ([play.md](systems/play.md#contestant-exam)).
- **The sprites' palettes are blue, green, red:** chosen by drawing
  them over the backgrounds, which they fit only that way; the game's
  drawing copies the three bytes in that order into a 24-bit screen,
  whose order isn't traced ([uap.md](formats/uap.md#palette-entries)).
- **A puzzle's rows hold whole words:** where two rows run edge to edge
  they are read as two words ([puzzles.md](formats/puzzles.md#records)).
- **The original plays the train for the $15,000 prize:** the 10th
  movie name runs `fpSky.avi` and `fpRail.avi` together, and its path
  is made from the last part; seen so in Reluva, not in the original
  ([play.md](systems/play.md#the-bonus-rounds-prizes)).
- **The timed games run 9.6, 19.2 and 24 minutes:** 6,000, 12,000 and
  15,000 counts of 96 ms, the game's tenths of a second, so 10, 20 and
  25 minutes by its own count; in Reluva the counts ran out when they
  say (the Short 10's Hurry-up Round set 8 seconds later, its event
  waiting behind a turn's start). Nothing in the code pauses them in a
  game, but the original's 16 ms timer may keep time differently
  ([play.md](systems/play.md#a-timed-game)).
- **The original stops on the Bonus Round's 11th prize:** its movie
  name is null in the code, and Reluva's interpreter stopped reading it;
  the original isn't run to that point
  ([play.md](systems/play.md#the-bonus-rounds-prizes)).

## Guessed

None yet.

## Settled

- **A right Bonus Question answer pays $3,000, in any round:** the
  code adds 0xbb8 to the winnings for a click or a key (0x418dad,
  0x41a6fd), and Tom's totals went up by that
  ([play.md](systems/play.md#the-bonus-question)).
- **A game asks a Bonus Question for each puzzle of seven categories
  solved, not one at most:** the round 5 puzzle that brought none was a
  Slogan, which isn't one of them (0x41f856)
  ([play.md](systems/play.md#the-bonus-question)).
- **Which place each of `[Themes Played]`'s numbers is:** the index the
  place screen steps (0x47b4d8, from 6, Hawaii), a game played in each
  place counting in its own number
  ([play.md](systems/play.md#places)).
- **A computer player's win names whoever's turn it was:** the code
  puts 0x4a53b0 in the winner's place (0x4086b4), and 0x4a53b0 is set
  to the turn's player as each turn starts (0x41fac0, from 0x4a5868); a
  run watching it saw it follow the turns, and Tom named when he solved
  the last puzzle, a computer player when it did
  ([play.md](systems/play.md#two-or-three-people)).
- **What skips the Bonus Round when a computer player ends ahead:** the
  winner is chosen from all three seats (0x41ece8, 0x4a5394 set to the
  seats filled at 0x41874d), and a computer's win marks 0x4a5230
  (0x41ede8), which keeps the game screen's events from the Bonus
  Round's handler (0x4185b1); a run watching those variables saw the
  computer chosen and 0x4a5230 set
  ([play.md](systems/play.md#two-or-three-people)).
- **0x6000 is the $10,000 wedge:** read from where round 2's wheel puts
  it, between two thirds of Bankrupt; Tom's spin aimed at it landed on
  $10,000 ([play.md](systems/play.md#the-wheel)).
- **How an archive's entries are named:** the archive's number, 1 to 3
  in the order opened, times 0x10000 plus the entry's (0x43a900, from
  the code); the exam's 0x20746 played as `menus.dat`'s entry 1862
  ([dat.md](formats/dat.md)).
- **The puzzles' category byte names the program's table:** read with
  the puzzle (0x41d0e4) and used to pick Vanna's line for the category
  (0x47e4cc); ten of those lines say the table's names, by a speech
  recogniser ([puzzles.md](formats/puzzles.md#categories)).
- **What the sprites' fields mean:** the program's drawing reads them
  so (0x44cab7), and its blending shows the colours stored times their
  alpha, which none of the archives' passes
  ([uap.md](formats/uap.md)).
- **How the puzzles are drawn:** `rand()` modulo 2,499, or 501, as each
  round starts, passing over those used and 13 never used (`0x41cd30`,
  from the code); each of a match's six draws worked out from the seed
  and the calls to `rand()` counted in a run, and the board shown the
  same ([play.md](systems/play.md#how-the-puzzles-are-drawn)).
- **The fonts it adds aren't needed to run:** each it can't find it
  goes on without (`0x444484` to `0x44450b`), and it names the face in
  its own `LOGFONT` all the same (`0x4446a0`, from the code)
  ([hosting.md](systems/hosting.md#its-start-up-as-run)).
- **The game reads its movies from the CD:** it looks from C: to Z: for
  a CD-ROM labelled `WHEEL3`, and takes `DATA\` and `VIDEO\` from it
  (`0x40d050`, seen running); the import is given that label
  ([hosting.md](systems/hosting.md#its-start-up-as-run)).
