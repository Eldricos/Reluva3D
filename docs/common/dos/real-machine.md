# The real-mode machine

## What it is

A PC running one real-mode DOS program, in
`src/emulation/dos/real_machine.cpp` (`dos::RealMachine`): the
[16-bit processor in real mode](../x86/cpu16.md#real-mode) on
[the board's devices](../pc/devices.md), [DOS's kernel for real-mode
programs](real-mode.md), [the BIOS](bios.md) at its vectors, [the
VGA](../pc/vga.md), the mouse driver, [the PC
speaker](../pc/speaker.md) and a [Sound Blaster](../pc/sound-blaster.md),
its drives folders on this machine. It's item D23 of the [expansion
plan](../../expansion-plan.md#d-dos-games), the machine of phase 5's
real-mode games.

`reluva-tool dos-real-run` runs a program on it headless:

```bash
reluva-tool dos-real-run <folder> <program> [seconds] [picture.ppm] [-writes folder] [-every seconds] [-sb 16|pro2|pro|2] [-gus] [-patches folder] [-wav file] [-args text] [-xms KiB] [-ems KiB] [-video vga|tandy|pcjr] [-dpmi] [-keys seconds:scan,...] [-env NAME=value] [-clicks seconds:x:y[:r|m],...] [-save file] [-restore file]
```

The folder is drive C:, at 10 million instructions a second, a 386 at
about 25 MHz *(guessed)*. It prints what the program asked for that
isn't there, how it ended and where, and can keep the screen and the
sound. `-gus`, `-patches`, `-keys`, `-env`, `-clicks`, `-save` and `-restore` are as [`dos-run`'s](machine.md).

## What Reluva supports

- **Memory**: 640K of conventional memory, DOS's own data at 0080h and
  the programs' first block at 0800h *(guessed)*, the video memory at
  A0000h and B8000h, the ROM at F0000h, and the high memory area past
  1 MB.
- **Address line 20** *(published)*: off at the start, as an AT's BIOS
  leaves it, so FFFF:0010 is 0:0 and a program packed by EXEPACK and
  loaded low unpacks; the 8042's output port turns it on and off.
- **The vector table** *(published)*: every vector an IRET in the ROM,
  then the BIOS's: 08h to 0Fh and 70h to 77h, the hardware's; 10h, 11h,
  12h, 15h, 16h and 1Ah, its services; 33h, the mouse driver's; and
  DOS's, 20h to 2Fh. A program's own handler chains to them as to a
  BIOS's.
- **The timer's tick** *(inferred)*: 08h counts the day's ticks, calls
  the program's 1Ch, then sends the end of interrupt, so 1Ch's handler
  runs with IRQ 0 in service, as the AT's BIOS does it.
- **The keyboard's wait** *(published)*: 16h's 00h and 10h with no key
  wait with interrupts on, halted, till the keyboard's IRQ 1 brings
  one; their flags (01h's ZF) are given back with `RETF 2`.
- **The mouse driver**: 33h's functions as on the 32-bit machine, its
  vector's first byte not an IRET, which programs take for no driver
  *(published)*; a handler set by 0Ch called with a far call and the
  registers as the driver gives them, between two of the program's
  instructions, and out of `HLT`.
- **The model byte** at F000:FFFEh *(published)*: FCh, an AT's.
- **Video**: the VGA's modes, text, CGA's, the 16-colour planar ones,
  mode 13h and Mode X, through the latches as on the 32-bit machine,
  and VBE's banked modes through the window at A0000h; the card's own
  memory is past 1 MB, where real mode doesn't reach.
- **A PCjr or a Tandy 1000**, when asked: [its video](../pc/tandy-video.md)
  in place of the VGA, with its 16-colour modes and pages, [the
  SN76489](../pc/sn76489.md) at C0h mixed with the speaker, its model
  bytes, 608K for DOS, and no memory past 1 MB.
- **Sound**: the PC speaker always, and a Sound Blaster with its FM
  chip when asked, its BLASTER string in the environment, and [a Gravis
  UltraSound](../pc/ultrasound.md) when asked, with `ULTRASND`; all
  mixed, stereo at 44100 frames a second.
- **The game port**, with one or two joysticks, when asked.
- **Expanded and extended memory**, when asked: [XMS 3.0](xms.md)'s
  blocks, the high memory area and A20, and [EMS 4.0](ems.md)'s pages in
  a frame at E000h; and the BIOS's own move, 15h's 87h, always.
- **16-bit protected mode**, when asked (`-dpmi`): [a DPMI
  host](dpmi16.md) for a program that switches into it, with XMS's
  memory past 1 MB.
- **The drives**: as [the 32-bit machine's](machine.md), names matched
  without case, and what the program writes kept apart with `-writes`.

## What it leaves out

- **The EGA and CGA cards themselves**: their modes are the VGA's, as a
  VGA BIOS gives them; a program that writes CGA's 3D8h and 3D9h on the
  VGA changes nothing, as on a VGA.
- **13h's disks, 14h's serial ports and 17h's printers**: reported;
  13h fails with AH 01h.
- **15h's 4Fh**: the keyboard's IRQ doesn't ask it, so a program can't
  take keys before the BIOS.
- **Upper memory blocks**, MSCDEX, the MPU-401 and IPX on this machine.
- **Its own window**: no engine shows it yet; `dos-real-run` is the
  way to run a program.

## How it works

The board drives the 16-bit processor as it does the 32-bit one, its
ports and interrupts the board's, its slices to the devices' events.
The BIOS, the mouse driver and interrupt 21h reach the program's
registers through `dos::Caller`, so the same code serves both
processors.

The BIOS's handlers are native functions in the vector table. Three
have code of their own in the ROM at F000h, for what a native can't do
alone: 08h's calls the program's 1Ch; 16h's waits in a `HLT` loop, its
native sending the return there when there's no key; and 33h's begins
with `PUSHF`, not an IRET.

## Sources and checks

- **The BIOS's vectors, its data area, the model byte and A20**: IBM's
  *AT Technical Reference* and Ralf Brown's Interrupt List.
- **Confidence:** published for the vectors and the BIOS's functions,
  inferred for the order of 08h's work, guessed for where memory starts
  and the pace, and seen with real programs, not traced:
  - Companions of Xanth's `XANTH.EXE` with a Sound Blaster 16 plays its
    introduction: Legend's logo, the two demons' talk in mode 13h,
    and its music;
  - Need for Speed II SE's `PROPANEL.EXE`, PKLITE and PKZIP's
    self-extractor, inflates its 13 files into the folder for writes;
  - CWSDPMI 0.90+ stays resident;
  - Quake's `PDIPX.COM` looks for its packet driver and says it isn't
    there;
  - MechWarrior 2's demo (version 2.0, 1994): its `INSTALL.EXE`, driven
    by `-keys`, unpacks its 64 files into the folder for writes, and its
    `MW2SHELL.EXE` shows its title and menu in 256 colours with the
    mouse's pointer.

`common.unit.real_machine` checks it with hand-encoded programs:

- **A key**: 16h's 00h halted till the keyboard sends A, 'a' and 1Eh.
- **The timer**: the program's 1Ch 18 times in a second.
- **The speaker**: 440 Hz for nine ticks, 220 rises in its sound.
- **The BIOS**: the teletype's character in the text memory, a picture,
  the mouse driver found, the model byte, and FFFF:0010h wrapping to 0.
- **A mouse handler**: called when the host's mouse moves, waking the
  program from `HLT`.

`common.unit.real_dpmi` checks its DPMI host, on [its page](dpmi16.md).

`common.unit.real_video` checks its video and the Tandy's, on [the
VGA's](../pc/vga.md) and [the Tandy's](../pc/tandy-video.md) pages.

## Used by

`reluva-tool dos-real-run`.
