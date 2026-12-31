# The PC's devices

## What it is

The devices on an IBM AT's board that a DOS program reaches through its
I/O ports and interrupts, in `src/emulation/pc/`: the master clock and a
queue of its events (`clock.cpp`), the port bus (`port_bus.cpp`), the
two Intel 8259A interrupt controllers (`pic.cpp`), the Intel 8254 timer
with port 61h (`pit.cpp`), the 8042 keyboard controller and its keyboard
(`keyboard_controller.cpp`), the Motorola MC146818 clock and CMOS
memory (`cmos.cpp`), and the two Intel 8237A DMA controllers
(`dma.cpp`, on [the Sound Blaster's page](sound-blaster.md), the card
that uses them). `Board` (`board.cpp`) wires them as an AT's board
does, sets them up as its BIOS leaves them, and runs the
[32-bit processor](../x86/cpu.md#dos-programs) between their events.
They're item D4 of the [expansion plan](../../expansion-plan.md#d-dos-games),
for DOS programs on the 32-bit processor.

## What Reluva supports

- **The clock**: the machine's time in cycles of the PC's 14.31818 MHz
  crystal, which every device's time divides, and events at a cycle,
  run in the order they were scheduled when they share one. The
  processor's instructions make the time at a pace that's fixed (so many
  a second, the same on every run and every machine, for tests and
  recordings) or the host's wall clock, with or without a limit on the
  instructions a second, as a slower processor would run them.
- **The port bus**: any of the 64K ports given to a device; a word or a
  doubleword access taken as bytes at the port and the ones after it.
- **The 8259As**, master at 20h and slave at A0h on the master's IR2:
  their initialization words, edge and level triggering, the mask,
  priority and nesting, every end of interrupt and rotation command,
  automatic EOI, special mask mode, reading the request and in-service
  registers, polling, and the spurious IR7.
- **The 8254** at 40h-43h: its three counters in all six modes, in
  binary and BCD, each way of reading and writing a count, the latch
  command and read-back with the status; counter 0 on IRQ 0, counter 1
  the refresh that port 61h's bit 4 shows, counter 2's gate and output
  at port 61h's bits 0 and 5.
- **The 8042** at 60h and 64h: its status, the command byte with IRQ 1
  and translation, the commands a program sends (the self-tests, the
  keyboard interface off and on, reading and writing the output port
  with A20 and the processor's reset, a byte as if from the keyboard or
  the auxiliary device, the reset pulse), and the keyboard's own: reset,
  identify, echo, the LEDs, the typematic rate, the scan code set,
  scanning off and on, resend. Keys come as set 1 scancodes, a byte's
  time apart.
- **The MC146818** at 70h and 71h: the date and time in BCD or binary,
  12 or 24 hours, its century at 32h, the day of the week, SET, UIP,
  the periodic interrupt at every rate, the alarm with its "any" values,
  the update-ended interrupt, register C's flags and IRQ 8, and the
  memory, filled in as a setup program leaves an AT: one 1.44 MB drive,
  a coprocessor, 640 KiB of base memory, the extended memory, the
  checksum. Port 70h's bit 7 is kept as the NMI mask.
- **An OPL chip** ([the OPL chip](../audio/opl.md)) put on the bus at
  any base, its time moved on to the machine's at each access.
- **The 8237As** at 00h-0Fh and C0h-DEh, with their pages at 80h-8Fh
  ([the Sound Blaster and the DMA controllers](sound-blaster.md)).

Not supported:

- **The 8259A's special fully nested mode**, and its buffered and
  8080 modes, which change nothing a DOS program sees.
- **The auxiliary device** (a PS/2 mouse) behind the 8042: written to,
  it doesn't answer, as a port with nothing on it doesn't. The mouse
  comes from interrupt 33h (item D12).
- **Scan code sets 2 and 3** untranslated: the keyboard sends set 1
  whatever the command byte's translation bit or the scan code set says.
- **The waits** a real 8042 and 8254 need between a command and its
  data, and the 8259A's between its words: every write is taken at once.
- **Port 92h**'s fast A20, NMIs (the mask is kept, nothing raises one),
  and the parity and channel checks at port 61h's bits 2, 3, 6 and 7.
- **The speaker's sound**: counter 2's output and port 61h's bit 1, as
  [the speaker](speaker.md) plays them (`speakerHigh`).
- **The time base** in register A's bits 6-4: always 32.768 kHz.

## How it works

### The clock

`Scheduler` keeps the time (`now()`, in master cycles) and the events
waiting, keyed by their cycle and the order they were scheduled, so the
same writes in the same order run the same way. `advanceTo(cycle)` runs
every event due by then, each with the time at its own cycle; an event
may schedule another, which runs in the same advance if it's due.

`Pace` turns the processor's `executed()` into cycles. At a fixed pace
of R instructions a second, n instructions are n × 14318180 / R cycles,
the division's remainder carried to the next call, so a second's
instructions are a second's cycles however the slices fall. At the wall
clock the cycles are the host's steady clock's time since the last
call; a slice's length there is a guess, a 100 MHz processor's
*(guessed)*, as the time itself is the host's. With a limit
(`Board::Settings::speedLimit`) a slice is the limit's instructions
for its time, and a processor that runs them before the host's clock
has got there waits, as a halted one does, so it runs no more than the
limit a second. A sleep that runs over (macOS's often do, by
milliseconds), or a run the host takes longer over than its slice's
time, leaves that time's instructions owed, and the next slices run
them, a twentieth of a second's at most, so a stall doesn't come back
as a burst. What's owed when the run has reached its time is run
before it returns, as that time has passed *(from the code)*. On CI's
Macs a 1 MHz processor, run for a tenth of a second, ran its first two
slices' instructions (27,457 on Linux) to within twenty, every time and
under both processors, and none after: the machine's time was past the
run's end after the second, with what was owed for it left unrun
*(seen, not traced)*. `resume` (the board's
too) starts it again from now, for a host that stopped running the
machine a while (a window being moved, a dialog asking to quit): the
time away isn't the program's, so it doesn't run to catch it up.

### The port bus

`PortBus` is the processor's `Cpu::PortBus`. Each port has a device or
none; a port with none reads FFh and takes writes to nowhere, as an
empty ISA bus does. A 16- or 32-bit access is split into bytes, lowest
first, as the bus splits one for an 8-bit card: `OUT 3C4h, AX` is 3C4h
and 3C5h. Before each byte the board brings the machine's time up to
the processor's, and after each write it checks whether the write
brought an event nearer.

### The interrupt controllers

`Pic` is one 8259A, `PicPair` the AT's two. A request is set in IRR on
an input's rising edge, or while it's high in level mode, and taken
back if the input falls before the acknowledge. The INT output is high
while an unmasked request outranks everything in service; in special
mask mode, a level both in service and masked holds back only itself.
Priority runs from the IR after the lowest (IR7 at first), so a
rotation or "set priority" moves it.

An acknowledge (the processor's INTA, through `Cpu::Dos::acknowledge`)
takes the highest request: IRR's bit cleared (but in level mode), ISR's
set (but in automatic EOI, which may rotate instead), and the vector is
ICW2's top five bits with the IR. On the master's IR2 the slave
acknowledges in turn and gives its own vector. With nothing to take,
the vector is IR7's and nothing is set in service: the spurious
interrupt a handler at IR7 checks ISR for.

At the even port a write with bit 4 set is ICW1, which clears the mask,
the requests, the in-service bits and special mask mode and makes IR7
the lowest priority; then ICW2, ICW3 (unless single) and ICW4 (if ICW1
asked for it) at the odd port. Writes there after are OCW1, the mask.
At the even port, bit 3 set is OCW3 (the register to read, polling,
special mask mode) and clear is OCW2 (the EOIs and rotations, by bits
7-5). The odd port reads the mask; the even port IRR or ISR by OCW3, or
after a poll command the poll's answer, bit 7 and the IR, which is its
acknowledge.

Clearing the in-service bits at ICW1 isn't in the data sheet's list
*(inferred)*, nor is clearing the automatic EOI when no ICW4 comes.

### The timer and port 61h

`Pit` works each counter out from the time when it's read, not by
counting it down: from the count in use, the input clock at which it
was loaded (the one after its write, as the 8254 takes a count at its
next clock) and the clocks since, less those its gate was low. Its
input is the master clock / 12, 1.193182 MHz. Only counter 0's output
waits in the scheduler, as IRQ 0, at each change.

| Mode | OUT | A new count |
|---|---|---|
| 0, interrupt on terminal count | Low from the control word until the count runs out, then high; the first byte of a two-byte count stops it | At once |
| 1, retriggerable one-shot | Low from the gate's rising edge for the count | At the next trigger |
| 2, rate generator | Low for the clock before each reload | At the next reload |
| 3, square wave | High for half the count (an odd count's half a clock longer), low for the rest | At the next reload *(inferred)*: the data sheet says at the half's end |
| 4, software strobe | Low for one clock when the count runs out | At once |
| 5, hardware strobe | Low for one clock when the count runs out after the gate's rising edge | At the next trigger |

The gate (port 61h's bit 0, for counter 2; counters 0 and 1 have theirs
high) stops modes 0 and 4 while low, holds modes 2 and 3's output high
and starts them again from the count on its rising edge, and triggers
modes 1 and 5. In mode 3 the counting element goes down two a clock
from the count, an odd count's from one less *(inferred)*. A count of 1
in modes 2 and 3, which the data sheet calls illegal, is taken as 2
*(guessed)*. A count of 0 is 65536, or 10000 in BCD.

Port 61h reads back bits 0-3 as written, bit 4 toggling at each of
counter 1's periods and bit 5 counter 2's output. The BIOS leaves
counter 1 in mode 2 with a count of 18, so bit 4 toggles about every
15 µs, as a delay loop timing itself by it expects.

The board's setup leaves counter 0 in mode 3 with a count of 65536,
18.2 interrupts a second; its output was already high, so setting it
asks for no interrupt at the start.

### The keyboard controller

`KeyboardController` has one output buffer. The controller's own
answers (the self-tests, the command byte, the output port) go into it
at once; the keyboard's bytes (its answers and keys) wait for it to be
empty, and come a byte's time after the last was read, about 1 ms,
11 bits at the keyboard's 10 to 16.7 kHz *(guessed)*, as the 8042
holds the keyboard's clock while its buffer is full. IRQ 1 is high
while the buffer holds a keyboard byte and the command byte's bit 0 is
set; reading 60h empties the buffer and lowers it, so each byte is an
edge for the 8259A. With the interface off (ADh) the keyboard's bytes
wait; with its scanning off (F5h) keys are dropped.

| Status bit (64h) | |
|---|---|
| 0 | The output buffer full |
| 2 | The command byte's system flag |
| 3 | The last write was to 64h |
| 4 | The keyboard not inhibited: always |
| 5 | The byte is the auxiliary device's (D3h's) |

The command byte starts as an AT's BIOS leaves it, 45h: IRQ 1, the
system flag, translation. The output port starts with A20 on, as HIMEM
leaves it *(guessed)*; its bit 0 written low resets the processor,
which the board's owner sees (`onReset`), as it does F0h-FFh's pulses
of bit 0. The keyboard identifies itself as an MF2 (ABh, 41h when
translation is on, 83h when it's off), and gives its scan code set as
2 (41h translated).

### The CMOS clock

`Cmos` keeps the time as seconds since 1 January 1900 at a cycle of
the machine's, so it goes on with the machine's time, and reads the
registers from it in register B's format: BCD or binary, 12 hours (bit
7 for PM) or 24. The century at 32h is BCD whatever B says. Writing a
time register sets that field, the second going on where it was; with
SET the time is held, and starts again from what was written when SET
is cleared. SET clears UIE, as the data sheet says.

UIP is high from 244 µs before each second's update until it ends,
1984 µs into the second, as Motorola gives them for the 32.768 kHz time
base. The registers change at the second's start; a program that waits
for UIP to fall reads the new time.

Register C's flags are set at each update's end (UF, and AF if the
alarm matches: an alarm byte with its top two bits set matches any
value) and at each period of register A's rate (PF: 256 Hz and 128 Hz
for rates 1 and 2, 32768 >> (rate - 1) Hz for 3 to 15). IRQ 8 is high
while a flag is set whose interrupt is enabled in B; reading C gives
the flags (bit 7 if the interrupt was asked for) and clears them, which
lowers IRQ 8, as a handler must read C for the next. The periodic flag
waits in the scheduler only while its interrupt is on; off, it's worked
out when C is read.

The memory has the BIOS's settings: 10h one 1.44 MB drive A, 14h a
coprocessor and one drive, 15h-16h 640 KiB, 17h-18h and 30h-31h the
memory above 1 MiB in KiB (65535 at most), and the checksum of
10h-2Dh at 2Eh-2Fh. The rest of the 128 bytes is memory. A time
written out of range is kept as the nearest the clock counts.

### The board

`Board` owns the devices and the time. `attach(cpu, dos)` gives the
processor the bus as its ports and the 8259As' acknowledge, and the
interrupt line follows the master's INT output; `attach(cpu16)` does
the same for the 16-bit processor in real mode, for [the real-mode
machine](../dos/real-machine.md). It sets the devices up
by writing their ports as an AT's BIOS does: the master's vectors at
08h, the slave's at 70h, IRQs 0, 1 and 2 unmasked and the slave's all
masked, a DOS program unmasking what it uses *(guessed)*, counter 0 at
18.2 Hz, counter 1 the refresh.

`run(cycles, end)` runs the processor in slices, each to the next event
or the end (`Cpu::run`), then brings the time up and runs what's due,
so the devices' interrupts come at their cycles. A port access brings
the time up first, so a program reading the timer in a loop sees it
move. A write that brings an event nearer than the slice's end (a count
written for a sooner interrupt) ends the slice (`Cpu::endRun`). A
halted processor waits for the next event: at a fixed pace the time is
moved on to it, at the wall clock the host sleeps till it, or till an
event the run itself set sooner.

`placeOpl(chip, base, ports)` puts an OPL2's two ports or an OPL3's four
at `base`, or as many as `ports` says: two of an OPL3's give its first
bank, as a Sound Blaster's base+8 does. Each access moves the chip's
time on to the machine's first, so its timers run as the program's
waits do.

The DMA controllers are on the bus from the start, all channels
masked, their memory the processor's from `attach`.

## Sources and checks

- **The 8259A**: Intel's data sheet, *8259A Programmable Interrupt
  Controller* (its initialization and operation command words, priority
  modes, polling, cascading and the spurious interrupt).
- **The 8254**: Intel's data sheet, *8254 Programmable Interval Timer*
  (its control word, read-back, modes and gate).
- **The MC146818**: Motorola's data sheet (its registers, UIP's timing,
  the periodic rates, the alarm's "don't care" values).
- **The 8042, port 61h, the CMOS's layout and the BIOS's settings**:
  IBM's *Personal Computer AT Technical Reference* (the keyboard
  controller's commands and status, the system's port B, the CMOS
  memory map, the interrupt and timer assignments). The keyboard's
  commands and answers are as widely documented for the PC/AT and MF2
  keyboards; the 41h of a translated ID and scan code set is an
  inference from translation's table *(inferred)*.
