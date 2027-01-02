# James Bond 007: Nightfire: the renderer's block fits

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

From `RenderD3D.dll`'s code of a retail 1.0 install, read in its
disassembly, and from the routines' inputs and outputs in Reluva's
emulator, as the game loaded two maps (*seen running*). Addresses are at
the module's preferred base, 0x44000000; the host loads it elsewhere.

## What they are

Two routines take most of a map's load: of `m1_austria01`'s 12.9 billion
instructions, 7.9 billion are in two of `RenderD3D.dll`'s code pages
([TESTING.md](../TESTING.md#the-gates-measurements-in-a-container-after-the-remedies)),
and these two routines are the first of those pages' hot code. Both are
plain C calls, the caller taking the arguments off *(from the code)*:

| Routine | Arguments | What it works out |
|---|---|---|
| 0x440453e9, the alpha fit | two pointers to a float each (the low end, the high end), 16 floats (a block's alphas), the steps: 6 or 8 | two ends for the alphas, 0 to 1 |
| 0x440456ee, the colour fit | two pointers to three floats each (the low end's red, green and blue, the high end's), 16 colours of three floats (16 bytes apart), the colours: 3 or 4 | two ends for the colours |

The steps are those of DXT's compressed blocks: 6- and 8-step alphas
(DXT5's two modes) and 3- and 4-colour blocks (DXT1's), which is what
the renderer compresses its textures into as it loads them *(inferred)*.
Both call 0x440452ad first, which sets the x87 rounding to chop and keeps
the control word as it was in a global at 0x4409f020; each sets it back
from there before it returns *(from the code)*.

## How they work

**The alpha fit** *(from the code)*:

- The ends start as the least and the most of the alphas. With 6 steps
  the ends leave out 0 and 1, which that mode has steps of its own for:
  they're the least and most of the alphas between.
- Then up to 8 passes. Each makes the steps between the ends (each a
  weight of the low end plus one of the high, from two tables of the
  renderer's), gives each alpha its nearest step, and adds up, for each
  end, its weight in each alpha's step times the alpha's error, and its
  weight squared. Each end moves back by its least-squares step, the
  first sum over the second, where the second isn't 0; ends out of order
  are swapped. The passes end when both ends' first sums are small, or
  before a pass when the ends are nearer together than a constant of
  the renderer's.
- With 6 steps an alpha at or below the low end counts towards it only
  if it's nearer it than 0; one nearer 0 is left out of the sums, the
  mode's 0 being for it. Likewise at or above the high end, and 1.
- The ends are held to 0 to 1 as they're stored.

**The colour fit** *(from the code)*:

- The box around the colours (its low corner starts from three floats
  in the renderer's writable data, not from the first colour). A box too
  small to matter (its diagonal's squared length under the least normal
  float) gives its corners as the ends.
- Which of the box's four diagonals the colours lie along: each
  colour's distance from the box's middle, each channel times the box's
  size in it over its diagonal's squared length, is put along each of
  the four, and the one whose squares add up most is taken. For two of
  them the green corners are swapped, for two the blue.
- A diagonal too short (its squared length under a constant) gives its
  corners as the ends. Otherwise up to 8 passes: the steps between the
  ends; each colour's projection on the line from the low end to the
  high, scaled to the steps and rounded (half up, then chopped), gives
  its step; the sums, for each end, of its weight (an eighth of the
  table's) times its weight and times the colour's error in each
  channel; each end moved by minus the second sums over the first. The
  passes end when all six sums of weight times error are small, or
  before a pass when the ends are too near.
- A projection below -0.5 rounds to a step below the first, and the
  routine then reads its step's colour from the stack below its table,
  where its saved registers and older words are *(from the code)*. The
  stand-in leaves that to the routine; it didn't happen in the two
  loads below.

What either leaves besides its results, which a caller could see *(from
the code)*: EAX the second pointer; ECX and EDX where its last steps left
them; the x87 stack as it was, its status word's condition codes from the
last compare; the global with the caller's control word in its low half
and, in its high half, ECX's as the rounding was set; and the last
argument's place on the stack overwritten with the same. Its own locals
are below the stack pointer, where no caller reads.

## The stand-ins

`src/engines/nightfire/host/texture_blocks.cpp` does each routine's x87
operations one by one, as Reluva's emulator does them: in doubles, each
result rounded to a float when the precision control is 24 bits, each
store to memory a float, each compare's condition codes, the stack's
registers, tags and top. It reads the routine's tables and constants
from the renderer's memory as the routine does, so it holds none of them,
and it counts the instructions of each stretch of the routine it goes
through, so the instruction clock counts as it would have
(`Cpu::countInstead`, [cpu.md](../../../common/x86/cpu.md)). A hash of the
two routines' bytes and 0x440452ad's, the relocations taken back, says
the code is the expected.

The routine itself runs, from a copy, where the stand-in can't stand in:
steps other than 6 or 8 (3 or 4), a colour projecting below the first
step, and, on the instruction clock, a thread's slice due among the
routine's instructions, which there has to come where it would
(another thread may run, and see the clock). `-texture-blocks emulated`
runs them all; `-texture-blocks compare` runs the copy every time, its
`RET` a jump to a check, and compares everything above with what the
stand-in worked out, the instructions too where no slice came among
them (another thread's would be counted).

The stand-ins are added untimed (`Cpu::addNative`): with `-measure`
their time is the program's code's, without two reads of the clock for
each of a load's million calls.

## How fast

In a Linux container, with native code for the blocks, a native fit
costs about 2.5 µs (`m1_austria01`'s load, by `perf`), and the call
round it, the routine's arguments and tables read and its results
written back, about 0.4 more; the routine's native code, by the loads'
difference, about 9. Three loads of `m1_austria01` each way,
alternated:

| Load | Native | Emulated |
|---|---|---|
| With native code for the blocks | 28.4, 25.2, 26.2 seconds | 31.6, 33.5, 32.2 |
| Interpreted (`-interpret`) | 79.6, 76.1 | 100.2, 105.1 |

The instructions counted are the same each way. On the reference
machine (Windows 10, Clang) the load with native code for the blocks got
slower with the stand-ins, where without native code it got faster by
as much as in the container
([TESTING.md](../TESTING.md#the-gate-on-the-reference-machine-round-3)),
and going untimed didn't change it: there `m1_austria01`'s load took
28.16 seconds with them and 24.24 with the routines' native code, and
`m7_island03`'s 43.84 and 37.71, the difference all in the program's
code, which their time is part of
([round 4](../TESTING.md#the-gate-on-the-reference-machine-round-4)).
So there a fit costs about 5 µs more natively than as native code,
where in the container it costs about 7 less. On Windows the routines
therefore run by default (`reluva-tool nightfire host` without
`-texture-blocks`), and the stand-ins only when asked for; elsewhere
the stand-ins are the default.

What the stand-ins do on Windows that the native code doesn't: the one
call out of their own code was `std::isnan`, twice in each of their
hundreds of compares a fit. With Visual Studio's headers before 2022's
17.12, Clang's build included, that's a call into the C runtime (`<cmath>`
takes it from the runtime's `corecrt_math.h`, where it's `fpclassify`,
its `_dtest`), where the native code's compare is one `UCOMISD`
([jit.md](../../../common/x86/jit.md)). The compares now find a NaN by
themselves, as the emulator's interpreter now does too; `-texture-blocks
compare` still found no difference on `m1_austria01`'s load, and the
checksums on the instruction clock are as they were. Whether that was
the cost, and whether the reference machine's build has those headers,
is for its next `-gate` to show: its loads run with both *(inferred)*.

## How sure

- The routines' arguments and what they do are *from the code*: their
  disassembly, read an instruction at a time, with what the callers pass.
- That the stand-ins are the routines, bit for bit, is *seen running*:
  `-texture-blocks compare` on two maps' loads, every call compared.

| Load | Calls | Their instructions compared too | Differences |
|---|---|---|---|
| `m1_austria01` | 808,954 | 632,707 | none |
| `m7_island03` | 1,295,642 | 1,027,500 | none |

  One kind of difference was seen and set aside: the x87 unit's marks
  of which registers hold an exact 64-bit integer (`Cpu::Fpu::exact`).
  The emulator's native code doesn't clear the mark of the register it
  pushes onto, where its interpreter, and so the stand-ins, do; left on
  a register the routine has emptied again, the mark means nothing but
  to a later `FISTP` of a 64-bit integer the double still equals. Only
  the marks of registers in use are compared.
  Every call of those loads had steps the stand-ins take and no colour
  below the first step. On the instruction clock, with the stand-ins,
  `m1_austria01`'s first 200 frames and `m4_infiltrate05`'s first 260
  have the checksums they had without them, the routine running for the
  calls a slice came among (175,635 of 808,954 and 130,007 of 667,340).
- Not known: which textures take which steps, and whether any call with
  other steps or a colour below the first step comes in another map.
  Both run the routine.
