# Avoid the Noid: music, tones and sampled sounds in play

> **Status:** done · **Code:** `src/engines/noid/game/game_sound.cpp` · **Checked against:** the original in DOSBox, recorded with its picture · **Confidence:** confirmed unless marked

## Overview

Each screen has its song, on an AdLib card or else as a tune on the PC's
speaker. Everything else is the speaker's: tones for the score, the phones,
a lock and the Noid Avoider, and sampled sounds for blows and laughs. The
speaker does one thing at a time, so on a PC without an AdLib the last to
start is heard.

## How it works

The songs, tunes and samples themselves are on
[sounds.md](../formats/sounds.md).

### Music

- **The title** starts song 1, if the music is on (`02ba:09e6`).
- **A screen** starts its own when it's loaded from another (`0969:054b`):
  the street song 1, the next song 2, and so on to the roof's, 12.
- **Going to a screen** stops the music where it is, and it goes on once the
  new one is shown (`0969:00f0`, `0969:049f`).
- **A pizza lost** stops it (`0069:0671`). After a second and the laugh, the
  same screen goes on with it from there.
- **Esc** stops it until a key is pressed (`0525:084a`). Boxes and the
  phones' scenes don't.
- **The last scene** starts song 13, after its first 100 ticks
  (`086a:0c0d`).

Stopped on an AdLib, every voice is let go of and dies away (`0b33:018a`).
On the speaker a tune just falls silent, and goes on with its next note
(`0cc8:011c`, `0cc8:013d`).

### The speaker's tunes

The BIOS's clock calls the program 18.2 times a second, which starts the
next note when the last one's ticks are over (`0cc8:016f`). A note takes the
speaker from whatever had it, so it breaks into a tone or follows a sample.

### Tones

`095b:00b3` sets the timer's divisor to 1,193,181 over the pitch, and turns
the speaker on if it's off. A pitch of 18 Hz or less changes nothing.
`095b:00df` turns it off.

| Tone | Pitch, Hz | Code |
|---|---|---|
| The score climbing | 2,700 to 4,100: 200 times the score shown modulo 8, over 2,700; another each frame | `07b5:0001` |
| A phone ringing | 1,500 and 100 times the number of its [kind](building.md#phones), and 1,000 more every other frame | `095b:0000` |
| Floor 29's lock opening | 275 for each frame left of 30, so it falls from 7,425 | `068b:01d8` |
| The Noid Avoider | 75 tones of 10 ms, each 80 times 0 to 49 at random | `0069:1de8` |

Each turns the speaker off when it's over. With tones off, the Noid Avoider
draws no random numbers, so what the Noids do after it differs.

### Sampled sounds

`0a04:03bd` sends a sound to the speaker bit by bit, and the game stands
still for it. It leaves the speaker as its last bit has it, so a tune is
heard again from its next note. With them off, the game waits half a
millisecond for each byte instead.

### The keys

`0525:00eb`. They count in play, once a frame.

| Key | Turns on or off |
|---|---|
| F3 | Music |
| F4 | Tones |
| F5 | Clipping: a tune's notes last one tick, then silence (`0cc8:00fd`). Off at first |
| F6 | Sampled sounds |
| F9, S, Ctrl-S | Tones, with the music and the sampled sounds made the same |

The same can be chosen as the game starts, on its command line.

## In Reluva

- `noid::GameSound` does it, for `noid::Session`. What the rules ask for,
  `noid::Game` tells its `Host`.
- The speaker is an [`audio::PcSpeaker`](../../../common/audio/pc-speaker.md),
  worked as the program works the port and the timer. Its sound is made as
  the game's time passes, and kept 80 ms ahead of what's heard.
- **Music Played On,** among the game's settings, chooses the AdLib or the
  speaker (`music_device`). The original looks for a card by itself, or
  goes by its command line.
- The speaker is as loud beside the AdLib as DOSBox 0.74-3 has it: a tone
  2.8 times a song, on average.
- `reluva-tool noid play ... --sound out.wav` saves what a game sounds like.

## Sources and checks

- **Where the facts come from:** the program at the addresses given, and
  films of it with their sound made by DOSBox 0.74-3.
- **How it was checked:** the films' pictures say when each frame of the
  game was, and Reluva's sound was made by the same keys.
  - Tones: the score, the phones, the lock and the Noid Avoider are at the
    same pitches to 2 Hz, in the same order, within some 30 ms.
  - Tunes: the same notes, through F3, F5, S, Esc and a pizza lost.
  - Songs: stopped and started at the same moments by the same.
  - Sampled sounds: each of the six effects and eight laughs, where Reluva
    plays it.
  - F6: it changes the sampled sounds' flag in memory. In a film of the title's
    laughs with that off, their pictures last as long as the waits should, to
    a frame of the film.
- `noid.unit.sound` tests it on made-up data.

## Open questions

- How fast a song's notes die away when it's stopped. Reluva's emulated
  chip takes about half as long as DOSBox's, on the very same register
  writes ([UNCONFIRMED.md](../UNCONFIRMED.md)).
