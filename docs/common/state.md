# Saved machines

## What it is

A whole emulated machine kept in a file and put back, so a game goes on
from where it was: `src/common/state.cpp` (`SavedState`), and each
part's `sync(SavedState &)` that lists what it holds. It's item D29 of
the [expansion plan](../expansion-plan.md#d-dos-games), on both
[the DOS machine](dos/machine.md) (`dos::Machine::save()` and
`restore()`) and [the real-mode machine](dos/real-machine.md)
(`dos::RealMachine`). The `dos` engine keeps one on quitting, for
Continue Game, when the player asks it to
([`dos_keep_machine`](../engines/dos/README.md#the-machines-settings)). `reluva-tool
dos-run` and `dos-real-run` keep one with `-save` and put it back with
`-restore`.

It isn't a game's own save. A game's saves are its files, which stay
where it wrote them; a kept machine is the PC it runs on, at an
instant between two of the processor's runs. This is the one exception
to [the rule against memory snapshots](../gameplay-integration.md#resume-support):
an engine whose whole machine is emulated may keep it, as its own
file, never in place of the game's saves.

## What Reluva supports

- **What's kept:** memory, the processor (its registers, segments,
  flags, the x87's and MMX's registers, the line and halt), and every
  device on the board: the PICs, the PIT, the keyboard controller, the
  CMOS, the DMA controllers, the VGA (its registers, planes, font and
  timing) or the Tandy's video and its sound chip, the speaker, the Sound
  Blaster, the OPL2 or OPL3, the UltraSound with its memory and voices,
  the MPU-401 and the game port. Then DOS's services: the open files,
  interrupt 21h's state, the BIOS's, the mouse driver's, MSCDEX's, the
  DPMI host's (descriptors, memory, vectors, exceptions and callbacks),
  XMS's and EMS's, the kernel's, and the programs waiting on a child
  program. The sound made and not yet taken goes with them.
- **Files open** are opened again by their DOS paths, through the
  machine's drives as they are now, at their positions: a kept machine
  never names a file of the host, so one can't open a file outside the
  game's drives.
- **Time** goes on from where it was kept: the scheduler's cycle, the
  pace's count of instructions, and the CMOS's clock, not the host's.
  At the wall clock's pace, the time away is left out.
- **MIDI:** a synthesizer's state isn't the machine's, so its channels'
  controllers, programs and pitch bends are kept, with the last 64
  exclusive messages, and sent again when the machine is put back.
  Notes held then are lost: they sound again at their next note on.
- **What's refused**, with the reason, by `whyNotSaved()`:
  - a machine not loaded, or whose program has ended;
  - one on the network (IPX or a serial link): the other side's half
    isn't the machine's to keep;
  - the 32-bit machine while a callback's procedure runs, between
    interrupt 31h's call to real mode and its return, as that return is
    the host's own code;
  - the 32-bit machine once its program has called Glide
    ([DOS Glide](dos/glide.md)): the pipeline's buffers and textures
    aren't kept.
- **What isn't put back:** a file of another machine, of another
  layout, cut short or changed by a byte; one made with other settings
  (the program, its arguments, the drives' letters, the memory, the
  cards and their ports, the joysticks, XMS, EMS, DPMI and the video).
  The drives' folders, the pace and the MIDI instruments may differ. A
  restore that fails leaves the machine unusable: make another.
- **A file's trust:** the MD5 finds a file damaged, not one made to
  harm. Lengths, the open files' handles, Nuked OPL3's places, the
  UltraSound's voice, the DAC's colour, EMS's pages and XMS's blocks are
  checked to fall inside what they index; other values are taken as a
  machine of Reluva's wrote them, so a kept machine is the player's own
  file, like their settings, not one to take from others.

## How it works

The same list writes and reads: a part's `sync` calls `s.io(x)` for
each thing it holds, and a saving state writes it while a loading one
reads it back in its place. Numbers are little-endian whatever the
host; doubles and floats go by their bits; lists by their length, then
each element. Each part starts with its name (`s.part("pit")`), so a
load that meets another part fails at once. A load that runs short
fails and gives 0 from then on, so a part reads on without checking,
and the caller asks `error()` at the end, which must also find nothing
left over.

Memory goes as runs of bytes and of zeros: 16 zeros or more are a
count, so a machine's mostly empty megabytes take little room. Fable's
32 MB machine, at its introduction, is 4.3 MB.

The file is the state sealed: Reluva's mark (`Reluva saved machine`),
the machine's kind (`dos machine` or `dos real-mode machine`), a
version, the contents' length and their MD5, then the contents. Any
byte changed or missing is refused before a part is read.

The scheduler's events are the host's closures, which can't be kept, so
each device keeps whether its event waits and its key (the cycle, and
the order it was scheduled in), and puts the same event back at the same
key when loaded. Two events at one cycle run in the order they did.
Other parts keep their own pointers the same way, as indexes: Nuked
OPL3's slots and channels by their places in its chip, its other
pointers by their offsets in it, each checked to fall inside it.

The processor's translated code isn't kept. On loading, the 32-bit
processor drops its blocks and the JIT's code, as for memory written
whole, and builds them again as it runs.

A run cut in two at a kept machine meets the same events as one never
cut, so it ends the same. `dos-run` and `dos-real-run` count their
steps in whole cycles for this: a run of 20 seconds and another of 20
end where a run of 40 passes the same instant.

## Sources and checks

- **Where it comes from:** Reluva's own design; nothing in it is any
  other program's.
- **Confidence:** confirmed for the runs below, which end as runs never
  cut do; the other kinds of card and video are kept by the same lists,
  not yet checked by a game.
- **How it was checked:** `common.unit.saved_state` checks each kind of
  value written and read back, a load cut short, memory's zeros, a file
  refused for each byte changed or cut, and events put back in their
  order. `common.unit.saved_machine` runs a program on each machine that
  reads a file in two parts with a wait between, keeps the machine in
  the wait and puts it back in a new one: it ends with the same memory,
  file, time and sound as one never kept, and the refusals are checked.
  With games:
  - Fable on the Sound Blaster 16, run 20 seconds, kept, put back and
    run 20 more: its screen and all 40 seconds of its sound, 7 MB, the
    same as a run of 40. The same on the UltraSound.
  - Companions of Xanth on the real-mode machine, with the Sound
    Blaster 16 and XMS, 10 seconds and 10 more: the machine at the end
    the same, byte for byte, as after a run of 20, its screen and sound
    too.
  - The `kept` step of Fable's [game-data test](../engines/dos/games/fable/TESTING.md):
    played to its introduction, quit with the machine kept, and
    continued, its title is the same as a run never quit shows at that
    instant of the machine's time.

## Used by

[The `dos` engine](../engines/dos/README.md), for Continue Game, and
`reluva-tool dos-run` and `dos-real-run`.
