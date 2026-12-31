# Windows stand-ins

## What it is

`src/emulation/x86/win32*.cpp`, `wide_text.cpp`, `msvcrt.cpp`, `msvcr7*.cpp`
and `com.cpp`: a Windows process for programs run in the
[x86 emulator](README.md), with stand-ins for the parts of Windows and the C runtime they call. DirectX, A3D and the
C++ library have pages of their own ([directx.md](directx.md),
[a3d.md](a3d.md), [msvcp60.md](msvcp60.md), [msvcp71.md](msvcp71.md)).

## What Reluva supports

- **`win32.h`, `win32.cpp`: a Windows process.** It loads a DLL or an EXE
  (relocated if its preferred address is taken), binds its imports
  (functions, and variables for data imports), and runs its `DllMain`, or
  an EXE's entry point. Where the stack and thread blocks go is the
  engine's choice (`Win32Process`'s constructor): by default first in
  memory, as the engine tests' records were made with; kept clear of
  0x400000 when an EXE is to be loaded (`loadsExe`); or at the top of
  memory (`stackAtTop`, LEGO Alpha Team's), so an EXE without relocations
  can have 0x400000. The KERNEL32
  functions a Visual C++ 6 C runtime calls are stood in for:
  - the heap and pages, and `LocalAlloc`'s blocks, all fixed (a movable
    block's handle is its address) and zeroed;
  - the version: Windows XP, so the runtime uses the system's heap;
  - the command line, environment and start-up details;
  - text conversion for code page 1252;
  - `CompareStringA` and `CompareStringW`, character by character
    rather than by Windows' word sort: the locale is ignored, and of the
    flags only `NORM_IGNORECASE` (Latin-1's letters) counts, so "abc"
    sorts after "ABC" as it wouldn't on Windows;
  - the standard handles, whose output is passed on.

  An import nothing stands in for is bound to a function that fails the
  run, naming it. `binding` says what an import would be bound to,
  without loading anything.
- **`win32_files.cpp`: files.** The program's Windows paths become paths on
  this machine through `mapPath`, which the engine provides. These are
  stood in for:
  - handles: `CreateFileA`, `ReadFile`, `WriteFile`, `SetFilePointer`,
    `GetFileSize`, `GetFileTime`, and the 16-bit era's `OpenFile`,
    `_lread`, `_hread`, `_hwrite` and `_llseek`; every file opened is
    reported (`fileOpened`), whichever way; `GetFileType` says a file is
    on a disk (a C runtime closes a handle of no known type at once);
  - searches (`FindFirstFileA` with wildcards);
  - memory-mapped views: copies, as these programs only read them;
  - the current folder;
  - the drives: C: and a CD-ROM drive, whose volume label the engine sets
    so a game's CD check passes.
- **`msvcrt.h`, `msvcrt.cpp`: MSVCRT.dll**, for programs that link
  Visual C++'s C runtime dynamically, written from Microsoft's
  documentation of each function:
  - memory, strings and characters (the "C" locale);
  - numbers, and Visual C++'s `rand` (so random choices come out as they
    did);
  - maths, including the `_CI` functions that take their operands on the
    x87 stack, `_ftol` and `_controlfp`;
  - `printf` and `scanf` formatting, and `FILE` files over the process's
    file handles;
  - `_stat` with Visual C++ 6's structure, `remove`, and time;
  - a `FILE`'s `_flag` word (offset 12) kept as Visual C++ 6's is: read,
    write and `+` as `fopen` opens it, end of file and error after each
    read and seek, for a program that reads the word itself rather than
    calling `feof`;
  - the start-up helpers (`__getmainargs`, `_initterm`, its variables);
  - `_EH_prolog`'s exception frame, and the `exception` class.

  Exceptions, and `longjmp`, are in [exceptions.md](exceptions.md).
- **`msvcr7*.cpp`: MSVCR70.dll and MSVCR71.dll**
  ([below](#visual-c-nets-runtimes-msvcr70-and-msvcr71)).
- **Memory** (`win32.cpp`): `VirtualAlloc`'s blocks, which `VirtualQuery`
  and `VirtualQueryEx` describe (a block's pages committed, a module's as
  its image, other memory of the process committed, the rest free);
  `VirtualLock` and `VirtualProtect` need nothing, as every page is
  readable and writable and stays in memory. `GlobalSize` gives a
  block's size.
- **`win32_system.cpp`: the system.** System information (one Pentium
  II-class processor, 256 MB), the performance counter (microseconds),
  `MulDiv`, the computer's name, `GetDateFormatA`/`GetTimeFormatA` with
  English (United States) pictures, and `GetProfileStringA`: WIN.INI
  holds nothing, so each key reads as its default. The time and the time zone are the
  host's (`GetLocalTime`, `GetSystemTime`, `GetTimeZoneInformation`,
  `FileTimeToLocalFileTime`, `FileTimeToSystemTime`). No console can be
  made; what's written to one goes to `output`. The environment stays
  empty: `SetEnvironmentVariableA` is accepted, not kept. There's one thread, so critical
  sections do nothing, `InterlockedExchange` is a plain exchange, `Sleep` returns at once and a wait on an event finds
  it signalled. No other program can be run: `WinExec` and `LoadModule`
  fail with `ERROR_FILE_NOT_FOUND`, as for a program that isn't there,
  saying so to `output`. `DebugBreak` ends the run, naming it, there being
  no debugger. Besides:
  - code page 1252 has no lead bytes (`IsDBCSLeadByte`);
  - the global atom table (`GlobalAddAtomA`, `GlobalFindAtomA`,
    `GlobalDeleteAtom`): names from 0xc000, matched ignoring case and
    counted, and `#123` the integer atom 123;
  - `FormatMessageA` gives a few system errors' text, as English Windows
    words them (codes 0, 2, 3, 5 and 8), or a caller's format string, its
    inserts left as they are, into a buffer or a block of its own. A
    module's message table isn't read;
  - `FileTimeToDosDateTime`, for 1980 to 2107;
  - `GetPrivateProfileStringA` reads an INI file of the program's through
    `mapPath`, a name without a folder being in `C:\WINDOWS`: a key, a
    section's keys, or the sections. A key that isn't there reads as its
    default.
- **`win32_user.cpp`: USER32 and GDI32.** Window classes and windows, kept
  as records (procedure, place, size, visibility) that the engine can show
  as it likes. Making one sends `WM_NCCREATE` and `WM_CREATE`. Showing a
  top-level window the first time activates it (`WM_ACTIVATEAPP`,
  `WM_ACTIVATE`, `WM_SETFOCUS`), whether by `ShowWindow` or by making it
  with `WS_VISIBLE`, as Windows does: Jedi Knight makes its window visible
  and waits for the activation before it starts. Other pieces:
  - the active window and the focus (`SetFocus`, with `WM_KILLFOCUS` and
    `WM_SETFOCUS`), and window longs (`GetWindowLongA`, `SetWindowLongA`:
    the procedure, style, identifier and user data);
  - `GetWindow` and `GetTopWindow` among windows in the order they were
    made, and `GetClassInfoA` for a class's style and procedure;
  - a message queue for each thread. A message posted to a window goes to
    the thread that made the window, the engine's input included. One
    posted with no window goes to the thread that posts it, or to the
    thread named (`PostThreadMessageA`). `PeekMessageA` reads the running
    thread's, calling `idle` when it's empty; `GetMessageA` waits for a
    message (calling `idle`, and letting other threads run), and gives up
    when the process is ending; `WaitMessage` waits for one, or for the
    shortest timer's period; `MsgWaitForMultipleObjects` waits for its
    objects or a message of a kind the mask asks for that no
    `GetMessageA` or `PeekMessageA` has seen yet (`QS_SENDMESSAGE`: one
    sent from another thread), as Windows does. Waking for a message
    already seen would leave a loop of `MsgWaitForMultipleObjects` and
    `PeekMessageA` with `PM_NOREMOVE` never seeing its objects signalled;
  - `SendMessageA` to a window of the running thread calls its procedure
    at once. To one of another running thread, the sender waits, while
    still answering messages sent to it. The window's own thread runs
    the procedure in its next `GetMessageA`, `PeekMessageA` or
    `WaitMessage`. Run on the sender instead, it would race the window's
    own thread: Jinx at the Sphinx tears its stage down that way when
    quitting;
  - `SendNotifyMessageA` sends at once to a window of the running thread,
    and posts to another's; `ReplyMessage` doesn't answer a send early
    (the sender has its answer when the procedure returns);
    `AttachThreadInput` needs nothing, the input being the engine's;
  - `EnumThreadWindows` lists a thread's top-level windows, in the order
    they were made, and `GetWindowThreadProcessId` gives a window's
    thread;
  - window properties (`SetPropA`, `GetPropA`, `RemovePropA`) by name,
    ignoring case, or by atom;
  - `CloseWindow` and `OpenIcon` minimize and restore a window, showing
    nothing; `MapWindowPoints` moves points between windows' client
    areas and the screen;
  - `ChangeDisplaySettingsA` sets the desktop's size and depth to what
    it's asked (unless `CDS_TEST`), from 320 by 200 up, at 8, 16, 24 or
    32 bits; `EnumDisplaySettingsA` lists 640 by 480, 800 by 600 and 1024
    by 768, at 8, 16 and 32 bits and 60 Hz, and gives the mode it's in;
  - `DispatchMessageA` and `TranslateMessage` (a key that types makes
    `WM_CHAR`: letters, digits, the marks and the keypad's, unshifted, as
    on a US keyboard);
  - window timers (`SetTimer`, `KillTimer`);
  - no menu bar (`GetMenu`, `SetMenu`, `DrawMenuBar`); painting (`RedrawWindow`)
    and the window's being at the front (`SetForegroundWindow`) need
    nothing;
  - `DefWindowProcA` destroys a window it's asked to close, and answers
    `WM_SETCURSOR` as Windows documents it: a child's parent is asked
    first, and over the client area the class's cursor is set;
  - `SetCursor` keeps the cursor it's given (`cursor()`, and
    `cursorResource()` for the number `LoadCursorA` was given), starting
    from the arrow; nothing draws it, so an engine shows or hides the
    host's pointer by it;
  - frames and captions are Windows 98's sizes;
  - the mouse pointer, and the desktop's size and colour depth, which the
    engine sets;
  - `MessageBoxA` and `MessageBoxW` are reported and answered so the
    program goes on;
  - nothing is ever waiting to be painted (`GetUpdateRect`, `BeginPaint`),
    and the desktop is a window of its own (`GetDesktopWindow`);
  - COMCTL32's `InitCommonControls`, by its ordinal, does nothing;
  - `LoadStringA` reads the module's string table resources, from its
    image in memory, as Latin-1 ('?' beyond);
  - `GetKeyboardState` says which keys the engine holds down;
  - `wsprintfA` and `wvsprintfA` format as MSVCRT's `sprintf` does (a superset of its
    conversions: it would print no floating point), at most 1024 bytes;
  - a window's text: `SetWindowTextA`, `GetWindowTextA`,
    `GetWindowTextLengthA`; `GetParent`; `DestroyWindow` destroys a
    window's children with it.
