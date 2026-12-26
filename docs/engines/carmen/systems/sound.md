# Carmen Sandiego: the sound

> **Status:** partial · **Code:** `src/engines/carmen/audio/` · **Checked against:** recordings of the original, version 1.1, in DOSBox · **Confidence:** from the code unless marked

## Overview

Sounds come from the PC's speaker, or are digitised ones, and tunes play
on the speaker or on a sound card's FM chip. Which it is depends on the
card. What's in the files is on [their own page](../formats/sounds.md).

## How it works

### The devices

The program takes a word on its command line for the device (0000:13a6), by
the numbers it uses inside:

| Word | Device | Number | Digitised | Tunes on its chip | Both at once |
|---|---|---|---|---|---|
| `adlib` | AdLib | 1 | no | yes | |
| `gblast` | Game Blaster | 2 | not traced | not traced | |
| `sblast` | Sound Blaster | 3 | yes | yes | yes |
| `covox` | Covox | 4 | not traced | not traced | |
| | IBM PS/1's audio | 5 | not traced | not traced | |
| `tandysnd` | Tandy | 6 | not traced | not traced | |
| `stdsnd` | the PC speaker alone | | no | no | |

- `gblast` and `sblast` can end in the card's port, 21 to 26 for 0x210 to
  0x260.
- With no word, or if the card isn't there, the program looks for one
  (0857:8516): a Sound Blaster or a Game Blaster, Tandy's, the PS/1's,
  Covox's, then AdLib's.
- What the device can do is kept in the three lowest bits of DS:4eab, in
  the order of the table's last three columns. `stdsnd` clears them
  (0000:011a).

### Which version is played

A sound has one id in every file that has it. The program opens the
speaker's file, then the digitised sounds' two if the device can play
those, then the tunes' if it can play them (0000:0d13), and looks for an id
from the one it opened last to the first (0857:b21d). So a device plays the
best version it can, and the speaker's where there's no other.

### What stops what

One sound of each kind can play at a time (0857:8912). A new one stops:

| New | Speaker's | Digitised | Tune |
|---|---|---|---|
| Speaker's | stopped | | stopped |
| Digitised | | stopped | stopped, unless the device can do both at once |
| Tune | stopped | stopped, unless it can do both | stopped |

A sound for the speaker without notes, as 10225 is, only stops the others.

### On the PC speaker

- A note's frequency divides 1,193,180, for the timer that drives the
  speaker (0857:8df5). Its length goes by the PC's other timer, which
  divides 1,193,181 by the ticks a second (0857:8d63).
- One that repeats goes on from its first note *(confirmed)*.

### Digitised sounds

A Sound Blaster is told how long a sample takes in whole microseconds
(1696:0388), so a sound goes at 1,000,000 / ⌊1,000,000 / rate⌋ samples a
second: 5,500 comes out as 5,525.

The one with a rate of 0, 10260, is given one of four as it's played, 8,000,
9,500, 11,000 or 12,500 (DS:2a1c, 0560:0d1d): one for each of the
Chronoskimmer's lamps *(confirmed)*. On the speaker they're four sounds, 10260 to 10263.

### The program's own beep

