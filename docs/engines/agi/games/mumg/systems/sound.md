# Mixed-Up Mother Goose: how sounds are played

> **Status:** done · **Code:** `src/engines/agi/game/sound_player.cpp`, `src/engines/agi/game/sound_output.cpp` · **Checked on:** the English DOS release · **Confidence:** confirmed unless marked

## Overview

Tunes, and a few effects. On a Tandy 1000 they play in three voices and a
noise; on a PC, whose speaker has one voice, the first part plays alone. One sound plays at a time. What a sound's file holds
is in [sound.md](../formats/sound.md).

## How it works

Addresses are in `agi`, unless another file is named.

### Which computer

As it starts, the original looks at the computer (`0x40e3`) and tells the
scripts what it found (`0x1080`) *(from the code)*:

| Computer | Known by | Variable 20 | Variable 22 | Flag 11 | Sounds on |
|---|---|---|---|---|---|
| A PC | none of the others | 0 | 1 | off | the speaker |
| A PCjr | the byte `FD` at the end of its BIOS | 1 | 3 | on | the chip |
| A Tandy 1000 | "Tandy" in its BIOS | 2 | 3 | on | the chip |
| Another | the model byte `FA`, from its BIOS (`0x4178`) | 8 | 3 | on | the speaker |

`-p`, `-t` and `-s` after the program's name choose the first, the third and
the last instead (`0xc4`).

In this game's scripts it makes little difference. On a Tandy the help has
two more lines, for *+* and *-*. With flag 11 on, room 35 plays sound 56 now
and then.

### Playing

`sound` (`0x5109`) stops any other sound, clears the flag it's given and
begins (`0x7ebb`). From then on each sixtieth of a second (`0x7f41`) does
this for each part in turn:

1. Counts the note down. At its end the next begins: its divisor is sent to
   the chip or the speaker (`0x8018`).
2. Sends how loud it is now (`0x8087`).

A part without notes left is silenced. When every part is, the sound ends:
all is silenced, and the flag is set (`0x7fe6`). So a sound lasts as long as
its longest part, on a PC its first, and a sixtieth more.

It ends sooner when another starts, `stop.sound` is called, the room
changes, or sound is turned off (flag 9), which is looked at each
sixtieth.

### Loudness

**A tone swells, then dies away.** To its attenuation is added a number for
each sixtieth since the note began, from a table in `agidata.ovl`
(`0x17ae`), and the sum is kept within 0 and 15:

| Sixtieths | Added |
|---|---|
| 1 to 6 | -2, -3, -2, -1, 0, 0 |
| 7 to 10 | 1 |
| 11 to 18 | 2 |
| 19 to 25 | 3 |
| 26 to 29, 30 to 33 | 4, 5 |
| 34 to 38, 39 to 42 | 6, 7 |
| 43 to 46, 47 to 50 | 8, 9 |
| 51 to 54, 55 to 60 | 10, 11 |
| 61 to 66, 67 | 12, 13 |

After that a note stays as it was left. A noise is as loud as written
throughout.

**The speaker** has one loudness. But there too a note goes silent once the
sum has come to 15 at the table's end: one written with an attenuation of 2
or more is heard for 68 sixtieths at most.

**Turned down.** Variable 23, 0 to 15, is added to a tone's attenuation
while the table lasts. It does nothing to a noise, nor to a tone that has
died away (`0x80bf`).

**On a Tandy** an attenuation under 8 is sent as 2 more (`0x80e9`), after
all that. On a PCjr it isn't.

### The speaker's pitch

A tone's divisor times 12 is what the speaker's timer is given (`0x8101`).
Everything is a whole tone lower than on the chip
([sound.md](../formats/sound.md#behaviour)).

## In Reluva

- **Two devices,** chosen by *Sound* in the options: a Tandy 1000, which is
  the default, and a PC's speaker. The scripts are told which. The PCjr and
  the fourth computer aren't offered.
- **`SoundPlayer`** is all of the above, a sixtieth at a time. It sends what
  the original does to a `SoundPorts`.
- **It runs twice.** The interpreter steps one, three sixtieths to a tick of
  the game's, to know when a sound ends. `SoundOutput` steps another by the
  samples the sound card takes, and gives what it sends to
  [the chip](../../../../../common/audio/sn76496.md) or
  [the speaker](../../../../../common/audio/pc-speaker.md). So music keeps
  even time whatever the screen does.
- **The master volume** of the launcher works on top of the game's own.

`reluva-tool agi sounds`, `sound-sent` and `sound-wav` play sounds without
the game, and the data viewer's Sounds page plays them
([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#the-tools)).

## Sources and checks

- **Where the facts come from:** `agi` and `agidata.ovl`, at the addresses
  given.
- **How it was checked:** the original's own code for starting and playing a
  sound (`0x7ebb`, `0x7f41`) was run in an emulated processor on each of the
  53 sounds, and every byte it sent to the chip and the speaker kept
  ([how](../REVERSE_ENGINEERING.md#comparing-the-sounds)). Reluva sends the
  same in every sixtieth: 37,758 of them as a Tandy, with variable 23 at 0,
  3, 9 and 15, and 37,235 as a PC. The title's tune was also recorded from
  the original in DOSBox, as a Tandy and as a PC: over 22 seconds neither
  drifts from Reluva's by as much as 2 ms, and their loudness goes together.
- **Tests:** `agi.unit.sound_player`, on made-up sounds;
  `agi.gamedata.sounds`, on the game's.

## Open questions

- How a real Tandy 1000 or PC sounds: DOSBox imitates them too
  ([UNCONFIRMED.md](../UNCONFIRMED.md#inferred)).
