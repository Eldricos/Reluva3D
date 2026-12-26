# iMUSE's music

## What it is

The music system of LucasArts' games of the 1990s, which takes the music
from one place to another as the game goes on. Its files are
[MIDI](midi.md) of format 2, a track a piece, with messages of iMUSE's own
among the notes. Played by `src/audio/imuse.cpp`: `ImuseSequencer` sends a
synthesizer's messages in time, to anything; `ImusePlayer` plays them
through the mixer on any `MidiSynth`. What one piece of music does is in
`src/audio/imuse_piece.cpp`.

What's here is what Star Wars: Dark Forces' version does, of 1995. Other
games have others.

## What Reluva supports

- One track of a file at a time, from its start or any other place, going on to where
  its jumps lead; places counted in tracks, measures, beats and ticks.
- Jumps taken always, or only when the game asks (*hooks*), with notes that
  go on past them.
- A volume for all music, and fades of what's playing.
- Programs, volume, pan, modulation, the pedal, and bends with a range of
  their own, for 16 parts; the synthesizer's channels given to parts as
  they need them.
- A second file in place of the first, which goes on for a while beside it.
- Markers with a text, told to the game as the music comes to them; there it can jump, or
  start another file.
- Twelve notes at once, and which of them gives way to another.

Left out are markers with a number, which are read and passed over, and more
than two pieces of music at once.

## How it works

Addresses are those of `IMUSE.ENG` in Dark Forces' `IMUSE.EXE`, loaded at
`0x10000`.

**Messages** (`0x17a5e`) are system exclusive ones whose first byte is `7D`,
the number MIDI keeps for research, and whose second is their type:

| Type | What |
|---|---|
| 0 | A marker, a number in the next byte |
| 1 | A jump |
| 3 | A marker, a text to the end of the message, with a 0 after it |

A jump's bytes:

| Byte | What |
|---|---|
| 2 | Its number, its *hook*: 0 for one taken always |
| 3 | The track to go to, from 1 |
| 4, 5 | The measure, from 1, 7 bits to a byte, the high ones first |
| 6 | The beat, from 1 |
| 7, 8 | The tick in it, as the measure |
| 9 | 1: notes that sound go on |
| 10 | `F7`, the end |

**Hooks** (`0x12421`). The game sets a number. A jump of that number is
taken, once, and one of any other number but 0 isn't. The number `0x80`
keeps the next jump that would always be taken from being taken, once.

**A jump** (`0x16ec2`) lets go of the notes that sound, or, where it's told
that they go on, works out from the track they're in how long each has left
(`0x144fd`). One that the new place strikes again ends 10 ticks before. The
parts keep their settings, and the tempo and the measures are read again up
to the new place.

**Markers** (`0x17ac8`). A game can ask to be told when the music comes to a marker, to a
certain one or to any, once each time it asks (`0x116ff`). What it does then happens at once,
in the middle of the track.

**Parts and channels.** A part of the file plays the drums until it's given
a program, and then has a channel to itself, the lowest free. Dark Forces'
files never give channel 10 one.

**Two pieces** can sound at once, and the game can have them share their parts
(`0x13113`): the same part of both has the same channel then, with the settings it was last told,
and each piece ends its own notes. That way one takes over from the other without the
synthesizer being set up again.

**Volumes** run from 0 to 127. All music's is multiplied by the fade's plus
1 and divided by 128, and the result by the part's plus 1 in the same way. A
part that comes to 0 is told no notes.

**Fades** (`0x1153f`) are counted 60 times a second, and heard on every
sixth. One that gets to 0 stops the music.

**Speech.** Sounds and music belong to groups, each with a volume. While a
sound of group 2, speech, plays, group 4's volume goes down to 82 parts in
128 of group 3's, and back once it's over (`0x101bd`). Music starts in group
3 (`0x128e9`), so it gives way only in a game that puts it in group 4. Dark
Forces doesn't, and Reluva has no groups.

**Twelve notes** sound at once, in all parts together, as the General MIDI
driver has it (`0x1018b` in `GMIDI.MDR`). Which one gives way to a
thirteenth, itself included:

1. One of a part with more notes than are kept for it, before one of a part
   with no more. Controller 17 sets how many are kept, 1 at first.
2. Of those, one of the part with the lowest priority, controller 18, 0 at
   first.
3. Of those, the oldest.

The original's drivers for FM cards have limits of their own, by their
chip's voices. Reluva keeps to this one on any synthesizer.

**On a General MIDI synthesizer** the original's driver makes a note's
velocity 110 parts in 128 of the file's, plus 17. A bend's range is a
controller of iMUSE's own, 16, of up to 12 semitones; the synthesizer is set
to 16, and the bends are worked out for that.

## Sources and checks

- **Confidence:** from the code; confirmed for which notes Dark Forces' cut
  scenes and missions play, how long, and their instruments, velocities,
  volumes and pans.
- **Where the facts come from:** `IMUSE.ENG` and `GMIDI.MDR`, read in a
  disassembler; and Dark Forces' 55 files.
- **Checked against the original:** its MIDI messages recorded in DOSBox as
  it played its cut scenes, and compared with those Reluva sends
  ([Dark Forces' cut scenes](../../engines/jedi/games/darkforces/systems/cut-scenes.md#sources-and-checks));
  and those it sends as its missions' music changes, from its own code run in a processor emulator
  ([Dark Forces' missions](../../engines/jedi/games/darkforces/systems/music.md#sources-and-checks)).
- **Checked** by `common.unit.imuse`: notes, the pedal and bends, jumps and
  hooks, tempos and measures, notes that go on past a jump, notes that give
  way, volumes, fades, time passing in uneven steps, one piece taking over
  from another at a marker, and the player.

## Used by

- **`jedi`**: the music of
  [Dark Forces' cut scenes](../../engines/jedi/games/darkforces/systems/cut-scenes.md#music)
  and [its missions](../../engines/jedi/games/darkforces/systems/music.md).