- **`win32_dialog.cpp`: dialog boxes.** Made from their templates
  (`DLGTEMPLATE` and `DLGTEMPLATEEX`), a resource of the module's
  (`CreateDialogParamA`, `DialogBoxParamA`) or in memory (their
  `Indirect` forms), as windows of class `#32770` with their controls
  (buttons, edits, statics, list and combo boxes) as child windows; the
  program's dialog procedure gets `WM_INITDIALOG` and `WM_COMMAND`, and
  reads and sets the controls: `GetDlgItem`, `GetDlgCtrlID`,
  `SendDlgItemMessageA`, `Set`/`GetDlgItemTextA`, `Set`/`GetDlgItemInt`,
  `CheckDlgButton`, `IsDlgButtonChecked`, `CheckRadioButton`, and the
  controls' messages (text, `BM_GETCHECK` and `BM_SETCHECK`, list and
  combo boxes' strings and choice). Dialog units are pixels by MS Sans
  Serif's average size where the template names a font (6 by 13), the
  system font's otherwise (8 by 16).
  - Nothing is drawn. The engine is told of each dialog, its caption and
    controls (`Win32Process::dialogBox`); unset, they go to `output`.
  - A modal dialog (`DialogBoxParamA`) is answered at once: by the
    button `dialogBox` names, else its default button (the one marked
    `BS_DEFPUSHBUTTON`, or IDOK), as a player pressing Enter would; if
    that doesn't end it, IDCANCEL; if nor that, it ends as cancelled. It
    returns what the procedure gave `EndDialog`.
  - A modeless one runs as the program runs: `IsDialogMessageA` takes
    the messages for it and its controls, Enter pressing its default
    button and Escape IDCANCEL; `EndDialog` hides it.
