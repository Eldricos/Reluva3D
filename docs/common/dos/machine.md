# The DOS machine

## What it is

A PC running one 32-bit DOS program, as DOS/4GW runs one, in
`src/emulation/dos/machine.cpp` (`dos::Machine`): the program's LE
image loaded, [the DPMI host](dpmi.md), [DOS](files.md),
[the BIOS](bios.md), [the board's devices](../pc/devices.md) and
[the VGA](../pc/vga.md), with two resident programs a game of the
1990s expects: MSCDEX (`dos::Mscdex`, `mscdex.cpp`) and a mouse driver
(`dos::Mouse`, `mouse.cpp`). Its drives are folders on this machine.
It's the first part of item D7 of the
[expansion plan](../../expansion-plan.md#d-dos-games); its first game
is Fable (Telstar, 1996).

`reluva-tool dos-run` runs a program on it without a window, for
looking into a game:

```bash
reluva-tool dos-run <folder> <program> [seconds] [picture.ppm] [-writes folder] [-cd folder] [-disc image.cue] [-every seconds]
```

The folder is drive C:, the program in it, at 50 million instructions
a second; `-cd` is drive D:, a CD, and `-disc` its image for MSCDEX's
sectors. It prints the calls the machine doesn't support and the
program's end, and saves the screen, or one picture every `-every`
seconds. With `RELUVA_DOS_TRACE=1` it prints every interrupt with its
registers, and the paths a program opens.

## What Reluva supports

- **The program**: an LE or LX program, bound to its extender or not,
  whose objects are loaded from 110000h, each on its own pages, and its
  fixups applied for there. The extender's stub and `DOS4GW.EXE` aren't
  run: the machine is the extender. Interrupt 21h's FF00h with DX 0078h,
  DOS/4G's check that it's there, gives AL FFh *(published)*.
- **Its start**: ES the PSP's selector, as DOS/4GW starts a program
  *(published)*; the PSP with `INT 20h` at its start, the top of memory
  (A000h) at 02h, the environment's selector at 2Ch and the command line
  at 80h, the disk transfer area there too; the environment's strings
  and then the program's whole path after a count of 1. EIP and ESP the
  LE's, IF set.
- **Memory**: 32 MB by default. DOS memory from 10900h, above the
  environment (10000h) and the PSP (10800h); linear memory from the end
  of the image to the VGA's linear memory, the last 2 MB.
- **Drives**: each a folder, its names matched without case. With a
  folder for what's written (`writes`), a file is copied there before
  it's first changed, and found there after; the game's own files stay
  as they were. A search lists both.
- **Time**: the board's; 2Ch's hundredths from the BIOS's ticks, so
  they move on 5 or 6 at each tick, as on a PC *(inferred)*; a program
  that waits for them to change goes on.
- **DOS's busy flag** (34h): a byte that's always 0, at FFF0h, as
  ES:EBX from protected mode (the host's flat data) and as ES:BX from
  real mode.
- **MSCDEX**, on interrupt 2Fh, its drives the machine's CDs, a disc
  image (a cue sheet or an .iso, its first data track) in each:

  | Function | What it does |
  |---|---|
  | 1500h | The CD drives: their count and the first |
  | 150Bh | Whether a drive is a CD: AX non-zero, BX ADADh |
  | 150Ch | The version, 2.21 |
  | 150Dh | The drives' numbers, a byte each, at ES:BX |
  | 1505h | A volume descriptor, sector 16 and on, into ES:BX: AX 1 for a primary one, FFh for the set's end; errors 15 (no such drive) and 21 (not ready) |
  | 1510h | A device request at ES:BX |

  Its device header is at F1000h, as 1510h's IOCTL 00h gives it. The
  requests it serves: IOCTL input (03h) codes 00h (the header), 01h
  (the head's place), 06h (the drive's status: a door that's unlocked,
  cooked and raw reading, and no disc when there's none), 07h (the
  sector's size, 2048), 08h (the volume's size), 09h (the media
  changed: no), 0Ah and 0Bh (one data track, no audio) and 0Fh;
  reading cooked sectors (80h, 82h), by HSG or Red Book address;
  0Ch, 83h-85h and 88h taken. A request it doesn't serve gives error 3,
  unknown command.
- **The mouse driver**, on interrupt 33h: reset (00h, 21h: AX FFFFh,
  two buttons), showing and hiding its cursor, counted as a driver
  counts them (01h, 02h), its place and buttons (03h), moving it (04h),
  presses and releases since last asked (05h, 06h), its range (07h,
  08h), the motion since last asked (0Bh), the mickeys' ratio (0Fh),
  the sensitivity (1Ah, 1Bh, 1Dh) and the version, 8.05 (24h). Its
  coordinates are 640 by 200, as a driver's are in the 320 by 200
  modes. `move` takes the host's pointer from 0 to 1 across the screen,
  and `setButtons` its buttons.

Not supported:

- **Programs other than LE and LX ones**, and running another
  program. A 16-bit real-mode program is phase 5's.
- **An LE object of 16-bit code**: loaded, but its segment is the
  host's flat 32-bit one.
- **MSCDEX's audio**: no Red Book tracks are played (D14); 1510h's
  writing, its other IOCTL codes, and the drive's raw sectors.
- **The mouse's event handler** (0Ch, 14h), its cursor's shape (09h,
  0Ah) taken but not drawn, and any cursor: a game that asks the
  driver to draw one sees none.
- **Sound**: the machine has none of the cards a game's sound driver
  looks for. Fable's driver, HMI's, looks at the card its `FABLE.CFG`
  names; with DeviceID 0 in its `[DIGITAL]` part the game runs without
  digital sound *(seen, not traced)*, which a copy in the folder for
  what's written gives it without changing the game's own.

## How it works

`Machine::load` reads the program from its drive and loads its
objects, then makes the DPMI host with DOS memory and linear memory
between them, attaches it and the board to the processor, puts the
BIOS on the port bus and the VGA in memory and on the bus, and starts
the host and MSCDEX, which writes its device header. Then the discs go
in their drives, the current folder is the program's, and the
program's PSP and environment are made.

Interrupts the program hasn't hooked go to the DPMI host, which asks
the machine first (`Dpmi::resident`), from protected mode and from
0300h's real-mode calls alike: MSCDEX's 2Fh, the mouse's 33h, DOS/4G's
check, 34h; then the machine's own `resident` hook for a host. The
`observe` hook sees every one before, for tracing.

`Machine::run` runs the board for a number of the clock's cycles, on
past the program's yields, until they're used or the program ends.

## Sources and checks

- **Where the facts come from:** Ralf Brown's Interrupt List: MSCDEX's
  functions, its device header, the request header's layout, the
  status word's bits and the error codes, the IOCTL control blocks;
  interrupt 33h's functions and their registers; 21h's 34h and 38h,
  the country information's 34 bytes; DOS/4G's FF00h check. Tenberry's
  DOS/4GW documentation for the PSP and environment given as
  selectors. The LE format as [the LE page](../le.md) has it. Fable's
  `FABLE.CFG` and what its sound driver does with DeviceID 0, from
  running the game.
- **Confidence:** published, but for the hundredths' pace
  *(inferred)* and Fable's sound setting *(seen, not traced)*.

`common.unit.dos_machine` checks it with programs built in the test:

- **A program**: an LE program loaded at 110000h, run as a program is,
  its PSP's selector in ES, the command line and the environment's
  strings and path where DOS puts them, a file read from the folder it
  starts in, one written kept apart from the drive's folder, 34h's
  address and byte, its exit code; a program not there and one that
  isn't LE refused.
- **Instructions**: `LAR` and `LSL` on the PSP's selector, and a null
  selector clearing ZF; `LFS`, `LGS` and `LES` from memory, with the
  Jit on and off; and off, without DOS, `LAR` an undefined
  instruction.
- **MSCDEX**: on a disc image made in the test, every function above,
  a drive that isn't a CD refused, IOCTL's codes, sector 16 read and a
  sector past the end refused.
- **The mouse**: reset, showing and hiding counted, its place, motion,
  presses and releases, its range, the version, an unsupported
  function named.
- **DOS's answers**: 2Ch's hundredths from the ticks, 4408h and 4409h
  for a hard disc, a CD and no drive, 38h's country.

Fable reaches its title screen headless with its CD, its menu drawn in
VESA's 640 by 480 mode.

## Used by

The `dos` engine, which shows the machine's screen in a window
(D7's second part), and `reluva-tool dos-run`.
