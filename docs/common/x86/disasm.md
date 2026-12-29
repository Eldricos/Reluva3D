# The x86 disassembler

## What it is

`src/emulation/x86/disasm.h` (`reluva::x86::disassemble`) turns x86
code back into text, in Intel syntax as capstone writes it, for studying a
game's executable. `reluva-tool pe-disasm <file> <address> [count]` shows
any executable's or DLL's instructions from an address, as loaded at its
own base; `reluva-tool ne-disasm <file> <segment> <offset> [count]` those
of a [16-bit one](../ne.md).

## What Reluva supports

Code is 32-bit, or 16-bit where it's told so. It covers:

- the one-byte opcodes with their ModRM/SIB forms and prefixes;
- the 0x0F map's general and system instructions, with the Pentium Pro's
  NOPs with operands, `SYSENTER` and `SYSEXIT`;
- the x87 FPU and the string instructions;
- MMX, and SSE's new MMX-register instructions (the "MMX extensions",
  which AMD's Athlon has too), with the prefetches and `SFENCE`;
- 3DNow! and the Athlon's additions to it;
- `FXSAVE` and `FXRSTOR`, SSE, SSE2 and SSE3, each form by its prefix
  (none, 66, F3 or F2), with `MONITOR`, `MWAIT` and `FISTTP`.

SSSE3 and later (the 0F 38 and 0F 3A maps, MPX, CET) come out as `db`.

Each instruction says which set it's from (`Instruction::set`): the 386,
the 486, the Pentium, the Pentium Pro, MMX, the MMX extensions, 3DNow!,
its extensions, `FXSAVE`, SSE, SSE2 or SSE3. These are the first
processors it ran on, as a program checks for them by CPUID's feature
bits. The Pentium Pro's includes the Pentium II's `SYSENTER`.

The prefixes go as on the hardware. F3 or F2 picks a scalar form over a
66, and the last of F3 and F2 counts. A prefix that picks no form is no
instruction (66 on `EMMS`). 3DNow! and the prefetches ignore one. LOCK
makes any SIMD instruction invalid.

Where its text may differ from capstone's:

- small immediates and displacements are decimal (up to 9);
- a sign-extended byte immediate is negative for arithmetic and a full
  mask for and/or/xor;
- a segment register moved to memory says `dword ptr`;
- register-form FPU instructions name both operands;
- `COMISD` reads a `qword`, as Intel's manual has it, where capstone
  says `xmmword`;
- the hint NOPs (0F 18 to 0F 1E) name one operand, and later sets'
  instructions there (MPX's `bnd*`, `CLDEMOTE`) are hint NOPs;
- capstone also takes the MXCSR's instructions with an F3 or F2.

As capstone does, `CMPPS` and its kin name a predicate below 8 in the
mnemonic (`cmpltps`).

## Sources and checks

- **Where the facts come from:** Intel's published instruction set
  reference and its opcode maps; for 3DNow!, AMD's 3DNow! Technology
  Manual and its manual of the Athlon's extensions.
- **How it's checked:**
  - `common.unit.x86` checks it against hand-checked byte sequences:
    one case or more of each set, each with its set, and prefixes and
    operands that make no instruction.
  - In 16-bit mode, 40,000 random byte sequences were also compared with
    capstone 5.0.9: every instruction both know is as long in both, and
    the text differs only as above and where capstone's is wrong (`99`
    is `cwd` in 16-bit code).
  - For SIMD, 120,000 random sequences, an SIMD opcode of the 0x0F map
    after a prefix or none, were compared with capstone 5.0.1. Every
    instruction both know is as long in both, and the text differs only
    as above. What capstone alone decodes there is of later sets
    (`prefetchwt1`, AMD's SSE4a, VMX).
- **Confidence:** published unless marked.

## Used by

- **The compatibility scan**: `reluva-tool windows-needs` counts each
  set's instructions in a program's code
  ([windows-needs.md](windows-needs.md#the-instruction-sets)).
- **`legoisland`**: `reluva-tool pe-disasm`, for `LEGO1.DLL`, to see why
  the program stops where it does
  ([running.md](../../engines/legoisland/systems/running.md)).
- **`stharbinger`**: `reluva-tool stharbinger exe-disasm`, for Harbinger's
  `DEEP.EXE` ([REVERSE_ENGINEERING.md](../../engines/stharbinger/REVERSE_ENGINEERING.md#the-tools)).
