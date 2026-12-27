# Knights of the Old Republic: compiled scripts (`.ncs`)

> **Status:** partial · **Code:** read and disassembled, not run yet · **Checked on:** US 1.0, all 13,137 compiled scripts (5,892,048 instructions), `nwscript.nss` and the 1,774 sources · **Confidence:** confirmed unless marked

## Overview

The game's scripts are NWScript, BioWare's C-like language, compiled to
bytecode for a stack machine. A compiled script, resource type 2010, runs
when something happens: a module loads, a creature is spawned or
attacked, a conversation reaches a node, a trigger is entered. It works
on the stack and calls the program's own routines, by number, for
everything else.

- **Compiled scripts:** 13,137, of 8,924 names. `data/scripts.bif` holds
  1,784, the modules' `_s.rim` files 10,861, `rims/global.rim` and
  `rims/miniglobal.rim` 246 each. 628 names have copies that differ, and
  8,664 contents are distinct.
- **Sources:** 1,774 `.nss` files, all in `scripts.bif`
  ([the sources](#the-sources)), `nwscript.nss` among them: the routines'
  declarations ([nwscript.nss](#nwscriptnss)).

Tim Smith's (Torlack's) notes on Neverwinter Nights' NCS files describe
the header, the stack machine and each instruction *(published)*. This
page uses his names for the instructions, and checks his sizes and types
on every script here. They hold for all that the scripts use.

## Layout

All numbers in a compiled script are big-endian.

### The header

| Offset | Size | Field |
|---|---|---|
| 0 | 8 | `NCS V1.0` |
| 8 | 1 | 0x42: Torlack's `T`, not an instruction *(published)* |
| 9 | 4 | The file's size, u32 |
| 13 | | The instructions, to the end of the file |

### The instructions

An instruction is an opcode byte, a type byte, then its operands, whose
sizes the opcode fixes, and for `CONST` and `EQUAL`/`NEQUAL` the type. In
every script the instructions run end to end from byte 13 to the file's
end. The first is `JSR` (8,414 scripts) or `RSADD` of an int (4,723);
the last is always `RETN`. In `scripts.bif`, the 983 whose source has
`int StartingConditional()` start with the `RSADD`, room for its value,
and the 766 with `void main()` start with the `JSR`. The largest,
`k_ai_master`, is 92,832 bytes, 14,472 instructions.

### The types

The type byte's meanings are Torlack's *(published)*. The last column is
what the scripts use each with.

| Type | Torlack's meaning | Used by |
|---|---|---|
| 0 | None | `MOVSP`, jumps, `ACTION`, `RETN`, `SAVEBP`, `RESTOREBP` |
| 1 | Given no meaning | The copies, `DESTRUCT` |
| 3 | int | `RSADD`, `CONST`, `NOT`, `NEG`, `INCISP`, `DECISP` |
| 4 | float | `RSADD`, `CONST`, `NEG` |
| 5 | string | `RSADD`, `CONST` |
| 6 | object | `RSADD`, `CONST` |
| 0x10–0x13 | effect, event, location, talent ([the engine structures](#the-engine-structures)) | `RSADD`; 0x10 also as `STORE_STATE`'s offset |
| 0x20 | int, int | The logical and bitwise operations, the comparisons and the arithmetic |
| 0x21 | float, float | `EQUAL`, `GEQ`, `GT`, `LT`, `LEQ`, `ADD`, `SUB`, `MUL`, `DIV` |
| 0x22 | object, object | `EQUAL`, `NEQUAL` |
| 0x23 | string, string | `ADD`, `EQUAL`, `NEQUAL` |
| 0x24 | structure, structure, with a u16 size | `NEQUAL` once |
| 0x25 | int, float | `ADD`, `MUL`, `DIV` |
| 0x26 | float, int | `ADD`, `SUB`, `MUL` |
| 0x30–0x39 | Two of one engine structure: 0x30 plus its number | `NEQUAL` of locations (0x32) once |
| 0x3a–0x3c | Vector with vector or float | None |

No script uses the vector types. A vector is three floats, and the 863
copies of 12 bytes are vectors *(inferred)*.

### The opcodes

Torlack's 45, 0x01 to 0x2d. Size is the whole instruction; operands are
after the two bytes of opcode and type.

| Op | Name | Operands | Size | Uses | Types seen |
|---|---|---|---|---|---|
| 0x01 | CPDOWNSP | i32 offset, u16 size | 8 | 715,088 | 1 |
| 0x02 | RSADD | | 2 | 630,904 | 3: 555,371; 6: 26,783; 5: 26,734; 0x13: 15,163; 4: 5,056; 0x10: 1,099; 0x12: 662; 0x11: 36 |
| 0x03 | CPTOPSP | i32 offset, u16 size | 8 | 621,358 | 1 |
| 0x04 | CONST | By type: i32, f32 or i32 object; or u16 length and the characters | 6, or 4 + length | 1,189,647 | 3: 896,457; 5: 134,920; 6: 104,334; 4: 53,936 |
| 0x05 | ACTION | u16 routine, u8 arguments | 5 | 347,758 | 0 |
| 0x06 | LOGAND | | 2 | 69,149 | 0x20 |
| 0x07 | LOGOR | | 2 | 49,045 | 0x20 |
| 0x08 | INCOR | | 2 | 56 | 0x20 |
| 0x09 | EXCOR | | 2 | 0 | None; the size is Torlack's *(published)* |
| 0x0a | BOOLAND | | 2 | 12 | 0x20 |
| 0x0b | EQUAL | With type 0x24, a u16 size | 2, or 4 | 174,505 | 0x20: 172,895; 0x22: 935; 0x23: 669; 0x21: 6 |
| 0x0c | NEQUAL | The same | 2, or 4 | 13,590 | 0x20: 7,374; 0x23: 5,653; 0x22: 561; 0x24: 1; 0x32: 1 |
| 0x0d | GEQ | | 2 | 3,084 | 0x20, 0x21 |
| 0x0e | GT | | 2 | 21,416 | 0x20, 0x21 |
| 0x0f | LT | | 2 | 12,484 | 0x20, 0x21 |
| 0x10 | LEQ | | 2 | 6,074 | 0x20, 0x21 |
| 0x11 | SHLEFT | | 2 | 1 | 0x20 |
| 0x12 | SHRIGHT | | 2 | 0 | None; the size is Torlack's *(published)* |
| 0x13 | USHRIGHT | | 2 | 0 | None; the size is Torlack's *(published)* |
| 0x14 | ADD | | 2 | 42,642 | 0x23: 33,382; 0x20: 8,867; 0x21: 299; 0x25: 72; 0x26: 22 |
| 0x15 | SUB | | 2 | 2,288 | 0x20, 0x21, 0x26 |
| 0x16 | MUL | | 2 | 3,122 | 0x20, 0x21, 0x25, 0x26 |
| 0x17 | DIV | | 2 | 2,080 | 0x21: 1,931; 0x20: 139; 0x25: 10 |
| 0x18 | MOD | | 2 | 3 | 0x20 |
| 0x19 | NEG | | 2 | 24,130 | 3: 24,088; 4: 42 |
| 0x1a | COMP | | 2 | 0 | None; the size is Torlack's *(published)* |
| 0x1b | MOVSP | i32 | 6 | 878,217 | 0 |
| 0x1c | STORE_STATEALL | | 2 | 0 | None; the size is Torlack's *(published)* |
| 0x1d | JMP | i32 offset | 6 | 313,943 | 0 |
| 0x1e | JSR | i32 offset | 6 | 153,550 | 0 |
| 0x1f | JZ | i32 offset | 6 | 365,674 | 0 |
| 0x20 | RETN | | 2 | 81,840 | 0 |
| 0x21 | DESTRUCT | u16 size, u16 offset, u16 size kept | 8 | 2,520 | 1 |
| 0x22 | NOT | | 2 | 14,368 | 3 |
| 0x23 | DECISP | i32 offset | 6 | 11,305 | 3 |
| 0x24 | INCISP | i32 offset | 6 | 11,414 | 3 |
| 0x25 | JNZ | i32 offset | 6 | 23,527 | 0 |
| 0x26 | CPDOWNBP | i32 offset, u16 size | 8 | 2,745 | 1 |
| 0x27 | CPTOPBP | i32 offset, u16 size | 8 | 77,255 | 1 |
| 0x28 | DECIBP | i32 offset | 6 | 0 | None; the size is Torlack's *(published)* |
| 0x29 | INCIBP | i32 offset | 6 | 0 | None; the size is Torlack's *(published)* |
| 0x2a | SAVEBP | | 2 | 4,625 | 0 |
| 0x2b | RESTOREBP | | 2 | 4,625 | 0 |
| 0x2c | STORE_STATE | i32 size from BP, i32 size from SP | 10 | 18,004 | 0x10 |
| 0x2d | NOP | | 2 | 0 | None; the size is Torlack's *(published)* |

Eight are never used: `EXCOR`, `SHRIGHT`, `USHRIGHT`, `COMP`,
`STORE_STATEALL`, `DECIBP`, `INCIBP` and `NOP`. Their sizes are
Torlack's, unchecked.

### The constants

- **int:** 4 bytes, signed.
- **float:** a 32-bit IEEE float, big-endian like the rest.
- **string:** up to 80 characters.
- **object:** only 0 (101,242) and 1 (3,092). In the 73 scripts whose
  source and includes name `OBJECT_SELF` and not `OBJECT_INVALID`, every
  object constant is 0. So 0 is `OBJECT_SELF` *(inferred)*. 1 is
  `OBJECT_INVALID` *(guessed)*.

### The stack

Torlack's notes have the stack in 4-byte elements and SP its top;
`SAVEBP` saves BP and sets it to SP, so that the globals can be reached
from BP *(published)*. The scripts agree:

- Every copy's offset is a negative multiple of 4, from SP or BP; its
  size is 4 (1,413,403 copies), 12 (863), 36 (20) or 40 (2,160).
- Every `MOVSP` is a negative multiple of 4.
- Every `DESTRUCT`'s three numbers are multiples of 4, and what it keeps
  lies within what it removes.

### The jumps

`JMP`, `JSR`, `JZ` and `JNZ` take an i32 offset from the instruction's
own start, as Torlack has it. All 856,694 land on the start of an
instruction in the same script; 69,845 go backwards; none is 0.

### Calls to the engine

`ACTION`'s u16 is the routine's number: its place among the declarations
in `nwscript.nss`, from 0 *(published)*. Of the 772 routines, 465 are
called; 307 never are. The highest called is 771, `YavinHackCloseDoor`.
The most called are 42 `GetIsObjectValid` (24,714), 377 `GetHasSpell`
(21,364), 397 `GetBaseItemType` (12,827), 0 `Random` (12,252) and 92
`IntToString` (11,769).

The u8 is the arguments pushed, an `action` argument counted. Against the
declarations:

- 346,554 calls give every parameter.
- 1,188 leave out trailing ones that have defaults: 204
  `ActionStartConversation` with 11 of its 12 (1,074) or 5 (15), 509
  `StartNewModule` with 4 of 8 (76), 712 `ShowPartySelectionGUI` with 1
  of 3 (18), 564 `EndGame` with 0 of 1 (2), one each of
  `DestroyObject`, `BeginConversation` and `PlayPazaak`.
- 16 fit no declaration: 574 `AddPartyMember` with 1 where 2 are needed
  (12), and 700 `ActionBarkString`, 469 `EffectBlasterDeflectionIncrease`
  and 518 `StartCreditSequence` with 2 where they take 1.

Only 30 of the routines' names are in the program as text, and as other
things: the C library's maths (`sin`, `sqrt`), labels in its data
(`WillSave`, `PopUpGUIPanel`) and parts of longer names
(`GetModuleFileNameA`). It has no `nwscript` either, so it doesn't read
`nwscript.nss`: its routines go by number alone *(inferred)*.

### Actions held for later

`STORE_STATE` saves what an `action` argument needs, the globals from BP
and the locals from SP, and is always followed by a `JMP` over the code
to be run later *(published)*. Its type byte, 0x10, is that code's
distance from the `STORE_STATE`: 10 bytes of it and 6 of the `JMP`. Its
18,004 uses are the calls to the three routines with an `action`
parameter: `AssignCommand` (6,645), `DelayCommand` (5,948) and
`ActionDoCommand` (5,411).

### The engine structures

`nwscript.nss` defines `ENGINE_NUM_STRUCTURES` as 4 and
`ENGINE_STRUCTURE_0` to `_3` as effect, event, location and talent. Type
0x10 plus that number is the structure's type, as Torlack has it: where
a routine's value is stored into a fresh `RSADD`, the slot's type matches
its return type every time (talent 0x13 2,827 times, effect 0x10 715,
location 0x12 623, event 0x11 36), as it does for int, float, string and
object. The scripts hold them only as values the program gives and
takes.

### nwscript.nss

In `scripts.bif`, 216,650 bytes, 5,172 lines ending in CR LF.

- **Routines:** 772, from 0 `Random` to 771 `YavinHackCloseDoor`.
  Returning void 254, int 236, object 95, effect 87, float 48, string 26,
  vector 11, location 6, talent 5, event 4. 198 have parameters with
  defaults; the most parameters is 12.
- **Their numbers:** all 772 have a comment giving their number, `// N:`
  or `// N.`, and each is its place in the declarations.
- **Constants:** 1,490: int 1,478, float 11, string 1. 22 more are
  commented out.
- 767 `SetAvailableNPCId` gives its parameters the types `INT` and
  `OBJECT_ID`, which aren't NWScript's. No script calls it.

### The sources

1,774 in `scripts.bif`, no name twice. 1,767 are plain ASCII. Seven have
one byte over 127: 0xa9 in five `k_pman_` scripts, 0x92 in
`k_sup_bands` and `nwscript.nss`. In Windows-1252 they're © and ’
*(inferred)*.

- 1,754 have a compiled script of the same name in `scripts.bif`. In
  1,738 of those, every routine the compiled script calls is, by its
  number, one the source or its includes name. In the other 16 it isn't.
  In ten the number is five less than the source's routine's:
  `k_act_bastadd`'s source calls 574 `AddPartyMember`, its compiled
  script 569 (`MusicBackgroundGetBattleTrack`), and nine `k_act_*rmv`
  call 570 for 575 `RemovePartyMember`, each with one argument, an
  object, which neither routine now takes. They were compiled against an
  older list *(inferred)*. The other six (`k_ptat_exitkrayt`, `k_qa`,
  `k_sup_droid`, `k_trp_generic`, `nw_g0_conversat`, `nw_s0_lghtnbolt`)
  call routines their sources don't name, as if the source changed after
  it was compiled *(inferred)*.
- Outside `scripts.bif`, 676 compiled scripts share a name with a
  source, and 630 match it the same way. The 46 others
  (`k_con_isfemale` and `k_con_ismale` 25 of them, `k_pebn_ctaris01` to
  `09` 9) are other scripts, or other versions, under the same name
  *(inferred)*.
- 20 have no compiled script. 19 have no `main` or
  `StartingConditional`: `nwscript`, `e3_scripts` and 17 `k_inc_`
  includes (`k_inc_dan`'s `main` is commented out). `fightback` has
  one.
- 7,170 compiled names (10,707 scripts) have no source.

## In Reluva

- `NCSScript` (`src/engines/odyssey/formats/ncs.h`) decodes a compiled
  script end to end from byte 13, by the sizes in
  [the opcodes](#the-opcodes). It turns away a script without the
  signature, with an opcode or type the table doesn't have, a `CONST`
  of a type with no constant, operands past the end, or a jump that
  doesn't land on an instruction. Byte 8 and the size field aren't
  checked, as what the program does with them isn't traced *(guessed)*.
- `NWScript` (`src/engines/odyssey/formats/nwscript.h`) reads
  `nwscript.nss`'s declarations, the comments and `#define` lines passed
  over, as statements ended by `;`: a routine's return type, name and
  parameters with their defaults as written, and each constant's type,
  name and value as written. A routine's number is its place.
- `disassemble()` gives a script as text, an instruction a line: where
  it starts, the name, the type and the operands, a jump's target, and,
  with `nwscript.nss`, a routine's name. `reluva-tool odyssey ncs
  <file.ncs> [nwscript.nss]` prints one.
- `reluva-tool odyssey formats <game folder>` decodes every one of the
  install's, 13,137 with 5,892,048 instructions and 18,004 actions held,
  and `nwscript.nss`: 772 routines and 1,490 constants. Of the 347,758
  calls to 465 routines, it counts 346,554 giving every parameter, 1,188
  leaving out defaults and 16 fitting no declaration, as above.
- `odyssey.unit.scripts` reads a script with every layout of operands,
  disassembles it, and checks each reject; and reads a made-up
  `nwscript.nss` with comments, a string holding `;//` and a default in
  brackets.
- Run by the script machine: [scripts.md](../systems/scripts.md#in-reluva).

## Sources and checks

- **Where the facts come from:** the files; Tim Smith's (Torlack's) *NWN
  Data Files: NCS File* for the instructions' names, sizes, types and
  stack *(published)*. `swkotor.exe` was searched for strings only.
- **How it was checked:** a throwaway decoder read every compiled script
  from byte 13 to its end with the sizes in
  [the opcodes](#the-opcodes), failing on any unknown opcode or type, and
  checked each header's size, each jump's target, each operand's range
  and the stack offsets. Another parsed `nwscript.nss`'s declarations and
  comments; a third matched each source's calls, with its includes,
  against its compiled script's. The counts are theirs.

## Open questions

- Which routine number the program gives each routine: by
  `nwscript.nss`'s order, as the 1,738 sources say, but not seen in the
  program.
- What the ten scripts compiled against another list do when run: call
  whatever routine their number now names, as the program would
  *(inferred)*.
- Where in the program the scripts are read: it has no `NCS V1.0` as
  text.
- What `1`, the other object constant, is.
