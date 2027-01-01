# Game++: music

> **Status:** partial · **Code:** `src/engines/gamepp/commands/music.cpp` · **Checked against:** Force Commander 1.0 (US), its code · **Confidence:** from the code unless marked

Which piece of music is played, and how one makes way for the next.

## Overview

The pieces are [iMUSE music](../../../common/audio/imuse.md), most of them
looping, in `Resource/Music`. The scripts never name one. They say what's
happening by a number, a state, through the library Music (`0x390`), and
the program has a table of 62 states with the piece of each (0x8595e0).

| Command | What it does |
| ------- | ------------ |
| `0x5`, `0xa` | Pauses it, and goes on (0x5b7540, 0x5b7580) |
| `0xf` | Once a frame: sets the volume, that of music from the options by that of all sound (0x67c910) |
| `0x14` | Says which state it is (0x67c9c0) |
| `0x19` | Says which sequence it is (0x67ca00) |
| `0x1e` | Sets the music's hook, which lets it out of a loop, if the state is still the one given (0x6b27c0) |

## How it works

### States

| States | What they're for |
| ------ | ---------------- |
| 1000 | Silence |
| 1 to 23 | What happens in a mission and round it: a briefing, an alarm, a victory |
| 1001 to 1123 | The campaigns' missions, by their place |
| 1201 to 1214 | The front end's screens |

Several states share a piece. State 11 has one, but the program does
nothing for it and what's playing goes on. The piece of state 3 isn't on
the discs. A number that isn't in the table is looked up in a second one,
which is empty, and comes out as silence *(inferred)*.

### From one to the next

A state that's already set changes nothing (0x6b2400). Otherwise
(0x6b2850):

- With nothing playing, the piece starts at once.
- Over another, it comes in as the other goes, in 0.8 seconds.
- If its piece is the one playing, that plays on.
- To silence, what's playing fades out in 2 seconds.
- If the piece can't be read, what's playing fades out in 1 second.

The table has places for another way of changing, another time and a hook
for each state, but the game leaves them all the same.

### Sequences

A sequence is played over the states' music, which comes back after it.
The program's table of them holds only the empty one, so the two that
scripts ask for do nothing (0x6b2570).

## In Reluva

`MusicCommands` has the table and the changes. `FadingStream` fades a
piece by the sample as it plays; the piece itself, with its loops, is
`audio::ImuseStream`.

## Sources and checks

- **Where the facts come from:** the program's code at the addresses
  given, its table, and the scripts.
- **How it was checked:** `gamepp.unit.music` tries the states, and the
  changes with made-up pieces. With the game's own files the main menu
  has its music from 4 seconds after the start, and it plays on.
- **Not checked:** how it sounds, which nobody has listened to, and the
  hosted game's changes.
- **Confidence:** from the code unless marked.

## Open questions

- Whether both halves of a change fade evenly, as Reluva's do
  *(guessed)*.
- The time to silence is in the music's own ticks, taken for sixtieths of
  a second *(inferred)*.
