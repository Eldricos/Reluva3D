# The BIOS

## What it is

The PC's BIOS as a DOS program sees it, in `src/emulation/dos/bios.cpp`
(`dos::Bios`): the BIOS data area at 400h, the services a program calls
by interrupt, and the handlers of the hardware's interrupts. It reaches
the devices through their ports, as a BIOS does, so it works with
[the PC's devices](../pc/devices.md) on the board, or with none. It
serves [the DPMI host](dpmi.md) both from protected mode and, through
DPMI's 0300h, as from real mode. It's part of item D5 of the
[expansion plan](../../expansion-plan.md#d-dos-games).

## What Reluva supports

- **The BIOS data area**, filled as a BIOS leaves it: the equipment
  word (a floppy drive, a coprocessor, an 80-column colour display),
  640K of base memory, the keyboard's buffer and shift flags, video
  mode 3 with its columns, page size, cursors, cursor shape and CRT
  port, 25 rows of 16-line characters, and the timer's ticks since
  midnight from the machine's start time.
- **Video** (interrupt 10h): setting a mode (00h, told to the machine
  by `onSetMode`, with the data area's fields for it and a text mode's
  screen cleared), the cursor's shape and place (01h-03h), the page
  (05h), scrolling a window up and down (06h, 07h), the character and
  attribute at the cursor (08h), writing characters (09h, 0Ah) and the
  teletype (0Eh) in text modes' memory, the mode (0Fh), the DAC's
  colours one at a time and in blocks by its ports 3C7h-3C9h (10h's
  10h, 12h, 15h, 17h), the attribute controller's palette, its
  overscan and the blink, set and read (10h's 00h-03h, 07h-09h), CGA's
  palettes in modes 4-6 (0Bh) *(published)*, the fonts (11h, below), the EGA's information (12h's 10h) and the
  display combination (1Ah: a VGA with a colour display). With
  [the VGA](../pc/vga.md) attached (`attachVga`), setting a mode sets
  the card's, and VBE 2.0's functions (4Fh) are the card's, as that
  page lists them.
- **The PCjr's and Tandy's video** (`attachTandy`, [its
  page](../pc/tandy-video.md)), in place of the VGA: its modes,
  8 and 9 and 0Ah among them; 05h's 80h-83h, the page register read and
  set; 0Bh and 10h's 00h-02h, its palette and border; 12h and 1Ah
  leaving the registers as they were, as on a card without them; and
  text in the page the processor sees *(published)*.
- **Text mode with the VGA** ([text mode](../pc/text-mode.md)): the
  cursor's shape (01h) and place (02h, 05h, 0Eh, and after DOS's
  console) in the CRTC's 0Ah, 0Bh, 0Eh and 0Fh, and the page's start in
  0Ch and 0Dh. A shape in a CGA's 8 lines that reaches line 4 or past is
  moved to the 16-line cell's bottom, as a VGA BIOS's emulation does:
  06h-07h gives 0Dh-0Eh *(guessed)*. The start
  leaves the screen blank, grey on black.
- **The fonts** (11h): the CP437 fonts in the ROM at F000:A000h (8 by
  16), F000:B000h (8 by 14) and F000:C000h (8 by 8, its second half at
  C400h), and where they are, with the cell's height in CX and the rows
  less one in DL (30h: BH 2, 3, 4 and 6; 0 and 1 the 8 by 8 halves; 5
  and 7, the 9-dot alternates, an empty list); a program's characters
  from ES:BP (00h, 10h: CX of them from DX, BH bytes each) and the ROM's
  (01h, 02h, 04h and 11h, 12h, 14h) loaded in the card's first block;
  with 10h-14h the rows the font makes of 400 lines, the cell, the page
  size and the cursor set too, so 8 by 8 gives 50 rows. 03h (the blocks
  shown) is taken.
- **DOS's console** (`write`): what DOS writes to the console, by the
  teletype at the cursor, tabs to the next eighth column, as its console
  driver does.
- **Equipment and memory** (11h, 12h).
- **System services** (15h): extended memory in KiB (88h), copying to
  and from it by a descriptor table (87h, on the real-mode machine;
  `common.unit.xms` checks it), waiting
  (86h), the keyboard's intercept (4Fh), the joysticks (84h, from
  [the game port](../pc/game-port.md), when the machine has one; CF and
  AH 86h without), device busy and done (90h, 91h), and A20
  (2400h-2403h): always on.
- **The keyboard** (16h): reading a key, waiting for one with
  interrupts on (00h, 10h), looking at the next (01h, 11h), the shift
  flags (02h, 12h), the typematic rate (03h), putting a key in the
  buffer (05h).
- **The clock** (1Ah): the ticks and the midnight flag (00h, 01h), and
  the CMOS clock's time and date, read and set, in BCD (02h-05h).