- **Confidence:** published unless marked (the timer's, the keyboard
  controller's and the BIOS's settings marked *(guessed)* or
  *(inferred)* above, where the sources say nothing or are read past).

`common.unit.pc_devices` checks it as a program would see it:

- **The clock**: the scheduler's order, cancelling and same-cycle
  events; a fixed pace's second of instructions in uneven slices making
  exactly a second's cycles, and the instructions for a given number of
  cycles the fewest that reach them.
- **IRQ 0**: x86 code on the processor, halting in a loop with a
  handler that counts and sends the EOI, takes 18 interrupts in a second
  at the BIOS's setting and 1000 after setting counter 0 to mode 2 with
  a count of 1193; none while IRQ 0 is masked. The same on all three of
  the processor's paths (one at a time, the cache's loop, native code).
- **The timer read by a program**: counter 0 latched and read twice
  about 120 clocks apart; its status read back; counter 2 as a one-shot
  through port 61h, its output low then high; the refresh bit toggling
  about every 18 clocks.
- **A nearer event**: a busy loop interrupted about 11 clocks after the
  program sets counter 0 to a short one-shot, not at the slice's end.
- **The 8259As** by their ports: nesting, both EOIs, the mask,
  edge and level triggering, the spurious IR7, the slave's vector and
  both in-service bits, set priority and rotation, polling, automatic
  EOI.