- **`win32_gdi.cpp`: GDI's device contexts, fonts and text, bitmaps and
  palettes.** A device context draws into a bitmap in the program's
  memory: DirectDraw's surfaces hand them out (`GetDC`), through
  `createDeviceContext`, with how a colour becomes a pixel and back
  (`GdiBitmap`). A window's (`GetDC`, `BeginPaint`) draws into a surface
  of 32 bits a pixel the size of its client area, made anew when the
  window's size changes; after each blit into it (`BitBlt`, `StretchBlt`,
  `StretchDIBits`) the engine is given the client area's pixels
  (`Win32Process::windowDrawn`): a game windowed shows its frames so. The
  desktop's (`GetDC(0)`) draws nowhere; it reads as the engine's
  `desktopPixels` gives the screen, else as black. Fonts
  (`CreateFontA`) keep their height; `TextOutA` draws in Reluva's built-in
  bitmap font scaled to it, in the text colour, over the background colour
  unless the mode is transparent, as does `ExtTextOutA`, with its opaque
  and clipping rectangle; `GetTextExtentPoint32A` and
  `GetTextExtentPointA` measure in the same font. The letters' shapes aren't the font's: no font of
  Windows is at hand. Besides:
  - memory device contexts (`CreateCompatibleDC`, `DeleteDC`) draw into
    the bitmap selected into them;
  - bitmaps are of 8, 16, 24 or 32 bits: `CreateDIBSection` (BI_RGB, or
    BI_BITFIELDS's masks; its colour table as RGBQUADs or, with
    DIB_PAL_COLORS, indices into the context's palette), and
    `CreateCompatibleBitmap`, as the context's bitmap is, else of the
    desktop's depth (16 bits being 5-6-5). A memory context that has no
    bitmap yet gives the desktop's depth too, where Windows would make a
    monochrome bitmap. A file mapping given to `CreateDIBSection` isn't
    shared: the pixels are in memory of their own;
  - `BitBlt`, `StretchBlt` and `StretchDIBits` (a bottom-up DIB's source
    measured from its lower left corner) convert between depths and
    colour tables, scale by the nearest pixel whatever
    `SetStretchBltMode` keeps, and mirror where the signs of the widths or
    heights differ. Raster operations are the ternary table, but those
    that use a brush's pattern fail: a blit doesn't take the context's
    brush;
  - brushes: solid ones and the stock ones, selected into a context
    (`SelectObject`). `FillRect` fills with a brush or a system colour's
    index + 1; `PatBlt` fills with the context's brush (`PATCOPY`), or
    inverts (`DSTINVERT`, and `PATINVERT` with white), or makes black or
    white. Its other operations fail;
  - regions are rectangles (`CreateRectRgn`). The one `SelectClipRgn`
    gives a context bounds `FillRect` and `PatBlt`, and the window origin
    (`SetWindowOrgEx`) moves them; blits and text don't take either yet.
    `SetTextAlign` is kept and given back, but text is drawn from its top
    left whatever it says;
  - `GetObjectA` describes a bitmap (a DIB section's `DIBSECTION`, if
    there's room, with its pixels' address), a palette, a font, a brush
    or a pen; `GdiSetBatchLimit` keeps the limit, every call being drawn
    at once;
  - pattern brushes (`CreatePatternBrush`, `CreateDIBPatternBrushPt` with
    a colour table of its own) fill with `FillRect` and `PatBlt`'s
    PATCOPY, 8 by 8 pixels of the bitmap at most, from the corner of what's
    drawn into (`common.unit.wing`);
  - `GetDIBits` gives a bitmap's format, or its scan lines in 16, 24 or
    32 bits (8 only from an 8-bit bitmap: colours aren't reduced to a
    table);
  - palettes: `CreatePalette`, `SelectPalette`, `GetNearestPaletteIndex`,
    `AnimatePalette` (only PC_RESERVED entries change),
    `GetPaletteEntries`, `SetPaletteEntries`, and an 8-bit DIB section's
    `SetDIBColorTable` and `GetDIBColorTable`. `RealizePalette` maps every
    entry on a desktop of 8 bits, where `GetSystemPaletteEntries` then
    gives them, and none above, where `GetSystemPaletteUse` says
    SYSPAL_ERROR; at 8 bits it's SYSPAL_STATIC. A palette realized
    doesn't change how a DirectDraw surface's context matches colours.
- **`win32_gdi_era.cpp`: GDI as games of Windows 3.1's time use it**, for
  an engine that calls `Win32Process::useEraGdi()` before its program
  runs. Without it, everything above holds. With it:
  - lines and shapes (`LineTo`, `Polyline`, `Polygon`, `PolyPolygon`,
    `Rectangle`, `RoundRect`, `Ellipse`, `Arc`, `Pie`, `Chord`, by
    [GDI's shapes](../graphics/shapes.md)), `SetPixel` and `GetPixel`,
    flood fills, pens, `SetROP2` and `SetPolyFillMode`;
  - hatched brushes, and ones with a bitmap or a DIB for a pattern;
    `BitBlt`, `StretchBlt`, `StretchDIBits` and `PatBlt` take them in
    every raster operation. A solid brush is its nearest colour, not
    dithered;
  - bitmaps of 1 and 4 bits: `CreateBitmap`, `CreateDIBitmap`,
    `LoadBitmapA`, `SetDIBits`, `SetDIBitsToDevice` and the calls above.
    A monochrome one becomes the text and background colours when blitted
    to colour; the other way, the background colour becomes 1. RLE DIBs
    fail;
  - clipping, the window's and viewport's origins and `SetTextAlign` hold
    for all drawing, and `SaveDC` and `RestoreDC` keep them.
    Clipping is a rectangle, and `MM_TEXT` the only mapping mode;
  - `DrawTextA`, `GetTextMetricsA`, `CreateFontIndirectA`,
    `GetCharWidthA` and `GetTextFaceA`, of the built-in font;
  - with `screenBits` 8, windows and bitmaps made for them hold slots of
    one [system palette](../graphics/system-palette.md): `RealizePalette`
    fits a palette in and sends WM_PALETTECHANGED, a window is sent
    WM_QUERYNEWPALETTE as it's activated, and `AnimatePalette` shows at
    once. `UpdateColors` changes nothing: a window behind keeps its slots
    until it draws again. DirectDraw's palettes stay apart.
- **For other stand-ins** (`win32.h`): `registerWindowClass` registers a
  class whose procedure is a native function, as
  [MCIWnd](mciwnd.md)'s is, and `drawIntoWindow` draws pixels into a
  window's client area as a blit there would.
- **Other pieces:** `OpenFileMappingA` finds no mapping by name (they
  have none), and `MapViewOfFileEx` maps a view as `MapViewOfFile` does
  where no address is asked for; `OpenProcess` opens only the program's
  own process, and `CreateProcessA` runs nothing (not found);
  `MoveFileA` moves a file where writes go, or copies one from where
  they don't; WINMM's MIDI is as with no MIDI device (`win32_midi.cpp`),
  unless there's [one](midi-out.md).
  WINMM's buffered file functions (`win32_mmio.cpp`): `mmioOpenA` on a
  file, its reads, seeks, `mmioDescend` and `mmioAscend` through RIFF
  chunks, and the direct buffer access of `mmioGetInfo`, `mmioSetInfo`
  and `mmioAdvance`, for reading only. SHELL32's special folders
  (`SHGetSpecialFolderLocation`, `SHGetPathFromIDListA`) give Windows XP's
  folders under C:. `GetTempPathA` gives `C:\WINDOWS\TEMP\`, which the
  engine is to make where C:'s writes go; `GetShortPathNameA` gives the
  path back as it is.
- **`win32_registry.cpp`: the registry and COM.** An in-memory registry,
  seeded with the installed locales. The engine can add an installer's
  values and hear of the program's writes (`registryWritten`) and of each
  value it asks for by name, there or not, once a call in either form
  (`registryRead`; not of those it enumerates). `RegDeleteKeyA` deletes a
  key and its values as Windows NT does, not one with keys under it
  (`ERROR_ACCESS_DENIED`); the engine isn't told of a deletion.
  `CoCreateInstance` asks the engine's `createComObject`; with none, no
  class is registered.
- **`com.h`, `com.cpp`: COM objects.** An interface is a table of method
  names and argument counts. `ComHost` builds its vtable of native
  functions in the program's memory, and makes the interface pointers,
  each dispatching to a C++ `ComObject`.
  - QueryInterface, AddRef and Release are done here: an object is freed
    when its count reaches 0.
  - An object can hand out another for an interface it hasn't
    (`ComObject::aggregate`), as COM's aggregation does: Direct3D 1's
    device asked of a DirectDraw surface.
  - A method an object doesn't stand in for ends the run, naming it.
- **Input** (`win32_user.cpp`): the engine passes the mouse and keyboard
  to the process with `mouseMoveTo`, `mouseButton`, `mouseWheel` and
  `key`; joysticks through `x86::Joysticks`
  ([joystick.md](joystick.md)).
  - They become window messages to the main window (`WM_MOUSEMOVE`,
    button presses, double clicks for classes with `CS_DBLCLKS`,
    `WM_KEYDOWN`/`WM_KEYUP` with the scan code in lParam).
  - They also update the pointer (within `ClipCursor`'s rectangle) and
    what `GetKeyState` and `GetAsyncKeyState` report.
  - With `setCursorMessages`, a move first posts `WM_SETCURSOR` to the
    window under the pointer, unless it holds the capture, as Windows
    sends it before `WM_MOUSEMOVE`. It's off unless asked for, as the
    programs hosted before didn't need it.
  - `rawInput` listeners (DirectInput) hear the same movements, buttons
    and keys.
  - Each call is one input, numbered from 1 (`lastInput`). What it
    posts and the raw input it makes carry its number, and
    `inputTaken` is told it each time the program takes something it
    made: a message removed from the queue (`PeekMessage` with
    `PM_REMOVE`, `GetMessage`; one only looked at isn't), or a
    DirectInput device's state or buffered data read (`GetDeviceState`,
    `GetDeviceData` but with `DIGDD_PEEK`), each input whose change it
    reads told once, in order. A message the program posts itself, or
    `SetCursorPos`'s move, is no input. A tracer uses it to record
    where in its run a program read what it was given, not when it was
    given ([the Star Trek: Legacy trace](../../engines/stlegacy/systems/native-game.md#the-players-commands)).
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
  `mapPath`) and runs its start-up. A DLL asked for in the system folder
  (`C:\WINDOWS\SYSTEM\`, which `GetSystemDirectoryA` gives, or
  `C:\WINDOWS\system32\`, any case) is the one of its name: a stand-in,
  or one loaded already. `GetProcAddress` reports the names it can't
  find to `output`.

### Drives (`addDrive`)

For a program that expects drive letters of its own (Need for Speed III
installs to C: and reads its CD on D:), instead of `mapPath`. The first
drive added puts its own stand-ins for files, folders and drives in
place of those above; `mapPath` then finds files on the drives too
(`LoadLibraryA`, the C runtime's). Each drive letter the program sees is
a host folder:

- names are matched ignoring case;
- a path stays on its drive: `..` at the top is the top, as on Windows,
  and a name with a colon in it is no file's;
- what the program writes can be kept in a folder of its own
  (`Drive::writable`), so the game's folder stays as it was; a file
  changed is copied there at its first write. A file opened for writing
  that's never written isn't copied: Jedi Knight opens its 150 MB of
  archives so, and only reads them. A search (`FindFirstFileA`, and the
  UTF-16 form and the C runtime's `_findfirst` through it) lists one
  folder, as Windows would show it: the drive's own entries and the
  copy's, a name in both once, as the copy has it, as reads take the
  copy's first; names compared ignoring case, and listed by them. A file
  of the drive's own that the program deleted or moved is listed still,
  as it's still read: what was taken from the drive's folder isn't
  recorded;
- a CD drive is read-only, with its label and serial;
- the stand-ins cover files (`CreateFileA` with each disposition's errors,
  a new file only in a folder that's there, `NUL`), searches, folders,
  drives, volume labels, free space and file mappings, a view mapped
  for writing put back into its file when flushed or let go;
- the shell's folders (`SHGetFolderPathA`, in `SHELL32.dll` and in
  `SHFOLDER.DLL` for programs that load it by name) are as on Windows 98
  with one user: My Documents is `C:\My Documents`, made among the
  writes when the call asks (`CSIDL_FLAG_CREATE`), and `S_FALSE` when
  it's missing and not made; a folder it doesn't know is `E_INVALIDARG`;
- handles are kernel objects (`addHandle`, `object<T>`), from 0x10000000;
- `COM1` to `COM9` are devices the engine provides (`openSerialPort`, a
  `DeviceObject`), read plainly or overlapped: an overlapped read with
  nothing there is left pending, its event signalled when there is, the
  bytes taken by `GetOverlappedResult`.

### Host threads (`useHostThreads`)

For a whole program whose threads wait on each other, instead of the
turns above. The program's threads take turns on the one processor. Each
runs on a host thread of its own, with its own stack and information
block; only the one holding the turn runs, and the processor's context
(`Cpu::saveContext`) changes with it. As on Windows:

- the runnable thread of highest priority runs, in turn with those of
  the same priority;
- one that wakes a thread of higher priority hands over at once;
- otherwise they change over when one waits, and every few thousand
  instructions (`slice`), so that a thread polling a variable lets the
  others run.

`useHostThreads` puts their stand-ins in place: threads, events, mutexes
(a named one is found again by `CreateMutexA` and `OpenMutexA`; no other
program runs, so a name the program hasn't made isn't there), semaphores,
critical sections, the waits, thread-local storage (the TLS array at the
block's 0xE10, as Windows 95's), `Sleep`, `ExitProcess`, and the
multimedia timer (`timeSetEvent`), whose callbacks run on one timer
thread of time-critical priority, as WINMM's do. `run` runs an
executable's entry point on the main thread until it ends the process.

### Input by a script

For runs no one plays, such as a test or a measurement, `InputScript`
(`input_script.h`) gives a program keys, the pointer and clicks from a
script, one step after another, each once the one before is done:

| Step | Done when |
|---|---|
| `size 1600x1200` | at once: points from here on are of a picture this size, stretched over the window's client area (else they are its pixels) |
| `wait 2.5` | so many seconds have passed on the program's clock |
| `frames 30` | the program has shown so many frames (`framePresented`, from its graphics) |
| `file name` | a file whose path ends so (in any case; the rest of the line, spaces and all) has been opened (`fileOpened`) since the last `file` step was done, or the start |
| `key esc [0.1]` | the key, pressed, has been held so long and let go |
| `hold f` | at once: the key pressed, and left down through the steps after, for a click while it's held |
| `release f` | at once: the key let go |
| `move 800,600` | at once: the pointer moved there |
| `click 800,600 [0.1]` | the pointer moved there and the left button pressed, held so long and let go |
| `mark text` | at once, for the steps' log alone |
| `stop` | at once: `stopped()` is true from then on, for the run to end |

A step goes on a line of its own or after a `;`; `#` begins a comment. A
key is a letter or digit, `esc`, `enter`, `space`, `tab`, `backspace`,
`up`, `down`, `left`, `right` or `f1` to `f12`, sent with its Windows
code and scan code; a key or button is held a tenth of a second unless
told. The engine calls `tick` with the program's clock as it runs (every
slice, and while every thread waits), and the input goes in through
`mouseMoveTo`, `mouseButton` and `key`, as a player's would, so to the
window those post to; `window` names the one whose client area the
points are in (the main window unless told). `onStep` is told of each
step as it's done, at the program's time, and `onInput` of each input
as it's given, in the script's words and points (`key f down`, `move
800,600`, `button down`), so that a run can record where its input
fell for another to give the same. Waiting for a file or a number
of frames, not for a time, lets a script run the same by any clock: the
moment a movie starts, say, differs between the host's clock and an
instruction clock.

### Executables

- an EXE is loaded at 0x400000, which is kept clear (`loadsExe`);
- a DLL loaded before the EXE (one it imports) that asks for the EXE's
  place is put elsewhere, as Windows loads the program first: Jedi
  Knight's `SMACKW32.DLL` asks for 0x400000, as `JK.EXE` does, which has
  no relocations. The EXE's place is what the engine gives from its
  header (`setProgramArea`), or else 0x400000 and the 12 MB after it, a
  guess wide enough for any program: LEGO Alpha Team gives its own, as
  its `NiDirect3d.dll` asks for 0x6f0000, past `LEGOATeam.exe`'s 60 KB,
  and Windows leaves it there;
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

### Windows XP's calls (`provideXpCalls`)

Programs of Windows XP's early years, and Visual C++ 7 to 9's C runtimes,
call more than the above. `Win32Process::provideXpCalls` adds what they
commonly do (`win32_xp.cpp`, `win32_xp_user.cpp`, and the registry's in
`win32_registry.cpp`). An engine asks for it, after `addDrive`,
`useHostThreads` and stand-ins of its own, and before it loads the
program. Unasked, an import still says it's missing, and the addresses
the engine tests' records hold stay as they are. Only `stlegacy` asks for
it so far, to probe Star Trek: Legacy's start and its missions.

- **UTF-16 forms.** Each is its narrow twin's stand-in, called with the
  text in code page 1252 ('?' for what that lacks), so both do the same.
  A form whose twin isn't there isn't added: without drives there's no
  `GetFullPathNameW`.
- **The C runtime's start-up:** `GetStartupInfoW`, `GetCommandLineW`,
  `HeapSetInformation`, `InitializeCriticalSectionAndSpinCount`,
  `InterlockedCompareExchange` and the singly linked lists,
  `EncodePointer` (which changes nothing), `IsProcessorFeaturePresent` (as
  `CPUID` says: no SSE), `GetSystemTimeAsFileTime`. `FlsAlloc` isn't
  there, as Windows XP hasn't got it (it came with Vista); a runtime asks
  for it by name and uses `TlsAlloc` instead, which needs host threads.
- **The system:** `GetVersionExW` and `VerifyVersionInfo` (Windows XP
  with no service pack), `GlobalMemoryStatusEx`, affinity masks for the
  one processor, a priority class that's only kept, English (United
  States) as every default language, and the user's name, `User`.
- **Files:** `CopyFile`, `MoveFileEx` (not at the next start of Windows),
  `GetFileAttributesEx`, `GetTempFileName`, `GetFileSizeEx` and
  `SetFilePointerEx` (files up to 2 GB), `GetDiskFreeSpaceEx`, and
  `WritePrivateProfileString`, which writes the INI file at once.
  `SetFileTime` and `LockFile` are accepted and do nothing.
- **Windows:** classes unregistered and their fields read and set,
  `SetWindowPlacement`, `EnumWindows`, `SendMessageTimeout` (which never
  times out), `MsgWaitForMultipleObjectsEx`, `wsprintfW`. The text of
  `WM_SETTEXT` and `WM_GETTEXT` is turned from and to UTF-16 by
  `SendMessageW`; a window procedure of the program's sees it, and the
  names in `WM_CREATE`'s structure, as code page 1252. No other message's
  text is turned (a list box's strings, say).
- **The pointer:** `TrackMouseEvent` is accepted, but `WM_MOUSELEAVE` is
  never sent. `LoadImage` gives icons and cursors as `LoadIconA` and
  `LoadCursorA` do; for bitmaps and files it fails, saying so to
  `output`. An icon or cursor is only a number, so `GetIconInfo` has no
  bitmaps to give and fails (`ERROR_INVALID_CURSOR_HANDLE`).
  `SetSystemCursor` changes none of the host's pointers, and succeeds
  for any cursor but none.
- **Text and fonts,** with the era's GDI (`useEraGdi`): `DrawTextExA` is
  `DrawTextA` within the margins its parameters give; `GetObjectW` is
  `GetObjectA`, a font's face in UTF-16; `EnumFontsA` lists the one
  font, which draws every face, as `System`, a raster font with the
  context's metrics, when that or no face is asked for; `DPtoLP` moves points
  by the window's origin less the viewport's, the one mapping mode being
  `MM_TEXT`.
- **The display:** one monitor, `\\.\DISPLAY1`, all of it free for
  windows. `EnumDisplaySettings` lists 640x480, 800x600, 1024x768,
  1280x1024 and 1600x1200, at 8, 16 and 32 bits and 60 Hz: Reluva's own
  choice, as is the display's description, `Reluva`.
- **The keyboard:** the US layout, whatever the host's: `MapVirtualKey`,
  `GetKeyNameText`, `ToAscii`, `ToUnicode`, `VkKeyScan`. Of the keys
  typed with Ctrl, only letters give a character. A keypad's scan code
  gives `MapVirtualKey` the key it is without Num Lock *(inferred)*.
- **The registry:** keys enumerated and described (`RegEnumKeyEx`,
  `RegQueryInfoKey`), in the order of their names, and values deleted.
  Text is kept as code page 1252 whichever form wrote it. The engine
  isn't told of a deletion.
- **Other libraries:** SHLWAPI's paths, SHELL32's folders, ole32's
  memory (`CoTaskMemAlloc`) and GUIDs as text, and IMM32 answering that
  there's no input method. `CoCreateGuid` makes random GUIDs (version 4)
  from a generator of the process's own with a fixed seed, so that each
  run makes the same ones. `UnDecorateSymbolName` undoes no decoration
  and fails.
- **What a desktop would do:** no program is run. `ShellExecuteA` and
  `ShellExecuteExA` find none to open a file or address with
  (`SE_ERR_NOASSOC`, `ERROR_NO_ASSOCIATION`), saying what was asked to
  `output`. `ExtractIconW` reads no file's icons, so finds none.
  comdlg32's file boxes, `GetOpenFileNameA` and `GetSaveFileNameA`,
  aren't shown: each is as if cancelled, which `CommDlgExtendedError`
  calls no error, and is said to `output`.

Not there yet: raw input, the clipboard, waitable timers and timer
queues, completion ports, the lists of processes, files' version
information, CryptoAPI, tokens and security, `VARIANT`s and `BSTR`s, and
XInput.

### Visual C++ .NET's runtimes (MSVCR70 and MSVCR71)

Programs built with Visual C++ .NET 2002 and 2003 import their C runtime
from `MSVCR70.dll` or `MSVCR71.dll`, which came with each program.
`addMsvcr70` and `addMsvcr71` (`msvcrt.h`) stand in for them; an engine
asks for the one its program imports, after `addDrive`, `useHostThreads`
and `provideXpCalls`. Only `stlegacy` asks for one so far, MSVCR71, to
probe Star Trek: Legacy's start.

Both have all of MSVCRT's stand-in, under their own names and with state
of their own (`rand`'s seed, `errno`, the open files), and the same
additions, though a few of them are in only one of the real DLLs:

- **Start-up:** the arguments, split as Microsoft documents it, also as
  UTF-16; the variables (`_osver`, `__argc`...) and the functions that give
  their addresses; Windows XP's version.
- **C++:** `dynamic_cast` and `typeid`, by the type information in the
  program; `type_info`; `bad_cast` and its like; `new[]`. `name()` undoes
  the decoration of plain classes, structures, unions and enumerations,
  nested ones too, and gives any other type's as it is.
- **Text:** UTF-16's functions, whose cases and classes are ASCII's alone;
  `%S` and `%ls`, in code page 1252; `swscanf`, `sscanf`'s conversions on
  the text in code page 1252, its strings stored in UTF-16 but with `h`;
  the multibyte functions, for code page 1252, where a character is one
  byte. The only locale is "C".
- **Files:** by number (`_open`, `_read`...), from and to a `FILE`; a
  `FILE` holds its number at +16 (`_file`), made with it and ended by
  `fclose`, as a program may read it there rather than call `_fileno`:
  Star Trek: Legacy does, for `_filelength` (0x6280df). MSVCRT's
  stand-in, which has no numbers, keeps the process's handle there;
  `fscanf`, which looks at no more than 4096 characters in one call;
  `_findfirst`; `_stat` and searches with 64-bit sizes and times; the
  environment, which `_putenv` changes for the runtime alone.
- **Time:** `_time64` and its like, `strftime`, `mktime`.
- **Threads:** `_beginthreadex` by `CreateThread` where the engine uses
  host threads, else in turns with the main thread, as MSVCRT's.
- **Other programs** are never started: `system(NULL)` says there's no
  command interpreter (0), and `system` and `_execv` fail as for a
  program not found (-1, `ENOENT`), saying what was asked to `output`.

Exceptions and `longjmp` are as MSVCRT's ([exceptions.md](exceptions.md)).
A failed `dynamic_cast` to a reference throws `bad_cast`, and `typeid` of
nothing `bad_typeid`; their messages are Reluva's own words.

What `atexit` was given isn't run. Not there: `_ecvt` and `_gcvt`, the
other ways of starting programs (`_spawn` and the rest of `_exec`), pipes,
and the console's input (it's always at its end). Calling one names it as
missing.

## Sources and checks

- **Where the facts come from:** Microsoft's published API documentation,
  each function as it's documented. For Windows XP's calls, the numbers
  of arguments were checked against the Windows SDK's x86 import
  libraries (`_Name@bytes`), and the structures' layouts and constants
  are from its headers. The keys' names are facts read from the US layout
  in Microsoft's published driver samples (`kbdus.c`, of about 2000);
  Windows XP's own haven't been compared.
- **Visual C++ .NET's runtimes** are from Microsoft's C run-time library
  reference. Which names each DLL exports was checked against mingw-w64's
  lists of them (`msvcr70.def.in`, `msvcr71.def.in`). The type
  information's layout is the one clang documents and writes for the same
  target. The structures of `_stat64` and `_findfirst64` follow the
  reference's fields in order, each on a multiple of its size
  *(inferred)*.

- **How it's checked:** the tests (`common.unit.windows`) call the
  stand-ins as a program would.
- They call MSVCRT's and the file stand-ins:
  - strings;
  - `rand`'s sequence;
  - `sscanf` and `sprintf`;
  - `_ftol` and `_CIpow` on the x87 stack;
  - `_EH_prolog`'s frame;
  - `fopen` relative to the program's folder;
  - a mapped view, a search, and the CD's label;
  - `MulDiv`'s rounding, date and time text, the performance counter.
- It makes a window with a native window procedure and checks the
  messages it gets, the queue, frame sizes, and closing. It also checks
  the registry's keys, values, sizes and enumeration, the reads the
  engine is told of, and `CoCreateInstance`.
- `testUserAndKernelMore` checks a window timer's `WM_TIMER` on a clock
  the test sets, a window's style and user data, the work area,
  `MoveWindow`, WIN.INI's defaults, and, with host threads, a semaphore
  taken and released and a named mutex found again; a file read, moved
  through and written with the 16-bit functions; `VirtualQuery` in a
  block and beyond memory.
- `testCursors` checks `SetCursor`, the `WM_SETCURSOR` a move posts,
  and `DefWindowProcA`'s answer to it, from a window and from a child.
- `testInput` checks the messages input becomes, double clicks, key
  states and `ClipCursor`. It also checks DirectInput's mouse (its state,
  its movement since the last read, its buffer) and keyboard, and when
  each input is told taken: by a message removed and not one looked at,
  by a device's state and its data read and not peeked at, and not for
  the program's own move.
- `testGdi` blits an 8-bit DIB section into a 32-bit one, mirrored, with
  raster operations and a changed colour table, stretches a 24-bit DIB
  over it, reads it back with `GetDIBits`, and checks palettes.
  `testOddsAndEnds` checks `CompareStringA` and `CompareStringW`,
  `LocalAlloc`, `wsprintfA`, a dialog that isn't there and programs that
  fail, `RegDeleteKeyA` and `DebugBreak`. `testDialogs` makes a dialog
  from a `DLGTEMPLATE` and a `DLGTEMPLATEEX` in memory, its procedure
  filling and reading its controls, modal (answered by its default
  button, then by the engine's Cancel) and modeless (Enter through
  `IsDialogMessageA`, then destroyed with its controls).
  `tests/common/windows_resources.cpp` (`common.unit.windows_resources`)
  loads a module with a string table and checks `LoadStringA`, and one
  with a dialog found by its name.
- `testUserAndKernelMore` also checks a file moved, not onto one there
  nor from one not; the locale's values and the room they need; no
  mapping by name nor view at an address; the own process only; nothing
  run; no MIDI device. `testDirectX` draws on a surface's device
  context: text in a colour with nothing behind it, its size, and a
  bottom-up bitmap stretched; and a flat-shaded triangle, its first
  corner off the screen, still that corner's colour.
- **Confidence:** published unless marked.

- `tests/common/drives.cpp` (`common.unit.drives`) checks the drives'
  paths, a new file's folder, My Documents from `SHFOLDER.DLL`, a search
  of a drive with a writable copy (a file in either folder or both, a
  folder in both, wildcards across them, the root, the UTF-16 form), and
  a serial port read plainly and overlapped.
- `tests/common/windows_more.cpp` (`common.unit.windows_more`) checks:
  - atoms, `FormatMessageA`, a DOS date and an INI file read;
  - a message posted to another thread kept from this one's, a
    notification sent at once, the thread's windows listed, properties,
    `MapWindowPoints` and the display's mode;
  - `FillRect` and `PatBlt` within a clipping rectangle and by a window
    origin, and `GetObjectA`.
  - [MCIWnd](mciwnd.md) and [MCI](mci.md) playing a movie.
- `tests/common/windows_xp.cpp` (`common.unit.windows_xp`) checks
  `provideXpCalls`: that it replaces nothing and adds nothing unasked;
  the version and its comparison; text; files, INI files and times, with
  and without drives; the registry's two forms, a UTF-16 read told of
  once; windows, the display's modes and monitor; the keyboard; paths;
  and what a desktop would do: the pointers, text and fonts on the era's
  GDI, the shell, the file boxes, GUIDs and undecorating, each broken
  once to see the test fail. Only Star Trek: Legacy's start and its mission DLLs have run on
  it (`reluva-tool stlegacy start`, `stlegacy mission`).
- `tests/common/input_script.cpp` (`common.unit.input_script`): a
  script's steps read and wrong ones refused, and played into a window:
  a file opened before its step, frames, a key, a wait, a click scaled
  from the script's size to the client area, the stop, a key held
  through a click by `hold` and `release`; and the windows
  listed in the order they were made. Each check was broken once to see
  it fail.
- `tests/common/msvcr7.cpp` (`common.unit.msvcr7`) checks both of Visual
  C++ .NET's runtimes: each under its own name and with its own state;
  arguments; `longjmp`, in machine code; casts to
  public, private and virtual bases; text, `swscanf` among it; other
  programs not run; files by number and by `FILE`, a `FILE`'s number
  in it too; numbers and time. A small program compiled by clang for Windows, with
  the same kinds of casts, files and jumps, was also run on each; of a
  game, only Star Trek: Legacy's: its start, on Reluva's
  [MSVCP71](msvcp71.md), through reading its settings and data,
  starting its threads, making its [Direct3D 9](direct3d9.md) device by
  the system folder's `d3d9.dll`, and playing its movies to its main
  menu; and the game's own
  `msvcp71.dll`'s start-up, 1,718 instructions until a locale call
  MSVCR71 doesn't have (`reluva-tool stlegacy start`, with
  `-own msvcp71.dll`).
