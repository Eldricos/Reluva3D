# The VGA and VBE 2.0

## What it is

IBM's VGA, as a DOS game of the 1990s uses it, with a VESA BIOS
Extension 2.0 card's 256-colour and direct-colour modes, in `src/emulation/pc/vga.cpp`
(`pc::Vga`): the card's registers at their ports, the DAC's 256
colours, the retrace a program waits for, and the picture, made from
memory as the card shows it. The BIOS's video service sets its modes,
and VBE's functions are [the BIOS's](../dos/bios.md) 10h's 4Fh. It's item
D6 of the [expansion plan](../../expansion-plan.md#d-dos-games), with
[the PC's devices](devices.md); its direct colour, page flipping and
protected-mode interface are item D15, its planes, Mode X and the
16-colour modes item D19.

## What Reluva supports

- **Mode 13h**: 320 by 200 in 256 colours, its memory at A0000h, a byte
  a pixel, as the VGA BIOS programs it. The picture follows the
  registers a program changes: the start address (CRTC 0Ch and 0Dh) for
  scrolling and page flipping, the offset (13h), the lines' doubling
  (09h), the displayed width and height, the doubleword, word and byte
  modes, the PEL mask (3C6h), and the screen off (the sequencer's
  clocking mode, bit 5).
- **The planes**: the card's four planes of 64K, which the window at
  A0000h is in a graphics mode with chain 4 off (the sequencer's memory
  mode, bit 3), reached through the latches by the graphics controller's
  rules: a read loads the four latches, and gives the read map's byte
  (read mode 0) or where the planes match the colour compare, its
  don't-care leaving planes out (read mode 1); a write goes to each
  plane the map mask (the sequencer's 02h) enables, by write mode 0
  (the data rotated, or set/reset's for each plane it's enabled for),
  1 (the latches), 2 (the data's bits as the colour) or 3 (set/reset's
  colour, the rotated data ANDed with the bit mask), through the
  logical operation with the latches (AND, OR, XOR) and the bit mask.
- **Mode X** and the other unchained 256-colour modes: mode 13h with
  chain 4 turned off, each pixel's byte in plane x & 3; with the CRTC's
  byte mode, a pixel a byte at x / 4 in its plane; any width, height,
  start address and offset the CRTC's registers give, so 320 by 240,
  360 by 200 and page flipping work. Turning chain 4 off moves the
  window's bytes to the planes as chain 4 kept them, and on, back.
- **The 16-colour modes** 0Dh (320 by 200), 0Eh (640 by 200), 10h (640
  by 350) and 12h (640 by 480, 60 Hz): each pixel a bit of each plane,
  the first the byte's top bit, through the colour plane enable and the
  attribute controller's palette to the DAC, which the BIOS fills with
  the EGA's 64 colours, or in the 200-line modes, their 16 with bit 4
  the intensity. Also in any graphics mode with chain 4 off and the
  attribute controller's 8-bit pixels (bit 6 of its mode control)
  clear.
- **CGA's graphics modes** 4 and 5 (320 by 200 in 4 colours) and 6 (640
  by 200 in 2), as a VGA BIOS keeps them: at B8000h, the even lines in
  the first 8K and the odd in the next, the leftmost pixel in a byte's
  top bits, through the attribute controller's palette, which the BIOS
  fills with CGA's palettes (10h's 0Bh) and colours *(inferred)*.
- **Mode 11h**: 640 by 480 in 2 colours, mode 12h's timing with one
  plane shown *(inferred)*.
- **Text modes** 0 to 3 and 7, their characters drawn with the CP437
  fonts, with the cursor and the blink:
  [text mode](text-mode.md).
- **The DAC** at 3C7h-3C9h: a colour's three parts in turn after an
  index to write or read, the index moving on after each colour, a
  colour changed when its third part comes, the parts' 6 bits, and its
  state at 3C7h. Its colours reach the picture as 8 bits, at full scale.
- **The retrace**: input status 1 at 3DAh, bit 3 during the vertical
  retrace and bit 0 while nothing is displayed, from the time on the
  board's clock, at the mode's timing: the pixel clock (25.175 or
  28.322 MHz by the miscellaneous output) and the totals, display and
  retrace the CRTC's registers give, with their overflow bits. Mode 13h
  and the text modes are 70.086 Hz, 449 lines of 800 dots. Reading 3DAh
  puts the attribute controller's flip-flop back to its index.
- **A frame at each retrace**: `onFrame` at the vertical retrace's start,
  for the machine to show `frame()`, the picture as indices and the
  DAC's colours, or in a direct-colour mode as red, green and blue.
- **The registers**: the CRTC's (with registers 0-7 locked by 11h's
  bit 7, but for 7's line compare bit), the sequencer's, the graphics
  controller's, the attribute controller's (with its flip-flop and the
  palette's address source, bit 5 of its index: clear, the screen shows
  nothing), the miscellaneous output, read back at their ports.
- **VBE 2.0**, with 2 MB of memory: the card's information (4F00h,
  with a "VBE2" signature the 512 bytes of 2.0's block), a mode's
  (4F01h), setting a mode, banked or linear and with its memory kept or
  cleared (4F02h), the mode (4F03h), the bank at the window (4F05h), the
  line's length (4F06h), the first pixel shown (4F07h), the DAC's width
  (4F08h, 6 bits), the palette (4F09h) and the protected-mode
  interface (4F0Ah). Its modes in 256 colours: 640 by 400 (100h), 640 by
  480 (101h), 800 by 600 (103h), 1024 by 768 (105h) and 1280 by 1024
  (107h). A linear mode's memory is at E00000h, which DPMI's 0800h maps
  where it is; DPMI's linear memory stops below it.
- **Direct colour**: VESA's numbers 10Dh-11Bh, 320 by 200, 640 by 480,
  800 by 600, 1024 by 768 and 1280 by 1024, each in 15 bits (5 each of
  red, green and blue, and one spare), 16 (green 6) and 24 (a byte
  each, blue first); those that fit in 2 MB are listed and set, to 1024
  by 768 in 16 bits. 4F01h gives their bits, the memory model (6,
  direct colour) and each colour's size and place.
- **Page flipping**: the first pixel shown, by 4F07h's x and y in any
  mode, or the CRTC's start address in 4 bytes; a picture takes it at
  the retrace, so 80h's wait is the same as 00h.
- **The protected-mode interface**: 4F0Ah's table in the ROM at
  F000:E000, with 32-bit code for setting the window (4F05h's), the
  display start (4F07h's, DX:CX in 4 bytes) and the palette (4F09h's,
  from ES:EDI), which a program copies and calls with a near call. Its
  list of ports and memory is empty: the code uses only the VGA's ports.
- **The screen's shape**: 4:3 in every mode, as it was on a monitor
  (`Vga::kAspectWidth`, `kAspectHeight`), for the machine to give the
  presenter. Until the presenter takes an aspect
  ([A3](../../expansion-plan.md#a-the-picture-scaling-and-crt-filters)),
  pictures are shown with square pixels, so mode 13h is wider than it
  was.

Not supported:

- **Mode 0Fh**, monochrome graphics, and odd/even addressing in the
  planes: its picture is blank. CGA's modes are the processor's memory
  at B8000h, not the planes', and CGA's own 3D8h and 3D9h aren't the
  VGA's. The BIOS's text in graphics modes (its teletype and character
  writes) draws nothing.
- **The planes' memory map past 64K** (the graphics controller's 128K
  at A0000h), and the planes' other uses: a text mode's font in plane 2
  is the card's own, not the planes'. Chain 4 with the other write
  modes: chained memory is the processor's, written as it is.
- **Speed in planar modes**: every instruction is interpreted, and each
  load and store in the window is the card's, a byte at a time.
- **The attribute controller's palette** in 256-colour modes, its
  overscan colour, horizontal panning and the line compare's split
  screen.
- **VBE's other functions**: saving the state (4F04h), a window
  function for real mode in 4F01h's block (0: real-mode code doesn't
  run), 8-bit DAC, 32-bit direct colour, VBE 3.0's (its scheduled flips
  and its own protected-mode entry). They give 014Fh.
- **4F0Ah from protected mode**: ES isn't set, as it can't name the
  ROM; a program asks through DPMI's real-mode call (0300h) for its
  segment, as VBE has it.
- **Timing in VBE modes past 480 lines** from the registers: VESA's 60 Hz
  timings for each are used, whatever the CRTC holds.

## How it works

Chained, the card's memory is the processor's: the window at A0000h, which
mode 13h and a banked mode's current bank use, and the card's own 2 MB
at a linear address past the memory DPMI gives out. A program writes
pixels straight into it, so the card reads them only when it makes a
picture: no write is seen to one at a time. In a banked mode the card's
memory has each bank but the one in the window, which goes back to it
when another bank comes, the mode changes, or a picture is made.

The time a register reads is worked out from the board's clock: the
dots of the pixel clock since the mode's timing began, so the line and
dot now are that over the totals. Nothing runs each line; the one event
is the next vertical retrace's start, which counts a frame and calls
`onFrame`.

Mode 13h's picture is the CRTC's view of memory: each character clock 4
pixels, so the width is 4 times the displayed characters (CRTC 01h + 1),
the height the displayed lines over each line's repeats (09h's maximum
scan line and double scanning), each line the offset × 2 times the
memory addressing's unit (4 in doubleword mode) on from the last, from
the start address × that unit. The registers' values for mode 13h and
mode 3 are the VGA BIOS's *(published)*.

