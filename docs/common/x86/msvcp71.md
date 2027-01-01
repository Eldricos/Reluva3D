# MSVCP71

## What it is

`src/emulation/x86/msvcp71.h` and `runtime/`: MSVCP71.dll, the C++ library
of Visual C++ .NET 2003 (7.1). As with [MSVCP60](msvcp60.md), programs build
its classes inline and read their fields, so it isn't stood in for
natively. `runtime/msvcp71.cpp` is our own replacement, written from the
C++ standard with the layouts measured from a game's code (below).
`runtime/build_msvcp71.sh` builds it with clang into a real DLL
(`runtime/msvcp71_dll.h`, embedded), importing only MSVCR71 and KERNEL32.
`loadMsvcp71` loads it into a process.

## What Reluva supports

- The 145 names Star Trek: Legacy's `Legacy.exe` and `NetworkManager.dll`
  import: `string`; the string, file and memory streams; numbers in and
  out; `setw`; the pieces of `use_facet<ctype<char>>` the games build
  inline; `numeric_limits`; and the locks.
- Strings keep up to 15 characters in place. No string shares its
  characters, so a string copied byte for byte, as a container moves its
  elements, stays good.
- Destructors and the vftable entries of the streams take `this` at the
  ios. The `vbase destructor`s take the whole object. Constructors take a
  hidden last argument, whether to build the ios.
- The games call `~basic_istream` and `~basic_iostream` only while
  unwinding a constructor, with `this` where that class alone would have
  its ios, which isn't where the object's is. So ours do nothing, and the
  `~basic_ios` the games call next does the work.
- Open modes: in 1, out 2, ate 4, app 8, trunc 0x10, binary 0x20. State
  bits: eof 1, fail 2, bad 4. A file opened without `binary` is in text
  mode, as MSVCR71 gives it.
- File buffers read and write the `FILE` directly and keep no characters
  of their own.
- Only the "C" locale, with `ctype<char>` its one facet.
- `_Lockit` and `_Mutex` are real locks, KERNEL32's critical sections,
  which a thread may enter again. The games' threads take turns every few
  thousand instructions ([windows.md](windows.md)), and the games' inline
  `use_facet` takes `_Lockit(0)` inside another.
