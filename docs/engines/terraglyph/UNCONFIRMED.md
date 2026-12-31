# TerraGlyph: unconfirmed items

What Reluva does that hasn't been checked against the running original.

<!-- Each item: what Reluva does, what it rests on, and what would settle
it (a recording, a screenshot, a trace), with a link to its page. -->

## Read from the code, not seen running

None now.

## Seen running, not traced in the code

None now.

## Inferred

- The cheat room's names are in Courier New Bold, as Windows' font
  mapper would choose for the font the program asks for; to settle, by
  a screenshot of the cheat room on Windows
  ([systems/running.md](systems/running.md#how-far-it-gets)).

- The clipping at the loudest moments, in the Guest Book, is the game's
  own levels, a voice at full volume over its music, not Reluva's
  mixing; to settle, by a recording of the original on a card
  ([systems/running.md](systems/running.md#how-far-it-gets)).

- The words of the jester's poem, and of the lines past the Guest Book,
  are as speech recognition heard them, three of Whisper's models
  alike; to settle, by listening, to `BK.057` above all, for the word
  heard as "stand" or "Stan"
  ([systems/running.md](systems/running.md#how-far-it-gets)).

## Guessed

None now.

## Settled

<!-- Items confirmed or corrected since: the date, and how. Once the page
it belongs to says so, an item can go. -->
| Date | Item | How |
|---|---|---|
| December 2026 | A room's objects drawn by their 136th byte, lower behind | Corrected: the order comes from each object's kind, key and parent, read from the code and traced, and matches a longplay in all 35 rooms it shows comparably ([formats/art.md](formats/art.md#drawing-a-room)) |
| December 2026 | The second number in each `.dat` file is its sounds' count | Each file's table read, and the code that reads it (0x43d2d0) ([formats/sounds.md](formats/sounds.md#the-header)) |
| December 2026 | Reluva keeps the registry between runs, so the logos can be skipped from the second | The program writes `FBFTitleMovies` as the title is shown and reads it at the start (0x426534, 0x4408f0), and every run with it kept has skipped them; Windows keeps the registry between runs as it's documented to ([systems/running.md](systems/running.md#loading-and-starting)) |
| December 2026 | A drawbridge flag takes no click as it turns | Traced: a turn's steps, all but the first, have no hit area, and the pointer found a flag only in steps that have one ([systems/running.md](systems/running.md#how-far-it-gets)) |
| December 2026 | No click until a room's opening lines end, or Escape skips them | Traced: the room code every room shares begins its opening lines with the pointer's input off, and turns it on as they end or are skipped (0x40b490) ([systems/running.md](systems/running.md#how-far-it-gets)) |
| December 2026 | `object.ini`'s 14 sections the art file lacks are never used | The program names none of them and can't build their names ([formats/objects.md](formats/objects.md#sources-and-checks)) |
| December 2026 | An animation's owner by its name | The program plays an animation's number on the object it's asked to, and never reads the key's object bits (0x431758) ([formats/art.md](formats/art.md#the-header)) |
| December 2026 | A sound's 13th byte is its lip shapes a second, its 11th a volume | Traced: the shape shown is the rate times the sound's place (0x443b96); the volume goes to DirectSound in decibels below 100 (0x445d1d) ([formats/sounds.md](formats/sounds.md#the-entries)) |
| December 2026 | The game acts on the left button, Escape and typed letters only | Corrected: it also takes the right button as a click, Space, Delete in the Guest Book and F12 for the cheat room, all of which reach it as they are ([systems/running.md](systems/running.md#how-far-it-gets)) |
| December 2026 | Hit areas are where an object can be clicked | A step with none can't be pointed at, in a hosted run ([formats/art.md](formats/art.md#an-objects-block)) |
| December 2026 | The hit areas' points and the frames' outlines are shapes the pointer is tested against | Traced: an animated object's step by its hit area's box and four-sided shape, a picture's frames by their pixels and outlines (0x431fd0, 0x432130, 0x438f40) ([formats/art.md](formats/art.md#the-frames)) |