Planar, the window is the card's: when a register makes the window the
planes' (chain 4 off in a graphics mode, or a 16-colour mode set),
`onPlanar` asks the machine to give the processor's A0000h-AFFFFh to
`planarLoad` and `planarStore`, and to take it back when it isn't. The
processor then runs one instruction at a time, its loads and stores
there going to the card a byte at a time, the lowest first
([the processor](../x86/cpu.md)). A picture from the planes reads, at
each character clock, the CRTC's address times its unit, as mode 13h's
does: 4 pixels of 256 colours, one from each plane, or 8 of 16 colours,
a bit of each plane each.

Chain 4 keeps byte A in plane A & 3, at A with its low two bits clear,
as the CRTC's doubleword mode reads it back *(inferred)*: so the
picture of mode 13h is the same from the planes. The 16-colour modes'
registers aren't in IBM's reference as values; they're worked out from
its table of modes (each mode's size, character box, rate and double
scanning) and its registers' definitions *(inferred)*: mode 13h's and
mode 3's timing for the 70 Hz modes, VGA's 525 lines of 800 dots at
25.175 MHz for 480 lines, 8-dot characters, byte addressing, the four
planes enabled, the graphics controller at A0000h for 64K, and the
palette of each mode's colours. The sequencer's clocking mode bit 3
halves the dot clock, as modes 0, 1 and 0Dh have it. The 200-line
modes' DAC, with bit 4 the intensity and colour 6 brown, is *(guessed)*.