- **The mouse's reset** (33h's 0000h): no driver.
- **The hardware's interrupts**: IRQ 0 counting the day's ticks, to
  1800B0h and the midnight flag; IRQ 1 taking a set 1 scancode from
  port 60h into the buffer; IRQ 8 reading the CMOS's register C; each
  sending the 8259As their end of interrupt, the slave's too for IRQs
  8-15.
- **Keys**: a US keyboard's, with Shift, Ctrl, Alt, Caps Lock, Num Lock,
  Scroll Lock and Insert in the shift flags; letters, digits and
  punctuation shifted and with Caps Lock; Ctrl's control codes; Alt's
  zero ASCII codes; the keypad's digits with Num Lock; the gray keys
  after E0h with an ASCII code of E0h for 10h's callers and 00h for
  00h's; F11 and F12 as 85h and 86h.

Not supported:

- **Graphics modes' text**: 09h, 0Ah and 0Eh in a graphics mode write
  nothing to the screen; the machine's display shows the mode.
- **VESA's BIOS** (4Fh) with no VGA attached: there's none, so AL
  isn't 4Fh.
- The graphics modes' fonts (11h's 20h-24h), a font block
  other than the first, and the rest of video's functions are reported
  (`onUnsupported`) and change nothing.
- **Disks** (13h), serial ports (14h), printers (17h), and 15h's memory
  maps (C0h, E801h, E820h), which give CF and AH 86h, "not supported",
  as a BIOS without them does.
- **Ctrl+Alt+Del, Pause, Print Screen, Sys Req**, and the alarm's
  interrupt 4Ah from IRQ 8.
- **Real time in 15h's 86h**: it returns at once; a program's wait is
  the machine's time, which runs as the program does.
- **Other keyboard layouts**.

## How it works

Every service reads and writes the data area in the processor's memory
and the devices through the board's ports, so what a program sees by
reading 40h:6Ch or port 60h itself agrees with what the BIOS says.

The keyboard's buffer is the usual 16 words at 41Eh, its head and tail
at 41Ah and 41Ch, its start and end at 480h and 482h; a key when it's
full is lost. A key's word is its scancode high and ASCII code low.
16h's 00h with an empty buffer turns IF on and runs the `INT 16h` again
(EIP back two bytes), so interrupts come between, and the keyboard's
fills it; from real mode (DPMI's 0300h), where it can't wait, it gives
0. On [the real-mode machine](real-machine.md) it waits in the ROM's
`HLT` loop. The registers are reached through `dos::Caller`, so the
same services serve both processors; `tick` counts IRQ 0's tick
alone, for the real-mode machine's 08h, which calls 1Ch before the end
of interrupt.

The ticks are seconds since midnight × 1800B0h / 86400, about 18.2 a
second *(published)*. IRQ 7 and 15 send their end of interrupt only if
they're in service, read by OCW3 from the 8259A, as a spurious
interrupt mustn't have one.

Setting a mode: the columns are 40 for modes 0, 1, 4, 5, 0Dh and 13h,
else 80, and the page 800h or 1000h bytes for text, as a VGA BIOS has
them; AL is given back as a VGA BIOS gives it, 30h for text modes, 3Fh
for mode 6 and 20h for the others *(published)*.

## Sources and checks

- **Where the facts come from:** IBM's *Personal Computer AT Technical
  Reference* and *PS/2 and PC BIOS Interface Technical Reference* (the
  data area, the services and their registers, the keyboard's buffer
  and flags, the scancodes); the services' registers and what a VGA
  BIOS gives as in
  [Ralf Brown's interrupt list](https://www.ctyme.com/intr/int.htm).
- **Confidence:** published: the table of keys is IBM's scancode set 1
  on a US layout, from the AT's reference.

`common.unit.dpmi` checks it through the DPMI host:

- **The data area** at the start, and 11h, 12h, 15h's 88h and an
  unsupported E801h, 33h's reset.
- **Video**: mode 13h and back to 3, 0Fh, the teletype writing text
  memory with a carriage return and line feed, the cursor after it,
  scrolling up a line, 02h, 1Ah, no VESA with no VGA; the DAC set and
  read by a device of the test's at its ports.
- **VBE** with the VGA: `common.unit.vga`, on [its page](../pc/vga.md).
- **Text and fonts**: `common.unit.dos_machine`'s "text" case, on
  [the text mode's page](../pc/text-mode.md).
- **The clock**: the CMOS clock's time in BCD; the ticks the same as
  the data area's.
- **The keyboard**: Shift and A, A, the gray up arrow and Enter from
  the keyboard controller, through IRQ 1's handler to a program
  waiting at 16h's 10h, then nothing left, the shift flags clear again.
- **The timer**: 18 ticks in a second (the DPMI host's checks).

None has been checked against a real BIOS or a DOS game yet: the DOS
machine comes with item D7.

## Used by

[The DPMI host](dpmi.md); [the DOS machine](machine.md), and through
it [the `dos` engine](../../engines/dos/README.md); [the real-mode
machine](real-machine.md).
