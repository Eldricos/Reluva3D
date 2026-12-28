# The Gravis UltraSound

## What it is

Advanced Gravis's UltraSound as a DOS game uses it, in
`src/emulation/pc/ultrasound.cpp` (`pc::UltraSound`): the GF1 chip's 32
voices, which play samples from the card's own memory with their own
loops, volumes and pans; that memory, poked through ports or filled by
DMA through [the 8237s](sound-blaster.md#the-dma); its two timers; and
`ULTRASND`, which says where it is. It's item D28 of the
[expansion plan](../../expansion-plan.md#d-dos-games), on both
[the DOS machine](../dos/machine.md#sound) and
[the real-mode machine](../dos/real-machine.md), when they're given one
(`Settings::ultrasound`, `-gus`).

The card has no instruments of its own: a game that plays MIDI on it
loads Gravis's patches (`.PAT` files) from the folder `ULTRADIR` names,
its `MIDI` folder. Reluva has none to give. The player's own, from
their UltraSound's disks, are a drive (`-patches folder`, drive U:,
`ULTRADIR=U:\`); without them such a game's music is silent.

## What Reluva supports

All *(published)*, as Gravis's SDK manual gives them, but where marked:

- **Its ports**, at the card's base (240h unless set otherwise):
  - 2X0h, the mix control; its bit 6 picks which latch 2XBh writes;
  - 2X6h, the IRQ status: the timers', any voice's wave and ramp IRQs,
    and the DMA's;
  - 2X8h and 2X9h, the AdLib-like timer ports: 4 at 2X8h, then 2X9h
    starts, masks and clears the timers; reading 2X8h gives their
    expiry in bits 6 and 5, and bit 7 for either *(inferred)*;
  - 2XAh, which gives back what 2X8h was given *(seen, not traced)*:
    Quake's probe writes 55h and AAh there and reads them back;
  - 2XBh, the IRQ and DMA latches, set at the start as `ULTRASND` says,
    as Gravis's `ULTRINIT` leaves them *(inferred)*; 2XFh, a 3.4
    board's register select, whose other registers do nothing;
  - 3X0h and 3X1h, the MIDI port: always ready to send, nothing
    received; what's sent is reported;
  - 3X2h, the voice the registers are of; 3X3h the register; 3X4h a
    16-bit register's low byte, 3X5h its high byte or an 8-bit
    register, each taking effect as it's written;
  - 3X7h, the card's memory at the address of registers 43h and 44h.
- **The memory**: 256K to 1 MB, in 256K banks (1 MB unless set
  otherwise); past what's fitted, reads give 0 *(guessed)*.
- **The voices** (00h-0Dh, read at 80h-8Dh):
  - 8- and 16-bit samples, signed; a 16-bit sample's address counts
    samples in its 256K bank *(inferred)*;
  - the position moved by the frequency control, 6 bits of whole
    samples over 9 of fraction, each turn of the GF1 round its active
    voices, and the sample between two interpolated to 16 bits;
  - at the end: stopped, looped to the start, turned back, or with
    rollover going on, and an IRQ each time if asked. A loop is the end
    less the start long *(inferred)*, and going down the start is the
    end it reaches;
  - a voice is heard while it has a volume, running or not;
  - the volume, 4 bits of exponent over 8 of mantissa, each exponent's
    step 6 dB *(inferred)*, ramped from its start to its end by the
    rate's step each turn, 8th, 64th or 512th, then stopped, looped or
    turned back, with its IRQ;
  - the pan, 0 full left to 15 full right, linear *(guessed)*.
- **The active voices** (0Eh): 14 to 32; the GF1 serves one every
  1.619695497 microseconds, so with 14 each is served 44100 times a
  second, with 32, 19293.
- **The IRQ source** (8Fh): the first voice with an IRQ, its wave and
  ramp bits 0 where they're pending, which reading takes; E0h with
  none.
- **The DMA** (41h, 42h): to and from the card's memory through the
  latch's channel, at its rate of about 650 kHz over the divider, a
  byte or a word a transfer *(guessed)*; the sign bit flipped for
  unsigned samples, an 8-bit one's or a 16-bit one's high byte; within
  its 256K bank; the terminal count's IRQ, which reading 41h takes
  *(inferred)*. If the PC's channel auto-initialises, the card's goes
  on too, from its start address *(inferred)*: Quake enables it once to
  copy its buffer for good.
- **The timers** (45h-47h): counting from their counts to FFh, a step
  each 80 and 320 microseconds, each with its IRQ.
- **Reset** (4Ch): held in reset, the voices don't move; out of it,
  with the DAC on and the GF1's IRQs.
- **`ULTRASND`** (`ultrasnd()`): base, playback DMA, recording DMA,
  the GF1's IRQ and the MIDI port's, "240,3,3,11,7", as Gravis's setup
  puts it in `AUTOEXEC.BAT`; and `ULTRADIR` with the player's patches.

## What it leaves out

- **Recording** (48h, 49h): reported, and nothing is recorded.
- **MIDI through its port**: nothing sent goes anywhere, and nothing
  comes in.
- **The UltraSound MAX's and PnP's codecs**, its mixer at 3X6h and the
  joystick on the card.
- **The interrupts' timing**: a voice's IRQ is raised at the next
  millisecond's look, or at the next access to the card, not at its
  turn *(guessed)*.
- **Patches**: Reluva has none, and reads none itself; the game does.
- **The `dos` engine** offers it to no game yet: it's
  `reluva-tool dos-run`'s and `dos-real-run`'s.

## How it works

The card counts the GF1's turns from the machine's time: 617400 a
second over the active voices, rebased when their count changes. At
each turn it mixes the active voices, which the DACs hold till the
next; an output frame at 44.1 kHz takes the turn it falls in
*(guessed)*. It catches up to the machine's time at each access to its
ports, at each `produce()`, and once a millisecond, when it raises the
IRQs that turns have given.

The machines mix its output with the Sound Blaster's and the rest, each
counting its frames from its own start.

## Sources and checks

- **Where the facts come from:** Advanced Gravis's *UltraSound Software
  Development Kit (SDK)*, revision 2.10, December 1993, its
  [documentation](http://archives.oldskool.org/pub/drivers/Gravis/UltraSound/ULT/programming/sdk2.10/ULTRADOC.TXT):
  the port map, the global and voice registers and their bits, the
  voices' rates by their count, the frequency control, volume ramping,
  rollover, the IRQ source, the DMA's alignment and banks, and the
  memory. The [UltraSound FAQ](http://www.gravisultrasound.com/files/documentation/GUSFAQ.txt)
  for `ULTRADIR` and the patches in its `MIDI` folder; `ULTRASND`'s
  fields as the
  [kernel's notes on the UltraSound](https://kernel.org/doc/Documentation/sound/oss/ultrasound)
  give them. Quake's probe of 2XAh, from running it.
- **Confidence:** published for the registers and their bits, inferred
  for the volume's curve, a loop's length, 16-bit addresses, the DMA's
  auto-initialising and reading 41h, and guessed for the pan, the DMA's
  pace, the memory past what's fitted, the output between turns and the
  interrupts' timing. Seen, not traced, with two games:
  - Quake (1.06's shareware) finds the card, sets 32 voices and two
    looping its 16-bit stereo buffer, and copies it there by DMA. Its
    first map's sounds are as loud as on a Sound Blaster 16, both sides
    alike, and cross zero within 8% as often.
  - Fable, its `FABLE.CFG` naming HMI's driver for the card (E023h at
    240h, IRQ 11, DMA 3), plays its introduction through Gravis's own
    driver. It follows the Sound Blaster 16's second by second,
    crossing zero as often (291 against 299 a second), about 6 dB
    quieter, as its centred voices are split between the sides.

`common.unit.ultrasound` checks it as a program reaches it, with x86
code on the processor taking its IRQ 11 and reading 8Fh:

- **Found**: `ULTRASND` and `ULTRADIR` added, one already there kept;
  2XAh giving back 2X8h; the memory poked and peeked, and none past
  512K on a 512K card; the active voices, 14 at least; the page.
- **A voice**: a square wave looping at its rate with 14 voices and
  with 32, full left.
- **16-bit samples** in bank 1, interpolated half way.
- **The end**: a voice stopping, its IRQ, the source's voice and bits,
  then E0h, and no more.
- **Loops**: rollover going past the end with one IRQ; a loop's IRQs,
  ten in ten loops; a bidirectional loop turning back.
- **The ramp**: up at rate 0 to its end, stopped, its IRQ; down at
  rate 1, slower.
- **The timers**: timer 1's IRQ after its count, 2X8h's and 2X6h's
  bits, taken by 45h and 2X9h's bit 7, and masked.
- **The DMA**: 256 bytes from channel 3 with their sign bits flipped,
  the terminal count's IRQ and 41h's bit; 16-bit data's high bytes;
  auto-initialising, new data reaching the card's memory.
- **Reset**: the voices stopped, 14 active.

## Used by

[The DOS machine](../dos/machine.md#sound) and
[the real-mode machine](../dos/real-machine.md), `reluva-tool dos-run`
and `reluva-tool dos-real-run`.