For what the player can't do, whatever the device: 150 Hz, nothing and 125
Hz on the speaker, a tenth of a second each. It's in the program, not in a
file ([formats/program.md](../formats/program.md#the-beep)).

### The tunes' time

- **The timer** interrupts every 4,971 of its counts, 240 times a second,
  and the player sends what's due by then: all of a track's messages, then
  the next track's (0857:9a98).
- **The tempo is read wrongly.** Its three bytes are taken with the last
  two the wrong way round (0857:9be1), so tunes play from 6.5% slower to
  32% faster than their files say. The title's has 480,000 microseconds to
  a quarter note, and is played at 458,835 *(confirmed)*.
- **The FM chip needs time** after each register it's given. The driver
  measures a loop of its own against the timer as it starts, and waits a
  thirtieth of 5,042 counts after a register's number and a sixtieth after
  its value (0857:804c). So each takes 0.21 milliseconds on any computer,
  a note 2.7, and a chord is spread out.
- **Interrupts are lost** while the driver is at it, all but one, and a
  busy tune falls behind: the title's by about a second over 31
  *(confirmed)*.

### The FM chip's driver

By 0857:802a, for the YM3812 of AdLib and Sound Blaster *(confirmed)*:

- **It knows** notes on and off, programs, and its own
  [exclusive messages](../formats/sounds.md#tunes-for-sound-cards). Volume,
  pan, pitch bend and the rest do nothing.
- **Programs** are the game's 12 instruments. A channel has the one of its
  own number until it's given another.
- **Nine voices** are taken in turn. The search for a free one starts one
  voice further for each note (0857:84b6). With none free, the note isn't
  played.
- **A note's level** (0857:8361), in the chip's steps down from its
  loudest, is `(level + 64) * 225 / (velocity + 161) - 64`, or 0 if that's
  less. That's for the carrier, and for the modulator too where it's heard
  by itself.
- **Its pitch** (1776:0030) is one of 12 numbers for the chip, in the
  octave counted from key 31. A lower key is brought up by octaves.
- **A note let go of** is the first voice with its key and channel.

### Turning it off

Ctrl-S (0349:00e1), wherever there's something to choose, turns the volume
from 15 to 0 or back, and a [message](screen.md#windows) says which. The
sounds go on without being heard. On AdLib's chip no new note starts while
it's off, and those that were quietened stay so once it's back on
(0857:815c).

### What plays when

| Where | Sound | When |
|---|---|---|
| The title *(confirmed)* | 13000, its tune | from the name's coming up. After the credits have gone, the title waits for it to end |
| The hall *(confirmed)* | 10010, a bell | when the lift gets to the lobby |
| Any doors of the lift *(confirmed)* | 10200, closing; 10250, opening, or 10200 for digitised sounds | from their start to their end, where it's cut off |
| The lift's ride *(confirmed)* | 10225, only digitised | from the doors' closing to the bell |
| At the floor *(confirmed)* | 10010 | before the doors open. Nothing else happens until it has ended or a key is pressed (0857:001e) |
| The [Hall of Fame](building.md#the-hall-of-fame) *(confirmed)* | 12020 | as long as it's shown (0444:0769) |
| The [Lab](building.md#the-lab-and-the-lounge) *(confirmed)* | 10150, a drip | as each of six drops lands |
| | 10252, a bang; 10800 if it can't be digitised | as the beaker goes |
| The Lounge *(confirmed)* | 10024, a coin, only digitised | twice, each to its end |
| | 10050, or 10051 then 10052, a cup | as it lands, or falls over |
| | 10950, a drink | while it's poured |
| The [Chronoskimmer](chronoskimmer.md#opening) *(confirmed)* | 10260 to 10263, a beep | with each lamp |
| | 10302 | while the lid or the screen slides |
| | 10300, a click | as it stops |
| Its [buttons](chronoskimmer.md#pressing-a-button), but for the beep *(confirmed)* | 10012 | as one goes down, and again as it comes up |
| | 10900, an alarm | with each time the lamps light for Abort |
| | the program's beep | for Esc where there has to be an answer |
| [A trip](chronoskimmer.md#a-trip) *(confirmed)* | 10040 | as the year rolls, and as a case's hours are counted |
| | 10035 | with each figure counted down, to its end |
| | 10850, 10800, 10750 | before the leap, in it, and after it |
| Travel's chart *(confirmed)* | 10303 | as it goes down or up |
| [Searching](chronoskimmer.md#search) *(confirmed)* | 10350 | with the scanner's ray |
| | 10280 | with the object's window |
| | 11000 to 11003 | the accomplices' voices, but for the second one, who has none |
| | 12000 to 12004 | the henchmen's tunes |
| [The evidence computer](chronoskimmer.md#data) *(confirmed)* | 10025 | as it computes |
| | 10005 | once the robot is put together |
| [The end](chronoskimmer.md#the-end-of-a-case) *(confirmed)* | 10005 | before the robot is sent |
| | 10400; the second time 10020 if it can't be digitised | while it flies |
| | 10022, 10030 | with the light on the thief, and with the ray |
| | 10255 | as the thief vanishes |
| | 10390 | with the Chief's message |
| | 12060, 12040 | after it, for a case won and for one lost |

Those of the Lab and the Lounge are asked for by their animations, by
numbers from 11 to 17: 10950, 10150, 10051, 10052, 10050, 10252 and 10024
(0000:0f12). Each was heard as they were played *(confirmed)*.
The other numbers are for a case's animations:

| Number | Sound | Digitised | Asked for by |
|---|---|---|---|
| 0 | 10015 | 10009, at 5,500 a second | an accomplice |
| 1 | 10325 | the same | an accomplice |
| 2 | 10375 | 10009, at 16,000 | an accomplice |
| 3 | 10450 | the same | an accomplice |
| 4 | 10800 | 10252 | an accomplice |
| 5 to 8 | 10256, 10410, 10009, 10380 | the same | accomplices |
| 9 | 10257 | the same | a henchman |
| 10 | 10257 | 10270 | a henchman |
| 18 to 21 | 10007, 10322, 10320, 10324 | the same | the robot, as it's put together |
| 18, 19 | 10360, 10395 | the same | the arrest: the thief's stop, and their steps |

## In Reluva

- `Sounds` picks the version, stops what can't go on with it, and knows how
  long each lasts. That goes by the game's clock, so the game takes as long
  without any sound output.
- `AdLib` is the driver, `TunePlayer` the player with its waits and lost
  interrupts, and `FMCard` the card, on the shared
  [FM chip](../../../common/audio/fm.md).
- **The device** is *Sound Device* in the launcher's *Game Settings*: Sound
  Blaster, AdLib or PC Speaker. The others aren't there, and nothing is
  looked for: it's a Sound Blaster at first.
- **The game's own clock** doesn't fall behind while a tune plays, though in
  the original it hangs on the same interrupts.
- **A tune's loudness** beside the digitised sounds is as DOSBox has it.
  How a real card balanced them isn't known *(guessed)*.

`reluva-tool carmen tunes` writes what each tune gives the chip, and when.
`reluva-tool carmen play` can say what's playing at a time, and writes what
was heard as a WAV file.

## Sources and checks

- **Where the facts come from:** `CARMEN.EXE` at the addresses above. What
  the chip's registers do is from Yamaha's YM3812 data sheet *(published)*.
- **The tunes** were compared by DOSBox's log of what the original gives
  the chip: in all 13, every write that changes a register is Reluva's, in
  the same order (6,468 of them in the title's). They come at the same
  times within 0.14 seconds by the end of the title's, with DOSBox at 3,000
  cycles, and 0.05 at 8,000, where the processor takes less of the time.
- **Digitised sounds** in recordings have the waves of Reluva's: a
  correlation of 0.99 to 1.00 and the same loudness, for the bell, the doors
  and the ride.
- **The speaker's** wave rises as often as Reluva's: 5,598 times in the
  title's tune against 5,597, and for the bell and the doors the same but
  for one. Their lengths are the same to a thousandth.
- **What plays when,** where the table says so, was the same as in the
  original from the title to a ride in the lift and its way out, on Sound Blaster and on the speaker,
  and with the sound turned off. The original takes up to 0.4 seconds more
  for a ride, as it reads the disk.
- **From the lift to the end of a case,** each sound the program starts or
  stops (0857:8912, 0857:8906) was noted in the original's memory by its own
  clock, for a Sound Blaster and for the speaker. In the lift, the Lab, the
  Lounge with its three outcomes, the Hall of Fame and nine runs of cases,
  Reluva plays the same sounds in the same order. Those of the cases are
  some 1,900, within 6 ticks (0.08 seconds) of the original's time since the
  one before, and nineteen in twenty within one. Among them are every
  henchman and accomplice, a case won, one lost in two ways, one given up
  and one saved. The program's own beep isn't.
- **The speaker's repeating sounds:** a recording of the lid's has the
  pitches of Reluva's through ten rounds of its notes. The program's place in
  the Lounge's drink goes back to the first note every 0.66 seconds, which
  is as long as its notes last.
- `carmen.gamedata.sound` keeps what the tunes write, and what plays when on
  each device ([TESTING.md](../TESTING.md#the-game-files-test)).

## Open questions

- What the Game Blaster, Covox, Tandy and PS/1 devices play, and how.
- With DOSBox at 25,000 cycles, the original gave AdLib's chip no notes.
  Whether that's the game's or DOSBox's doing wasn't looked into.
- How loud the tunes are beside the digitised sounds on a real card.
