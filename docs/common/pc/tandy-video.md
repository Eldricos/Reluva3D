# The PCjr's and Tandy 1000's video

## What it is

The video of IBM's PCjr and of Tandy's 1000, in
`src/emulation/pc/tandy_video.cpp` (`pc::TandyVideo`): CGA's text and
graphics modes, and the 16-colour modes their games were made for. Its
memory is the machine's own, in pages of 16K: the page register picks
the page the processor sees at B8000h and the page shown, and the video
gate array's palette gives each pixel one of CGA's 16 colours. It's
part of item D25 of the [expansion
plan](../../expansion-plan.md#d-dos-games), on [the real-mode
machine](../dos/real-machine.md) in place of its VGA when asked
(`Video::kTandy` or `kPcjr`, `dos-real-run -video tandy|pcjr`), with
[the SN76489](sn76489.md) for its sound.

## What Reluva supports

- **Its modes**, as the BIOS sets them: text in 40 and 80 columns
  (0-3, and 7 as 3), CGA's 320 by 200 in 4 colours (4, 5) and 640 by
  200 in 2 (6), and the PCjr's and Tandy's 160 by 200 and 320 by 200 in
  16 colours (8, 9) and 640 by 200 in 4 (0Ah) *(published)*.
- **Memory** *(published)*: the lines in banks of 8K, two in CGA's modes
  and mode 8 (a line's low bit the bank), four in modes 9 and 0Ah (its
  low two bits); the leftmost pixel in a byte's top bits; in mode 0Ah
  each pair of bytes 8 pixels, the first byte their low bits
  *(inferred)*.
- **The page register** at 3DFh *(published)*: the page shown (bits
  0-2), the processor's (bits 3-5) and the address mode (bit 7 for the
  32K modes, whose pages go in pairs). The pages are the top 128K below
  640K, so pages 6 and 7 are 608K-640K, and the BIOS gives DOS 608K
  *(guessed)*.
- **The window** at B8000h: the processor's page, 32K in the 32K modes;
  in the others, its 16K twice *(guessed)*. A program's loads and stores
  there reach the page, wherever 3DFh puts it.
- **The gate array**: on the Tandy, its register at 3DAh and its value
  at 3DEh; on the PCjr, both at 3DAh in turn, a read of 3DAh starting
  again *(published)*. Its mode controls, the palette mask, the border,
  and the palette registers at 10h-1Fh.
- **The Tandy's CGA registers**: the mode select at 3D8h and the colour
  select at 3D9h, which sets the palette registers as CGA's palettes
  would show: the background and palette 0 or 1 in 4 colours, intensity
  in bit 4, the foreground in 2 *(guessed)*.
- **The colours**: CGA's 16, two thirds and a third, brown for 6
  *(published)*.
- **The CRTC** at 3D4h and 3D5h: text's start, cursor and its shape.
- **The retrace**: 3DAh's bit 3 in lines 224-227 and bit 0 outside the
  shown 640 cycles of a line's 912 and 200 of 262 lines, 59.92 frames a
  second *(guessed)*.
- **The BIOS's own functions** for it, on [its page](../dos/bios.md):
  10h's 05h with AL 80h-83h for the page register, 0Bh, and 10h's 00h-02h
  for the palette.

## What it leaves out

- **The PCjr's own memory**: its pages are the top of 640K, as the
  Tandy's, not the PCjr's first 128K, so a program that writes its
  video pages at their own addresses doesn't find them there.
- **The CRTC's timing**: its totals and sync don't change the rate or
  the picture, nor its start address in the graphics modes.
- **The border** in the picture, the light pen, and the later Tandys'
  640 by 200 in 16 colours (the TL and SL), their DAC and their 1E0h
  sound port.
- **The 8088**: the machine's processor is the 386 the real-mode
  machine always has, at its pace.

## How it works

The machine gives the processor's B8000h-BFFFFh to the adapter, a byte
at a time, as [the 16-bit processor](../x86/cpu16.md#real-mode) lets a
device have memory; the BIOS writes text in the page itself. The
picture reads the page shown from memory, its mode from the mode
controls: the PCjr's in the gate array's first, the Tandy's in 3D8h and
the gate array's fourth.

## Sources and checks

- **Where the facts come from:** IBM's *PCjr Technical Reference* (the
  gate array, the page register, the modes' memory, the BIOS's
  functions) and Tandy's *1000 Technical Reference* (3D8h-3DFh, the
  model bytes), and IBM's *CGA* reference for the colours and CGA's
  palettes.
- **Confidence:** published for the registers' places and the modes,
  inferred for mode 0Ah's bytes and the mode controls' meaning on the
  Tandy, guessed for the values the BIOS puts in them, where the pages
  are, the window in the 16K modes and the timing. No game here uses
  it yet.

`common.unit.real_video` checks it with hand-encoded programs:

- **Found**: the Tandy's model byte and 21h at F000:C000h, the PCjr's
  FDh, and 12h's 608K.
- **The Tandy's 16 colours**: mode 9's pixels in their banks, in page 6,
  none at B8000h itself, brown; the processor's page moved with 05h and
  written, the page shown unchanged; then shown.
- **CGA on the Tandy**: mode 4's palette 1, bright, then 3D9h's palette
  0 with a blue background.
- **The PCjr**: mode 8's 160 by 200 with a palette register set through
  3DAh; text by the teletype in page 7, its character drawn.
- **Its sound**: a tone at C0h heard in the machine's sound.

## Used by

[The real-mode machine](../dos/real-machine.md).
