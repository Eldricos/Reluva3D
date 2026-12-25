# Carmen Sandiego: unconfirmed items

What hasn't been checked against the running original. Nothing here is in
Reluva's code yet: these are facts it will rest on.

## Read from the code, not seen running

- **Banks of colours:** each set of pictures takes 16 of VGA's 256
  colours. The colours of a screen with several sets, captured from the
  original, would settle it ([formats/pictures.md](formats/pictures.md)).
- **What the game writes:** the roster's rank and number of cases, and a
  saved case. Playing a case, saving it, and comparing the files would
  settle it ([formats/saves.md](formats/saves.md)).
- **The ranks:** a promotion at 1, 6, 15, 25, 35, 50 and 80 cases. A new
  agent started near one, as
  [REVERSE_ENGINEERING.md](REVERSE_ENGINEERING.md#the-developers-shortcuts)
  says, would settle each.
- **Which instruments each sound card uses**
  ([formats/sounds.md](formats/sounds.md)).

## Seen running, not traced in the code

- **What things cost:** the first trip of a case took three hours, a
  search one and a computation one, out of 33.
- **The year at Acme** is the computer's own.

## Inferred

- **The Hall of Fame's** 24 names of 20 bytes, by its size
  ([formats/saves.md](formats/saves.md)).
- **Travel follows the places' joins** ([formats/places.md](formats/places.md)).
- **The object** in a place's small picture is the one its last text
  describes ([formats/places.md](formats/places.md)).

## Guessed

- **A copy never played** may have the three saved files empty, or not at
  all.
- **The high bit of a sound's first byte** may ask for it to be repeated
  ([formats/sounds.md](formats/sounds.md)).

## Settled

- **The font's spacing**, by the code that draws it: the rows above, below
  and between lines, and one space after every character. What had been
  taken for each character's own space is how many bytes its rows are
  ([formats/program.md](formats/program.md#the-font)).
