# Knights of the Old Republic: the script machine

> **Status:** partial · **Code:** `src/engines/odyssey/script/machine.h` · **Checked against:** the game's 13,137 compiled scripts, run with routines giving back nothing · **Confidence:** from the code unless marked

## Overview

The game's scripts ([ncs.md](../formats/ncs.md)) run on a stack
machine. Each element of its stack is 4 bytes and has a type: int,
float, string, object, or one of the four engine structures. A script
calls the program's routines by number for everything outside its
stack. Code it hands to `DelayCommand`, `AssignCommand` or
`ActionDoCommand` is held with the stack it needs, and a save holds it
that way too.

How the instructions behave is Torlack's account of Neverwinter Nights'
machine *(published)*. The game's scripts agree with it where they show
anything: see [the stack](#the-stack). How the program itself runs them
isn't traced; what a save holds of held code is, from the code that
writes and reads it.

## How it works

### The stack

Offsets in the instructions are bytes, from SP or BP, and always
negative multiples of 4 ([ncs.md](../formats/ncs.md#the-stack)). A copy
of 12 bytes is a vector, three floats, x pushed first.

- **`SAVEBP` and the globals:** a script with globals pushes them, then
  `SAVEBP`, then calls its `main`. Inside, the globals are read from BP:
  in `k_ai_master`, the 174 globals lie from BP-696 to BP-4, every
  `STORE_STATE` saves 696 bytes from BP, and after `RESTOREBP` a `MOVSP`
  of -696 takes the globals off. So `SAVEBP` sets BP to the top of the
  globals and pushes the old BP above them, and `RESTOREBP` pops it back
  into BP *(inferred)*.
- **A routine's arguments:** pushed last first, so the first is on top.
  A call gives fewer than the declaration has only for trailing ones with
  defaults ([ncs.md](../formats/ncs.md#calls-to-the-engine)), so the
  routine fills them in *(inferred)*. Its value, if any, is pushed after.
- **An `action` argument** isn't on the stack: it's the code the last
  `STORE_STATE` held *(published)*. That code starts `STORE_STATE`'s
  type byte on, past the `JMP` after it
  ([ncs.md](../formats/ncs.md#actions-held-for-later)). It's held with the
  globals from BP and the locals from SP that `STORE_STATE` names. Run
  later, it has those as its stack, BP at the top of the globals, until
  its `RETN`.
- **`StartingConditional`:** such a script starts with `RSADD` of an int,
  room for its value ([ncs.md](../formats/ncs.md#the-instructions)), so
  that int is the bottom of the stack when it ends.

### Held code in a save

The program names the fields of held code in its data, together
(`0x7440e8` to `0x74408c`), and writes them at `0x5d1440`, with the stack
at `0x5ce9f0`. It reads them back at `0x5cf390` and `0x5ceb90`. Each
field's type is that of the GFF call that writes and reads it; those
calls were matched to their types by the fields of known type they're
also used for, such as `HEIGHT` and `WIDTH` (INT) and `STRREF` (DWORD) in
the GUI files, `Gender` (BYTE) and `HitPoints` (SHORT) in the creatures
*(from the code)*.

| Field | Type | What |
|---|---|---|
| `CodeSize` | INT | The code's bytes; 0 if it can't be had |
| `Code` | VOID | The code: the held code's own copy, or else the script loaded by its name; not written when `CodeSize` is 0 |
| `CRC` | DWORD | Always written 0 |
| `InstructionPtr` | INT | Where it goes on |
| `SecondaryPtr` | INT | Not known |
| `Name` | CExoString | The script's name, which it's loaded by |
| `StackSize` | INT | Not known |
| `Stack` | Struct | The stack, below |

The `Stack` struct:

| Field | Type | What |
|---|---|---|
| `BasePointer` | INT | BP |
| `StackPointer` | INT | How many elements the list holds: the reader reads that many |
| `TotalSize` | INT | How many elements the reader makes room for |
| `Stack` | List | An element a struct: `Type` (CHAR), then `Value` |

An element's `Value` is by its `Type`: 3 an INT, 4 a FLOAT, 5 a
CExoString, 6 a DWORD (an object). Any other type is an engine
structure: the reader hands the element to the structures' own code, as
type minus 0x10, to read whatever it wrote *(from the code)*.

The reader's room for `TotalSize` elements, as 4 bytes each with a byte
of type beside, says the pointers count elements, not bytes *(inferred)*.
Which instruction `InstructionPtr` counts from, the file's start or its
first instruction, and whether `Code` holds the header, needs a save of
the game's.

## In Reluva

- `ScriptMachine` (`src/engines/odyssey/script/machine.h`) runs a script
  from its first instruction, or held code from where it goes on, with
  the stack in elements as above. It stops a script at a fault and says
  where and why: an element of the wrong type for the instruction, an
  offset off the stack, a division or modulus by zero, running past the
  last instruction, or 10,000,000 instructions, Reluva's own limit, as
  the program's isn't traced. `STORE_STATEALL` and `NOP`, never used,
  stop it too.
- `OBJECT_SELF`'s constant, 0, is the object the script runs as;
  `OBJECT_INVALID`'s, 1, is 0x7f000000, the number the program gives an
  object read with no `ObjectId` ([objects.md](objects.md#the-gits-lists))
  *(inferred)*. `RSADD` of an object pushes it.
- A routine is called through `ScriptHost::callRoutine` with its
  arguments in the declaration's order, those left out filled with their
  defaults from `nwscript.nss`, its constants' names read. An int given
  where an object is declared, or the other way, is passed on as the
  declared type with its number kept, as the scripts compiled against an
  older list need *(guessed)*. One left out with no default, as in the 12
  calls to `AddPartyMember` with one argument, is its type's empty value
  *(guessed)*.
- Shifts take their count's low five bits, and the int division of the
  lowest number by -1 gives it back, as an x86 would *(guessed)*.
- `saveSituation()` and `loadSituation()` write and read held code with
  the fields above. Reluva writes the script's whole file as `Code`, its
  `InstructionPtr` from the file's start, `StackSize` as the stack's
  bytes and `TotalSize` as `StackPointer` *(guessed)*. An engine
  structure is written and read by an `EngineValueSaver` the routines'
  side gives.
- `reluva-tool odyssey scripts <game folder>` runs every one of the
  install's scripts once, with routines that give back nothing, then
  each action they held, after a trip through a save's layout. All
  13,137 and the 4,851 actions held finish, in 2,812,898 instructions,
  and every action comes back with the same stack and pointers. That
  shows the machine sizes and types the stack as the scripts expect, on
  the paths empty routines take; most branches aren't taken.
- `odyssey.unit.scripts` runs made-up scripts: arithmetic on ints,
  floats and strings, a structures' comparison, globals through
  `SAVEBP`, `JSR` and `RETN`, `DESTRUCT`, a routine's defaults and
  vectors, the leniencies above, held code saved, read back and run, and
  each fault.

## Sources and checks

- **Where the facts come from:** Tim Smith's (Torlack's) *NWN Data Files:
  NCS File* for the instructions *(published)*; the game's scripts; and
  `swkotor.exe` of US 1.0, read only, for the save's fields at the
  addresses given.
- **How it was checked:** the game's scripts run as above, and the unit
  tests. No save of the game's has been read.

## Open questions

- What a save of the game's holds as held code's `Code`, `InstructionPtr`,
  `SecondaryPtr`, `StackSize` and `TotalSize`: a save made while a
  `DelayCommand` waits would show them.
- What the program does on a fault: a division by zero, a type it
  doesn't expect, a routine given too few arguments.
- How many instructions the program lets a script run.
- The program's numbers for objects.
