# The serial port's UART

## What it is

The 16550A UART of a PC's serial port, as a DOS game uses it for a
null-modem cable: in `src/emulation/pc/uart.cpp` (`pc::Uart`), eight
registers at its base port and an IRQ. [The DOS machine](../dos/machine.md#network)
puts COM1 at 3F8h with IRQ 4 and COM2 at 2F8h with IRQ 3, each on one
[network link](../net-links.md) to another copy. It's item D20 of the
[expansion plan](../../expansion-plan.md#d-dos-games).

## What Reluva supports

- **The registers** *(published)*: the receive and transmit buffers,
  the divisor latch with LCR's bit 7 (DLAB), IER, IIR and FCR, LCR, MCR,
  LSR, MSR and the scratch register.
- **The rate**: 115200 baud over the divisor, 9600 (a divisor of 12)
  at the start *(guessed)*, as a BIOS sets its own. One character, ten
  bits, goes each way every character time, on the board's scheduler:
  a program sees the rate it set.
- **The FIFOs** (FCR bit 0): 16 bytes each way, cleared by FCR's bits
  1 and 2, and the receive trigger at 1, 4, 8 or 14 bytes. Without them
  the buffers hold one byte each.
- **The interrupts**, in the datasheet's order, read from IIR: the
  line status (an overrun), received data (the trigger reached),
  the character timeout (bytes below the trigger and four character
  times without one), the transmitter empty (cleared by reading IIR
  or writing the buffer), and the modem status. With FIFOs on, IIR's
  bits 6 and 7 are set. The IRQ goes up only with MCR's OUT2 on, as a
  PC wires it.
- **The line status**: data ready, an overrun (in loopback, a byte sent
  with the receiver full), and the transmitter empty.
- **The modem status**: CTS, DSR and the carrier on while the far end
  is there, and each change since it was last read (bits 0 to 3).
- **Loopback** (MCR bit 4): what's sent comes back to the receiver, and
  the modem outputs read as the inputs (RTS as CTS, DTR as DSR, OUT1 as
  RI, OUT2 as the carrier). Nothing goes out.

## What it leaves out

- **The line's form**: the word length, parity and stop bits are kept
  in LCR but not used; a byte is always eight bits, and both ends agree.
  Parity and framing errors and breaks are never seen.
- **The modem lines going out**: DTR and RTS aren't carried
  ([network links](../net-links.md#what-it-leaves-out)); RI is never on
  but in loopback.
- **Flow control**: the receiver stops taking bytes from the link when
  its FIFO is full, which the far end doesn't see; a program that
  doesn't read in time loses none, but a real cable would.
- **The 8250 and 16450**: FCR is always there. A program that checks
  for a 16550 by IIR's top bits finds one.
- **DMA mode** (FCR bit 3) and the transmitter's own FIFO trigger.

## How it works

The UART is a `PortDevice` on the board's port bus, with its own event
on the scheduler every character time. Each tick sends one byte from
the transmit FIFO through `send` (or to its own receiver in loopback),
and takes one byte the link has into the receive FIFO, through
`receive` in runs of up to 256. The carrier is read each tick, for the
modem status's deltas. The IRQ is worked out again after every access
and every tick, and told to `onIrq`, which the machine wires to the
8259A.

## Sources and checks

- **The registers, FIFOs and interrupts**: National Semiconductor's
  *PC16550D Universal Asynchronous Receiver/Transmitter with FIFOs*
  datasheet.
- **The PC's ports, IRQs and OUT2**: IBM's *Technical Reference* for the
  PC AT's serial adapter; the BIOS data area's words at 400h and the
  equipment word's count from Ralf Brown's Interrupt List (memory
  table 0040h).
- **Confidence:** published unless marked *(guessed)* above. Not yet
  checked with a game: Quake's serial play runs its driver in real
  mode, which [DPMI](../dos/dpmi.md) doesn't run (D26).

`common.unit.uart` checks it as a program reaches it, on the port bus:

- **Registers**: the rate at the start, the divisor latch, LCR, the
  scratch register, IIR and LSR with nothing pending.
- **Loopback**: a byte back a character time later, none sent, the
  outputs read as the inputs.
- **Interrupts**: FIFOs on, the trigger at 8 reached and not before, the
  timeout for the ninth byte, the transmitter's interrupt cleared by IIR
  and by a write, bytes sent at the rate, and OUT2 off taking the IRQ
  down.
- **The modem status**: the far end there and gone, with its deltas and
  interrupt, read once.

`common.unit.dos_machine`'s "network" case finds COM1 at 400h and in
the equipment word, and reads its modem status.

## Used by

- [The DOS machine](../dos/machine.md#network): COM1 and COM2.
