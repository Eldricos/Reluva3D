# Windows stand-ins

## What it is

`src/emulation/x86/win32*.cpp`, `msvcrt.cpp` and `com.cpp`: a Windows
process for programs run in the [x86 emulator](README.md), with stand-ins
for the parts of Windows and the C runtime they call. DirectX, A3D and the
C++ library have pages of their own ([directx.md](directx.md),
[a3d.md](a3d.md), [msvcp60.md](msvcp60.md)).

## What Reluva supports

- **`win32.h`, `win32.cpp`: a Windows process.** It loads a DLL or an EXE
  (relocated if its preferred address is taken), binds its imports
  (functions, and variables for data imports), and runs its `DllMain`, or
  an EXE's entry point. A module is listed (`GetModuleHandleA`,
  `GetProcAddress`) before the DLLs it imports are started, as Windows
  lists it: one DLL's start-up asks its program for its exports. Where the stack and thread blocks go is the
  engine's choice (`Win32Process`'s constructor): by default first in
  memory, as the engine tests' records were made with; kept clear of
  0x400000 when an EXE is to be loaded (`loadsExe`); or at the top of
  memory (`stackAtTop`, LEGO Alpha Team's), so an EXE without relocations
  can have 0x400000. The KERNEL32
  functions a Visual C++ 6 C runtime calls are stood in for:
  - the heap and pages: `VirtualFree`'s `MEM_DECOMMIT` is kept, and pages
    committed again are zeroed, as a heap may check a block's pages are
    reserved before it releases it (Starfleet Command II's SmartHeap
    does; when every page read as committed, it never released one and
    ran out of memory);
  - the version: Windows XP, so the runtime uses the system's heap;
  - the command line (`GetCommandLineW` as well), environment and
    start-up details;
  - text conversion for code page 1252;
  - the standard handles, whose output is passed on.

  A DLL a module imports that's neither loaded nor stood in for is loaded
  from the program's files first, and started, as Windows does (Starfleet
  Command II 2.0.3.6 imports `ImportExportTable.dll` from its folder); one
  with stand-ins keeps them (its `Mss32.dll` beside it). A module's static
  TLS (`__declspec(thread)`, its TLS directory) gets a TLS slot of its own,
  its number written to the module's index variable, and each thread a
  copy of its template in that slot, `fs:[0x2C]` being the slots as on
  Windows 95. `FreeLibrary` undoes a `LoadLibraryA` (below). An import
  nothing stands in for is bound to a function that fails the run, naming
  it.
