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
- **Every sound is 22,050 samples a second.** The lips' count, a
  shape each 40 ms by the code, fits the speech's unpacked sizes at the
  rate of the game's sound buffers, and a note decoded at it is a C♯,
  but the rate isn't traced in the code. Settled by the code that gives
  the decoder its rate
  ([formats/mmfw.md](formats/mmfw.md#the-sounds-table)).
- **An animation's kind 11 is a jump to the frame with its mark.** It
  played Scooby's standing loop as the game does, but other jumps, such
  as the prize machine's, weren't compared. Settled by the code that
  plays an animation
  ([systems/scripts.md](systems/scripts.md#animations)).
- **The mystery is chosen at random when a game starts.** The save's
  fields set when the difficulty is picked differed between two new
  games for the same name. Settled by finding the call that picks them
  in `Scooby.exe`, or by two games' suspects and clues compared
  ([systems/running.md](systems/running.md#the-first-scene-and-a-game-saved-and-loaded)).
- **What the scripts' records mean** is read from their names and
  numbers, and has held at each step played, but few fields are traced
  in `Scooby.exe`'s code yet: an `Avatar`'s lips records are. Settled by finding the code that reads them
  ([systems/scripts.md](systems/scripts.md)).
- **The pictures' first byte, and their flags 4 and 8, change nothing
  in how they're drawn.** Reluva leaves them aside; every picture still
  draws, and those compared with the game's frames match. Settled by
  the code that draws a picture
  ([formats/mmfw.md](formats/mmfw.md#the-pictures-table)).
- **A clue's second number is the suspect it points to.** It matched
  all five clues one game gave, and the culprit they pointed to. Settled
  by a game with another culprit, or by the code that reads it
  ([systems/scripts.md](systems/scripts.md#clues-and-the-finale)).

- **A film's sound is 22,050 samples a second, and its kind 8 chunks
  leave the frame shown as it is.** The rate code is 1 in every track,
  and the chunks' sizes fit the frames' times at that rate; kind 8 sets
  the film's clock but not the flag kind 6 sets. Settled by a run of a
  film in the game, its sound and frames recorded
  ([formats/mmfw.md](formats/mmfw.md#the-films-entries)).
- **A sequence's steps wait for its film to end.** In every sequence
  with a film, what follows it, a place or a fright's chase, reads as
  coming after it. Settled by the code that runs step 4, or a run of a
  sequence with a film in the game
  ([systems/scripts.md](systems/scripts.md#running-a-sequence)).

## Guessed

- **Each run of a film's SoundBytes track starts from 0.** Settled by
  the code that starts a track's player again after it stops
  ([formats/mmfw.md](formats/mmfw.md#the-films-sound)).

- **A speaker standing plays part 6 while their line plays, and
  stands again when it ends, their mouth going with it.** Parts 6, 7
  and 8 all show the mouth's layer, but which the game plays, and what
  ends it, isn't known. Settled by the code that starts a line, or a
  capture of a speaker's parts through a line
  ([systems/scripts.md](systems/scripts.md#lips)).

- **The gang don't fidget while a sequence runs.** Settled by a capture
  of a long sequence
  ([systems/scripts.md](systems/scripts.md#running-a-sequence)).
- **One of the gang standing fidgets every five seconds, picked at
  random, with part 3, 4 or 5.** The game was seen to fidget one of
  them at a time, about five seconds apart, but who, which part and
  when are its own. Settled by the code that starts a fidget, or by
  longer captures of the gang standing
  ([systems/scripts.md](systems/scripts.md#playing-a-scene)).
- **The culprit is picked with the clues,** and kept in variable 8: each
  suspect has more clues than a game gives. Settled with the mystery's
  choice above
  ([systems/scripts.md](systems/scripts.md#clues-and-the-finale)).

## Settled

<!-- Items confirmed or corrected since: the date, and how. Once the page
it belongs to says so, an item can go. -->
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