- Unsupported:
  - `bool` is read and written as 0 and 1, since the games set no
    `boolalpha`;
  - `istream`'s constructor with its second flag true aborts (the games
    pass false);
  - what would throw (a string too long, a position past the end, a
    stream's exception mask) prints why and aborts, as it's built without
    exceptions.

## How it works

`src/emulation/x86/runtime/msvcp71.cpp` is a replacement written here,
each function doing what the C++ standard says. `build_msvcp71.sh` builds
it with clang (`i686-pc-windows-msvc`, freestanding, x87 only) into a DLL
embedded in Reluva. `msvcp71.def` maps each imported name to its function.
The windows engine loads it, after `addMsvcr71`, for a record with
`kMsvcp71`. The compatibility scan offers it as `loadMsvcp71()`
([windows-needs.md](windows-needs.md)).

### The layouts

Measured from Star Trek: Legacy's code *(from the code)*: the offsets its
inline code reads and writes, the room its frames keep for each object
(where its exception-state word falls), what its inline constructors set
up, and the order of the vftables it builds. Addresses are in
`Legacy.exe` (image base 0x400000), or in `NetworkManager.dll` (NM,
0x10000000).

| Class | Size | What the game touches |
|---|---|---|
| `string` | 0x1c | characters +4 while the capacity (+0x18) is below 16, else a pointer to them there; length +0x14 (inline `c_str`, NM 0x10001e4f, 0x10002586); strings on the stack 0x1c apart |
| `ios_base` | 0x28 | state +8 (NM 0x1000365d, 0x100036a3), width +0x18 (NM 0x100035cd, reset at 0x10003688) |
| `basic_ios` | 0x34 | stream buffer +0x28 (NM 0x10003117, 0x100035ff), fill, a byte, +0x30 (0x46e839) |
| `basic_streambuf` | 0x3c | vftable, then its `_Mutex` +4, which the inline sentry locks and unlocks (NM 0x10003220, 0x10003122) |
| `strstreambuf` | 0x54 | built inline (0x469dd0, 0x4dbc20): the `streambuf` constructor, the game's own vftable (0x6b43d8), then `_Init(n, get, 0, 2)` or `_Init(n, 0, 0, 0)` |
| `basic_stringbuf` | 0x48 | |
| `basic_filebuf` | 0x5c | the `FILE*` +0x58, which inline `is_open()` reads |
| `istream`, `ostream`, `iostream` | 8, 4, 0xc, then the ios | the vbtable pointer (the ios's offset is its second entry), and `istream`'s read count +4 |
| `istrstream` | 0x90 | strstreambuf +8, ios +0x5c; the game's vbtable at 0x6b4414 is {0, 0x5c} |
| `strstream` | 0x94 | ostream's vbtable pointer +8, strstreambuf +0xc, ios +0x60 (the frame at 0x4e31b0) |
| `stringstream` | 0x88 | ostream +8, stringbuf +0xc, ios +0x54 (frames at 0x616be0, 0x46eaf6) |
| `istringstream` | 0x84 | stringbuf +8, ios +0x50 (0x46a400) |
| `ostringstream` | 0x80 | stringbuf +4, ios +0x4c; the size follows from the rest *(inferred)* |
| `ofstream` | 0x94 | filebuf +4, its `FILE*` at +0x5c (0x5a5fab), ios +0x60 |
| `ifstream` | 0x98 | filebuf +8, its `FILE*` at +0x60 (NM 0x10010333), ios +0x64 |
| `ctype<char>` | 0x18 | the classification table, 16 bits a character, +0x10; the game tests space as 0x48 (space and blank) |
| `_Lockit`, `_Mutex` | 4 each | |
| `_Smanip<int>` | 8 | `setw` returns it through a hidden pointer: the function +0, called as `f(ios_base&, int)` (0x46ecdc-0x46ed13), its argument +4 |

- The vftable order, from the game's own `strstreambuf` vftable, is the
  same as MSVCP60's: destructor, `overflow`, `pbackfail`, `showmanyc`,
  `underflow`, `uflow`, `xsgetn`, `xsputn`, `seekoff`, `seekpos`,
  `setbuf`, `sync`, `imbue`.
- The inline `use_facet` (NM 0x10003000):
  - takes `_Lockit(0)`;
  - reads `ctype<char>::id`, numbering it from `_Id_cnt` if it's 0;
  - asks `locale::_Getfacet`;
  - failing that, with its own cache empty, calls `_Getcat`, where only
    -1 means failure;
  - then calls `_Incref` and `_Register`.
  Our id is 1 from the start.
- The format flags the game passes to `setf` (hex 0x800 in 0xe00, fixed
  0x2000 in 0x3000, left 0x40 in 0x1c0) are MSVCP60's. The other flags
  are taken to be MSVCP60's too *(inferred)*.
- The fields not listed are ours: the rest of `ios_base` (exceptions,
  flags, precision, the locale) and of the buffers.

## Sources and checks

- **Where the facts come from:** the C++ standard (ISO/IEC 14882:2003)
  for what each function does *(published)*. The layouts and calling
  conventions come from disassembly of Star Trek: Legacy's `Legacy.exe`
  and `NetworkManager.dll`, at the addresses above *(from the code)*. No
  part of Microsoft's library was used.
- `tests/common/msvcp71.cpp` (`common.unit.msvcp71`) loads our MSVCP71
  and calls it as the game does:
  - strings in their layout, and moved byte for byte;
  - a `stringstream` with numbers, `setw` through its `_Smanip`, hex, and
    `str()`, read back;
  - an `istringstream` reading numbers to a failure, and an
    `ostringstream` growing;
  - an `istrstream` built inline with the game's own vbtable and
    vftable, destroyed as the game destroys it, and a growing
    `strstreambuf`;
  - an `ofstream` and an `ifstream` with their `FILE` where the game
    reads it;
  - the inline `use_facet` with the table at +0x10, and the locks held
    twice over.
- `reluva-tool windows-needs` on `Legacy.exe` finds all 170 of the game's
  MSVCP71 import slots (both modules) bound with `loadMsvcp71()`.
- **Confidence:** the layouts are from the code, except where marked. The
  behaviour is the standard's *(published)*. No game runs on it yet: Star
  Trek: Legacy also needs Direct3D 9, which Reluva doesn't have.

## Used by

- No game record yet. Star Trek: Legacy imports it, and is waiting on
  Direct3D 9.
