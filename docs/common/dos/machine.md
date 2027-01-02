# The DOS machine

## What it is

A PC running one 32-bit DOS program, as DOS/4GW runs one, in
`src/emulation/dos/machine.cpp` (`dos::Machine`): the program's LE
image loaded, [the DPMI host](dpmi.md), [DOS](files.md),
[the BIOS](bios.md), [the board's devices](../pc/devices.md),
[the VGA](../pc/vga.md) and, when it's given one,
[a Sound Blaster](../pc/sound-blaster.md) with its FM chip and
[an MPU-401](../pc/mpu401.md), [a Gravis UltraSound](../pc/ultrasound.md),
[a game port](../pc/game-port.md) with
its joysticks, and two
resident programs a game of the
1990s expects: MSCDEX (`dos::Mscdex`, `mscdex.cpp`) and a mouse driver
(`dos::Mouse`, `mouse.cpp`). Its drives are folders on this machine.
It's item D7 of the
[expansion plan](../../expansion-plan.md#d-dos-games), with
[the `dos` engine](../../engines/dos/README.md), which shows it in a
window; its first game is Fable (Telstar, 1996).

`reluva-tool dos-run` runs a program on it without a window, for
looking into a game:

```bash
reluva-tool dos-run <folder> <program> [seconds] [picture.ppm] [-writes folder] [-cd folder] [-disc image.cue] [-label volume] [-every seconds] [-memory file] [-sb 16|pro2|pro|2] [-mpu base] [-gus] [-patches folder] [-wav file] [-args text] [-glide voodoo1|voodoo2|...] [-keys seconds:scan,...] [-env NAME=value] [-clicks seconds:x:y[:r|m],...] [-save file] [-restore file] [-ipx] [-serial listen:port | host:port] [-serial2 ...] [-netaddr a.b.c.d] [-broadcast a.b.c.d,...]
```

The folder is drive C:, the program in it, at 50 million instructions
a second; `-cd` is drive D:, a CD, and `-disc` its image for MSCDEX's
sectors, or `-label` the volume's label for a CD that's a folder. It
prints the calls the machine doesn't support and the program's end,
and saves the screen, or one picture every `-every` seconds, and with
`-args` gives the program its command tail; with
`-memory` the machine's memory at the end, whole, to read the
program's code. `-sb` gives the machine a Sound Blaster of that model,
at 220h, IRQ 5, DMA 1 and 5, and `-mpu` an MPU-401 at that base, in
hex (330); `-gus` an UltraSound at 240h, IRQ 11, DMA 3, and `-patches`
the player's own patches, a folder with Gravis's `MIDI` folder in it,
as drive U:. The tool then says how much of the sound
wasn't silent, and `-wav` keeps the sound, whole. With `RELUVA_DOS_TRACE=1` it prints every interrupt
with its registers, and the paths a program opens. `-ipx`, `-serial`
and the rest put the machine on the network ([network](#network)).
`-glide` gives it a Voodoo, by `boardByName`'s names, for a game that
imports Glide ([DOS Glide](#dos-glide)), and the tool then lists each
Glide procedure called, with its count. `-keys` presses keys at given
times, each held a tenth of a second: `8:1c,12:e048` is Enter at 8
seconds and the up arrow at 12, by their set 1 make codes in hex.
`-clicks` puts the mouse's pointer at a place in the picture (its
pixels, the picture's size the driver's screen, as the engine sets it)
and clicks there a tenth of a second later, holding the button a tenth:
`50:200:205` is the left button at 50 seconds, and `:r` or `:m` after
the place the right or middle. With clicks, the run goes a tenth of a
second at a time, `-every`'s pictures still taken at their times.
`-env` adds a string to the program's environment, after `PATH` and
`COMSPEC`, for what a game's launcher would have set; it can be given
more than once.
`-save` keeps the machine at the end in a file, and `-restore` puts one
back at the start, made with the same options
([saved machines](../state.md)); the runs are counted in whole cycles,
so one cut in two ends as an unbroken one.

## What Reluva supports

- **The program**: an LE or LX program, bound to its extender or not,
  whose objects are loaded from 110000h, each on its own pages, and its
  fixups applied for there. The extender's stub and `DOS4GW.EXE` aren't
  run: the machine is the extender. Interrupt 21h's FF00h with DX 0078h,
  DOS/4G's check that it's there, gives AL FFh *(published)*, and, with
  the Voodoo, GS the selector of DOS/16M's kernel, for its module loader
  ([DOS Glide](glide.md#the-module-loader)). A 16-bit object gets a
  segment of its own, from its first byte; the 32-bit ones share the
  flat code's and data's.
- **DJGPP's programs**: a COFF image loaded and started as its go32
  stub would ([DJGPP programs](djgpp.md)).
- **Phar Lap's programs**: a flat P3 image loaded as TNT would, and
  TNT's system calls answered ([Phar Lap programs](pharlap.md)).
- **DOS's list of lists** (52h): its system file table made up of the
  files open when it's asked, each handle's entry (its size, position,
  time and date, name), handles 0 to 4 the devices, and the PSP's job
  file table leading to them, as DOS 4.0 to 6 has them *(published)*;
  at E000h, ES:BX from real mode and ES:EBX (the host's flat data) from
  protected mode. Nothing else in the list is filled in.
- **Child programs and crash reports**: EXEC's child run while its
  parent waits, and a report of where a program was when an exception
  ended it ([child programs](programs.md)).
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
- **The console on the screen**: what a program writes to DOS's
  console (handles 1 and 2, 02h, 06h, 09h) goes to the BIOS's teletype,
  so it shows on a text screen, as well as to `output`
  ([text mode](../pc/text-mode.md)).
- **Time**: the board's; 2Ch's hundredths from the BIOS's ticks, so
  they move on 5 or 6 at each tick, as on a PC *(inferred)*; a program
  that waits for them to change goes on.
- **DOS's busy flag** (34h): a byte that's always 0, at FFF0h, as
  ES:EBX from protected mode (the host's flat data) and as ES:BX from
  real mode.
- **MSCDEX**, on interrupt 2Fh, its drives the machine's CDs, a disc
  image (a cue sheet or an .iso, its first data track) in each, or, for
  a CD that's a folder with a label (`Settings::labels`), a volume made
  up (`Mscdex::insertVolume`): a primary volume descriptor at sector 16
  (`CD001`, the label at byte 40, the volume's size at 80 both ways,
  the set of one, 2048-byte blocks, version 1) and the set's end at 17,
  as ECMA-119 has them *(published)*, its size the folder's files in
  sectors and 32 more, its other sectors zeros. A game that checks its
  disc's label, as Fable does, finds it:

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
  changed: no), 04h, 0Ah, 0Bh, 0Ch and 0Fh (the channels, the tracks,
  the Q channel and the audio's status); reading cooked sectors (80h,
  82h), by HSG or Red Book address; IOCTL output (0Ch) and playing,
  stopping and resuming the audio (84h, 85h, 88h), on
  [CD audio's page](cd-audio.md); 83h taken. A request it doesn't serve
  gives error 3, unknown command.
- **The mouse driver**, on interrupt 33h: reset (00h, 21h: AX FFFFh,
  two buttons), showing and hiding its cursor, counted as a driver
  counts them (01h, 02h), its place and buttons (03h), moving it (04h),
  presses and releases since last asked (05h, 06h), its range (07h,
  08h), the motion since last asked (0Bh), the mickeys' ratio (0Fh),
  the cursor's hot spot (09h), an area it's hidden in (10h), the
  double-speed threshold (13h), swapping the event handler (14h), its
  state's size, saved and restored to a program's buffer (15h, 16h,
  17h), the sensitivity (1Ah, 1Bh), the interrupt rate (1Ch), the page
  (1Dh, 1Eh), the language, English (22h, 23h), the version, 8.05
  (24h), the largest place (26h), the cursor's counter and hot spot
  with a PS/2 mouse (2Ah) and the range (31h). Its
  coordinates are 640 by 200, as a driver's are in the 320 by 200
  modes. `move` takes the host's pointer from 0 to 1 across the screen,
  and `setButtons` its buttons.
- **The mouse's event handler** (0Ch), set from protected mode at
  ES:EDX for the conditions in CX's mask, as DOS/4GW's interrupt 33h
  takes it *(published)*: called when the mouse moves or a button goes
  down or up, with AX the conditions since it was last called, BX the
  buttons, CX and DX the place, SI and DI the motion in mickeys since
  the reset, as a driver calls it *(published)*; it returns with
  `RETF`. A mask of 0 takes it away, as a reset does. One set from real
  mode through DPMI's 0300h is called through its [real-mode
  callback](dpmi.md#callbacks), with the same registers in real mode's;
  one that isn't a callback is told (`onRealCode`) and not called.
- **The host's pointer**: a real mouse moves the driver's place by
  mickeys within the program's range; the host's pointer is a place, so
  `move` puts the driver's where the program's own pointer would be
  under it. On the screen, in its units: a pixel, or a part of one where
  the range across is a few screens wide, as Fable's play is 0 to 2559
  on a screen 640 wide, its own pointer a quarter of the driver's
  *(from the code)*. Down or across, a range bigger than the screen at
  that scale is taken as a dial, not a place, and spread across the
  whole screen: Fable's title menu's 0 to 1023 down, which picks the
  menu's line by the pointer's height *(from the code)*. So is a range
  smaller than the screen, which the program scales itself: Links LS
  keeps the driver's 640 by 200 on its 800 by 600 screen, and a click at
  "Play Golf" in the picture opens its menu *(seen, not traced)*. A game
  that moves its own pointer by the motion counts (0Bh), as Under a
  Killing Moon's demo does, gets the counts of those places' steps,
  which put its pointer near the host's but not on it.

Not supported:

- **Programs other than LE, LX, DJGPP's COFF and Phar Lap's flat P3
  ones**, as the first program; and other than LE and LX ones as a
  child. A 16-bit real-mode
  program is phase 5's.
- **An LE object of 16-bit code**: loaded, but its segment is the
  host's flat 32-bit one.
- **MSCDEX**: 1510h's writing, its other IOCTL codes, and the drive's
  raw sectors. A CD drive given only its disc's image has the image's
  files ([disc-drive.md](../disc-drive.md)). Its audio's gaps
  are on [CD audio's page](cd-audio.md).
- **The mouse's cursor**: its shape (09h, 0Ah) taken but not drawn,
  and any cursor: a game that asks the driver to draw one sees none.
  Nor its alternate handlers (18h, 19h), disabling and enabling the
  driver (1Fh, 20h), its video modes (28h, 29h), its strings (4Dh,
  6Dh) and its other functions, each reported (`onUnsupported`). 16h's buffer holds
  Reluva's own state, which only its 17h reads.
- **Network play in the `dos` engine**: the machine's network is only
  `reluva-tool dos-run`'s so far; the engine has no setting for it. Nor
  is there a modem, or real-mode network drivers.
- **Sound cards but the Sound Blaster, the MPU-401 and the
  UltraSound**: no Pro Audio Spectrum, no Roland Sound Canvas's own
  sounds. A machine without a card is
  silent, its ports empty; a game whose driver finds no card runs
  without sound, if it can.

## How it works

`Machine::Settings` is the machine: its memory (32 MiB, the VGA's 2 MiB
at its top among it), the processor's pace (fixed, or the wall clock's
with `speedLimit` at most), the drives, the program, the environment,
the sound card, MPU-401 and MIDI instruments, and the joysticks, for
which the game port is put at 201h and given to the BIOS. The `dos` engine
fills them from a game's settings
([the machine's settings](../../engines/dos/README.md#the-machines-settings)).

`Machine::load` reads the program from its drive and loads its
objects, then makes the DPMI host with DOS memory and linear memory
between them, attaches it and the board to the processor, puts the
BIOS on the port bus and the VGA in memory and on the bus, and starts
the host and MSCDEX, which writes its device header. Then the discs go
in their drives, the current folder is the program's, and the
program's PSP and environment are made.

### DOS Glide

With `Settings::glide`, `load` makes a Glide 2 library before the
program is placed, so its imports from `GLIDE2X` are filled in from it,
by name, and DOS/16M's module loader is put in place for a game that
loads it itself ([DOS Glide](glide.md)). Glide's memory is the 8 MB below the
VGA's, out of DPMI's. `frame()` is what the monitor shows: the Voodoo's
front buffer while its window is open, the VGA's otherwise. The host and
`dos-run` take their pictures from it.

### Sound

With `Settings::soundBlaster`, `load` puts the card on the bus and its
IRQ on the 8259As. Its FM chip, an OPL3 (an OPL2 on the 2.0), goes at
three places:
- the card's base, four ports, for the Pro's and the 16's two banks;
- the base's 8h and 9h, the first bank;
- 388h, the AdLib's.

With `Settings::ultrasound`, the UltraSound goes at its base and its
IRQ on the 8259As, and the environment gets `ULTRASND`, and
`ULTRADIR` with `Settings::ultradir`, unless the game's strings have
them ([the UltraSound](../pc/ultrasound.md)).

With `Settings::mpu401`, the MPU-401 goes at its base, and its MIDI is
played on `Settings::midiInstruments`, or Reluva's own General MIDI set
([the MPU-401](../pc/mpu401.md#how-it-works)).

The environment gets `BLASTER`, as Creative's setup puts it in
`AUTOEXEC.BAT`, unless the game's own strings have one already; with
both an SB16 and an MPU-401, it names the MPU-401's port too.

After each `run`, the machine makes the card's output up to its time
and mixes in the FM chip's, at the mixer's FM level, the UltraSound's, and the MIDI the
synthesizer plays, as stereo frames at 44.1 kHz. `takeSound` gives what's made since the last call. What
isn't taken is kept, up to 4 seconds of it, the oldest dropped. The FM
chip makes its sound as its ports are used, and runs ahead to make what
the card's output asks for.

Interrupts the program hasn't hooked go to the DPMI host, which asks
the machine first (`Dpmi::resident`), from protected mode and from
0300h's real-mode calls alike: MSCDEX's 2Fh, the mouse's 33h, DOS/4G's
check, 34h; then the machine's own `resident` hook for a host. The
`observe` hook sees every one before, for tracing.

`Machine::run` runs the board for a number of the clock's cycles, on
past the program's yields, until they're used or the program ends.
Before each slice it gives the mouse's event, if there is one, to the
program's handler, as a driver's interrupt calls it between two of the
program's instructions: through the DPMI host's `call`, on the host's
stack with IF clear, the program's registers and flags put back when
the handler returns ([the DPMI host](dpmi.md#calling-the-program)). An
event that can't be given yet (a call not back, IF clear, the processor
halted, an interrupt on the host's stack) is kept, with what comes
after, for the next slice.

## Sources and checks

- **Where the facts come from:** Ralf Brown's Interrupt List: MSCDEX's
  functions, its device header, the request header's layout, the
  status word's bits and the error codes, the IOCTL control blocks;
  interrupt 33h's functions and their registers; 21h's 34h and 38h,
  the country information's 34 bytes; DOS/4G's FF00h check. Tenberry's
  DOS/4GW documentation for the PSP and environment given as
  selectors, and its interrupt 33h's 0Ch taking ES:EDX. ECMA-119 for
  the volume descriptors. The LE format as [the LE page](../le.md) has
  it. Fable's `FABLE.CFG`, and the ID of HMI's SB16 driver read from the
  game's `HMIDRV.386`; its mouse handler, at 11619Dh, keeping CX
  and DX divided by 4 as its pointer, and its ranges, set at 116514h
  from its screen's (0 to 640 across, 40 to 440 down, times 4) or 128
  by 256 for its title menu, read from its code
  ([how it was worked out](../../engines/dos/games/fable/REVERSE_ENGINEERING.md)).
  `BLASTER`'s form, as [the Sound Blaster's page](../pc/sound-blaster.md#sources-and-checks)
  has it; the MPU-401's, as [its page](../pc/mpu401.md#sources-and-checks)
  does.
- **Confidence:** published, but for the hundredths' pace
  *(inferred)*, Fable's driver ID *(from the code)* and the
  host's pointer as a place, which is Reluva's choice, from Fable's
  code *(from the code)*.

`common.unit.dos_machine` checks it with programs built in the test
(child programs and crash reports on [their page](programs.md)):

- **A program**: an LE program loaded at 110000h, run as a program is,
  its PSP's selector in ES, the command line and the environment's
  strings and path where DOS puts them, a file read from the folder it
  starts in, one written kept apart from the drive's folder, 34h's
  address and byte, its exit code; a program not there and one that
  isn't LE refused.
- **Instructions**: `LAR` and `LSL` on the PSP's selector, and a null
  selector clearing ZF; `LFS`, `LGS` and `LES` from memory; `JCXZ` and
  `LOOP` counting CX with the address-size prefix; with the Jit on and
  off; and off, without DOS, `LAR` an undefined instruction.
- **MSCDEX**: on a disc image made in the test, every function above,
  a drive that isn't a CD refused, IOCTL's codes, sector 16 read and a
  sector past the end refused; a volume made up for a label, its
  descriptor's label, size and block size, and the set's end. Its audio:
  on [CD audio's page](cd-audio.md).
- **The mouse**: reset, showing and hiding counted, its place, motion,
  presses and releases, its range, the version, an unsupported
  function named; the host's pointer on Fable's two ranges and on the
  driver's own range at 800 by 600, as Links LS's; the event
  handler told once of what its mask asks, an event kept, none from
  real mode.
- **The mouse's other functions**: 14h's swap giving back the handler
  and its ES, 16h's state saved to a program's buffer and 17h's
  restore, 1Ah and 1Bh, 13h, 1Dh and 1Eh, 23h, 26h, 31h, 2Ah, and 10h,
  1Ch and 22h taken.
- **A joystick**: the game port at 201h with A plugged in, 84h's axes
  and buttons; no port without one, 84h saying so.
- **The mouse's handler**: a program's, set with 0Ch, called by the
  machine with the move and the press in its registers, the program
  going on where it was with its registers back, with the Jit on and
  off.
- **A Sound Blaster**: the card at 22Ch and its FM chip at 220h, 228h
  and 388h; a program's 10h level in the sound taken, taken once;
  `BLASTER` after the game's strings, or the game's own kept; no card,
  no ports.
- **An UltraSound**: the card at 240h's ports and 340h's, and no
  Sound Blaster; 2XAh giving back 2X8h; a looping voice a program sets,
  left of centre, in the sound; `ULTRASND` and `ULTRADIR` after the
  game's strings.
- **An MPU-401**: a program's reset acknowledged as it polls the
  status, UART mode, a note played that sounds and ends, the same sound
  on two runs; `BLASTER`'s P330 with an SB16.
- **DOS's answers**: 2Ch's hundredths from the ticks, 4408h and 4409h
  for a hard disc, a CD and no drive, 38h's country.

Fable plays headless with its CD and an SB16: its title menu and its
first scene in VESA's 640 by 480 mode, its pointer under the host's,
its music and speech
([Fable's tests](../../engines/dos/games/fable/TESTING.md)).

Other DOS/4GW games seen headless *(seen, not traced)*:

- Terra Nova's demo (Looking Glass, 1996): its `SETUP.EXE` driven by
  `-keys` saves `TN.CFG`, and `_TNDEMO.EXE` shows its title menu at 640
  by 480 and, after Enter, its briefing. Setup takes the first key it's
  given for something of its own, so a second Down moves its menu.
- Links LS 1997's download version: `LINKSLS.EXE` run as its launcher
  `LS.EXE` would run it, with `-env DOS4GVM=@LS.VMC -args MOAB`, shows its
  menu at 800 by 600 in 16-bit colour, and P its Practice. Without
  `MOAB` it asks for `LS` to be run; without `DOS4GVM` it stops.

### Network

The network is there only when the settings ask for it, with
`Settings::sockets` the machine's (`net::systemSockets()`):

- **`ipx`**: [IPX](ipx.md), found by 2Fh's 7A00h and called at its
  entry point through DPMI's 0301h, or interrupt 7Ah through 0300h.
- **`serial[0]` and `serial[1]`**: COM1 and COM2, [16550 UARTs](../pc/uart.md)
  at 3F8h (IRQ 4) and 2F8h (IRQ 3), each on a null-modem cable to
  another copy over TCP: `listen:<port>` on one, `<host>:<port>` on the
  other ([network links](../net-links.md)). Their bases are in the
  BIOS's data area at 400h and 402h, and their count in the equipment
  word's bits 9 to 11 *(published)*.
- **`netAddress`**: this machine's IPv4 address, for IPX's node and the
  sockets' own address; `broadcastTo` the machines a broadcast goes to
  instead of the local network. Two copies on one machine take
  127.0.0.2 and 127.0.0.3, each the other's to broadcast to.

`common.unit.dos_machine`'s "network" case has a program find COM1's
base, the equipment word's count, the modem status with no cable at
the far end, and IPX; and, with the settings leaving them out, none of
them.

## Used by

[The `dos` engine](../../engines/dos/README.md), which shows the
machine's screen in a window, and `reluva-tool dos-run`.