- **`win32_files.cpp`: files.** The program's Windows paths become paths on
  this machine through `mapPath`, which the engine provides. These are
  stood in for:
  - handles: `CreateFileA`, `ReadFile`, `WriteFile`, `SetFilePointer`,
    `GetFileSize`, `GetFileTime`, `GetFileType` (a file is a disk file,
    which a statically linked C runtime's `open` checks), and the 16-bit era's `OpenFile`/`_lread`;
  - searches (`FindFirstFileA` with wildcards; a name without them finds
    that one file or folder through `mapPath`, so a program's folder is
    found though its parent isn't mapped; with `writtenFolder`, what the
    program wrote to a folder, kept elsewhere, is listed with it, first,
    each name once, as the drives list their writable copies);
  - full paths (`fullPath`) with `.` and `..` resolved, from the drive's
    root or the current folder, as Windows resolves them; a name starting
    `\\` (a device's, a network path) as it is;
  - memory-mapped views: copies; on drives, a view of a writable mapping
    (`PAGE_READWRITE`) is written back to its file when it's flushed or
    unmapped, the file growing to the mapping's size, as RTPatch builds
    each file it patches in one;
  - `OPEN_ALWAYS` opens a file to change it, not to append to it, and,
    where the program writes elsewhere than it reads (a save folder),
    starts its copy as the file was; `SetFilePointer` before a file's
    start fails with `ERROR_NEGATIVE_SEEK`, which a C runtime opening a
    file with `"a+"` checks for (Starfleet Command II 2.0.3.6 opens
    `Above8BitTextures.txt` so);
  - on drives, `MoveFileExA` (replacing a file with
    `MOVEFILE_REPLACE_EXISTING`; with no new name, deleting it now),
    `GetShortPathNameA` (names as they are), `GetTempPathA` (`tempFolder`),
    `SetFileTime` (the host file keeps its times), and the file API mode
    (ANSI);
  - the current folder;
  - the drives: C: and a CD-ROM drive, whose volume label the engine sets
    so a game's CD check passes; `GetVolumeInformationA` and `W` answer
    for a volume's root alone (`C:\\`), as Windows does, and fail with
    `ERROR_DIR_NOT_ROOT` for a folder.
- **`win32_wide.cpp`: KERNEL32's UTF-16 file functions** (`CreateFileW`,
  `FindFirstFileW`, `GetFileAttributesW`, `GetCurrentDirectoryW` and the
  like), done by their ANSI twins: the strings converted (characters past
  code page 1252's first 256 become `?`), the ANSI stand-in called, its
  results converted back, so the two behave the same.
- **`win32_exceptions.cpp`: structured exceptions.** `RaiseException`
  builds the `EXCEPTION_RECORD` and the x86 `CONTEXT` below the stack and
  calls the handlers registered at `fs:[0]` in turn: one that goes on with
  the program (`ExceptionContinueExecution`) has the context's registers
  put back, one that searches on passes to the next, and with none left
  the run ends, naming the exception (`describeException`).
  `RtlUnwind` calls each handler up to its target frame with
  `EXCEPTION_UNWINDING`, takes each off the chain, and returns to its
  caller. A handler is called by pointing the program's stack and `eip`
  at it, with a native function as its return address, not by a nested
  `Cpu::call`: a handler that catches jumps to its catch's continuation
  itself, so nothing is left behind on the host's side, however many
  exceptions are thrown. A load or store of the program's own code
  outside memory is raised the same way, as Windows raises it:
  `EXCEPTION_ACCESS_VIOLATION` at the instruction, the registers as
  before it, with the address (`Cpu::memoryFaulted`). Whether it read or
  wrote isn't told: 0 (read) is given. Only at the outermost run, not in
  code a native called (a handler jumping away would skip the native's
  frames on the host), and only with a handler registered: otherwise the
  run ends as before. `exceptionRaised` tells the engine of each one
  raised. Visual C++'s `throw`, `catch`, `__try` and `__except`, in a
  program's own C runtime, are built on these.
- **`msvcrt.h`, `msvcrt.cpp`: MSVCRT.dll**, for programs that link
  Visual C++'s C runtime dynamically, written from Microsoft's
  documentation of each function:
  - memory, strings and characters (the "C" locale), the multi-byte ones
    as the single-byte ones (code page 1252), and the wide ones a program
    of the time asks for (`wcslen`, `wcsncpy`);
  - low-level I/O on descriptors (`_sopen`, `_open_osfhandle`, `_read`,
    `_write`, `_lseek`, `_chsize`, `_close`), not translating text
    mode's line ends; `_fullpath`; `bsearch` with the program's
    comparison;
  - numbers, and Visual C++'s `rand` (so random choices come out as they
    did);
  - maths, including the `_CI` functions that take their operands on the
    x87 stack, `_ftol` and `_controlfp`;
  - `printf` and `scanf` formatting, and `FILE` files over the process's
    file handles;
  - `_stat` with Visual C++ 6's structure, and time;
  - the start-up helpers (`__getmainargs`, `_initterm`, its variables);
  - `_EH_prolog`'s exception frame, and the `exception` class.

  Throwing a C++ exception through these stand-ins (`_CxxThrowException`),
  or reaching their exception handler, ends the run naming the type
  thrown: they don't raise it for `win32_exceptions.cpp` to dispatch yet.
- **`win32_system.cpp`: the system.** System information (one Pentium
  II-class processor, 256 MB), the performance counter (microseconds), the
  tick count (`GetTickCount`, `timeGetTime`: `milliseconds`, by default
  the time since the host machine started, as Windows counts, not since
  the program did: Starfleet Command II keeps such counts in its campaign
  saves, and with every run starting at 0 a loaded campaign's next
  mission never started), the date and time (`GetLocalTime`, `GetSystemTime` and their FILETIME
  conversions) by `wallClockMicros` (the host's unless the engine fixes
  it), in UTC with no time zone,
  `MulDiv`, the computer's name, and `GetDateFormatA`/`GetTimeFormatA` with
  English (United States) pictures. There's one thread, so critical
  sections do nothing, `Sleep` returns at once and a wait on an event finds
  it signalled.
- **`win32_desktop.cpp`: the rest of the desktop.** Global memory as
  fixed blocks (a handle is its address), interlocked operations,
  `lstrlenA`, the locale (English (United States), code page 1252:
  `GetLocaleInfoA`/`W` give the code pages the C runtime asks for),
  `CompareStringA`/`W` (with `NORM_IGNORECASE`), `VirtualQuery` (in a
  `VirtualAlloc` block, its run of committed or decommitted pages, the
  decommitted as `MEM_RESERVE`; elsewhere one committed read-write page), the window's menus as empty handles,
  rectangles, the focus and the active window as one, and GDI's text and
  blits as calls that draw nothing. Where a game would get a feature
  Reluva hasn't, it gets Windows' answer when it isn't there: no other
  copy running (`OpenMutexA`), no program started (`CreateProcessA`,
  `WinExec`) or opened, the file dialogs cancelled
  (`CommDlgExtendedError` 0), no clipboard, no display mode but the one
  it's in, no serial port or console to set up, an event log written to
  nowhere. The INI files (`GetPrivateProfileStringA`, `...IntA`, in
  `win32_files.cpp`) are read as Windows reads them: names without
  case, the value trimmed and unquoted, a comment after it kept, a file
  named without a path in the Windows folder; and written
  (`WritePrivateProfileStringA`): a key changed keeping its name as the
  file has it, added at its section's end, the section at the file's, a
  key or a whole section deleted.
  Also: `lstrcpyA`, `lstrcatA`, `LocalFree`, `IsDBCSLeadByte` (code page
  1252 has no lead bytes), `Beep` (no speaker), `ExpandEnvironmentStringsA`
  (the environment is empty, so the text as it is), the temporary folder
  (`tempFolder`, which an engine maps where it can write) and its files
  (`GetTempFileNameA`), `GetShortPathNameA` (the long path, as Windows
  gives it where it keeps no short names), `GetFileInformationByHandle`,
  this process's memory read (`ReadProcessMemory`), the desktop's work
  area (`SystemParametersInfoA`), `GetMessageA` (`PeekMessageA`'s, waiting),
  and DIB sections (`CreateDIBSection`: their pixels' memory, not drawn).
  Refused as Windows refuses what it doesn't have: named events and
  mappings to open (none is named here), a view at a chosen address
  (`MapViewOfFileEx`), a thread's registers (`GetThreadContext`), a DIB's
  colours.
- **`win32_user.cpp`: USER32 and GDI32.** Window classes and windows, kept
  as records (procedure, place, size, visibility) that the engine can show
  as it likes. Making one sends `WM_NCCREATE` and `WM_CREATE`. Showing it
  first activates it (`WM_ACTIVATEAPP`, `WM_ACTIVATE`, `WM_SETFOCUS`).
  Windows hooks (`SetWindowsHookExA`) are given a handle and never
  called, input coming as messages. `wsprintfA` and `wvsprintfA` format as
  printf does. The console's `WriteConsoleA` passes its text on.
  Other pieces:
  - one message queue, which the engine posts its input to and
    `PeekMessageA` reads, calling `idle` when it's empty;
  - `DispatchMessageA`, and `TranslateMessage`, which types what a US
    keyboard does, Shift giving capitals and the symbols over the digits
    and punctuation;
  - a window's longs (`GetWindowLongA`, `SetWindowLongA`): its procedure,
    which a program subclasses by setting it, then calling the one it
    replaced with `CallWindowProcA`; its styles; any other index kept as
    it's set;
  - `DefWindowProcA` destroys a window it's asked to close;
  - frames and captions are Windows 98's sizes;
  - the mouse pointer, and the desktop's size and colour depth, which the
    engine sets;
  - `MessageBoxA` is reported and answered so the program goes on.
- **`win32_registry.cpp`: the registry and COM.** An in-memory registry,
  seeded with the installed locales. The engine can add an installer's
  values and hear of the program's writes, and of its deletes
  (`RegDeleteValueA`; `RegDeleteKeyA`, which, as Windows NT's, doesn't
  delete a key with keys under it). `CoCreateInstance` asks the
  engine's `createComObject`; with none, no class is registered.
- **`com.h`, `com.cpp`: COM objects.** An interface is a table of method
  names and argument counts. `ComHost` builds its vtable of native
  functions in the program's memory, and makes the interface pointers,
  each dispatching to a C++ `ComObject`.
  - QueryInterface, AddRef and Release are done here: an object is freed
    when its count reaches 0.
  - A method an object doesn't stand in for ends the run, naming it.
- **Input** (`win32_user.cpp`): the engine passes the mouse and keyboard
  to the process with `mouseMoveTo`, `mouseButton`, `mouseWheel` and
  `key`.
  - They become window messages to the main window (`WM_MOUSEMOVE`,
    button presses, double clicks for classes with `CS_DBLCLKS`,
    `WM_KEYDOWN`/`WM_KEYUP` with the scan code in lParam).
  - They also update the pointer (within `ClipCursor`'s rectangle) and
    what `GetAsyncKeyState` reports at once. `GetKeyState`, and Shift for
    `TranslateMessage`, go by the key messages the program has taken
    from its queue, as Windows has them: a program behind on its
    messages still sees Shift down for a capital typed with it. With
    the live state instead, Starfleet Command II typed a CD key's
    capitals as small letters headless, and a saved game's name came
    out mixed.
  - `rawInput` listeners (DirectInput) hear the same movements, buttons
    and keys.
  - `VkKeyScanA` gives the virtual key that types a character on a US
    keyboard, Shift in its high byte (`]` 0xDD, `` ` `` 0xC0, `?` 0x1BF),
    -1 for none (Starfleet Command II asks it for `-` and `=` each frame).
    `MapVirtualKeyA` turns a virtual key into its scan code (0), a scan
    code into its virtual key (1, or 3 with left and right Shift, Ctrl and
    Alt apart), or a virtual key into the character it types unshifted
    (2, letters in capitals). Starfleet Command II turns each key with no
    name of its own into its character that way, as its bindings name
    them; given the virtual key back unchanged, its punctuation keys (`]`
    and `[` for the game's speed, the backquote for the nearest enemy)
    did nothing.
- Threads (`_beginthread`) take turns with the main thread, so no two
  ever run at once (`Win32Process::startThread`, `runThreads`):
  - Each has its own registers, stack and thread information block (a
    `Cpu::Context`).
  - When the main thread calls `Sleep`, `PeekMessage` or `GetMessage`,
    each thread that's due runs (`Cpu::resume`).
  - A thread runs until its own `Sleep`, which yields (`Cpu::yield`)
    until its wake time, or until it ends (`_endthread`, or returning from
    its function).
  - Code a thread shares with the main thread is never run by both at
    once, so the critical sections can stay no-ops. `testThreads` checks
    the turns.
- `LoadLibraryA` loads a DLL from the program's files (through
  `mapPath`) and runs its start-up, or counts another load of one already
  there. `FreeLibrary` undoes a load; at the last, the DLL's `DllMain` is
  told it's leaving (`DLL_PROCESS_DETACH`, 0) and it's unmapped, so a later
  `LoadLibraryA` maps it again and starts it afresh, as Windows does. What
  a DLL imported, and modules not loaded by `LoadLibraryA` (the program,
  its imports, the stand-ins), stay. Starfleet Command II loads each of its
  missions to list it, frees it, and loads it again to play it; without
  unloading, all 104 stayed loaded and a mission was played with what its
  listing left behind. `testDllUnload` loads a DLL built in the test twice,
  frees it twice (its `DllMain` told of each), and loads it again.
  `GetProcAddress` reports the names it can't find to `output`.

### Drives (`addDrive`)

For a program that expects drive letters of its own (Need for Speed III
installs to C: and reads its CD on D:), instead of `mapPath`. The first
drive added puts its own stand-ins for files, folders and drives in
place of those above; `mapPath` then finds files on the drives too
(`LoadLibraryA`, the C runtime's). Each drive letter the program sees is
a host folder:

- names are matched ignoring case;
- what the program writes can be kept in a folder of its own
  (`Drive::writable`), so the game's folder stays as it was; a file
  changed is copied there first, and a search lists both;
- a CD drive is read-only, with its label and serial;
- the stand-ins cover files (`CreateFileA` with each disposition's errors,
  a new file only in a folder that's there, `NUL`), searches, folders,
  drives, volume labels, free space and read-only file mappings;
- handles are kernel objects (`addHandle`, `object<T>`), from 0x10000000;
- `COM1` to `COM9` are devices the engine provides (`openSerialPort`, a
  `DeviceObject`), read plainly or overlapped: an overlapped read with
  nothing there is left pending, its event signalled when there is, the
  bytes taken by `GetOverlappedResult`.

### Fibers (`useFibers`)

For a whole program whose threads wait on each other, instead of the
turns above. The program's threads take turns on the one processor. Each
runs on a fiber of its own (`src/emulation/x86/fiber.h`: ucontext on
Linux and macOS, Windows' own fibers there), with its own stack and
information block, all on the caller's host thread; only the one holding
the turn runs, and the processor's context (`Cpu::saveContext`) changes
with it. Being on one host thread, the whole program is copied by a
`fork()`. As on Windows:

- the runnable thread of highest priority runs, in turn with those of
  the same priority;
- one that wakes a thread of higher priority hands over at once;
- otherwise they change over when one waits, and every few thousand
  instructions (`slice`), so that a thread polling a variable lets the
  others run.

`useFibers` puts their stand-ins in place: threads, events, mutexes,
semaphores, critical sections, the waits, thread-local storage (the TLS array at the
block's 0xE10, as Windows 95's), `Sleep`, `ExitProcess`, and the
multimedia timer (`timeSetEvent`), whose callbacks run on one timer
thread of time-critical priority, as WINMM's do. `run` runs an
executable's entry point on the main thread until it ends the process.

### Snapshots (`serveSnapshot`)

A program on fibers kept where it is, to go on from there as often as
asked (`src/emulation/x86/snapshot.h`): a tool calls it at a point the
program can go on from (a frame shown), and each request is served by a
`fork()` of the process, which runs on with input of its own while the
first waits for the next. Requests are files in a folder (`<name>.request`,
its lines the arguments), the child's output goes to `<name>.out`, and
`<name>.done` says how it ended. Before forking, the Direct3D stand-in's
drawing threads are ended (`DirectX::endDrawThreads`; they start again
with the next draw), and everything buffered is written out. Each child
opens again the files the program has open (`hostFiles`), at the same
place, as a forked process otherwise shares their offsets with the
others; it gets a copy of the folder the program writes to, and opens
those there from its copy. Sockets stay shared. POSIX only: Windows has
no `fork()`, and there it returns nothing.

### Executables

- an EXE is loaded at 0x400000, which is kept clear (`loadsExe`);
- its name, folder and command line are set by the engine (`setProgram`,
  `setCommandLine`);
- zero-filled sections are left as zeros whatever raw size the file
  gives them (Watcom's linker gives one);
- resources can be read (`findResource` in `src/common/pe.cpp`: the
  version information, for one);
- `VirtualProtect` succeeds (every page is readable and writable);
- a library a program loads can be a set of native functions under its
  exports' names: `src/emulation/x86/glide/glide2_x86.h` serves 3dfx's
  `glide2x.dll` so, reading the structures its arguments point at from
  guest memory ([the Glide stand-in](../graphics/glide.md)).

## Sources and checks

- **Where the facts come from:** Microsoft's published API documentation,
  each function as it's documented.

- **How it's checked:** the tests (`common.unit.windows`) call the
  stand-ins as a program would.
- They call MSVCRT's and the file stand-ins:
  - strings;
  - `rand`'s sequence;
  - `sscanf` and `sprintf`;
  - `_ftol` and `_CIpow` on the x87 stack;
  - `_EH_prolog`'s frame;
  - `fopen` relative to the program's folder;
  - a mapped view, a search, an exact name found, and the CD's label;
  - the UTF-16 twins (a file opened through a `.` in its path, a search,
    the current folder) and volumes by their roots alone;
  - `MulDiv`'s rounding, date and time text, the performance counter.
- `testMoreStandIns` checks those added for imports no game had called
  yet: strings, memory read, INI files written and deleted from, temporary
  files, a file's information, the registry's deletes, the C runtime's
  descriptors and `bsearch`, `GetMessageA`, DirectDraw's own clipper and
  DirectSound's absence. `testWinsock2` connects two sockets on the
  machine's loopback through WS2_32 ([winsock.md](winsock.md)).
- It makes a window with a native window procedure and checks the
  messages it gets, the queue, frame sizes, closing, and subclassing. It also checks
  the registry's keys, values, sizes and enumeration, and
  `CoCreateInstance`.
- `testExceptions` raises exceptions under handlers assembled in the test:
  one that goes on with the program, its context changed; one that
  searches on and one that catches, unwinding the first and jumping to its
  continuation; one nothing handles, which ends the run; and a read
  outside memory, raised as an access violation to a handler that skips
  it, and with no handler, ending the run.
- `testInput` checks the messages input becomes, double clicks, key
  states and `ClipCursor`. It also checks DirectInput's mouse (its state,
  its movement since the last read, its buffer) and keyboard.
- `testPatcherCalls` opens with `OPEN_ALWAYS` a file only the install
  has (its copy starting as it was), seeks before its start
  (`ERROR_NEGATIVE_SEEK`), converts a SYSTEMTIME to a FILETIME and back,
  reads the wide command line and formats with `wvsprintfA`; then, on a
  drive, writes a file through a writable mapping and moves it over
  another with `MoveFileExA`. Static TLS and the DLLs a module imports
  were checked by running Starfleet Command II 2.0.3.6, which needs both.
- `testDesktop` reads an INI file (case, spaces, quotes, a comment kept,
  a default, a value cut to fit, a name without a path not found in the
  game's folder), resizes a global block keeping its bytes, compares
  strings with and without case, reads a locale's code page and the
  system folder (wide), sets the focus, and is refused a program, a file
  dialog and the clipboard.
- **Confidence:** published unless marked.

- `tests/common/drives.cpp` (`common.unit.drives`) checks the drives'
  paths, a new file's folder, a serial port read plainly and overlapped,
  and semaphores.

## Used by

- **`idtech3`**: Star Trek: Voyager - Elite Force's single-player DLLs
  ([single-player.md](../../engines/idtech3/games/stvef/systems/single-player.md)).
- **`netimmerse`**: LEGO Alpha Team's whole program
  ([running.md](../../engines/netimmerse/games/legoalphateam/systems/running.md)).
- **`awe`**: Murder on the Orient Express's `granny2.dll` and `binkw32.dll`,
  run by its tools to check Reluva's own decoders against them.
- **`nfs`**: Need for Speed III's whole program, on drives, with host
  threads ([the game's threads](../../engines/nfs/games/nfs3/systems/threads.md)).
