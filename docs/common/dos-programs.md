# Telling DOS programs apart

## What it is

A classifier of DOS programs: given a file, its format (real mode, or
which of the others), the DOS extender it's bound to or asks for, and the
packer it was squeezed with, by the marks each leaves. It's for counting
a player's library by what running each game would take. Code:
`src/common/dos_program.cpp` (`classifyDosProgram`); `reluva-tool
dos-classify <file or folder>...` counts the programs in folders by class,
and `-list` gives each file's.

## What Reluva supports

- Formats: `.COM` (by its name alone), real-mode MZ with or without data
  after what DOS loads (an overlay, debug information, anything), NE, PE,
  LE and LX (with their own stub, the extender as their stub, or bound
  behind the extender's program), DJGPP's COFF after its go32 stub or on
  its own, Phar Lap's `.EXP` and Rational's DOS/16M `BW`, bound or on
  their own.
- Extenders: DOS/4GW, DOS/4G, PMODE/W, DOS/32A, CauseWay, WDOSX, Phar Lap,
  Rational DOS/16M, DJGPP's go32 stub, and CWSDPMI's own program, by their
  names in the stub.
- Packers: those [the LE reader](le.md#packed-programs) knows (LZEXE,
  PKLITE, EXEPACK, UPX, DOS/32A's LC).
- Not told apart: programs whose stub doesn't name its extender (a stub
  that only runs the extender's program from the path may not), the
  other extenders (X32, Ergo's), packers whose marks aren't known
  (PMODE/W's, DIET, WWPACK), booter discs and copy protection. A
  DOS/32A's LC program reads as real mode, with LC as its packer.

## How it works

The format comes first, from the file's start:

1. **No MZ header:** Phar Lap's `MP`, `P2` or `P3`; COFF; `BW`; an LE or
   LX header; else a `.COM` file by its name, else not a program.
2. **MZ, e_lfanew to `PE\0\0` or `NE`:** that format; the stub is the
   bytes before it.
3. **An LE or LX header,** found as [the LE reader](le.md#the-format)
   finds it: the stub is everything before the program's own MZ stub, or
   before the header if e_lfanew leads straight to it.
4. **After the bytes the MZ header says DOS loads** (its page count, and
   its last page's size, 0 meaning a whole page): COFF, Phar Lap's
   formats or `BW`; the stub is the MZ program.
5. **Else real mode,** with data after it if the file is longer.

Then the stub (never the program behind it, whose own text could name
anything) is searched for these names, the first found winning:

| Text | Extender | Confidence |
|---|---|---|
| `DOS/32A` | DOS/32A | *(guessed)* |
| `PMODE/W` | PMODE/W | *(guessed)* |
| `CauseWay` | CauseWay | *(guessed)* |
| `WDOSX` | WDOSX | *(guessed)* |
| `DOS/4GW` | DOS/4GW | *(guessed)* |
| `DOS/4G` | DOS/4G, the professional one | *(guessed)* |
| `DOS/16M` | Rational DOS/16M | *(guessed)* |
| `Phar Lap` | Phar Lap | *(guessed)* |
| `go32stub` | DJGPP go32, the v2 stub's information | published |
| `CWSDPMI` | CWSDPMI, the DPMI host itself | *(guessed)* |

A COFF program whose stub names nothing is DJGPP go32's.

The formats' marks:

| Mark | Format | Confidence |
|---|---|---|
| `MZ`, e_lfanew at 0x3c | DOS's header, and the newer formats' | published |
| `NE`, `PE\0\0` at e_lfanew | 16-bit Windows or OS/2; 32-bit Windows | published |
| `LE`, `LX` and six zero bytes | linear programs ([le.md](le.md)) | published |
| 0x014c, then 28 at 16 and 0x010b at 20 | COFF for the 386 with a.out's ZMAGIC header, as DJGPP links | published |
| `MP`, `P2`, `P3` | Phar Lap's `.EXP` | *(guessed)* |
| `BW` | Rational's DOS/16M | *(guessed)* |

## Sources and checks

- **Confidence:** published, unless a table's row says otherwise:
  Microsoft's MZ, NE and PE descriptions, IBM's LX description, and DJGPP's own documentation
  of its COFF programs and of the go32 stub's information block. The
  guessed marks are plain strings the extenders show in their banners and
  messages, and the signatures their programs are known by; none has been
  checked here on a program of theirs.
- **Checked** by `common.unit.dos_program` on programs built in the test:
  real mode with and without data after it, each packer's mark, PE, NE,
  Phar Lap's and DOS/16M's formats bound and on their own, DJGPP's stub
  with COFF and COFF alone, LE programs bound behind DOS/4GW, DOS/4G and
  CauseWay, PMODE/W's and DOS/32A's as stubs, LX with and without a stub,
  and each cut at every length.

## Used by

- `reluva-tool dos-classify`, for counting a library: the guesses in
  [the plan for DOS games](../expansion-plan.md#d-dos-games) are to be
  replaced by its counts.
