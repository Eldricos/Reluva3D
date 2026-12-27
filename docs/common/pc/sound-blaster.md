# The Sound Blaster and the DMA controllers

## What it is

Creative's Sound Blaster as a DOS game uses it, in
`src/emulation/pc/sound_blaster.cpp` (`pc::SoundBlaster`): the DSP that
plays samples, its interrupts, its mixer, and `BLASTER`, which says
where it is. Its samples come from memory through the AT's two Intel
8237A DMA controllers, in `src/emulation/pc/dma.cpp` (`pc::Dma`), which
are on [the board](devices.md#the-board). The card's FM chip is
[the OPL chip](../audio/opl.md), put on the bus by
[the DOS machine](../dos/machine.md#sound). These are item D9 of the
[expansion plan](../../expansion-plan.md#d-dos-games).

## What Reluva supports

- **Four models**, by their DSP's version: the 2.0 (2.01), the Pro
  (3.00), the Pro 2 (3.02) and the 16 (4.05). The 2.0 has an OPL2 and
  no mixer. The others have an OPL3, though the first Pro had two OPL2s
  (an OPL3 answers a program the same way). The Pro and Pro 2 have the
  Pro's mixer, and the 16 has its own.
- **The DSP's ports**, at the card's base (220h unless set otherwise):
  - 6h, reset: 1 then 0, and the DSP answers AAh;
  - Ah, read data;
  - Ch, write commands and their data; its status always says ready;
  - Eh, read status: bit 7 is set while there's a byte to read, and
    reading it acknowledges the 8-bit interrupt;
  - Fh, the 16's port that acknowledges the 16-bit interrupt.
- **Playing by DMA**:
  - 8-bit single-cycle (14h);
  - 8-bit auto-initialising (1Ch), with the block size from 48h;
  - the high-speed commands (90h, 91h), played as the others, at their
    rate;
  - silence (80h);
  - the 16's 8- and 16-bit commands (B0h-CFh): mono or stereo, signed
    or unsigned, single-cycle or auto-initialising, at the rate 41h
    sets in frames a second;
  - the rate from the time constant (40h), 256 - 1000000 / rate,
    counted over both channels' samples in stereo;
  - the Pro's stereo, turned on by the mixer's 0Eh bit 1.
- **A transfer's control**:
  - pausing and continuing (D0h and D4h for 8-bit samples, D5h and D6h
    for 16-bit);
  - ending auto-initialising at the end of the block (DAh, D9h);
  - continuing it (45h, 47h).
- **Recording** (24h, 2Ch, 98h, 99h, the 16's input commands): silence
  written to memory at the rate, and an interrupt at each block's end.
  Direct input (20h) answers 80h, silence.
- **Its interrupts**: one at each block's end, 8-bit or 16-bit, on the
  card's IRQ, held until the program acknowledges it. F2h and F3h
  raise one at once.
- **Other commands**:
  - direct output (10h), the level held until the next;
  - the speaker on and off (D1h, D3h) and its status (D8h);
  - the DSP's version (E1h) and identification (E0h, which answers
    the byte's complement);
  - the test register (E4h and E8h);
  - a MIDI byte (38h), taken and dropped.
- **The mixer**, at the base's 4h (index) and 5h (data):
  - the Pro's master, voice and FM levels (22h, 04h, 26h), a nibble each
    for left and right;
  - the 16's levels (30h-35h), 5 bits each in 2 dB steps from -62 dB;
  - on the 16, the Pro's registers are kept as its own;
  - 80h and 81h read the card's IRQ and DMA channels, and 82h which
    interrupt is waiting;
  - 00h resets the levels.
- **The output**: the DSP's samples at 44.1 kHz, stereo, each run to the
  next in a straight line, at the mixer's voice and master levels, its
  time the machine's. The FM chip's gain is the mixer's FM and master
  levels (`fmGain`).
- **`BLASTER`**, as Creative's setup writes it in `AUTOEXEC.BAT`: the
  base, the IRQ, the 8-bit DMA, the 16's high DMA, its MPU-401's port
  when the machine has one ([the MPU-401](mpu401.md)), and the type (T3
  for the 2.0, T2 the Pro, T4 the Pro 2, T6 the 16).
- **The 8237As**:
  - channels 0-3 move bytes, at 00h-0Fh;
  - channels 4-7 move words, at C0h-DEh, on even ports;
  - their pages are at 80h-8Fh (87h, 83h, 81h, 82h for 0-3; 8Fh, 8Bh,
    89h, 8Ah for 4-7);
  - the base and current address and count, which a program reads back
    to see where a transfer has got to;
  - the flip-flop and the mode (read or write transfer, auto-initialise,
    the address down);
  - the single, all and four-bit masks, and master clear;
  - the status's terminal counts, cleared by reading it;
  - the command register's bit 2, which turns a controller off.

  A channel that reaches its terminal count without auto-initialising
  masks itself. A byte channel's address wraps in its 64K page and a word
  channel's in its 128K.

## What it leaves out

- **ADPCM**: the compressed 2-, 2.6- and 4-bit commands (16h, 17h, 1Fh,
  74h-77h, 7Dh, 7Fh). The DSP takes their parameters and plays nothing,
  and names the command to `onUnsupported` once.
- **The DSP's MIDI port** (30h-37h): named as unsupported. The MPU-401,
  item D10, is its own.
- **E2h's DMA identification and E3h's copyright string**: named as
  unsupported.
- **The 16's mixer's other inputs and settings**: the CD, line and
  microphone levels, the input and output switches (3Ch-3Eh), the gains
  (3Fh-42h), AGC, and the treble and bass. They're kept, read back, and
  change nothing.
- **Changing the 16's IRQ or DMA through 80h and 81h**: the jumpers'
  settings are kept.
- **Recording anything but silence**: there's no microphone or line in.
- **The DMA's memory-to-memory transfers, demand and block modes'
  timing, and the request register's own transfers**: a transfer is the
  device's to ask for, as much at a time as it wants.
- **The speaker's sound**: see [the PC's devices](devices.md).

## How it works

### The DMA

`Dma` is a `PortDevice` for both controllers and the pages. A device asks
for its data when it wants it: `read(channel, to, bytes)` for a read
transfer (from memory to the device) and `write` for a write transfer.
Each moves at most what's asked, a whole word at a time on channels 4-7.
It moves nothing on a channel that's masked, set for the other direction,
already at its terminal count, or on a controller that's turned off. The
current address and count move as the bytes do, so a program polling the
count (as HMI's drivers do) sees where the card is.

### The DSP's time

The card has no clock of its own. A transfer's block starts at a cycle
of the board's scheduler, and its sample frames fall at that cycle plus
n × 14318180 / rate. An event on the scheduler marks the block's end:
there the rest of its frames are taken, the interrupt is raised, and an
auto-initialising transfer starts its next block at that same cycle. A
pause takes the frames up to the moment, cancels the event, and a
continue starts the block's rest from the moment it comes.

The output is made up to whatever cycle is asked for. Output frame k is
at the card's start plus k × 14318180 / 44100, and taking it first takes
any of the DSP's frames due by then from the DMA channel. Each frame is
taken just after its time, so the DMA's count moves at the sample
rate's pace. A block's end makes the output up to its cycle before it
raises the interrupt, so a program that refills a buffer's half at the
interrupt never overwrites samples not yet taken. Output made that way
is kept for `produce()`.

Between two of the DSP's samples the output runs in a straight line from
one to the next *(guessed: as the card's output filter smooths the
steps)*. The line is one of the DSP's samples late.

### The levels

The 16's levels are 5 bits, 2 dB a step from -62 dB at 0 to 0 dB at 31
*(published)*. The Pro's 4-bit nibbles are taken as the 16's levels 1 to
31 *(guessed)*. The 2.0 has no mixer, and plays at full level.

A reset of the mixer gives the 16 -14 dB on its master, voice and FM
*(published)*, and the Pro 99h on its three *(guessed)*. The card starts
as its setup leaves it, though: the volumes at their loudest *(guessed)*,
as a player's own set-up has them. Creative's setup programs set the
mixer from the player's choices at each start.

The speaker commands mute the DSP's output on the 2.0 and the Pros. The
16's speaker is always on *(published)*.

## Sources and checks

- **The DSP's ports, commands, versions, time constant, interrupts, the
  16's commands and the mixers' registers**: Creative's *Sound Blaster
  Series Hardware Programming Guide*, and the 16's register and reset
  tables there.
- **`BLASTER`'s fields**: Creative's setup and manuals, as widely
  documented.
- **The 8237A**: Intel's data sheet, *8237A High Performance
  Programmable DMA Controller* (its registers by their address lines,
  modes, masks, status and terminal count).
- **The AT's wiring**: IBM's *Personal Computer AT Technical Reference*
  (the second controller's word channels on even ports, the cascade on
  channel 4, the page registers' ports).
- **HMI's driver IDs** used for Fable: its own `HMIDRV.386`
  ([Fable's notes](../../engines/dos/games/fable/REVERSE_ENGINEERING.md#its-sound)).
- **Confidence:** published unless marked *(guessed)* above: the Pro's
  levels and reset values, the levels at the start, and the output's
  line between samples.

`common.unit.sound_blaster` checks it as a program and a card see it.
The card's tests run x86 code on the processor, with an IRQ 5 handler
that acknowledges the card and counts:

- **The DMA**:
  - by its ports: channel 1 masked at the start;
  - two bytes moved, then the address and count read back as a program
    polls them;
  - a write transfer refused on a read channel;
  - the terminal count, which masks the channel and shows in the status
    (cleared by reading it);
  - auto-initialising wrapping to its base;
  - channel 5 moving whole words from its page and word address;
  - master clear.
- **The DSP**:
  - reset's AAh and the status bits;
  - the version, identification, test register and speaker status;
  - the 16's IRQ and DMA in the mixer;
  - an ADPCM command named once, its parameters taken;
  - F2h's interrupt taken by the program's handler and acknowledged;
  - each model's version.
- **`BLASTER`** for the 16, a Pro 2 at 240h, and the 2.0.
- **8-bit auto-initialising playback**:
  - 10 interrupts in a second at 10989 Hz, 1024 bytes a block;
  - 44100 output frames;
  - the samples at full level;
  - the DMA count moving;
  - DAh ending it after the block.
- **The 16's 16-bit stereo**:
  - 21 interrupts in a second at 22050 Hz, 1024 frames a block, from
    channel 5;
  - left and right as written;
  - a pause holding the count and the interrupts, then continuing;
  - the mixer's reset at -28 dB in all;
  - the Pro's 22h kept as 30h and 31h;
  - D9h ending it.
- **The Pro 2's stereo**: the mixer's 0Eh, the time constant over both
  channels, left and right mid-block, silence after a single cycle's
  end, and the FM gain from 26h.

[Fable](../../engines/dos/games/fable/README.md)'s game-files test plays
its music and speech through HMI's SB16 driver, auto-initialising 16-bit
stereo over DMA 5, and records a checksum of what it heard.

## Used by

- [The DOS machine](../dos/machine.md#sound): its card, its FM chip on the
  bus, and the sound mixed for the host.
- [The `dos` engine](../../engines/dos/README.md), through the machine.