VBE's mode information says each mode is supported, colour and
graphics, not VGA's registers, banked and linear (attributes BBh): a
64K window A at A000h, readable and writable, with a 64K granularity;
packed pixels, 8 bits, one plane, or direct colour with its masks. A
line in 4F06h is set in pixels (00h) or bytes (02h), and given in both.
4F00h puts its mode list and its
strings in the caller's own block (at 22h and E0h), where a program can
read them however it called *(inferred)*: VBE 2.0 lets a BIOS put them
in the block's reserved and OEM areas *(published)*. Its far pointers
are real mode's, so a block above 1 MB, from protected mode, gets ones
that don't reach it.

A direct-colour picture is read pixel by pixel from the display start,
each colour widened to 8 bits by repeating its top bits, and has no
indices: the host then shows it on an RGBA screen. The first pixel
shown is kept as a byte in the card's memory, so 4F07h's x and y, and
4F07h's get, work in any mode's bytes a pixel.

VBE 2.0's 32-bit functions program the card's registers themselves, so
they need registers for what 4F05h and 4F07h set: the CRTC's 0Ch and 0Dh
hold the start in 4 bytes, as on a VGA, and Reluva's card adds its own
19h, the start's next 8 bits, and 1Ah, the window's bank, in VBE modes
only: Reluva's own, as each card had its own. Each function saves the registers it uses but its
inputs' high halves, which VBE says it may lose, and returns no status,
as VBE 2.0 has it *(published)*.

## Sources and checks