- `tests/common/direct3d9.cpp` (`common.unit.direct3d9`, "loading")
  finds a stand-in by `LoadLibraryW` with the system folder's path,
  `system32`'s in another case, and its name, and not by another
  folder's path.
- `tests/common/unit.cpp` (`common.unit.x86`, "binding") loads DLLs made
  in code (`tests/support/pe_writer.h`), checking that what `binding` says
  of each import before the load is what the load binds: an export by
  name and by number, a function provided only once it's imported, and
  what nothing stands in for, which stays so for the next DLL until it's
  provided; a stand-in before an export; and one the processor had no
  room for, which binds nothing.

## Used by

- **`idtech3`**: Star Trek: Voyager - Elite Force's single-player DLLs
  ([single-player.md](../../engines/idtech3/games/stvef/systems/single-player.md)).
- **`netimmerse`**: LEGO Alpha Team's whole program
  ([running.md](../../engines/netimmerse/games/legoalphateam/systems/running.md)).
- **`awe`**: Murder on the Orient Express's `granny2.dll` and `binkw32.dll`,
  run by its tools to check Reluva's own decoders against them.
- **`legoisland`**: LEGO Island's whole program, with host threads
  ([running.md](../../engines/legoisland/systems/running.md)).
- **`sith`**: Jedi Knight's whole program, on drives, with host threads,
  in a trial of how far it gets
  ([hosting.md](../../engines/sith/games/jk/systems/hosting.md)).
- **`nfs`**: Need for Speed III's whole program, on drives, with host
  threads ([the game's threads](../../engines/nfs/games/nfs3/systems/threads.md)).
- **`scoobydoo`**: Jinx at the Sphinx's whole program, on drives, with
  host threads, each with its own windows and messages
  ([running.md](../../engines/scoobydoo/games/jinx/systems/running.md)).
- **`stlegacy`**: Star Trek: Legacy's whole program, on drives, with host
  threads, Windows XP's calls and MSVCR71, in a probe of how far its start
  gets; and its mission DLLs, with host threads and Windows XP's calls
  ([running.md](../../engines/stlegacy/systems/running.md)).
