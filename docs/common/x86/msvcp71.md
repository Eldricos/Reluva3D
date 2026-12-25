# MSVCP71

## What it is

`src/emulation/x86/msvcp71.h` and `runtime/`: MSVCP71.dll, Visual C++
.NET 2003's C++ library. As with [MSVCP60](msvcp60.md), programs build
its classes inline and read their fields, so it isn't stood in for
natively. `runtime/msvcp71.cpp` is our own replacement, written from the
C++ standard (C++03), with the layouts measured from the programs that
use it (below). `runtime/build_msvcp71.sh` builds it with clang into a
real DLL (`runtime/msvcp71_dll.h`, embedded, 32,768 bytes), importing
only MSVCR71, and only the 22 functions Reluva's MSVCR71 has;
`loadMsvcp71` loads it into a process.

## What Reluva supports

- The 145 names Star Trek: Legacy's program and network library import,
  mapped to their functions by `runtime/msvcp71.def`, three of them data
  (`string::npos`, `ctype<char>::id`, `locale::id::_Id_cnt`):
  - `basic_string<char>`: construction, assignment, `+=` and `append`,
    `c_str`, `size`, `max_size`, `[]`, `copy`, `erase`, `substr`,
    `find`, `find_first_of`, `find_last_of`, and `==`, `!=` and `<`;
  - `ios_base` and `basic_ios`: state, flags, width, precision, the
    locale, `rdbuf`, `tie`, `widen`;
  - `basic_streambuf` and its 13 virtual functions; `basic_filebuf`,
    `basic_stringbuf` and `strstreambuf`;
  - `istream`, `ostream` and `iostream`; `ifstream` and `ofstream`;
    `istringstream`, `ostringstream` and `stringstream`; `istrstream`
    and `strstream`;
  - reading `short`, `int`, `long`, their unsigned forms, `float`,
    `bool` and `unsigned char`, `getline`, `ignore` and `_Ipfx`; writing
    numbers, `bool`, characters, `endl`, `ends`, `flush`, `setw` and
    manipulators;
  - `use_facet`'s parts: `_Lockit`, `_Getfacet`, `_Getcat`, `_Incref`,
    `_Register`;
  - `numeric_limits` of `float`, `double`, `int` and `long`;
    `char_traits`; `uncaught_exception`, which is false.
- Methods are thiscall, free functions and static members cdecl. A
  stream's destructor and vftable entries take `this` at the ios, its
  constructor a hidden last argument, whether to build the ios; `??_D`,
  the destructor of a class with a virtual base, takes the whole object.
  What's returned by value (a `string`, a `locale`, an `fpos`, `setw`'s
  `_Smanip`) is written through a hidden pointer, the first argument.
- Open modes: in 1, out 2, ate 4, app 8, trunc 0x10, binary 0x20. State
  bits: eof 1, fail 2, bad 4. Format flags as MSVCP60's, `boolalpha`
  0x4000 *(inferred)*.
- Numbers are read with the standard's rules: an integer out of range,
  or with nothing to read, sets failbit, as does a `bool` other than 0
  or 1. Floating point is written with the precision only when it's
  above 0 or the format is fixed (C++03 22.2.2.2.2), else with 6.
- File buffers read and write the `FILE` directly and keep no characters
  of their own, as MSVCP60's do.
- Only the "C" locale, with `ctype<char>` its one facet. `_Getcat` makes
  a copy of it for `use_facet`, and gives the category 2, a value of Reluva's own.
