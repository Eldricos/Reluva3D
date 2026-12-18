# Scooby-Doo! Jinx at the Sphinx: unconfirmed items

What Reluva does that hasn't been checked against the running original.

<!-- Each item: what Reluva does, what it rests on, and what would settle
it (a recording, a screenshot, a trace), with a link to its page. -->

## Read from the code, not seen running

None yet.

## Seen running, not traced in the code

None yet.

## Inferred

- **A sequence's wait (step 33) takes a part at a frame that waits as
  ended,** as Fred's, Daphne's, Velma's and Shaggy's standing parts end
  on one. Settled by the code that runs a sequence's wait, or a capture
  of a sequence that waits on one of them standing
  ([systems/scripts.md](systems/scripts.md#running-a-sequence)).
- **An animation's kind 11 is a jump to the frame with its mark.** It
  played Scooby's standing loop as the game does, but other jumps, such
  as the prize machine's, weren't compared. Settled by the code that
  plays an animation
  ([systems/scripts.md](systems/scripts.md#animations)).
- **How many of a mystery's five clues point to its culprit depends
  on the level.** Three games at *Spooky* gave four for the culprit and
  one for another suspect; one each at *Spookier* and *Spooktacular*,
  and a recording's at *Spookier*, gave three for the culprit and two
  for others, and the
  culprit is chosen at random by the code, but the clues' choosing isn't
  traced. Settled by the code after 0x401557 that picks them
  ([formats/sav.md](formats/sav.md#the-variables)).
- **What the scripts' records mean** is read from their names and
  numbers, and has held at each step played, but few fields are traced
  in `Scooby.exe`'s code yet: an `Avatar`'s lips records are. Settled by finding the code that reads them
  ([systems/scripts.md](systems/scripts.md)).
- **A film's sound is 22,050 samples a second, and its kind 8 chunks
  leave the frame shown as it is.** The rate code is 1 in every track,
  and the chunks' sizes fit the frames' times at that rate; kind 8 sets
  the film's clock but not the flag kind 6 sets. Settled by a run of a
  film in the game, its sound and frames recorded
  ([formats/mmf.md](formats/mmf.md#the-entries)).
- **A sequence's steps wait for its film to end.** In every sequence
  with a film, what follows it, a place or a fright's chase, reads as
  coming after it. Settled by the code that runs step 4, or a run of a
  sequence with a film in the game
  ([systems/scripts.md](systems/scripts.md#running-a-sequence)).

## Guessed

- **Each run of a film's SoundBytes track starts from 0.** Settled by
  the code that starts a track's player again after it stops
  ([formats/mmf.md](formats/mmf.md#the-sound)).

- **A speaker standing plays part 6 while their line plays, and
  stands again when it ends, their mouth going with it.** Parts 6, 7
  and 8 all show the mouth's layer, but which the game plays, and what
  ends it, isn't known. Settled by the code that starts a line, or a
  capture of a speaker's parts through a line
  ([systems/scripts.md](systems/scripts.md#lips)).

- **One of the gang standing fidgets, picked at random, with part 3, 4
  or 5.** A recording of the original showed one at a time, every five
  seconds, all five in turn, and none during a line; who and which part
  are the game's own. Settled by the code that starts a fidget
  ([systems/scripts.md](systems/scripts.md#playing-a-scene)).

## Settled

<!-- Items confirmed or corrected since: the date, and how. Once the page
it belongs to says so, an item can go. -->
- **The culprit is chosen at random, and kept in variable 7**
  (December 2026), not with the clues: the program picks it from its
  random numbers at 0x401531, unless `Scooby.ini` names one, as the
  save's variables showed
  ([formats/sav.md](formats/sav.md#the-variables)).
- **The gang fidget one at a time, five seconds apart, and not while a
  sequence runs** (December 2026). A recording of the original at
  *Spookier* showed both
  ([systems/scripts.md](systems/scripts.md#running-a-sequence)).
- **The prize machine's place 2 holds the sand statue or the
  sandburger** (December 2026): a recording showed each, in one game,
  and the code chooses one at random each time the machine is set up
  ([systems/scripts.md](systems/scripts.md#the-prize-machine-and-the-bottle-game)).
- **Every sound is 22,050 samples a second** (December 2026). The
  sounds' flags give each sound's rate by a code, read at `0x41dc80`
  and turned into 11,025, 22,050 or 44,100 at `0x41dd00`, and every
  sound's code is 1
  ([formats/mma.md](formats/mma.md#the-flags)).
- **The pictures' first byte, and their flags 4 and 8, change nothing
  in how they're drawn** (December 2026). The game never reads the
  first byte, and flags 4 and 8 say how a picture is clicked on, not
  drawn, as the program's reader and click test show
  ([formats/mmp.md](formats/mmp.md#the-first-byte)).
- **Play on the Sign In screen didn't need `Mummy_01.MMF`'s films**
  (December 2026). That had been the guess for why Play does nothing;
  with the CD's own file it still did nothing. The reason was its save
  folder, which it asks `SHFOLDER.DLL` for, as the program's code and a
  run with it stood in for showed
  ([systems/running.md](systems/running.md#playing-it)).
- **The CD's volume name is `JINX`** (December 2026). The program
  compares each drive's label with its string 475, `JINX`, to find its
  CD, as a run of it showed
  ([systems/running.md](systems/running.md#finding-the-cd-and-the-files)).
