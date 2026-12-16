# Streets of SimCity: the radio

> **Status:** done · **Code:** none of its own; the game's program, run as [hosting.md](hosting.md) describes · **Checked against:** the English CD's `Streets.exe` run in Reluva's x86 emulator, what it played recorded and matched against its files, and its code where marked · **Confidence:** from the code unless marked

## Overview

While the player drives, the car's radio plays songs, DJs' chatter,
jingles and commercials, from WAV files on the CD. There are five
stations, and KMIX, the station the game starts on, mixes the songs of
the other four. The radio needs nothing of Reluva's own: the
emulator's `mmio`, clocks and DirectSound play it, as they play the
rest of the game's sound ([playing.md](playing.md#sound)).

## How it works

### The stations

As the game starts (0x4706c2), the radio (one object, at 0x6ef930)
lists the folders in `sound\radio\stations\` (0x537880). A folder is a
station if it holds a file matching `*.id*` (0x536a80). On the CD that
file is empty, and its name is the station's call letters *(inferred)*:

| Folder | File | Station |
|---|---|---|
| `Bluegrass\` | `Kyal.id` | KYAL |
| `JAZZ\` | `KJAZ.ID` | KJAZ |
| `MIX\` | `KMIX.ID` | KMIX |
| `ROCK\` | `KROC.ID` | KROC |
| `TECHNO\` | `KTEC.ID` | KTEC |

The station chosen reads its files when it starts *(seen, not traced)*:

- its songs, `music\*.wav`;
- its DJs, `dj\English\*.wav`;
- its jingles, `jingle\English\*.wav`;
- the commercials, which all the stations share, from
  `sound\radio\commercl\English\*.wav`.

The CD has five songs each for Rock, Techno and Jazz, seven for
Bluegrass, DJ files from 6 (KYAL) to 15 (KROC and KTEC), 87 commercials,
and no jingles *(seen, not traced)*. KMIX has no `music\` folder. When
it starts, it takes the songs of `rock\`, `techno\`, `jazz\` and
`bluegrass\` instead, named in a table at 0x690608 (0x535b00). The
program's table of folder names (0x6905b8) also has `classic\`,
`country\`, `oldies\`, `rb\`, `easy\`, `talk\` and `streets\`, which
aren't on the CD. The game's readme says that the game looks for the
`Radio` folder on the hard drive first, then on the CD, and that players
can make stations of their own *(published)*.

### On and off

- **When it plays:** the radio comes on as a drive starts (0x42c9c3),
  if its setting is on. It goes off at 0x42bbf2, which seems to be the
  drive ending *(inferred)*.
- **The blast:** it also goes off while the game plays a sequence of
  its own with `blast.wav` (0x46e310), and comes back on after it
  (0x43c115). During a drive, the game checks every 5 seconds whether
  that sequence is due (0x44cd63). It becomes due when something
  reaches a city tile of kind 0xcb (0x4e7beb). It was seen in the
  Apocalypse career, whose city is blown up around the car
  *(seen, not traced)*.
- **Its turn:** while the radio is on, it gets a turn every
  1,200,000 counts of `QueryPerformanceCounter` (0x44cd40). That is
  1.2 seconds at the counter's rate in Reluva.
- **Between items:** at each turn, the station waits until what it
  played has ended, then 4 seconds more (0x535277).
- **What comes next:** the next item is the next of four kinds in a
  shuffled list, kept by the station (0x535282). Each kind has its own
  chance of being played when its turn comes:
  - kind 0 always, and one time in ten it comes again straight after,
    instead of the next kind;
  - kinds 1 and 3, 20 times in 100;
  - kind 2, 90 times in 100.

  A kind with nothing to play is passed over. Which kind is songs,
  DJs, jingles or commercials wasn't traced.

### The sound

The radio plays through a sound object of its own, whose methods are at
0x5c6e24, with one DirectSound buffer. Each item's WAV file is opened as
it starts *(seen, not traced)*. The radio's volume runs from 0 to 10,000
and starts at 10,000. It is set on the buffer with `SetVolume`, as the
volume less 10,000, so in hundredths of a decibel from −100 dB to 0
(0x51dd60).

The radio can also be quietened for a while, by 1,000 (10 dB), when
its volume is over 100. Each call to quieten it is counted, and the
volume comes back after as many calls to undo it (0x537280). The
calls come from 0x43c631, 0x43c684 and 0x44ce54, and what makes them
wasn't traced. The sound settings' strings name an "Auto-Quiet"
switch beside the stations and the commercials.

### Its settings

The radio's settings are 28 bytes kept under the tag `RIEO`
(0x5245494f) in the game's settings store, read at 0x5370d0 and
written at 0x537180. They hold:

- the volume;
- whether the radio is on: a value that is neither 0 nor 1 is read as
  off, and so is any volume under 100;
- the station;
- three switches, set by number at 0x5372d0. The program sets only
  number 1 that way, and only to 0, at two places (0x42c1a2,
  0x42c4a5).

With no settings kept, the radio starts on KMIX (0x53715f).

### Choosing a station

A window of the dashboard's (at 0x5429e9) chooses the station by
number, through 0x42afd0:

| Number | Station |
|---|---|
| 0 | KMIX |
| 1 | KYAL |
| 2 | KJAZ |
| 3 | KTEC |
| 4 | KROC |

The numbers come from a table at 0x5e6e40. Choosing one starts the
station at once (0x537550, 0x5373a0).

## In Reluva

Nothing of the engine's own: the radio is the game's program,
running in the emulator. Reluva gives it the following:

- the stations' files, found by `FindFirstFileA` in the imported game's
  folder;
- the songs, read through `mmio`;
- the clocks;
- the DirectSound buffer, mixed into Reluva's sound
  ([directx.md](../../../../../common/x86/directx.md)).

## Sources and checks

- **Where the facts come from:**
  - the program's code at the addresses given;
  - the searches and files it made in runs of `reluva-tool sparkal
    host -files`;
  - the radio's fields read out of the emulator's memory after runs;
  - the CD's files;
  - the game's readme, for where it looks.
- **How it was checked:**
  - **The run:** a drive in Player's Choice with `Arena.sc2`, recorded
    with `-wav`. KMIX chose Techno's `t5.WAV` a few seconds after
    the drive began.
  - **Matching the recording:** pieces of the recording were matched
    against the file, and the song was found at the place in it that
    the time since it started gives, 4 to 29 seconds in. The match was
    0.5 to 0.6, with the car's engine in the mix.
  - **The blast:** in a career's drive, the radio was seen to go off
    for the blast.
  - **Tests:** none of its own, as the radio is the game's code; what
    it uses of the emulator is checked by `common.unit.windows` and
    `common.unit.drives`.

## Open questions

- Which of the four kinds is songs, DJs, jingles and commercials.
- What the three switches in the settings are. The sound settings name
  Classical, Rock, Techno, Commercials and Auto-Quiet.
- Where the station is chosen on the dashboard, and whether a key
  chooses it.
- What makes the radio quieter for a while.
- What city tile 0xcb is.
