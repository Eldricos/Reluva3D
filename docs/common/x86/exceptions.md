# Exceptions

## What it is

Structured exceptions, as Windows raises them, for programs run in the
[x86 emulator](README.md): C++'s `throw` and `catch`, C's `__try`,
`longjmp`, and, for an engine that asks, the program's own faults. It's
in `src/emulation/x86/`: `win32_exceptions.cpp` has KERNEL32's part, and
`crt_exceptions.cpp` the C runtime's (MSVCRT, MSVCR70 and MSVCR71).

## What Reluva supports

- **`RaiseException`, `RtlUnwind`:** each handler on the chain from FS:[0]
  is asked in turn, with the exception's record and the registers
  (`CONTEXT`), which it may change and go on from. A program linked with
  its own C runtime needs no more than these two.
- **C++ exceptions**, for a program that imports the C runtime
  (`_CxxThrowException`, `__CxxFrameHandler`): catching by type, by a
  base, by reference and by `...`; destructors on the way; `throw;`; try
  blocks inside catch blocks; `_set_se_translator`; `set_terminate`'s
  handler for what isn't caught.
- **`__try`** (`_except_handler3`): `__except` filters and `__finally`
  blocks, `_abnormal_termination`, and leaving a block early
  (`_local_unwind2`).
- **`longjmp`** runs the `__finally` blocks and destructors on its way,
  for functions compiled to have it do so (`_setjmp3`). By `_setjmp` alone,
  the function it goes back to isn't unwound.
- **Through the host's calls:** an exception, or a `longjmp`, may leave a
  function that Windows or the C runtime called: `qsort`'s comparison, a
  window procedure.
- **What nothing handles** goes to `SetUnhandledExceptionFilter`'s
  function; then the run ends, saying what it was: a C++ exception by the
  type thrown.
- **For logs:** `Win32Process::exceptionRaised` is told of each exception,
  handled or not.

### The program's own faults