- **Where the facts come from:** IBM's *Video Graphics Array* technical
  reference (the registers, their bits, the modes' values, the DAC, the
  timings, the graphics controller's read and write modes; a
  [copy](https://www.read.seas.harvard.edu/~kohler/class/04f-aos/ref/hardware/ibm-vga.txt)
  of its register chapter); VESA's *VBE Core Functions Standard* version 3.0, which
  holds 2.0's functions with the version each came in, for the blocks,
  the mode numbers, the status codes, 4F09h's entry order (blue,
  green, red, pad), the direct-colour masks, and 4F0Ah's table, its
  calling rules and the 32-bit display start's unit; VESA's monitor timings for the modes past 480 lines;
  the functions' registers also as
  [Ralf Brown's interrupt list](https://www.ctyme.com/intr/rb-0273.htm)
  has them.
- **Confidence:** published, but for 4F00h's list and strings in the
  caller's block, a choice VBE allows *(inferred)*; the 16-colour modes'
  registers and chain 4's place in the planes *(inferred)*, the
  200-line DAC *(guessed)*; the 24-bit modes
  packed in 3 bytes guessed, as VESA's numbers don't say and cards
  differed; the CRTC's 19h and 1Ah are Reluva's own. Not compared with a
  real card.

`common.unit.vga` checks it, by its ports as a program reaches it, and
by x86 code on the processor through [the DPMI host](../dos/dpmi.md):

- **The DAC**: two colours in a row, the third part's change, its
  state, reading back, 6 bits, and 8 in the picture.
- **Mode 13h**: 70.086 Hz; 320 by 200; pixels at their places and as
  red, green and blue; the start address a line on; the PEL mask; the
  screen off and back; chain 4 off and on, the same picture from the
  planes; the attribute controller's index blanking the screen, and
  3DAh's reset of its flip-flop; a text mode drawn and mode 0Fh not,
  memory cleared.
- **The 16-colour modes**: 640 by 480 at 59.94 Hz; write mode 0 to
  every plane, set/reset through the bit mask with the latches kept,
  read modes 0 and 1 with the don't-care, write mode 1's copy, write
  mode 2, write mode 3 with the data rotated, XOR in one plane, the
  colour plane enable; 0Dh's size, rate and 200-line colours, 0Eh's and
  10h's sizes and 10h's colours; a text mode giving the window back.
- **Mode X**: chain 4 off with byte addressing, pixels in their planes
  by the map mask, a line on, and a page flip by the start address.
- **A planar program**: mode 12h by the BIOS, the map mask by its ports,
  byte and doubleword stores and `rep stosb` to the planes, a load
  through the read map, none of them in the processor's own memory,
  and mode 3 giving the window back.
- **On the real-mode machine**: `common.unit.real_video`'s programs
  draw through the latches in mode 12h and read a plane back, and in
  Mode X; mode 4's pixels and the BIOS's palettes before and after
  0Bh; mode 6, and mode 11h.
- **Text and the font**: on [the text mode's page](text-mode.md).
- **The retrace**: 3DAh's bits through a frame, the horizontal blank,
  the retrace at line 412 with its frame, 70 frames in a second; the
  CRTC's lock, and a vertical total that changes the rate.
- **A program**: mode 13h and a colour by the BIOS, a pixel, and the
  retrace waited for by polling 3DAh, 7 times and for a second (70).
- **VBE's information**: 4F00h's 2.0 block, its list and strings, the
  same from real mode through DPMI's 0300h with the block in DOS
  memory; 4F01h for 101h and a mode not there; 4F08h, 4F04h refused, no
  bank in a VGA mode, and no VESA BIOS with no VGA.
- **VBE's modes**: a linear mode at its address, 59.94 Hz, the display
  start, a longer line and its limits, DPMI's 0800h mapping and its
  linear memory short of the card; a banked mode's banks, kept in the
  card's memory between switches, refused past 2 MB and for window B;
  4F09h's order both ways; BIOS modes by 4F02h and 4F03h, and 1024 by
  768.
- **VBE's direct colour**: 4F01h's bits, model and masks for 15, 16 and
  24 bits, and a mode too big for 2 MB; red and green in 16 bits, red in
  15 and a pixel in 24 at their places; the display start in bytes, read
  back, and a line set in pixels.
- **VBE's protected mode**: 4F0Ah's table and its empty list, its code
  copied and called by a program: a page flip to the second page in 16
  bits, the window's bank, and two palette entries.

Fable plays in mode 13h. Quake's shareware release (1.06), started
with `+vid_mode 2`, plays its first demo in Mode X's 360 by 200 with
the picture whole; it isn't a listed game, and its files aren't part of
Reluva.

## Used by

[The DOS machine](../dos/machine.md), and through it
[the `dos` engine](../../engines/dos/README.md): Fable's screens; [the
real-mode machine](../dos/real-machine.md).
