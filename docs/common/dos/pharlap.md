# Phar Lap programs

## What it is

How [the DOS machine](machine.md) runs a flat program of Phar Lap's TNT
DOS-Extender: a [P3 image](../p3.md), on its own or bound after the
stub that starts TNT. As for DOS/4GW and DJGPP, neither the stub nor the
extender is run: the machine loads the image as TNT would and answers
TNT's own calls, each made of the [DPMI host](dpmi.md)'s functions. In
`Machine::startP3` (`src/emulation/dos/machine.cpp`) and `PharLap`
(`src/emulation/dos/pharlap.cpp`). It's item D31 of the
[expansion plan](../../expansion-plan.md#d-dos-games).

## What Reluva supports

- **The program's memory**: one block of the host's linear memory, the
  image unpacked at its start, then the least extra memory the header
  asks for, zeroed. CS (code) and DS, SS, FS and GS (data) are selectors
  over the block, so its addresses start at 0; ES is the PSP's; EIP and
  ESP the header's.
- **Phar Lap's selectors**: 34h, the first megabyte, from 0 with a limit
  of 1 MB, as 37h with the program's privilege *(from the code)*: the
  demo reads the BIOS's data and the screen through it, and names no
  other fixed selector.
- **Interrupt 21h's AH=25h, Phar Lap's system calls** *(published)*, by
  Ralf Brown's Interrupt List's registers:

  | AL | What | As the host does it |
  |---|---|---|
  | 01h | The extender's state reset | Nothing to reset |
  | 02h, 03h | A vector's protected-mode and real-mode handler | 0204h, 0200h |
  | 04h, 05h, 06h, 07h | Set them, one, the other, or both | 0205h, 0201h |
  | 0Ch | The hardware interrupts' vectors | 0400h's |
  | 0Eh, 10h | A real-mode procedure called | The interrupt whose handler it is |
  | 11h | A real-mode interrupt, with a block of registers | 0300h |
  | 17h | The buffer in DOS memory, 16 KB | 0100h at the start |
  | 20h | Memory's statistics | 0500h and 0100h |
  | 26h | The configuration, and the program's selectors | |
  | 2Bh, BH 05h and 06h | Pages locked and unlocked | Always are |
  | 32h, 33h | An exception's handler, read and set | 0202h, 0203h |
  | C0h, C1h, C2h | DOS memory taken, freed, resized | 0100h, 0101h, 0102h |

- **Interrupt 21h's AH=48h and 49h** in Phar Lap's way *(from the
  code)*: EBX pages of 4 KB, AX a selector over them; ES's segment freed.
- **AH=30h with EBX "PHAR"**: EAX "DX" in its high word, BL the
  version, 6 *(guessed)*: TNT's, by the demo's copyright years.
- **EXEC's block** in Phar Lap's way: the environment's offset and
  selector, then the tail's *(from the code)*.

Not supported:

- **A real-mode procedure** that isn't an interrupt's handler (2510h and
  250Eh): the 32-bit machine runs no real-mode code. Such a call, and
  any AH=25h call not in the table, sets CF with EAX 1 and is reported.
- **Real-mode children**, as for [other programs](programs.md): the
  demo's sound drivers (`ASOUND.COM`, `MUSIC.COM`) aren't run, so it
  plays silent.
- **PE programs under TNT**, P3 programs in segments (level 2), P2's
  286 programs, and TNT's virtual memory.
- **Saving the machine** (`whyNotSaved`): TNT's state, the selectors
  and blocks the program was given, isn't in the saved machine.
- **Speed**: the block's base isn't 0, so every instruction is
  interpreted, not run from the processor's cache.

## Sources and checks

- **Where the facts come from:** Ralf Brown's Interrupt List: AH=25h's
  [2502h](https://mirror.cs.msu.ru/oldlinux.org/Linux.old/docs/interrupts/int-html/rb-2604.htm),
  [2503h](https://mirror.cs.msu.ru/oldlinux.org/Linux.old/docs/interrupts/int-html/rb-2605.htm),
  [2504h](https://mirror.cs.msu.ru/oldlinux.org/Linux.old/docs/interrupts/int-html/rb-2606.htm),
  [250Ch](https://mirror.cs.msu.ru/oldlinux.org/Linux.old/docs/interrupts/int-html/rb-2614.htm),
  [250Eh](https://mirror.cs.msu.ru/oldlinux.org/Linux.old/docs/interrupts/int-html/rb-2616.htm),
  [2510h](https://mirror.cs.msu.ru/oldlinux.org/Linux.old/docs/interrupts/int-html/rb-2618.htm),
  [2511h](https://mirror.cs.msu.ru/oldlinux.org/Linux.old/docs/interrupts/int-html/rb-2619.htm),
  [2517h](https://mirror.cs.msu.ru/oldlinux.org/Linux.old/docs/interrupts/int-html/rb-2625.htm),
  [2520h](https://mirror.cs.msu.ru/oldlinux.org/Linux.old/docs/interrupts/int-html/rb-2634.htm),
  [2526h](https://mirror.cs.msu.ru/oldlinux.org/Linux.old/docs/interrupts/int-html/rb-2640.htm),
  [252Bh](https://mirror.cs.msu.ru/oldlinux.org/Linux.old/docs/interrupts/int-html/rb-2650.htm),
  [2532h](https://mirror.cs.msu.ru/oldlinux.org/Linux.old/docs/interrupts/int-html/rb-2661.htm),
  [2533h](https://mirror.cs.msu.ru/oldlinux.org/Linux.old/docs/interrupts/int-html/rb-2662.htm),
  [25C0h](https://mirror.cs.msu.ru/oldlinux.org/Linux.old/docs/interrupts/int-html/rb-2678.htm)
  and [AH=30h](https://mirror.cs.msu.ru/oldlinux.org/Linux.old/docs/interrupts/int-html/rb-2712.htm);
  the list has no page for 48h and 49h, the 34h selector or EXEC's
  block, which are from Transport Tycoon's demo (`TYCOON.EXE`),
  disassembled: what it passes and what it reads back.
- **Confidence:** published for the AH=25h calls' registers and blocks.
  48h, 49h, 34h and EXEC's block *(from the code)*. The configuration's
  fields other than the version, the processor, the buffer's size and
  the selectors left 0 *(inferred)*, as the demo reads no others. The
  version *(guessed)*.

`common.unit.dos_pharlap` checks it with a program built in the test,
packed, after a stub ("a Phar Lap program"): its image at its block's
start under CS and DS; 2526h's selectors and version; 2502h, and 2504h
set and read back; 2511h's DOS version in EAX and the block; 48h's
segment written at its end and freed by 49h; 37h reading the first
megabyte; 2517h's buffer in DOS memory; 250Ch; 250Eh to interrupt 11h's
handler, the BIOS's answer; and 2510h to code that's no handler, and an
unknown call, refused and reported.

Transport Tycoon's demo (version 1.05.126) runs headless: its company
logos, its title, and its menu over the animated world, a minute with
no call refused, silent. It isn't a listed game, and its files aren't
part of Reluva.

## Used by

[The DOS machine](machine.md), and through it the
[`dos` engine](../../engines/dos/README.md) and `reluva-tool dos-run`.
