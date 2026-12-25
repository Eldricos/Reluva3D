# Registration entries (.reg) files

## What it is

`src/emulation/x86/reg_file.h`, `reg_file.cpp`: Registry Editor's
registration entries files, read and written as `x86::RegFile`, for the
registry the [Windows stand-ins](windows.md) keep in memory.
`Win32Process::applyRegFile` puts one in the registry, `registryFile`
takes a key and all under it out as one, and `keepRegistry` keeps what a
program changes in one
[between runs](windows.md#the-registry-kept-between-runs).

## What Reluva supports

- Both forms: `REGEDIT4`, in the ANSI code page (1252 here), and
  "Windows Registry Editor Version 5.00", in UTF-16 with its byte order
  mark. Each is read by its first line, after any blank lines, and
  written in the form the `RegFile` says.
- Keys, values, and the default value (`@`); strings, `dword:`, `hex:`
  and `hex(n):` for any other type; deletions of keys and of values.
- Text kept as Windows-1252, as the registry's stand-in keeps it, in
  either form: a version 5 file's strings, and its text types' hex
  (`REG_SZ`, `REG_EXPAND_SZ`, `REG_MULTI_SZ`), are narrowed when read and
  widened when written; what code page 1252 hasn't reads as `?`.
- **Not supported:** a file in UTF-8, or in UTF-16 without its byte order
  mark; `REGEDIT4` files read in another ANSI code page.
- A line that doesn't read is an error naming it, and nothing after it
  is read.

## The format

A file is lines, ended by CR LF (a bare LF reads as well):

```text
REGEDIT4

[HKEY_CURRENT_USER\Software\Studio\Game]
@="The default"
"Path"="C:\\GAME\\"
"Count"=dword:0000002a
"Blob"=hex:00,01,fe,ff
"Expand"=hex(2):25,54,45,4d,50,25,00
"Long"=hex:00,01,02,03,04,05,06,07,08,09,0a,0b,0c,0d,0e,0f,10,11,12,13,14,\
  15,16,17
"Gone"=-

[-HKEY_CURRENT_USER\Software\Studio\Old]
```

- **The first line** is `REGEDIT4` or `Windows Registry Editor Version
  5.00`, then a blank line.
- **A key** is its full path from its root, between brackets; a `-`
  before the path deletes the key and every key under it. A backslash at
  its end is dropped *(guessed)*. A key that isn't there is made, with
  those above it.
- **A value** is its name between quotes, or `@` for the key's default,
  then `=` and its data; spaces about the `=` are allowed. In a name or a
  string, `\\` is a backslash and `\"` a quote *(guessed)*; any other
  backslash is kept as it is.
- **The data**, by its form:

  | Form | Type |
  |---|---|
  | `"text"` | `REG_SZ` (1), with a NUL after the text |
  | `dword:` and up to eight hex digits | `REG_DWORD` (4), little-endian |
  | `hex:` and bytes, two hex digits each, after commas | `REG_BINARY` (3) |
  | `hex(2):` | `REG_EXPAND_SZ` |
  | `hex(7):` | `REG_MULTI_SZ` |
  | `hex(n):`, `n` in hex | any type `n` *(guessed)* |
  | `-` | the value deleted |

- **A long line** goes on in the next after a backslash at its end, the
  next line's leading spaces dropped *(guessed)*. What's written breaks
  a list of bytes after a comma once a line reaches 76 characters, the
  next line indented by two spaces, as Registry Editor's own files are
  laid out *(guessed)*.
- **Lines starting with `;`** are comments *(guessed)*.

What's written puts a string between quotes only where it's a `REG_SZ`
with one NUL, at its end, and no line break; another `REG_SZ` is written
as `hex(1):`. A `REG_DWORD` of four bytes is `dword:`, eight hex digits
in lower case.

## Sources and checks

- **Where the facts come from:** Microsoft's Knowledge Base article 310516,
  "How to add, modify, or delete registry subkeys and values by using a
  Registration Entries (.reg) file" (the two first lines, `[`*path*`]`,
  `"name"="type:value"`, a `REG_SZ` with no type, `[-`*path*`]` and
  `"name"=-`), as Microsoft's search results quote it, its page not
  being readable when this was written; the table of types and their
  forms (`hex`, `dword`, `hex(2)`, `hex(7)`, none for `REG_SZ`) on
  Microsoft Learn's MSDN sidebar ms954417; the types' numbers from
  "Windows registry for advanced users" (KB 256986) and `winnt.h`; and
  a `REGEDIT4` file in Microsoft's "Programming the Windows 95 User
  Interface", which has spaces about its `=`. That version 5's files are
  UTF-16 is from the same search results; reading text's hex as UTF-16
  there is *(inferred)* from it.
- **Confidence:** published unless marked.
- `tests/common/reg_file.cpp` (`common.unit.reg_file`) reads a file of
  every kind, deletions too, and one with LF ends, spaces, a comment and
  a key's backslash; a version 5 file with text in UTF-16; and refuses
  an empty file, a wrong first line, each form's first line in the
  other's encoding, odd UTF-16 and twelve lines that don't read, each
  error naming its line. It writes both forms and reads them back the
  same, checks the lines Registry Editor would write and their length,
  and a string with a NUL inside. Then a file is put in a process's
  registry, its deletions made, taken out as a file and put in another
  process the same. `common.unit.windows_profile` keeps a program's
  changes through a file. No file Registry Editor wrote has been read.

## Used by

- No engine yet: `Win32Process::keepRegistry` is there for a host to ask
  for ([windows.md](windows.md#the-registry-kept-between-runs)).
