# TerraGlyph: unconfirmed items

What Reluva does that hasn't been checked against the running original.

<!-- Each item: what Reluva does, what it rests on, and what would settle
it (a recording, a screenshot, a trace), with a link to its page. -->

## Read from the code, not seen running

None yet.

## Seen running, not traced in the code

- Escape skips the title film, and nothing skips the two logo films; to
  settle, by the films' loop in the code
  ([systems/running.md](systems/running.md#how-far-it-gets)).
- TerraGlyph's logo shows a white band across its top as it turns red;
  to settle, by the film's frames decoded by themselves
  ([systems/running.md](systems/running.md#open-questions)).
- The drawbridge's first flag sometimes takes no notice of its first
  click; to settle, by the room's click handling in the code, or a run
  logged from the room's start
  ([systems/running.md](systems/running.md#open-questions)).

## Inferred

- A room's objects are drawn in the order of their 136th byte, lower
  behind; to settle, by the code that draws a room
  ([formats/art.md](formats/art.md#a-rooms-block)).

- `object.ini`'s 14 sections whose objects the art file doesn't have are
  never used; to settle, by the running game
  ([formats/objects.md](formats/objects.md#sources-and-checks)).

- Each animation in the art file belongs to the object whose name begins
  its own, of the two its key allows; to settle, by the code that finds
  an animation
  ([formats/art.md](formats/art.md#the-header)).

- A sound's 13th byte is how many lip shapes it has a second; to
  settle, by the code that shows the lips
  ([formats/sounds.md](formats/sounds.md#the-entries)).

- The game acts on the left mouse button, Escape and the letters of a
  typed name, and no other button or key (the arrow keys its films'
  loop polls aside), so those are the controls Game Controls lists;
  to settle, by its input handling in the code
  ([systems/running.md](systems/running.md#in-the-launcher)).

- The program writes `Scooby.ini` in its own folder, the one it reads
  `object.ini` from first; to settle, by the running game
  ([systems/game-files.md](systems/game-files.md#finding-the-cd)).

## Guessed

- The art file's hit areas are where an object can be clicked, and its
  frames' outlines are their shapes; to settle, by the code that uses
  them ([formats/art.md](formats/art.md#an-objects-block)).
- The 11th byte of a sound's header is a volume out of 100; to settle,
  by the code that reads it
  ([formats/sounds.md](formats/sounds.md#the-entries)).

## Settled

<!-- Items confirmed or corrected since: the date, and how. Once the page
it belongs to says so, an item can go. -->
| Date | Item | How |
|---|---|---|
| December 2026 | The second number in each `.dat` file is its sounds' count | Each file's table read, and the code that reads it (0x43d2d0) ([formats/sounds.md](formats/sounds.md#the-header)) |
