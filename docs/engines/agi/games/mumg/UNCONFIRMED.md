# Mixed-Up Mother Goose: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **What `init.joy` and `toggle.monitor` do.** Reluva does nothing for them
  ([KNOWN_DIFFERENCES.md](KNOWN_DIFFERENCES.md#by-choice)). No recording of
  the original goes through them: they are the menu's *Joystick* and *RGB
  monitor*. Every other command of the game's scripts was compared.

## Seen running, not traced in the code

- **What a window leaves above the picture is black.** The original copies
  it from memory that isn't its canvas, so it could be something else at
  another time ([text.md](systems/text.md#windows)). Playing the original
  through its windows in the first row would settle it.

## Inferred

- **Other releases call themselves `MG` too.** That is how Reluva knows one
  that isn't listed. Another release's files would settle it
  ([README.md](README.md#releases)).

- **A Tandy 1000's sound is its chip's alone.** A PCjr takes off what is
  over 4.8 kHz *(published)*; whether a Tandy does wasn't found, and Reluva
  takes nothing off, nor from a PC's speaker. A recording of either would
  settle it ([sn76496.md](../../../../common/audio/sn76496.md)).
- **A note of divisor 0** is played as one of 1,024, which is what a counter
  of 10 bits comes to. The four in this game last a sixtieth of a second
  ([sound.md](formats/sound.md#a-note)). A recording of a Tandy would settle
  it.

## Guessed

- **How loud the PC's speaker is,** next to the chip: about as loud, for the
  same tune ([pc-speaker.md](../../../../common/audio/pc-speaker.md)).

## Settled

- **The commands in the rhymes** (December 2026): 20 actions and 3 tests
  that had only been read are gone through in the rhymes and the ending,
  which are the same as the original's
  ([TESTING.md](TESTING.md#against-the-original)).
- **How long a sound is waited for** (December 2026): a sixtieth of a second
  more than its longest part, or on a PC its first. The original's own code
  was run on all 53 sounds
  ([sound.md](systems/sound.md#sources-and-checks)).
