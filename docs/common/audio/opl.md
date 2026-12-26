# The OPL chip (OPL2 and OPL3)

## What it is

Yamaha's FM chip as a DOS program sees it, through its I/O ports: the
YM3812 (OPL2) of the AdLib card and the first Sound Blasters, and the
YMF262 (OPL3) of the Sound Blaster Pro 2 and 16. `OPLChip` in
`src/audio/opl_chip.cpp` has its ports, its status and its two timers;
its sound is [Nuked OPL3](https://github.com/nukeykt/Nuked-OPL3)'s
(`third_party/nuked_opl3/`). [FM synthesis](fm.md) plays MIDI on the
same emulated chip by itself; this is the chip for a program that writes
its registers.

## What Reluva supports

- **An OPL2 or an OPL3**, chosen when it's made: an OPL2 has two ports,
  an OPL3 four.
- **The status register**, and **both timers** with their masks, their
  IRQ reset and the interrupt line, in a time the caller gives: the same
  writes and the same time make the same status and the same samples.
- **What an OPL2 hasn't**: no second register bank, waveforms 4 to 7
  never, and waveforms other than the sine only once register 01h's WSE
  bit is set.
- **The sound**, as 16-bit stereo at any rate: an OPL2's in both sides,
  an OPL3's outputs A and B as left and right.

Not supported:

- **A machine to reach it.** The PC's board puts it on the port bus at
  any base, its time the machine's
  ([the board](../pc/devices.md#the-board), `Board::placeOpl`), and a
  test program on the processor finds it there as an AdLib's test does;
  but no game reaches it yet: the DOS machine is item D7 of the
  [expansion plan](../../expansion-plan.md#d-dos-games), and its sound
  isn't mixed. Where it sits (388h, a Sound Blaster's 2x0h and 2x8h, or
  both) is the machine's choice, as two OPL2s for a Sound Blaster Pro
  would be.
- **The waits between writes**, which the chip needs and this doesn't
  check: every write is taken.
- **The OPL2's own sound.** It sounds as an OPL3 does in its OPL2 mode;
  the YM3812's DAC, and anything else that tells the two apart by ear,
  isn't copied. Nor is its speech mode (CSM, register 08h's bit 7).
- **Outputs C and D** of an OPL3, which the cards' DACs aren't thought
  to have taken *(guessed)*.

## How it works

### Ports

| Offset | Write | Read |
|---|---|---|
| +0 | The index of a register in the first bank | The status |
| +1 | Data, to the last index | 0xff *(guessed)* |
| +2 (OPL3) | The index of a register in the second bank | 0xff *(guessed)* |
| +3 (OPL3) | Data, to the last index, as at +1 | 0xff *(guessed)* |

The YMF262 takes data with A0 high whatever A1 is, so data written at +1
after an index at +2 goes to the second bank. Yamaha gives the status
only for A0 and A1 both low, and calls the others not guaranteed: what
they read here is a guess. Writes to an OPL2 at +2 and +3, which it
hasn't, are ignored. The second bank takes data only once register 105h's
NEW bit is set; 105h itself always does *(inferred: one sentence of the
data sheet)*.

### Timers

| Register | Bits |
|---|---|
| 02h | Timer 1's preset |
| 03h | Timer 2's preset |
| 04h | 7: IRQ reset; 6: mask timer 1; 5: mask timer 2; 1: start timer 2; 0: start timer 1 |

| Status bit | Means |
|---|---|
| 7 | IRQ: timer 1's or timer 2's flag is set |
| 6 | Timer 1 has overflowed |
| 5 | Timer 2 has overflowed |
| 2, 1 | Clear on an OPL3; on an OPL2, not both clear *(inferred)*, and here both set *(guessed)* |

- A timer counts up from its preset, by one every 80 µs (timer 1) or 320
  µs (timer 2); past FFh it sets its flag and starts again from the
  preset, so it overflows every 256 minus the preset counts. The YMF262
  data sheet's formula has 255; the YM3812 manual's 256, which an AdLib's
  test (a preset of FFh, overflowing in 80 µs) needs.
- Starting a timer loads its preset; one already running isn't reloaded
  by starting it again *(guessed)*. Clearing the bit stops it.
- A masked timer's overflow sets no flag. A flag already set when its
  mask is written stays *(guessed)*.
- The flags stay until a write with the IRQ reset bit, which clears all
  three; the write's other bits are ignored, so masks and timers stay as
  they were.
- The interrupt line is low (`irq()` true) while the status's bit 7 is
  set. The AdLib didn't wire it to the PC: programs poll the status.
  Whether a Sound Blaster did isn't known here; it's taken not to have
  *(guessed)*.

### Time

`advance()` counts in cycles of the master clock of 14.31818 MHz, the
PC's own crystal and the OPL3's clock (the OPL2's is a quarter of it).
The chip makes a sample every 288 cycles, about 49716 a second. The
timers count on that sample clock: timer 1 every 4 samples (80.5 µs),
timer 2 every 16 (321.8 µs), as 80 and 320 µs are exactly at the 3.6 MHz
Yamaha gives them for *(inferred)*. Their counts fall on every fourth or
sixteenth sample since `reset()`, not since a timer was started, so a
timer's first count comes from no time to a whole count after it starts
*(inferred)*.

### Sound

Samples made as `advance()` moves time on wait in a queue for
`render()`, which resamples them to the rate it's asked for, linearly,
in whole numbers. If `render()` is asked for more than there is, the
chip runs on ahead of its time to make it, and `advance()` doesn't make
those samples again. Past about a sixth of a second (8192 samples)
nobody has taken, the oldest are dropped, so a machine running ahead of
the sound isn't heard late.

Register writes go to Nuked's write buffer, which takes them two of the
chip's samples apart: writes made at one moment of a
machine's time are heard over a few samples, and a key let go of and
pressed again in one moment is still heard as a new note.

For an OPL2, the waveform registers (E0h to F5h) are kept, and Nuked is
given the sine while WSE is clear, then each register's own wave once
it's set. Nuked limits the waves to the first four while NEW is clear,
as on an OPL2. An OPL3 has no WSE, its register 01h being only a test
register, and its waves are always chosen as written *(inferred: the
data sheet's register map)*.

## Sources and checks

- **Where the facts come from:**
  - Yamaha's YMF262 data sheet (November 1994,
    <https://bitsavers.mirrorservice.org/components/yamaha/YMF262_199411.pdf>):
    the ports, A0 and A1, the master clock and fs = fM/288, the timers'
    registers and their 80 µs and 320 µs, the status bits, and the NEW
    bit's second bank. The waits it gives between writes: 32 master
    clock cycles after an index and after data.
  - Yamaha's YM3812 application manual
    (<https://archive.org/details/YamahaYM3812ApplicationManual>): the
    timers counting to 256, the IRQ reset bit's ignoring the others, the
    masks, the status, WSE (register 01h's bit 5), the 3.6 MHz the timers
    are given at, and the waits: 12 master clock cycles after an index,
    84 after data (3.3 µs and 23 µs).
  - Yamaha's YM3812 catalog (LSI-2138123, April 1992): the bus modes,
    a read with A0 high giving nothing assured.
  - Published write-ups: Tero Töttö's "The Ad Lib Music Synthesizer
    Card: Programming Guide" (ADLIB.DOC) for the AdLib's detection
    (timers reset, timer 1 at FFh, a wait of 80 µs, the status ANDed with
    E0h reading 0 then C0h) and the AdLib's timers having no interrupt;
    the ModdingWiki's
    [OPL chip](https://moddingwiki.shikadi.net/wiki/OPL_chip) page for
    telling an OPL3 by the status ANDed with 06h reading 0. AdLib's own
    programming guide and Creative's Sound Blaster documents weren't to
    be found, and nothing here is from them.
  - Nuked OPL3's own code, for how to drive it.
- **How it was checked:** `common.unit.opl_chip`: the AdLib's detection
  on both chips, telling an OPL3 from an OPL2, both timers counted to
  the sample, the masks, the IRQ reset, stopping, reloading, the ports
  and the second bank, WSE, a note sounding and dying away, the same
  samples however time and rendering are cut up, running ahead, and
  `reset()`. Not checked against a real chip.
- **Confidence:** published unless marked (see
  [DOCUMENTATION_STANDARD.md](../../DOCUMENTATION_STANDARD.md#sources-and-confidence)).

## Used by

- No engine yet: the DOS machine will
  ([expansion plan](../../expansion-plan.md#d-dos-games)).