- `_Lockit` and the stream buffer's mutex do nothing: Reluva's host
  threads take turns, so no two run the library's code at once
  ([windows.md](windows.md#host-threads-usehostthreads)).
- `fpos` is ours (a `long`, a 64-bit position, a state): the programs
  don't seek.
- What would throw prints why and aborts: it's built without exceptions.

## How it works

Built as MSVCP60 is ([msvcp60.md](msvcp60.md#how-it-works)): clang,
`i686-pc-windows-msvc`, freestanding, x87 and no SSE, plain structs at
measured offsets, the names mapped by the `.def`. `/brepro` makes each
build of the same sources the same bytes. The integer conversions are our
own, as Reluva's `strtol` clamps without setting `errno`; floating point is
read with `strtod`.

### The layouts

Measured from Star Trek: Legacy's code: `Legacy.exe` 1.0 (0x4xxxxx) and its
`NetworkManager.dll` (0x10xxxxxx). They import nearly everything as calls
(`c_str`, `size`, `sgetc`), so what they touch is little, and the rest of
each class is ours.

| Class | Size | What the game touches | Where |
|---|---|---|---|
| `string` | 0x1c | allocator byte; characters in place at +4 while the capacity (+0x18) is under 16, else a pointer at +4; length +0x14 | size: `imul` by 0x1c (0x46e576), members 0x1c apart (0x46ea11, 0x46eb03), a vector's copy loop (0x46e739); fields: the inline `c_str` and `size` (0x10001e4f, 0x10002586, 0x1000ab13, 0x1000f562) |
| `ios_base` | 0x28 | state +8, width +0x18 (set to 0 inline) | `operator>>(istream&, string&)` (0x1000365d, 0x100036a3; width 0x100035cd, 0x10003688) |
| `basic_ios` | 0x34 | stream buffer +0x28, fill +0x30 | 0x10003214, 0x100035ff; fill in `operator<<(ostream&, string&)` (0x46e839); size: a `stringstream` of 0x88 with its ios at +0x54 (0x50ba41, 0x50ba71, 0x50bc31) |
| `basic_streambuf` | 0x24 | its mutex at +4 | `_Lock` and `_Unlock` on it (0x10003220, 0x10003122, 0x100036cf) |
| `basic_filebuf` | 0x5c | the `FILE*` +0x58, which `is_open` reads | 0x5a5e1f, 0x10010333 |
| `strstreambuf` | 0x54 | built inline: `_Init(n, get, put, mode)`, mode 2 for a constant buffer, 0 for a growing one; the vftable below | 0x469dd0 (`push 2` at 0x469dfb), 0x4dbc20 |
| `istream`, `ostream`, `iostream` | 8, 4, 0xc before the ios | the vbtable pointer, whose second entry is the ios's offset; what else is before the ios is ours (a read count) | the inline `istrstream` and `strstream` (0x469fbb, 0x4dbcde) |
| `ifstream` | 0x98, ios at +0x64 | filebuf at +8, after the `istream`'s 8 bytes *(inferred)* | two in a frame 0x98 apart (0x5a5dd0); `is_open` at +0x60 (0x5a5e1f, 0x10010333) |
| `ofstream` | 0x94, ios at +0x60 | filebuf at +4 *(inferred)* | `is_open` at +0x5c (0x5a5fab); the size *(inferred)*, the most its frame has room for |
| `stringstream` | 0x88, ios at +0x54 | stringbuf at +0xc *(inferred)* | 0x50ba41, 0x50ba71 |
| `istringstream`, `ostringstream` | 0x84, 0x80; ios at +0x50, +0x4c | stringbuf (0x48) at +8, +4 | *(inferred)* from `stringstream` and the filebuf streams |
| `istrstream` | ios at +0x5c | strstreambuf at +8; vbtable {0, 0x5c} | inline at 0x469f60 (vbtable 0x6b4414, ios vftable 0x6b4410) |
| `strstream` | ios at +0x60 | strstreambuf at +0xc; vbtables {0, 0x60} at +0, {0, 0x58} at +8 | inline at 0x4dbc80 (0x6c4ffc, 0x6c4ff4, 0x6c4ff0); its destructor (0x4dbd20) |
| `ctype<char>` | | the classification table +0x10, tested with 0x48 | `use_facet<ctype<char>>` (0x10003000, 0x10003622) |
| `locale` | 4 | a pointer | `getloc`'s hidden return (0x1000358a) |

- **`strstreambuf`'s vftable** as the program builds its own (0x6b43d8):
  destructor, `overflow`, `pbackfail`, `showmanyc`, `underflow`,
  `uflow`, `xsgetn`, `xsputn`, `seekoff`, `seekpos`, `setbuf`, `sync`,
  `imbue` (the thunks 0x67e368 to 0x67e3aa).
- **The format flags** the game sets itself: `fixed` with
  `setf(0x2000, 0x3000)` (0x43ad60), `hex` with `setf(0x800, 0xe00)`
  (0x46ef50), `left` 0x40 in `adjustfield` 0x1c0 (0x46e826).
- **`setw`** returns `_Smanip{function, value}` (0x46ece2), and the game
  calls `function(ios, value)`, cdecl (0x46ed13).
- **The sentries are inline:** the program's `ostream` sentry locks,
  checks `good`, flushes the tied stream (0x46e590), and its end calls
  `_Osfx` unless `uncaught_exception` (0x46e640); the network library's
  `istream` sentry locks and calls `_Ipfx` (0x100031f0).
- **`use_facet` is inline** (0x10003000): under a `_Lockit`, an id of 0
  is given the next `_Id_cnt` (0x1000305d); then `_Getfacet`, else
  `_Getcat`, where -1 would be `bad_cast`, then `_Incref` and
  `_Register`; the facet is kept (0x1004d060).
- **The game reads a `strstream`** by writing, `ends`, `freeze(1)`, then
  `gptr()` as a C string (0x4e31b0 to 0x4e326f).

## Sources and checks

- **Where the facts come from:** the C++ standard for what each function
  does, and Microsoft's public documentation for the calling conventions;
  the layouts were measured from Star Trek: Legacy's code (above) with
  `reluva-tool pe-disasm`. The game's own `msvcp71.dll` and `msvcr71.dll`
  weren't disassembled: only their export tables were read, for the
  names.
- `tests/common/windows.cpp` (`common.unit.windows`, "msvcp71") loads it
  on Reluva's MSVCR71 and calls it as the game does: strings in the 2003
  layout, in place and on the heap, with `+=`, `find`, `substr`,
  `compare`'s operators and `erase`; an `ostringstream` with numbers,
  `float`, `endl`, `setw` and `hex`; an `istringstream` reading `int`,
  `float`, `bool`, `unsigned char`, a word through `use_facet`, an
  unsigned `short` out of range and `hex`; an `ifstream` reading a file
  of a test drive, `ignore` and `getline`, and a file missing; an
  `ofstream` writing to the drive's save folder; an `istrstream` and a
  `strstream` built inline, with a vftable built as the program builds
  its; the streams' state; the limits, the traits and `_Lockit`. Each
  layout was broken once to see the test fail.
- `common.unit.media_libraries` checks that `media-needs` counts its
  functions as bound.
- Star Trek: Legacy's start runs on it, in 1.0, 1.1 and 1.2, for over 27
  million instructions, to a fault of Reluva's folder listing, and with
  that listing fixed, through reading its settings, `db.pak` and its
  string tables
  ([running.md](../../engines/stlegacy/systems/running.md#loading-and-starting-the-program)).
- **Confidence:** published (the C++ standard); the layouts from the code unless marked.

## Used by

- **`stlegacy`**: Star Trek: Legacy's `Legacy.exe` and
  `NetworkManager.dll` import it
  ([running.md](../../engines/stlegacy/systems/running.md)).
