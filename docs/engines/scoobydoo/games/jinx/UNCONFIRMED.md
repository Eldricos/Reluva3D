# Scooby-Doo! Jinx at the Sphinx: unconfirmed items

What Reluva does that hasn't been checked against the running original.

<!-- Each item: what Reluva does, what it rests on, and what would settle
it (a recording, a screenshot, a trace), with a link to its page. -->

## Read from the code, not seen running

- **Scooby starts a line or a part only at cue 1 in his animation,**
  at most half a second late from standing, but for a few parts that
  start at once. Settled by a capture of Scooby speaking after another
  of the gang, the gap measured against his standing loop
  ([systems/scripts.md](systems/scripts.md#running-a-sequence)).
- **The fidgets follow the game's idle timer:** four ticks five seconds
  apart, each a character picked at random, playing their own next part
  of 3, 4 and 5 in turn. Settled by a capture long enough to see one
  character fidget twice
  ([systems/scripts.md](systems/scripts.md#playing-a-scene)).
- **Every fifth tick plays an idle line or sequence,** the scene's own
  line first, and the timer goes on through an idle line. Settled by a
  capture of a scene left alone for a minute or more, such as the
  souvenir stall, whose first should be line 453 at 25 seconds
  ([systems/scripts.md](systems/scripts.md#playing-a-scene)).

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

- **A speaker stands again when their line ends, their mouth going
  with it.** What the game does at the line's end isn't traced. Settled
  by the code after 0x441930, or a capture of a speaker through the end
  of a line ([systems/scripts.md](systems/scripts.md#lips)).

- **Scooby's line or part starts at once if the part he is in has
  ended or waits on a frame,** so that he can't wait for ever. Settled
  by the code that moves a frame that waits on
  ([systems/scripts.md](systems/scripts.md#running-a-sequence)).

## Settled

<!-- Items confirmed or corrected since: the date, and how. Once the page
it belongs to says so, an item can go. -->
- **The culprit is chosen at random, and kept in variable 7**
  (December 2026), not with the clues: the program picks it from its
  random numbers at 0x401531, unless `Scooby.ini` names one, as the
  save's variables showed
  ([formats/sav.md](formats/sav.md#the-variables)).
- **A speaker plays part 6 while their line plays** (December 2026):
  the step that starts a line asks for that part, at 0x440575
  ([systems/scripts.md](systems/scripts.md#running-a-sequence)).
- **Who fidgets, and with which part** (December 2026): the game's
  idle timer picks a character at random, and each plays their own
  parts 3, 4 and 5 in turn (0x42ff30, 0x42f190); Reluva had picked the
  part at random too
  ([systems/scripts.md](systems/scripts.md#playing-a-scene)).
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
