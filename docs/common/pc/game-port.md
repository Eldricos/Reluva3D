# The game port

## What it is

IBM's game control adapter as a DOS game uses it, in
`src/emulation/pc/game_port.cpp` (`pc::GamePort`): one port, 201h, for
two joysticks of two axes and two buttons each, A and B. A program
writes to the port to start each axis's timer, then counts how long its
bit stays set: the longer, the further right or down the stick is. The
BIOS's interrupt 15h's 84h reads it the same way
([the BIOS](../dos/bios.md)). It's part of item D12 of the
[expansion plan](../../expansion-plan.md#d-dos-games), and
[the DOS machine](../dos/machine.md) has one when a game's *Joystick*
setting asks for it
([the machine's settings](../../engines/dos/README.md#the-machines-settings)).

## What Reluva supports

- **The port** at 201h alone: bits 0 to 3 the axes (A's X and Y, B's X
  and Y), bits 4 to 7 the buttons (A's two, B's two), each 0 while held.
- **The axes' timers**: a write starts all four; each bit falls after
  24.2 µs and 0.011 µs an ohm of its stick's 0 to 100 kΩ, so 24.2 µs at
  the left or top and 1124.2 µs at the right or bottom *(published)*.
  The time is the machine's, so a program's loop counts the same on
  every run at a fixed pace. A write while they run starts them again.
- **A stick not plugged in**: its axes' bits never fall after a write,
  as with no resistance there, which is how games find there's none;
  before the first write every axis reads 0.
- **Interrupt 15h's 84h**: DX 0, the buttons as the port's bits 4 to 7
  in AL; DX 1, the four axes in AX, BX, CX and DX, each 0 to 255 across
  its travel and 0 for a stick not plugged in *(guessed: a BIOS gives a
  count of its own loop, which no source puts a scale on)*. CF clear;
  with no game port, CF set and AH 86h.
- **The player's controller**: in [the `dos` engine](../../engines/dos/README.md),
  its left stick is A and its south and east buttons A's; with four
  buttons, its right stick is B and its west and north buttons B's.

## What it leaves out

- **Ports 200h to 207h's mirrors**: a real adapter answers at all eight,
  as it decodes only some of the address; programs use 201h.
- **A second controller as joystick B**, and wheels' and flight sticks'
  extra axes (CH's and ThrustMaster's own use of the port): one
  controller is the port's.
- **Calibration**: the game's own, if it has one, measures the stick's
  range; the host's stick reaches the port's whole range.
- **The timers' real spread**: each axis's time is the formula's
  exactly, with no capacitor's tolerance or drift.

## How it works

A write keeps the scheduler's cycle. A read compares the cycles since
with each axis's time, worked out from its place at the read, so a
stick moved while a program counts changes where its bit falls. The
`dos` engine's host sets the axes and buttons from the player's
controller each time the window's events are read.

## Sources and checks

- **The port's bits and the timer's formula**: IBM's *Technical
  Reference* for the PC's game control adapter.
- **Interrupt 15h's 84h**: Ralf Brown's Interrupt List.
- **Confidence:** published, but for 84h's scale *(guessed)*. Not
  checked with a game: Fable uses no joystick.

`common.unit.pc_devices`'s "game port" case runs a game's own loop as
x86 code (write 201h, count while bit 0 stays set), on the three
paths: 61 loops at the left, 1436 in the middle and 2811 at the right
at 10 million instructions a second, as the formula gives; B's axes
never falling with no stick; the buttons' bits; and 84h's readings.
`common.unit.dos_machine`'s "joystick" case: the port in the machine at
201h with A plugged in, 84h's axes and buttons, and no port and CF set
without a joystick.

## Used by

- [The DOS machine](../dos/machine.md): its game port, and the BIOS's
  84h.
- [The `dos` engine](../../engines/dos/README.md): the *Joystick*
  setting, and the player's controller.