- **The keyboard**: six bytes of two keys to a program's IRQ 1 handler,
  three in three bytes' time; the self-tests, the command byte, identify,
  echo, reset, an unknown command's resend, the scan code set, the LEDs,
  scanning off and on, the interface off and on, D2h, A20 off and on and
  the reset by the output port and by FEh.
- **The CMOS clock**: its registers at the start; three seconds on;
  binary and 12 hours; SET; the end of 1999 to 1 January 2000 with its
  day of the week; UIP high a few times in 2200 reads over 1.1 seconds;
  512 periodic interrupts in half a second to a program's IRQ 8 handler;
  the alarm; the memory sizes and checksum.
- **The OPL chip**: an AdLib's detection run as x86 code on the
  processor, both timers reset then timer 1 run past its 80 µs.
- **The wall clock**: a halted processor's 50 ms taking at least 40 ms
  of the host's.
- **The speed limit**: a busy loop held to a million instructions a
  second running no more than a tenth of a second's in 100 ms of the
  machine's time, and taking at least 80 ms of the host's, on the three
  paths.

Fable runs on the board through [the DOS machine](../dos/machine.md).

## Used by

- [The VGA](vga.md): the board's clock for its retrace, and its ports
  on the board's bus, where the machine puts it.
- [The game port](game-port.md): the board's clock for its axes' timers.
- [The MPU-401](mpu401.md): the board's clock for its messages' time.
- [The Sound Blaster](sound-blaster.md): the board's clock for its
  samples' time, its DMA channels, and its IRQ on the 8259As.
- [The DOS machine](../dos/machine.md), its board, and through it
  [the `dos` engine](../../engines/dos/README.md), which resumes the
  clock after the window stops polling a while.
