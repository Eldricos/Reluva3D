# TerraGlyph: unconfirmed items

What Reluva does that hasn't been checked against the running original.

<!-- Each item: what Reluva does, what it rests on, and what would settle
it (a recording, a screenshot, a trace), with a link to its page. -->

## Read from the code, not seen running

- Reluva keeps what the program writes in the registry between runs,
  in the save folder, so from the second run on the logos can be
  skipped, as the code has it on Windows; to settle, by a second run on
  Windows
  ([systems/running.md](systems/running.md#loading-and-starting)).

## Seen running, not traced in the code

- A flag on the drawbridge takes no click for about a second as it
  turns; to settle, by the room's click handling in the code
  ([systems/running.md](systems/running.md#how-far-it-gets)).
- A drawbridge's flag takes no click while the gang say what the flags
  are for, as the room begins, unless Escape has skipped their lines,
  and the original's pointer appears as they end, in a longplay;
  to settle, by the room's click handling in the code
  ([systems/running.md](systems/running.md#open-questions)).

## Inferred

- A room's objects are drawn in the order of their 136th byte, lower
  behind, in the rooms where a longplay of the original shows the same,
  and the byte isn't the whole of the order, as two rooms show; to
  settle, by the code that draws a room
  ([formats/art.md](formats/art.md#in-reluva)).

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
  typed name, and no other button or key (Space, which skips a film as
  Escape does, and the arrow keys its films' loop polls aside), so
  those are the controls Game Controls lists;
  to settle, by its input handling in the code
  ([systems/running.md](systems/running.md#in-the-launcher)).

- The clipping at the loudest moments, in the Guest Book, is the game's
  own levels, a voice at full volume over its music, not Reluva's
  mixing; to settle, by a recording of the original on a card
  ([systems/running.md](systems/running.md#how-far-it-gets)).

- The words of the jester's poem, and of the lines past the Guest Book,
  are as speech recognition heard them; to settle, by listening
  ([systems/running.md](systems/running.md#how-far-it-gets)).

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
| December 2026 | A room's objects drawn by their 136th byte, lower behind | Corrected: the original, in a longplay, draws the dining room's table over the gang and the wizard's bottles over his table, the other way round ([formats/art.md](formats/art.md#in-reluva)) |
| December 2026 | The second number in each `.dat` file is its sounds' count | Each file's table read, and the code that reads it (0x43d2d0) ([formats/sounds.md](formats/sounds.md#the-header)) |
