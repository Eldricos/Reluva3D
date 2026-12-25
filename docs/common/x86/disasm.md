# The x86 disassembler

## What it is

`src/emulation/x86/disasm.h` (`reluva::x86::disassemble`) turns x86
code back into text, in Intel syntax as capstone writes it, for studying a
game's executable. `reluva-tool pe-disasm <file> <address> [count]` shows
any executable's or DLL's instructions from an address, as loaded at its
own base; `reluva-tool ne-disasm <file> <segment> <offset> [count]` those
of a [16-bit one](../ne.md), and `reluva-tool mz-disasm <file>
<segment:offset> [count]` those of a [DOS program](../mz.md).

## What Reluva supports

Code is 32-bit, or 16-bit where it's told so. It covers the one-byte opcodes with their ModRM/SIB forms and prefixes,
the 0x0F map's general and system instructions, the x87 FPU and the
string instructions; MMX, SSE and later extensions come out as `db`.

Where its text may differ from capstone's: small immediates and
displacements are decimal (up to 9), a sign-extended byte immediate is
negative for arithmetic and a full mask for and/or/xor, a segment register
moved to memory says `dword ptr`, and register-form FPU instructions name
both operands.

## Sources and checks

- **Where the facts come from:** Intel's published instruction set
  reference.
- **How it's checked:** `common.unit.x86` checks it against hand-checked
  byte sequences. In 16-bit mode, 40,000 random byte sequences were also
  compared with capstone 5.0.9: every instruction both know is as long in
  both, and the text differs only as above and where capstone's is wrong
  (`99` is `cwd` in 16-bit code).
- **Confidence:** published unless marked.

## Used by

- **`legoisland`**: `reluva-tool pe-disasm`, for `LEGO1.DLL`, to see why
  the program stops where it does
  ([running.md](../../engines/legoisland/systems/running.md)).
- **`stharbinger`**: `reluva-tool stharbinger exe-disasm`, for Harbinger's
  `DEEP.EXE` ([REVERSE_ENGINEERING.md](../../engines/stharbinger/REVERSE_ENGINEERING.md#the-tools)).