By default a fault (memory out of bounds, division by zero, an undefined
instruction, a breakpoint) ends the run and says where, even where the
program would handle it. That's Reluva's choice: a fault may be a mistake
of Reluva's, which a handler would hide. `Win32Process::raiseFaults` has
them raised as Windows does, with its codes, for a program that relies on
it, such as one that finds out what the processor has by trying. An
instruction Reluva doesn't have then counts as undefined. An SSE
exception MXCSR doesn't mask is `STATUS_FLOAT_MULTIPLE_TRAPS`
(0xC00002B5), and a #GP, such as a misaligned 16-byte operand, an access
violation at 0xFFFFFFFF *(inferred)* ([cpu.md](cpu.md#what-reluva-supports)).
Where the processor has FXSAVE (a [profile](cpu-profiles.md) with FXSR),
a `CONTEXT` has `CONTEXT_EXTENDED_REGISTERS` (0x20) among its flags and,
at 0xCC, FXSAVE's 512 bytes of the x87, MMX and SSE state. `FloatSave`
has FSAVE's 108 bytes, the x87's eight registers among them. A handler
that goes on (`EXCEPTION_CONTINUE_EXECUTION`) gets the floating-point
state of the `CONTEXT`, whatever its own code did to the units: the
extended registers first, where the flags have them, then `FloatSave`
over their x87 part, so a change to either is taken *(inferred: the
order where both changed isn't documented)*. No engine asks for faults
yet.

### Not supported

- The x87's instruction and operand pointers in `FloatSave` and the
  extended registers are 0, as Reluva doesn't keep them.
- An instruction that faulted having changed a register (`push` with no
  stack) isn't put back first.
- A function's own list of the types it may throw isn't checked: nor does
  Visual C++ check it.
- A filter or a destructor can't sleep in a thread that takes turns with
  the main one (`startThread`). A catch block can.
- The exceptions Reluva's MSVCP60 would throw end the run
  ([msvcp60.md](msvcp60.md)).
- `_except_handler2`, and .NET's functions (`__CxxDetectRethrow` and its
  like).

## How it works

A handler is called as any function of the program's is from a native
([cpu.md](cpu.md)), one call of the host's deeper. One
that takes the exception never returns there: it unwinds the stack to its
own frame, then goes on in its function. So once the unwinding is done,
`Cpu::leaveTo` drops the host's calls made since that frame's, destroying
their C++ objects, and the program goes on in the call that frame is in,
with the registers as they are. Which one that is goes by the stack: each
call has the part of it below where it began.

While a handler is asked, a frame of Reluva's own is first on the chain.
An exception raised meanwhile finds it, and so knows that it's nested.
While a catch block runs, another is: it answers for the try blocks inside
the catch block, and when an exception leaves the block, the object it
handled is destroyed. A `__finally` block has one too, which is how
`_abnormal_termination` tells.

### The tables

What the compiler leaves in the program, all 32-bit words.

| | |
|---|---|
| A C++ function's frame | next, handler, state, EBP; ESP just before it |
| Its table (`FuncInfo`), which the handler gets in EAX | layout (`0x19930520` to `0x19930522`), how many states, their unwinding, how many try blocks, them, two for other processors, then by layout: the types it may throw, flags (1: `...` takes C++ exceptions alone) |
| A state's unwinding | the state around it, the code that destroys its object |
| A try block | its first and last states, its catch blocks' last, how many they are, them |
| A catch block | qualities (1 const, 2 volatile, 8 a reference, 0x40 a `...` for C++ exceptions alone), type (0: `...`), the variable's place from EBP, its code, which returns where to go on |
| What's thrown (`ThrowInfo`) | qualities, destructor, one unused, the types it can be caught as |
| Such a type (`CatchableType`) | qualities (1 a simple type, 2 by reference only *(inferred)*, 4 with virtual bases), type, where it is in the object (offset; a virtual base's table, or -1; place in that), size, copy constructor |
| A `__try` function's frame | next, handler, table, level, EBP; the exception's pointers and then ESP just before it |
| A level in its table | the level around it, filter (0: a `__finally` block), block |

## Sources and checks

- **Sources:** Microsoft's documentation of `RaiseException`,
  `RtlUnwind`, `EXCEPTION_RECORD` and `SetUnhandledExceptionFilter`; the
  Windows SDK's headers for the structures, the codes, and what a handler
  returns. The tables are those that clang writes for the same target:
  LLVM's `WinException.cpp` and `X86WinEHState.cpp` and clang's
  `MicrosoftCXXABI.cpp` name their fields, and `_setjmp3`'s arguments.
- *(inferred)*:
  - the order in which a caught object is copied, the stack unwound and
    the variables destroyed;
  - that a block's state or level is changed before the block is run;
  - what the handlers do with nested exceptions;
  - that the older layouts' `...` takes Windows' exceptions as well;
  - the `CONTEXT`'s layouts: `FloatSave` as FSAVE stores, and the
    extended registers as FXSAVE, from the SDK's `FLOATING_SAVE_AREA`,
    `CONTEXT_EXTENDED_REGISTERS` and the processor's own layouts (Intel's
    SDM, vol. 2, FSAVE and FXSAVE).
- `tests/common/exceptions.cpp` (`common.unit.exceptions`) checks all of
  it, on frames and tables laid out as above: C++ in both generations of
  the runtime, `__try`, a handler of the program's own that calls
  `RtlUnwind`, each fault with the instructions made native, cached and
  neither, and two threads at once. Its "simd go on" case has a filter
  change MXCSR and the x87's control word in the `CONTEXT`, and its own
  units, then go on: the instruction runs again under the `CONTEXT`'s;
  "control words" checks the C runtime's functions with and without SSE2,
  this one on a made-up profile as none has it yet.
- A program compiled by clang for Windows, optimised and not, was run on
  MSVCR71's stand-in: some forty cases of the above, nested in each other. clang
  marks its `...` as for C++ exceptions alone; those marks were cleared
  for the cases where one takes a fault, as in the older layouts.
  Nothing compiled by Visual C++ has been run on it yet, nor has any game
  been seen to need it.
- **Confidence:** published unless marked.

## Used by

- Programs whose engine stands in for a C runtime of Visual C++'s by
  `addMsvcrt`, `addMsvcr70` or `addMsvcr71` ([windows.md](windows.md)),
  and any that call `RaiseException` themselves.
