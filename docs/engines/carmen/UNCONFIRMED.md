# Carmen Sandiego: unconfirmed items

What hasn't been checked against the running original. Of these, Reluva's
code has the colours, the sounds that repeat, the tunes' loudness, the
bubbles' tails and the arrow keys' ways; the rest are facts it will rest
on.

## Read from the code, not seen running

- **The colours of the staff, the suspects and the objects:** which palette
  each is drawn in. They look right in the data viewer; photographs of
  their screens would settle it.
- **A speech bubble's tail at its side**
  ([systems/screen.md](systems/screen.md#speech-bubbles)). A photograph of
  one would settle it.
- **Where the arrow keys lead** from each of the lift's buttons
  ([systems/lift.md](systems/lift.md#the-floors)). Pressing each in the
  original would settle it; only a few were.
- **An animation's steps** that the title's doesn't have
  ([formats/program.md](formats/program.md#animations)). Each comes up
  with the part of the game that plays it.
- **The PC speaker's eight sounds that repeat:** that they go on from their
  first note. They come with the rooms that play them
  ([systems/sound.md](systems/sound.md#on-the-pc-speaker)).
- **The other rooms' sounds,** and the four rates of the one that has none
  ([systems/sound.md](systems/sound.md#digitised-sounds)).
- **What the game writes:** the roster's rank and number of cases, and a
  saved case. Playing a case, saving it, and comparing the files would
  settle it ([formats/saves.md](formats/saves.md)).
- **The ranks:** a promotion at 1, 6, 15, 25, 35, 50 and 80 cases. A new
  agent started near one, as
  [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-developers-shortcuts)
  says, would settle each.
- **Which instruments Covox and Tandy use**
  ([formats/sounds.md](formats/sounds.md#the-instruments)).

## Seen running, not traced in the code

- **What things cost:** the first trip of a case took three hours, a
  search one and a computation one, out of 33.
- **The year at Acme** is the computer's own.

## Inferred

- **The Hall of Fame's** 24 names of 20 bytes, by its size
  ([formats/saves.md](formats/saves.md)).
- **Travel follows the places' joins** ([formats/places.md](formats/places.md)).
- **The shapes** of one bit a pixel are drawn in a colour the game chooses
  ([formats/pictures.md](formats/pictures.md#a-picture)).
- **The 100 random numbers drawn before the title's stars** are for the
  joins between the places ([systems/title.md](systems/title.md#in-reluva)).

## Guessed

- **A copy never played** may have the three saved files empty, or not at
  all.
- **How loud the tunes are** beside the digitised sounds: as DOSBox has
  them. A recording of a real Sound Blaster would settle it
  ([systems/sound.md](systems/sound.md#in-reluva)).

## Settled

- **Banks of colours:** the colours of the title, the hall and the lift, by
  photographs that keep the original's own colour numbers
  ([formats/pictures.md](formats/pictures.md#behaviour)).
- **The object in a place's small picture** is the one its last text names
  tenth, by all 48 seen beside their names; it isn't the first of the eight
  the text lists ([formats/places.md](formats/places.md#layout)).
- **The high bit of a sound's first byte** asks for it to be repeated, by
  the code that plays it ([formats/sounds.md](formats/sounds.md#layout)).
- **The PC speaker's notes,** their frequencies and lengths, by recordings
  ([systems/sound.md](systems/sound.md#sources-and-checks)).
- **AdLib's instruments,** by all that the tunes write to its chip
  ([systems/sound.md](systems/sound.md#sources-and-checks)).
- **See-through pixels** are those of colour 0, where the drawing leaves
  them out; the pictures don't say
  ([formats/pictures.md](formats/pictures.md#behaviour)).
- **The font's spacing**, by the code that draws it: the rows above, below
  and between lines, and one space after every character. What had been
  taken for each character's own space is how many bytes its rows are
  ([formats/program.md](formats/program.md#the-font)).
