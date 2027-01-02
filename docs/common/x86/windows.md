# Windows stand-ins

## What it is

`src/emulation/x86/win32*.cpp`, `wide_text.cpp`, `msvcrt.cpp`, `msvcr7*.cpp`, `msvcr80.cpp`
and `com.cpp`: a Windows process for programs run in the
[x86 emulator](README.md), with stand-ins for the parts of Windows and the C runtime they call. DirectX, A3D and the
C++ libraries have pages of their own ([directx.md](directx.md),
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
  - the version: Windows XP, so the runtime uses the system's heap, or
    the one a [version](#windows-versions) gives;
  - the command line, environment and start-up details;
  - text conversion for code page 1252;
  - `CompareStringA` and `CompareStringW`, character by character
    rather than by Windows' word sort: the locale is ignored, and of the
    flags only `NORM_IGNORECASE` (Latin-1's letters) counts, so "abc"
    sorts after "ABC" as it wouldn't on Windows;
  - the standard handles, whose output is passed on.

  An import nothing stands in for is bound to a function that fails the
  run, naming it. Threads are in
  [host threads](#host-threads-usehostthreads), windows under
  `win32_user.cpp`, and what the loader does with a module's
  thread-local storage in
  [the thread's block](#the-threads-block-and-static-tls).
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
    x87 stack, and `_ftol`;
  - the floating-point control words: `_controlfp`, `_control87`,
    `_statusfp`, `_clearfp` and `_fpreset`, over the x87's and, where the
    processor has SSE2, MXCSR's too, with `_EM_AMBIGUOUS` where the two
    differ, as Microsoft's page has them; `_controlfp` never changes the
    denormal mask, which `_control87` can
    ([_control87](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/control87-controlfp-control87-2)).
    That MSVCRT.dll, as Windows XP has it, sets MXCSR too is *(inferred)*:
    Visual C++ 6 came before SSE2;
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
  ([below](#visual-c-nets-runtimes-msvcr70-and-msvcr71)), and
  **`msvcr80.cpp`: MSVCR80.dll** ([below](#visual-c-2005s-runtime-msvcr80)).
- **Memory** (`win32.cpp`): `VirtualAlloc`'s blocks, which `VirtualQuery`
  and `VirtualQueryEx` describe (a block's pages committed, a module's as
  its image, other memory of the process committed, the rest free);
  `VirtualLock` and `VirtualProtect` need nothing, as every page is
  readable and writable and stays in memory. `GlobalSize` gives a
  block's size. A [memory profile](#memory-under-a-profile) keeps pages
  reserved and committed, reports its memory, and sizes the stacks.
- **`win32_system.cpp`: the system.** System information (one processor,
  a Pentium II's family unless a [profile](#the-processor) says
  otherwise; 256 MB, or a [profile's](#memory-under-a-profile)), the
  [performance counter](#the-performance-counter) (microseconds),
  `MulDiv`, the computer's name, `GetDateFormatA`/`GetTimeFormatA` with
  English (United States) pictures, and `GetProfileStringA`: WIN.INI
  holds nothing, so each key reads as its default. The time and the time zone are the
  host's (`GetLocalTime`, `GetSystemTime`, `GetTimeZoneInformation`,
  `FileTimeToLocalFileTime`, `FileTimeToSystemTime`). No console can be
  made; what's written to one goes to `output`. Without a
  [Windows version](#the-system-under-a-version) the environment stays
  empty: `SetEnvironmentVariableA` is accepted, not kept. There's one thread, so critical
  sections do nothing, `InterlockedExchange` is a plain exchange, `Sleep` returns at once and a wait on an event finds
  it signalled. No other program can be run unless the engine runs them
  ([below](#programs-a-program-starts)): `WinExec` and `LoadModule`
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
    32 bits; `EnumDisplaySettingsA` lists the
    [display modes](#display-modes), at 60 Hz, and gives the mode it's in;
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
  Windows is at hand. With the XP-era calls, a TrueType face Reluva has is
  drawn in it (below). Besides:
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
    `GetCharWidthA` and `GetTextFaceA`, of the built-in font or of the
    TrueType one the XP-era calls give;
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
  own process, and `CreateProcessA` runs nothing (not found) unless the
  engine runs programs (below);
  `MoveFileA` moves a file where writes go, or copies one from where
  they don't; WINMM's MIDI is as with no MIDI device (`win32_midi.cpp`),
  unless there's [one](midi-out.md).
  WINMM's buffered file functions (`win32_mmio.cpp`): `mmioOpenA` on a
  file, its reads, seeks, `mmioDescend` and `mmioAscend` through RIFF
  chunks, and the direct buffer access of `mmioGetInfo`, `mmioSetInfo`
  and `mmioAdvance`, for reading only. SHELL32's special folders
  (`SHGetSpecialFolderLocation`, `SHGetPathFromIDListA`) give Windows XP's
  folders under C:, or a [version's](#the-system-under-a-version). `GetTempPathA` gives `C:\WINDOWS\TEMP\`, which the
  engine is to make where C:'s writes go; `GetShortPathNameA` gives the
  path back as it is.
- **`win32_registry.cpp`: the registry and COM.** An in-memory registry,
  seeded with the installed locales, and with the processor's key under
  a [profile](#the-processor). The engine can add an installer's
  values and hear of the program's writes. `RegDeleteKeyA` deletes a key
  and its values as Windows NT does, not one with keys under it
  (`ERROR_ACCESS_DENIED`); the engine isn't told of a deletion. A
  [Windows version](#the-system-under-a-version) adds its defaults. An
  engine can put a [.reg file](reg-file.md) in it (`applyRegFile`), take
  a key out as one (`registryFile`), and keep the program's changes
  [between runs](#the-registry-kept-between-runs).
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
  `mapPath`) and runs its start-up. `GetProcAddress` reports the names it
  can't find to `output`; what it finds is in
  [what GetProcAddress finds](#what-getprocaddress-finds).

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
  changed is copied there at its first write, and a search lists both. A
  file opened for writing that's never written isn't copied: Jedi Knight
  opens its 150 MB of archives so, and only reads them;
- a CD drive is read-only, with its label and serial; its files may be
  a disc image's (`Drive::disc`, [disc-drive.md](../disc-drive.md)), each
  read off the image as it's first opened;
- the stand-ins cover files (`CreateFileA` with each disposition's errors,
  a new file only in a folder that's there, `NUL`), searches, folders,
  drives, volume labels, free space and file mappings, a view mapped
  for writing put back into its file when flushed or let go;
- the shell's folders (`SHGetFolderPathA`, in `SHELL32.dll` and in
  `SHFOLDER.DLL` for programs that load it by name) are as on Windows 98
  with one user: My Documents is `C:\My Documents`, made among the
  writes when the call asks (`CSIDL_FLAG_CREATE`), and `S_FALSE` when
  it's missing and not made; a folder it doesn't know is `E_INVALIDARG`.
  Under a [Windows version](#the-system-under-a-version) they're the
  version's;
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
critical sections, the waits, thread-local storage (`TlsAlloc`'s slots at
the block's 0xE10, which by default the block's 0x2C points at too, a
layout of Reluva's own: see
[the thread's block](#the-threads-block-and-static-tls)), `Sleep`,
`ExitProcess`, and the
multimedia timer (`timeSetEvent`), whose callbacks run on one timer
thread of time-critical priority, as WINMM's do. `run` runs an
executable's entry point on the main thread until it ends the process.

### The performance counter

`QueryPerformanceFrequency` gives 1,000,000 a second, and
`QueryPerformanceCounter` counts `milliseconds()` in steps of 1,000: the
clock that `GetTickCount` and `timeGetTime` give, which a host may set
to one of its own (counted in instructions, say). So two readings within
a millisecond are the same.

A program that times each frame by the counter, and runs many frames a
millisecond, sees most of them take no time. Quake II's test does: its
loop takes a frame's time from two readings (`0x41b3e3`), and its world,
moved by that time, never got far enough to finish loading
*(seen, not traced)*. `useFineCounter()` has the counter count
microseconds of the process's own clock (`elapsedGuestMicros()`), which
stops while the process is suspended, as `milliseconds()`'s default
does. It's for a host that keeps that default, and only where a record
asks (the windows engine's `kFineCounter`), as the counter moving within
a millisecond changes what a program's timings come to.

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
- `loadProgram` loads a program with all the DLLs it needs, for a host
  that has only its path: the EXE is read through `mapPath` and its
  place kept (`setProgramArea`, from its header); each DLL it imports,
  and each those import, is read from the program's folder and loaded
  after the DLLs it imports from; then the EXE, then each DLL's
  `DllMain`, in the order they were loaded, so a DLL starts after those
  it calls. A DLL already loaded or stood in for (`providesAny`) isn't
  read, and one found nowhere is left to the imports' binding, its
  functions failing the run when called, naming them. DLLs importing
  from each other in a loop fail the load: Windows loads them all the
  same and starts them in an order Microsoft doesn't give *(guessed)*,
  and no game seen needs it. Only the program's folder is searched, not
  the system or Windows folder or `PATH`, as Reluva stands in for the
  system's DLLs; the engines that load their own (LEGO Island, LEGO
  Alpha Team and the like) still give each by name;
- `LoadLibraryA` with the path of a module already loaded from that
  folder gives that module, as Windows does, rather than loading the
  file again. A name without an extension is taken to end in `.dll`.
  UT2003's Core.dll loads `C:\System\Engine`, which the program
  imports, by its path;
- zero-filled sections are left as zeros whatever raw size the file
  gives them (Watcom's linker gives one);
- a module's thread-local storage directory is read (`PeImage::tls`), but
  by default nothing is done with it: its index, its blocks, its TLS
  callbacks and `DllMain`'s thread notifications are the
  [loader's](#the-threads-block-and-static-tls), under NT's or 95's;
- resources can be read (`findResource` in `src/common/pe.cpp`:
  [files' versions](#files-versions-versiondll), for one);
- `VirtualProtect` succeeds (every page is readable and writable);
- a library a program loads can be a set of native functions under its
  exports' names: `src/emulation/x86/glide/glide2_x86.h` serves 3dfx's
  `glide2x.dll` so, reading the structures its arguments point at from
  guest memory ([the Glide stand-in](../graphics/glide.md)).

### What GetProcAddress finds

What `GetProcAddress` and `LoadLibraryA` find, and what an import binds
to, is the loader's (`Loader::fullLookup`): on under a
[Windows version](#windows-versions), NT's or 95's, and off under the
default `Loader{}`, which answers as the engine tests' records were made
with. On, as Microsoft's pages for [GetProcAddress][gpa] and the
[PE format][pe-exports] give it:

- **A stand-in given an address only once imported**
  (`provideWhenImported`: [VERSION.dll](#files-versions-versiondll)'s
  functions, MSVCRT's `_setjmp` and the like) gets one when
  `GetProcAddress` asks for it: the next native, after every one there
  already, so nothing given before moves. Its DLL is found by
  `LoadLibraryA` and `GetModuleHandleA` with nothing of it imported, so
  `LoadLibraryA("version.dll")` finds VERSION.dll.
- **By ordinal**, a value below 0x10000 as the page says, a stand-in
  finds the functions it has numbers for (DirectSound's, Winsock's, which
  an import by ordinal binds to as "#n"); a loaded module, its export of
  that ordinal (the export directory's base added, as the PE format has
  it). An ordinal with no function is none: the page warns that Windows
  can give a non-null address for a number its table skips, which isn't
  done here.
- **A forwarded export**, one whose address is in the export section and
  names "MYDLL.expfunc" or "MYDLL.#27" (the PE format's examples), leads
  to that DLL's export: a module loaded, or a stand-in. The DLL's name is
  what comes before the last dot, ".dll" added *(inferred)*: the format
  gives no other form. A module that isn't loaded isn't loaded for it, so
  the forwarder leads nowhere then. A chain that comes back to an export
  already followed, as a cycle does, leads nowhere either. An import
  goes the same way; one that leads nowhere is a missing import under its
  own DLL's name.
- **A missing import's stub**, the native that ends the run, which an
  import of something nothing stands in for is bound to, isn't what
  `GetProcAddress` finds: it's none, as a program that looks for a
  function to see if Windows has it expects.
- **The errors**, from the [system error codes][errors]: none found is
  `ERROR_PROC_NOT_FOUND` (127), and a DLL `LoadLibraryA` can't find
  `ERROR_MOD_NOT_FOUND` (126). The page doesn't say which a handle that
  is no module's gives; it's 127. Found, the last error is left as it was
  *(inferred)*.

Off, `GetProcAddress` finds a stand-in's functions by name alone, once
they have an address (an import's missing stub among them), and a loaded
module's exports but not its forwarders; an import of a forwarded export is
missing; and a DLL is found by name only once something of it has an
address.

Left out: delay-loaded imports, a forwarder to a DLL not loaded yet,
`GetProcAddress` with a null handle, and `LoadLibraryExA`'s flags.

### The budget of natives

Each native function (`Cpu::addNative`: a stand-in, a COM method, a
missing import's stub) takes 16 bytes at the top of memory, in room the
`Cpu` is made with: `Cpu::kUsualNatives` (4096) unless the engine asks for
more, which every host leaves as it is, as more would move every native's
address and shrink the program's memory. `nativeCount()` and
`maxNatives()` say how much is used; past the room, each native added
gets one address, with a warning naming it, whose call stops the run
naming how many didn't fit and the first (`nativesRefused()`).

What's used, as `windows_exports`' "every library" test counts it:

| Process | Natives |
|---|---|
| `Win32Process` alone | 442 |
| with MSVCRT | 592 |
| and MediaLibraries' defaults (waveOut and MIDI with a mixer) | 3,232 |
| and Windows XP's calls (`provideXpCalls`) | 3,544, an eighth of the usual room to spare |
| MSVCR70 and MSVCR71 | 932 more |
| Winsock | 79 more |
| Direct3D 8 and the rest of DirectX 8 | 332 more |
| A3D | 411 more |
| Glide's DLLs, with a Voodoo2 | 694 more |
| DirectMusic | 229 more |
| DirectShow | 329 more |
| Everything at once | 6,552 |

So every library at once doesn't fit the usual room: it takes
`Cpu::kMostNatives` (8192, a fifth to spare), as `reluva-tool
media-needs`' scan has it. A host that offers all of them is to make its
`Cpu` so.

[gpa]: https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getprocaddress
[pe-exports]: https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#export-address-table

### Files' versions (VERSION.dll)

Every process has VERSION.dll's functions for files' version resources
(`src/emulation/x86/win32_version.cpp`), but none takes a native address
till a program's import asks for it (`provideWhenImported`), and then it
takes the one a missing import's stub would have had. A process whose
program imports none of them has no native address and no memory taken
for them; one that imports them has each at its stub's address, with the
function in place of a stub that ends the run, and `missingImports()`
doesn't list them. They're the same under every [Windows version](#windows-versions),
and without one.

- **`GetFileVersionInfoSizeA` and `W`** ([its page][gfvis]) find the
  file by `LoadLibrary`'s search order, as the page says, with no
  extension added to the name *(inferred)*: the page names only the
  search order, and [`LoadLibrary`'s own][loadlibrary] adds `.DLL` to a
  bare name. By a bare name: a module of that name loaded already, else
  the program's folder, the system folder (`C:\WINDOWS\SYSTEM`), the
  Windows folder (`C:\WINDOWS`) and the current folder, the order
  [Microsoft's page][search] gives desktop programs with known DLLs, the
  16-bit system folder and `PATH` left out. By a relative path
  (`BIN\ENGINE.DLL`, `..\SYS.DLL`): the path from each of those folders
  in turn, as `LoadLibrary`'s page says "the entire relative path is
  appended to every token in the DLL search path list". By a full path:
  that path alone. Wherever a path leads, it's that file, else a module
  loaded already that `GetModuleFileNameA` says is there. Files are read
  through `mapPath` (the [drives](#drives-adddrive), or the engine's
  own), not by the program's file functions, so `fileOpened` and
  `fileRead` aren't told.
  - The size is twice the resource's *(inferred)*: the page says only
    that it's the size `GetFileVersionInfo` needs, and the second half is
    where `VerQueryValueA` puts its copies of text (below), as NFS's host
    has it.
  - `lpdwHandle`, where it's given, is set to 0, as the page says.
  - Failing, it gives 0 and sets the last error: 2
    (`ERROR_FILE_NOT_FOUND`) where there's no such file, and 87
    (`ERROR_INVALID_PARAMETER`) for a null name, *(inferred)* from the
    codes' names on [Microsoft's list][errors]. A file that isn't a PE
    image, one with no resource section and one with no version resource
    all give 1813 (`ERROR_RESOURCE_TYPE_NOT_FOUND`, "the specified
    resource type cannot be found in the image file") *(guessed)*: no
    page says which code these set, and 1812's
    (`ERROR_RESOURCE_DATA_NOT_FOUND`), "the specified image file did not
    contain a resource section", would fit an image with none.
- **`GetFileVersionInfoA` and `W`** ([its page][gfvi]) find the file as
  above, ignore `dwHandle` and copy the resource into the buffer, cut to
  the buffer's size where that's short, as the page says. The rest of
  the buffer is left as it was. A null buffer, a size of 0 or a buffer
  not all in memory fails with 87 *(inferred)*.
- **`VerQueryValueA` and `W`** ([its page][vqv]) find the value the
  names name (`\`, `\VarFileInfo\Translation`,
  `\StringFileInfo\040904b0\FileVersion`) in the tree of
  [`VS_VERSIONINFO`][vsversioninfo], [`StringFileInfo`][stringfileinfo],
  [`StringTable`][stringtable], [`String`][string],
  [`VarFileInfo`][varfileinfo] and [`Var`][var] that the pages lay out
  (`src/common/version_resource.h`), each length checked against the
  block and the structure holding it.
  - Names are matched ignoring ASCII's case, and empty ones between
    backslashes are skipped *(inferred)*: the page's example asks for a
    table with `%04x`, in lower case, and `StringTable`'s page doesn't say
    which case its key's hexadecimal digits are in.
  - The root's [`VS_FIXEDFILEINFO`][vsfixedfileinfo] and a `Var`'s array
    are given where they are in the block, their length in bytes (52 for
    the root).
  - Text, under the W form, is given where it is, its length in
    characters with its NUL. Under the A form it's copied in code page
    1252 (`?` for a character it hasn't), with a NUL, to the root's
    `wLength` past the `String`'s own place in the block, and its length
    counts the NUL *(inferred)*: the page says only that the length is in
    characters, and NFS's host counts it.
  - A structure with no value, a `StringTable` say, gives 0, its value's
    place and a length of 0, as the page says no value is available
    where the length is 0 *(inferred)*.
  - A name that isn't there, a null name, or a block or pointer for the
    answer not in memory gives 0 and writes nothing. No case sets the
    last error *(inferred)*: the page names no error for it.
  - In a buffer `GetFileVersionInfo` cut short, a value past what it
    copied isn't there, nor is an A form's copy that wouldn't fit in the
    buffer it was given. A buffer it filled is known by its address and
    its root's `wLength`, and filling another over it forgets it. A
    block it didn't fill is read as far as its root's `wLength`. A copy
    of one has room for the copies to twice that *(inferred)*, the size
    `GetFileVersionInfoSize` gives, in a module's data sections as
    anywhere. One in a module's resources, as a resource the program
    found itself with `LockResource` is, has none,
    so the A form gives 0 for its text rather than writing past it
    *(guessed)*: the page asks for a block `GetFileVersionInfo` filled.
- **`VerLanguageNameA` and `W`** ([its page][vln]) give a language's
  name. The page gives "Spanish (Traditional Sort)" for 0x040A and
  "Language Neutral" for an identifier it doesn't know; nine more are
  [MS-LCID]'s language and location in the same form *(inferred)*:
  0x0407 German (Germany), 0x0409 English (United States), 0x040C French
  (France), 0x0410 Italian (Italy), 0x0411 Japanese (Japan), 0x0413
  Dutch (Netherlands), 0x041D Swedish (Sweden), 0x0809 English (United
  Kingdom) and 0x0C0A Spanish (Spain). Any other is "Language Neutral",
  so another language a game names is shown as that. The name is cut to
  the room, with its NUL *(inferred)*: the page says it's cut to the
  buffer's length. The length returned is without the NUL; a null buffer
  or a room of 0 gives 0.

NFS's host provides its own `GetFileVersionInfoSizeA`,
`GetFileVersionInfoA` and `VerQueryValueA`, which its program is given in
their place, as what's provided binds first; how they differ is in
[NFS III's known differences](../../engines/nfs/games/nfs3/KNOWN_DIFFERENCES.md#not-yet-as-the-original).

Left out:

- `VerFindFile` and `VerInstallFile` ([VerFindFileA][verfindfile]), the
  installers' functions, and Windows Vista's `GetFileVersionInfoSizeEx`
  and `GetFileVersionInfoEx` ([GetFileVersionInfoSizeExW][gfvisex]), are
  missing imports; `VerLanguageName` is VERSION.dll's alone, not
  KERNEL32's too.
- A 16-bit image's version resource isn't read: its file gives 1813,
  though [the page][vqv] says the functions work on 16-bit images.
- The system's DLLs Reluva stands in for (`DDRAW.DLL`, `DSOUND.DLL`...)
  have no file, so no version: 2, under every Windows version. A program
  that reads DirectX's version from `ddraw.dll`'s resource is told it
  hasn't one.
- Under the default loader, `LoadLibraryA("version.dll")` and
  `GetProcAddress` find VERSION.dll only once the program imports
  something of it, as any DLL with an import bound, and then only the
  functions imported. A program that loads it by name alone is refused
  (126), as Jinx at the Sphinx is
  ([running.md](../../engines/scoobydoo/games/jinx/systems/running.md#playing-it)).
  Under a Windows version's, both find all of it
  ([what GetProcAddress finds](#what-getprocaddress-finds)).

[gfvis]: https://learn.microsoft.com/en-us/windows/win32/api/winver/nf-winver-getfileversioninfosizea
[gfvi]: https://learn.microsoft.com/en-us/windows/win32/api/winver/nf-winver-getfileversioninfoa
[vqv]: https://learn.microsoft.com/en-us/windows/win32/api/winver/nf-winver-verqueryvaluea
[vln]: https://learn.microsoft.com/en-us/windows/win32/api/winver/nf-winver-verlanguagenamea
[gfvisex]: https://learn.microsoft.com/en-us/windows/win32/api/winver/nf-winver-getfileversioninfosizeexw
[verfindfile]: https://learn.microsoft.com/en-us/windows/win32/api/winver/nf-winver-verfindfilea
[vsversioninfo]: https://learn.microsoft.com/en-us/windows/win32/menurc/vs-versioninfo
[vsfixedfileinfo]: https://learn.microsoft.com/en-us/windows/win32/api/verrsrc/ns-verrsrc-vs_fixedfileinfo
[stringfileinfo]: https://learn.microsoft.com/en-us/windows/win32/menurc/stringfileinfo
[stringtable]: https://learn.microsoft.com/en-us/windows/win32/menurc/stringtable
[string]: https://learn.microsoft.com/en-us/windows/win32/menurc/string-str
[varfileinfo]: https://learn.microsoft.com/en-us/windows/win32/menurc/varfileinfo
[var]: https://learn.microsoft.com/en-us/windows/win32/menurc/var-str
[search]: https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-search-order
[loadlibrary]: https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-loadlibrarya
[errors]: https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes
[MS-LCID]: https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-lcid/

### The thread's block and static TLS

FS holds the running thread's block, the thread environment block (TEB),
whose 0x30 points at the process's (PEB): the PE/COFF specification's
[TLS steps][pe-tls] read the block through FS, and winternl.h's
[TEB][teb] and [PEB][peb] give the fields named below. What the loader
does with a module's TLS directory, and whom it tells of threads, is a
`Win32Process::Loader`:

- **`Loader{}`, the default**, which the engine tests' records rest
  on: the directory is read and nothing is
  done with it, no callback runs, and `DllMain` is told only of the
  process's start, with `lpvReserved` 0.
- **`Win32Process::ntLoader()`** is Windows NT's as far as Microsoft
  documents it, every part below on, with 1088 TLS indexes.
- **`Win32Process::windows9xLoader()`** is Windows 95 to Me's: static TLS
  for the modules not loaded by `LoadLibraryA`, as the specification says
  of Windows before Vista. Microsoft's pages don't say whether 95 to Me
  did the rest (the callbacks, `DllMain` told of threads, `lpvReserved`,
  more than 64 indexes, a last error for each thread), so it's left as
  `Loader{}` has it *(guessed)*.
- **`setWindowsVersion`** gives NT's for an NT version, 95's for 95 to Me,
  and `Loader{}` for null. 2000's and XP's have 1088 indexes
  *(inferred)*, and NT 4.0's 64 *(guessed)*: the pages give 1088 as the
  most a process has without saying since which version.
- **`setLoader(loader)`** gives one of the engine's own. Both are for
  before the first module is loaded: after one, `setLoader` returns false
  and changes nothing, and a version changes its answers but not the
  loader, as the modules loaded already would be wrong for another. Given
  before, a loader takes no memory, adds no function, and writes only
  the 0x2C of the blocks there are, where its value differs.

The blocks, with what each loader puts there:

| Offset | Field | `Loader{}` | Under the loader's switch | Source |
|---|---|---|---|---|
| TEB 0x00 | the exception handlers' chain | 0xFFFFFFFF (none) | the same | `NT_TIB`'s `ExceptionList`; 0xFFFFFFFF as the chain's end unpublished *(guessed)* |
| TEB 0x04, 0x08 | the stack's top and bottom | the thread's | the same | `NT_TIB`'s `StackBase` and `StackLimit` |
| TEB 0x18 | the block's own address | the block's | the same | `NT_TIB`'s `Self` |
| TEB 0x20, 0x24 | the process's id and the thread's | 0x100; 0x104, then 4 more for each thread | the same | unpublished *(guessed)* |
| TEB 0x2C | the TLS array | 0 without host threads; with them, each block's 0xE10, but 0 on threads that take turns | `staticTls`: the thread's array of blocks, one for each module with TLS; 0 until there's one | the specification's step 2, for x86 |
| TEB 0x30 | `ProcessEnvironmentBlock` | the PEB | the same | `TEB` |
| TEB 0x34 | the last error | not kept there | not kept there | unpublished, not written |
| TEB 0xE10 | `TlsSlots[64]` | `TlsAlloc`'s slots: the host thread's, and for threads that take turns the host thread's that runs them | `tlsSlots`: the running thread's, those that take turns too | `TEB` |
| TEB 0xF94 | `TlsExpansionSlots` | 0 | `tlsSlots`: an array for indexes 64 to 1087, made at a thread's first `TlsSetValue` of one | `TEB` |
| PEB 0x08 | the EXE's handle | 0x400000 | the same | unpublished: `PEB`'s `Reserved3[1]` *(guessed)* |

winternl.h's page warns that both structures "may be altered" in later
versions of Windows; the offsets are 32-bit Windows'. winternl.h's `TEB`
keeps 0x00 to 0x2F reserved; the fields from `NT_TIB` are the Windows
SDK's (winnt.h), whose members Microsoft's [Windows metadata][nt-tib]
lists in order, 4 bytes each in 32-bit code. That the block begins with
an `NT_TIB` is *(inferred)*: WinDbg's [`!teb`][debugger-teb] page shows
a TEB's first fields in `NT_TIB`'s order, without offsets. No page of
Microsoft's gives the fields marked unpublished; Reluva writes them as
the table has them.

- **The directory** (`PeImage::tls`, `src/common/pe.cpp`), in PE32 and
  PE32+: the template's start and end, the index's address, the
  callbacks' list (up to 64 read), the zero fill, and the alignment that
  bits 23:20 of its characteristics give as `IMAGE_SCN_ALIGN_*` do, 1 to
  8192 bytes. `reluva-tool pe-info` prints it.
  - The template is from its start up to its end, the end one past its
    last byte *(guessed)*. The specification calls Raw Data End VA "the
    address of the last byte of the TLS", but its zero fill is "beyond the
    initialized data delimited by" the two. Two images read with
    `pe-info` while this page was written had whole words from start to
    end, where "the last byte" would make them a byte longer: 4 bytes in
    a 32-bit DLL that MinGW's linker (binutils 2.36) made, 8 in a 64-bit
    EXE of Visual C++ 14.0's. Neither was kept, so neither can be named
    or read again: the choice stays a guess until an image that can be
    is read.
- **Static TLS** (`staticTls`):
  - After a module is relocated, its directory is read from its memory,
    so its addresses are this load's. It's given the next index, from 0 in
    the order loaded, written where Address of Index says.
  - Each thread there is gets a block of it: the template copied from the
    module's memory as it is then, then the zero fill's zeros, on the
    directory's alignment and at least 16 bytes'. A thread made later gets
    its blocks so too, as the specification says "the system copies all
    of this data each time a thread is created".
  - A thread's array has room for 64 modules; a 65th with TLS fails to
    load, a limit of Reluva's own. A host thread's blocks are given back
    when it's reaped; a thread that takes turns keeps its own, as it
    keeps its stack.
  - For a DLL that `LoadLibraryA` loads (`dynamicTls`), under NT's
    loader, every thread there is gets a block too, as Vista's loader
    does: before Vista, the specification says, static TLS was
    "unreliable" in a DLL loaded so. That's Reluva's choice, as a program
    then reads a block of its own rather than another module's. Under
    95's, such a DLL's index is left as the file has it.
- **TLS callbacks** (`tlsCallbacks`): each is called with the module's
  base, the reason and 0, in the list's order, the list read from memory
  as it is at each call, so one a callback adds is called too.
  - The process's start (1): a DLL's in `attach`, before its `DllMain`;
    the EXE's in `start` and `run`, before its entry point, holding the
    loader as `attach` does. A callback that faults in a module attached
    before the program runs (the host's `attach`, the EXE's in `start`
    and `run`) fails the start-up, naming its address. In a DLL that
    `LoadLibraryA` loads, a fault in a callback or in `DllMain` goes on
    out of `LoadLibraryA` as the program's own, as a fault in any
    function it calls does, and the loader is let go on the way.
  - A thread's start (2), in the thread before its function, and its end
    (3), after its function returns or it calls `ExitThread`: none for a
    thread `TerminateThread` ends, nor for one still running when the
    process ends, as `DllMain`'s page says for it. The threads told of are
    `CreateThread`'s (and `_beginthreadex`'s, which calls it),
    `_beginthread`'s turns, and the multimedia timer's thread, which runs
    the program's callbacks as WINMM's own thread does; not the threads
    of Reluva's own devices (the multimedia devices', MCI's), a choice of
    Reluva's.
  - The order at a thread's start: each module in the order attached
    (the DLLs, then the EXE), its callbacks, then its `DllMain`; at its
    end the other way round, the last attached first, `DllMain` then its
    callbacks. Neither order, nor the callbacks' against `DllMain`, nor
    the EXE's against the DLLs', is published: they're Reluva's choice. A
    fault in one at a thread's start or end ends the process, naming it,
    or for a thread that takes turns ends the thread, as a fault in its
    function does. A thread ended meanwhile, by the process's end,
    `TerminateThread` or `ExitThread`, ends quietly, and a thread ended
    while it waits for another's start-up never runs its function.
  - On a thread that takes turns, a `Sleep` in one of these, at the
    thread's start or end, returns at once rather than giving way, a
    limit of Reluva's own: the notifications are calls the thread's start
    and end make, and a call can't stop part way.
  - `DLL_PROCESS_DETACH` isn't sent, at `ExitProcess` or `FreeLibrary`,
    to callbacks or `DllMain`: it would need the other threads stopped
    first, and is left out.
- **`DllMain` told of threads** (`threadNotifications`): of the threads
  made after it was attached, in each thread, as its [page][dllmain]
  says; one running before is told of its end, not its start, and the
  main thread of neither. What it returns then is ignored, as the page
  says.
  - `DisableThreadLibraryCalls` stops them for a module, and fails (0) for
    a module with static TLS or a handle that's no module, as
    [its page][disablethreadlibrarycalls] says. It sets no error
    *(guessed)*: the page says `GetLastError` gives one, but names no
    code. With `Loader{}` it returns 1 for any handle.
  - One host thread at a time runs a module's start-up, callbacks or
    thread notifications; another waits, as the page says "access to the
    entry point is serialized by the system on a process-wide basis".
- **`lpvReserved`** (`staticLoadReserved`): `DllMain`'s page gives "NULL
  for dynamic loads and non-NULL for static loads", naming no value, and
  Reluva gives 1 for a DLL not loaded by `LoadLibraryA` *(guessed)* and 0
  for one that is.
- **`TlsAlloc` and the slots** (`tlsSlots`), with host threads, whose
  stand-ins they are:
  - `TlsAlloc` gives the indexes up to the loader's count (1088 under NT
    5, the most the [Thread Local Storage][tls] page gives a process),
    and clears the index's slot in every thread, as
    [its page][tlsalloc] says; an index from 64 is cleared only where a
    thread has its expansion array.
  - `TlsGetValue` and `TlsSetValue` use the running thread's block (FS).
    `TlsGetValue` clears the last error when it succeeds, as
    [its page][tlsgetvalue] says, and reads 0 for an index from 64 that
    the thread hasn't set.
  - Their failures set errors the pages don't name: `TlsAlloc` with none
    left `ERROR_NO_MORE_ITEMS` (259); an index past the count, or
    `TlsFree` of one not given, `ERROR_INVALID_PARAMETER` (87); no room
    for an expansion array `ERROR_NOT_ENOUGH_MEMORY` (8) *(guessed)*.
  - With `Loader{}`: 64 indexes; the slots are the host thread's, and
    for threads that take turns the host thread's that runs them;
    `TlsAlloc` leaves the slots as they were; and failures set no error.
- **The last error** (`perThreadLastError`): each thread has its own, as
  [`GetLastError`'s page][getlasterror] says, those that take turns too;
  it's kept outside the program's memory, not at the block's 0x34. With
  `Loader{}` there is one for the process.
- **What's found by name and ordinal** (`fullLookup`), under 95's loader
  and NT's alike: in [what GetProcAddress finds](#what-getprocaddress-finds).
  That 95's follows forwarders is *(inferred)*: the PE format names no
  Windows without them.

[pe-tls]: https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#the-tls-section
[teb]: https://learn.microsoft.com/en-us/windows/win32/api/winternl/ns-winternl-teb
[nt-tib]: https://microsoft.github.io/windows-docs-rs/doc/windows/Win32/System/Kernel/struct.NT_TIB.html
[debugger-teb]: https://learn.microsoft.com/en-us/windows-hardware/drivers/debuggercmds/-teb
[peb]: https://learn.microsoft.com/en-us/windows/win32/api/winternl/ns-winternl-peb
[dllmain]: https://learn.microsoft.com/en-us/windows/win32/dlls/dllmain
[disablethreadlibrarycalls]: https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-disablethreadlibrarycalls
[tls]: https://learn.microsoft.com/en-us/windows/win32/procthread/thread-local-storage
[tlsalloc]: https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-tlsalloc
[tlsgetvalue]: https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-tlsgetvalue
[getlasterror]: https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-getlasterror

### Display modes

The modes a program is offered when it lists them to choose one:

- **Two lists**, by bits, then width, then height:
  - `Win32Process::displayModes`, for every form of `EnumDisplaySettings`;
  - `DirectX::modes`, for DirectDraw's `EnumDisplayModes` and, its 16-
    and 32-bit ones, Direct3D 8's `EnumAdapterModes`
    ([DirectX](directx.md)).

  A mode is an `x86::DisplayMode` (`src/emulation/x86/display_modes.h`).
  A host can put its own anywhere in them: Jedi Knight's widescreen
  modes go last.
- **By default, those of the program's time:** 640x480, 800x600 and
  1024x768.
  - Windows lists them at 8, 16 and 32 bits. DirectX lists them at 16 and
    32 bits, and at 8 too once an engine asks (`DirectX::offerPalettized`).
  - [`provideXpCalls`](#windows-xps-calls-providexpcalls) adds 1280x1024
    and 1600x1200 at each depth to Windows's list, which Windows 95's
    `EnumDisplaySettingsA` reads too.
  - The sizes and depths are Reluva's own choice *(guessed)*: each card
    listed its own.
- **More, where a host asks** (`MediaLibraries::Machine::displayModes`,
  and the `display_modes` setting where an engine offers it). Both lists
  gain the sizes of later monitors, at each depth each has:
  - 4:3, 5:4, 5:3, 16:10 and 16:9 sizes, from 640x480 to 3840x2160, up
    to the desktop's in both directions. The desktop is the one
    `System::desktopMode` gives, where the window is: on a Mac's Retina
    display, its size in points, as SDL gives it *(inferred)*;
  - with no desktop known, as in a tool's run with no window, they stop
    at 1920x1200;
  - the desktop's own size, unless it is under 640x480 or past 4096, the
    most `ChangeDisplaySettingsA` and Direct3D 8 take.

  The list of sizes is Reluva's own *(guessed)*: the common ones of
  monitors and panels from the VGA's to 4K's. Each mode goes in before
  the first that sorts after it, so the modes already there keep their
  order.
- **Off by default.** A program that lists the modes runs more of its own
  code for more. The tests' records of LEGO Island and Alpha Team count
  its instructions or hash its memory, and they keep their values.
- **Each mode's pitch,** in DirectDraw's list and `GetDisplayMode`, is
  the one its surfaces are made with, the row rounded up to 8 bytes
  ([DirectX](directx.md)). It differs from the row only where the row
  isn't a multiple of 8 bytes. Of the lists hosts offer unasked, that's
  at Jedi Knight's 16:9 width, 854: 856 bytes at 8 bits, 1712 at 16. A
  mode a host adds of the game's own choosing can be such a width too,
  as Alpha Team's from `Game.txt` can.
- **What more leaves as it is:**
  - the desktop a program starts on, 800x600 at 16 bits;
  - the video memory DirectX says the card has (`DirectX::videoMemory`,
    32 MB). A game's buffers at the largest sizes can use all of it, and
    the free memory then reads 0;
  - `offerPalettized`, which puts in its own five 8-bit modes, not more.
- **Who asks:** LEGO Alpha Team, whose Options screen chooses from
  DirectDraw's list *(inferred)*
  ([its options](../../engines/netimmerse/games/legoalphateam/systems/options.md#in-reluva)).
  These don't ask, and why:
  - Jedi Knight and its expansion keep the mode chosen as its place in
    their sorted list of modes, and have a widescreen setting of their
    own ([hosting](../../engines/sith/games/jk/systems/hosting.md#its-start-up-as-run),
    item 24);
  - LEGO Island's display settings choose its depth, not its size
    ([running it](../../engines/legoisland/systems/running.md#how-far-it-gets));
  - the Need for Speed games have a DirectDraw of their own.

### The processor

What a program is told of the processor it runs on:

- **`setCpuProfile(profile, mhz)`** tells it it runs on one of the
  [processor's profiles](cpu-profiles.md): `CPUID`, `GetSystemInfo`,
  `IsProcessorFeaturePresent` and the registry's
  `HARDWARE\DESCRIPTION\System\CentralProcessor\0` say what that one
  says. Without one, they give the default's answers, and there's no
  such key. It adds no function, takes no memory, and writes none of the
  program's, so the engine tests' records are the same without a
  profile.
- **`timeStampFromClock`**: `RDTSC` counts as a processor at `cpuMhz()`
  would by the process's clock (`milliseconds`): within a millisecond, by
  the instructions run, up to the next millisecond's count. That's 1000
  MHz, the profile's clock, or the one `setCpuProfile` was given. Without
  it, `RDTSC` counts the instructions run. Programs time the counter
  across a `Sleep` to measure the processor (LEGO Alpha Team's
  `DDCaps::CalcProcSpeed`); LEGO Island, Alpha Team and Scooby-Doo's
  hosts ask for it.

### Windows versions

What a program is told of the Windows it runs on:

- **`setWindowsVersion(version)`** tells it it runs on one of the
  releases below (`src/emulation/x86/windows_version.h`): `GetVersion`,
  `GetVersionExA` and `GetVersionExW`, `VerifyVersionInfoA` and
  `VerifyVersionInfoW`, and the
  [runtimes'](#visual-c-nets-runtimes-msvcr70-and-msvcr71) `_osplatform`,
  `_osver`, `_winmajor`, `_winminor` and `_winver` say what it says.
  `x86::windowsVersions()` lists them oldest first, and
  `x86::findWindowsVersion(id)` finds one by the
  [`windows_version`](../../launcher-integration.md#options) setting's
  value; it finds none for `legacy` (`x86::kLegacyWindows`) or
  an id no version has. `WindowsVersion::nt()` says whether one is of
  Windows NT's line.
- **Without one** (`legacy`, the default) each gives the answer below,
  which the engine tests' records rest on, as a static C runtime picks
  its heap by the version:
  - `GetVersion` gives 0x0a280105: Windows XP, 5.1, build 2600;
  - `GetVersionExA` takes any size from 148 bytes up. It writes the four
    numbers (5, 1, 2600, platform 2) and `szCSDVersion`'s first byte, a
    NUL, and leaves the rest of the block as the program had it,
    `OSVERSIONINFOEXA`'s fields too. Under 148 bytes it fails, writing
    nothing. It never sets the last error;
  - `GetVersionExW` takes 276 or 284 bytes. It copies the four numbers
    from `GetVersionExA`, an engine's own included, zeroes the rest, and
    gives the product as a workstation (1);
  - `VerifyVersionInfo` compares with `GetVersionExA`'s numbers, no
    service pack, no suite (only `VER_AND` with none asked holds) and a
    workstation;
  - the runtimes' variables are 2, 2600, 5, 1 and 0x501.

  `setWindowsVersion` adds no function and takes no memory. A version
  given after a runtime is added rewrites those five variables in place,
  and null after a version puts back the values above; nothing else of
  the program's is written, but for the thread blocks' 0x2C where the
  version's [loader](#the-threads-block-and-static-tls), which it sets
  before the first module is loaded, has another value there.
- **Under a version:**
  - `GetVersion` gives the version's packed form, as in
    [the table](#the-versions);
  - `GetVersionExA` and `GetVersionExW` take only the structures' own
    sizes: `OSVERSIONINFO`'s (148 bytes, or 276 in UTF-16) and, where the
    version has it, `OSVERSIONINFOEX`'s (156 or 284). Another size, or a
    block not all in memory, fails with `ERROR_INSUFFICIENT_BUFFER`
    (122), writing nothing *(inferred)*: Microsoft's page says only that
    a wrong size fails, and 122 is what `GetVersionExW` sets without a
    version. They write the four numbers and the version's
    `szCSDVersion`, with zeros to its end *(guessed)*, and in an
    `OSVERSIONINFOEX` the service pack's numbers, the suites, the
    product type and a reserved byte of 0;
  - `VerifyVersionInfo` compares with the version's numbers, its
    `dwBuildNumber` as `GetVersionEx` gives it, its service pack, its
    suites (`VER_AND`: all of those asked for are there; `VER_OR`: one
    is) and its product type;
  - the runtimes' `_osplatform` is the platform, `_winmajor` and
    `_winminor` the version, `_winver` the major version above the minor
    (0x40a for 98), and `_osver` the build alone, on 95 to Me too
    *(inferred)*: from their names and their values without a version,
    as no page of Microsoft's describes them.

#### The versions

| `id` | Name | Version | `dwBuildNumber` | Platform | `szCSDVersion` | Service pack | Suites | Product | `OSVERSIONINFOEX` | `GetVersion` |
|---|---|---|---|---|---|---|---|---|---|---|
| `95` | Windows 95 | 4.0 | 0x040003b6 (950) | 1 | empty | - | - | - | no | 0xc0000004 |
| `95osr2` | Windows 95 OSR2 | 4.0 | 0x04000457 (1111) | 1 | " B" *(guessed)* | - | - | - | no | 0xc0000004 |
| `98` | Windows 98 | 4.10 | 0x040a07ce (1998) | 1 | empty | - | - | - | no | 0xc0000a04 |
| `98se` | Windows 98 Second Edition | 4.10 | 0x040a08ae (2222) | 1 | " A " *(guessed)* | - | - | - | no | 0xc0000a04 |
| `me` | Windows Me | 4.90 | 0x045a0bb8 (3000) | 1 | empty | - | - | - | no | 0xc0005a04 |
| `nt4sp6` | Windows NT 4.0 SP6 | 4.0 | 1381 | 2 | "Service Pack 6" | 6.0 | 0 *(guessed)* | 1 *(inferred)* | yes *(guessed)* | 0x05650004 |
| `2000sp4` | Windows 2000 SP4 | 5.0 | 2195 | 2 | "Service Pack 4" | 4.0 | 0 *(guessed)* | 1 | yes | 0x08930005 |
| `xp` | Windows XP | 5.1 | 2600 | 2 | empty | 0.0 | 0x110 *(inferred)* | 1 | yes | 0x0a280105 |
| `xpsp1` | Windows XP SP1 | 5.1 | 2600 | 2 | "Service Pack 1" | 1.0 | 0x110 *(inferred)* | 1 | yes | 0x0a280105 |
| `xpsp2` | Windows XP SP2 | 5.1 | 2600 | 2 | "Service Pack 2" | 2.0 | 0x110 *(inferred)* | 1 | yes | 0x0a280105 |

The NT releases are the editions for a desktop: NT 4.0 Workstation,
2000 Professional and XP Professional. Where each value comes from:

- **The versions:** Microsoft's print system protocol ([MS-RPRN]),
  notes 19 and 20 of its appendix, lists the major and minor numbers:
  4.0 for Windows 95 and NT 4.0, 4.10 (0x0a) for 98, 4.90 (0x5a) for Me,
  5.0 for 2000 and 5.1 for XP. The [`OSVERSIONINFOA`][osversioninfoa]
  page gives 2000's and XP's too.
- **The builds:** Windows Installer's
  [operating system property values][installer] give 2195 for 2000 with
  each service pack, and 2600 for XP, SP1 and SP2, with their service
  pack levels. [MS-RPRN]'s note 2 gives NT 4.0's as 1381 or more;
  exactly 1381 *(inferred)*, as a service pack keeps the build in the
  Installer's table. 95 to Me are from Microsoft's Knowledge Base, read
  in archived copies, as Microsoft's site doesn't keep those articles:
  4.00.950 for 95 and 4.00.1111 for OSR2
  (Q161020, "Implementing Windows 95 Updates"), 4.10.1998 and 4.10.2222
  for 98 and its Second Edition (206071), 4.90.3000 for Me (295413).
  That `GetVersionEx` gives the release's third number as its build is
  *(inferred)*.
- **95 to Me's `dwBuildNumber`** has the build in its low word and the
  major and minor numbers in its high word: Microsoft's Win32 reference
  of Windows 95's time, for `OSVERSIONINFO`, in an archived copy. The
  major number above the minor *(inferred)*: the order isn't stated, and
  Reluva's NFS host has it so.
- **The platform:** 2 is `VER_PLATFORM_WIN32_NT` (the `OSVERSIONINFOA`
  page). 1 is .NET's [`PlatformID.Win32Windows`][platformid], "Windows
  95 or Windows 98", which the Win32 reference calls
  `VER_PLATFORM_WIN32_WINDOWS`; Me is of the same line *(inferred)*.
- **`GetVersion`:** the low word is the major number in its low byte and
  the minor in its high byte (Microsoft's [`GetVersion`][getversion]
  page). On NT the
  high bit is clear and the build is above; on 95 and 98 the high bit is
  set and "the remaining bits of the high order word are reserved"
  (Microsoft's `GetVersion` of 1999, in an archived copy). Bit 30 is set
  as well, as Reluva's NFS and Yahtzee hosts have it *(guessed)*.
- **`szCSDVersion`:** on NT, the latest service pack ("such as
  "Service Pack 3""), empty with none (`OSVERSIONINFOA`). On 95 the Win32
  reference calls it "arbitrary additional information". OSR2's and 98
  SE's are guessed: the letter Windows shows after its version (B for
  OSR2, in Knowledge Base article Q158238; A for 98 SE), with the spaces
  Reluva's NFS host gives 98's.
- **The service pack's numbers** are N and 0 for service pack N
  ([`OSVERSIONINFOEXA`][osversioninfoexa]). `nt4sp6` doesn't tell NT
  4.0's SP6a from SP6.
- **The suites:** XP's are `VER_SUITE_TERMINAL` (0x10, "always set") and
  `VER_SUITE_SINGLEUSERTS` (0x100, set "unless the system is running in
  application server mode"), by `OSVERSIONINFOEXA`'s page, which
  describes the Windows of today *(inferred)*. 2000 Professional and NT
  4.0 Workstation had no Remote Desktop, so none *(guessed)*.
- **The product type** is `VER_NT_WORKSTATION` (1), which
  `OSVERSIONINFOEXA` gives for XP Professional and 2000 Professional; NT
  4.0 Workstation's is taken to be the same *(inferred)*.
- **`OSVERSIONINFOEX`** is Windows 2000's on: its page's requirements,
  [`GetVersionExA`][getversionexa]'s, and the Platform SDK of 1999
  ("Windows NT: Requires version 5.0 or later. Windows: Unsupported.").
  That NT 4.0's sixth service pack takes it too is a guess *(guessed)*:
  no page of Microsoft's found says so.
- **`VerifyVersionInfo`'s rules** (the order of the comparisons,
  `VER_AND` and `VER_OR`, `ERROR_OLD_WIN_VERSION`) are
  [its own page's][verifyversioninfoa] and
  [`VerSetConditionMask`'s][versetconditionmask]. So is a condition on
  the major version standing for those on the minor version and the
  service pack: the page's major version greater than 5 with a minor
  version at most 1 is tested as a minor version greater than 1. That a
  major version's `VER_EQUAL` leaves theirs as they are is
  *(inferred)*: the page's range example, a major version of 5 with a
  minor version greater than 0, then of 5 with one at most 1, needs it,
  though the rule names no exception.
- **The runtimes' variables** were in Visual C++'s runtimes up to 2005:
  Microsoft's ["Breaking Changes (CRT)"][crt2008] for Visual C++ 2008
  lists them as removed, with `GetVersion` and `GetVersionEx` to use
  instead.

#### The system under a version

A version brings more than its numbers (`win32_profile.cpp`): the
registry's values installed programs read, the shell's folders, and the
process's environment, each as the version's line and release lay them
out. Without a version there are none of these: no key below, an empty
environment, and the shell's folders as each call gives them
([files](#drives-adddrive), [the rest](#what-reluva-supports)).

The folders all follow those the stand-ins give under every version:
`C:\WINDOWS`, `C:\WINDOWS\SYSTEM` and `C:\WINDOWS\TEMP` for the
Windows, system and temporary folders, NT's too, and `User` and `RELUVA`
for the user's and the computer's names (`GetUserNameA`,
`GetComputerNameA`). The profiles' folders:

| Folder | 95 to Me | NT 4.0 | 2000 and XP |
|---|---|---|---|
| The user's profile (`CSIDL_PROFILE`) | none | `C:\WINDOWS\Profiles\User` | `C:\Documents and Settings\User` |
| Desktop (`CSIDL_DESKTOP`, `CSIDL_DESKTOPDIRECTORY`) | `C:\WINDOWS\Desktop` | the profile's `Desktop` | the profile's `Desktop` |
| My Documents (`CSIDL_PERSONAL`) | `C:\My Documents` | the profile's `Personal` *(guessed)* | the profile's `My Documents` |
| Application Data (`CSIDL_APPDATA`) | `C:\WINDOWS\Application Data` | the profile's `Application Data` | the profile's `Application Data` |
| Local application data (`CSIDL_LOCAL_APPDATA`) | as Application Data | as Application Data *(guessed)* | the profile's `Local Settings\Application Data` |
| All users' desktop, application data and documents (`CSIDL_COMMON_DESKTOPDIRECTORY`, `CSIDL_COMMON_APPDATA`, `CSIDL_COMMON_DOCUMENTS`) | as the user's | `C:\WINDOWS\Profiles\All Users`' `Desktop`, `Application Data`, `Documents` *(guessed)* | `C:\Documents and Settings\All Users`' `Desktop`, `Application Data`, `Documents` |
| Program Files, Common Files, Windows, System | `C:\Program Files`, `C:\Program Files\Common Files`, `C:\WINDOWS`, `C:\WINDOWS\SYSTEM` | the same | the same |

`SHGetFolderPathA` and `SHGetSpecialFolderLocation` (and the calls made
of them, `SHGetSpecialFolderPathA` and the UTF-16 forms) give these for
each of those CSIDLs, and `E_INVALIDARG` or `E_FAIL` for another.

**The registry's defaults**, each a `REG_SZ`, put there when the version
is given, but where the engine has put the value already:

| Key | Value | Under | What |
|---|---|---|---|
| `HKLM\Software\Microsoft\Windows\CurrentVersion` | `ProgramFilesDir`, `CommonFilesDir` | every version | `C:\Program Files`, `C:\Program Files\Common Files` |
| the same | `VersionNumber` | 95 to Me | the version, its minor number in two digits, and its build: `4.00.950`, `4.00.1111`, `4.10.1998`, `4.10.2222`, `4.90.3000` |
| `HKLM\Software\Microsoft\Windows NT\CurrentVersion` | `CurrentVersion` | NT | `4.0`, `5.0`, `5.1` |
| the same | `CurrentBuildNumber` | NT | the build, as `GetVersionEx`'s `dwBuildNumber`: `1381`, `2195`, `2600` |
| the same | `CSDVersion` | NT with a service pack | `szCSDVersion`: `Service Pack 2`; not there without one *(guessed)* |
| the same | `ProductName` | NT | `Microsoft Windows NT`, `Microsoft Windows 2000`, `Microsoft Windows XP` *(guessed)* |
| the same | `SystemRoot` | NT | `C:\WINDOWS` |
| `HKLM\Software\Microsoft\DirectX` | `Version` | every version | `4.07.00.0700` (DirectX 7.0), or `4.08.00.0400` (8.0) with [MediaLibraries](media-libraries.md)' `directX8`, as `setDirectXVersion` gives it; not there till it does |
| `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Shell Folders` | `Desktop`, `Personal`, `AppData` | every version | the folders above |
| the same | `Local AppData` | 2000 and XP | the folder above |
| `HKLM\Software\Microsoft\Windows\CurrentVersion\Explorer\Shell Folders` | `Common Desktop`, `Common AppData`, `Common Documents` | NT | the folders above |

A new version, or none, takes the last version's defaults away, and the
keys they alone made, but for a value the program wrote over; it leaves
the engine's values, and the program's. The processor's key is the
[CPU profile's](cpu-profiles.md#what-windows-says), not the version's.

**The environment** is the version's, its variables sorted by their names
ignoring case, as Windows keeps them:

| Variable | 95 to Me | NT |
|---|---|---|
| `windir` | `C:\WINDOWS` | `C:\WINDOWS` |
| `winbootdir` | `C:\WINDOWS` | - |
| `COMSPEC` (`ComSpec` on NT) | `C:\WINDOWS\COMMAND.COM` | `C:\WINDOWS\SYSTEM\cmd.exe` |
| `PATH` (`Path` on NT) | `C:\WINDOWS;C:\WINDOWS\COMMAND` | `C:\WINDOWS\SYSTEM;C:\WINDOWS` |
| `PROMPT` | `$p$g` | - |
| `TEMP`, `TMP` | `C:\WINDOWS\TEMP` | `C:\WINDOWS\TEMP` |
| `OS` | - | `Windows_NT` |
| `SystemRoot`, `SystemDrive` | - | `C:\WINDOWS`, `C:` |
| `COMPUTERNAME`, `USERNAME` | - | `RELUVA`, `User` |
| `USERPROFILE`, `HOMEDRIVE`, `HOMEPATH` | - | the profile, `C:` and the profile without its drive |
| `NUMBER_OF_PROCESSORS` | - | `1` |
| `PATHEXT` | - | `.COM;.EXE;.BAT;.CMD`, and on 2000 and XP `;.VBS;.VBE;.JS;.JSE;.WSF;.WSH` |
| `PROCESSOR_ARCHITECTURE` | - | `x86` |
| `PROCESSOR_IDENTIFIER`, `PROCESSOR_LEVEL`, `PROCESSOR_REVISION` | - | as CPUID says, a profile's or not: `x86 Family 5 Model 4 Stepping 3, GenuineIntel`, `5`, `0403` (the model and the stepping, two hex digits each) |
| `ALLUSERSPROFILE`, `APPDATA`, `CommonProgramFiles`, `ProgramFiles` | - | on 2000 and XP: the folders above |

The environment is made when a program first asks for it, so it follows
a CPU profile given after the version. The calls on it:

- `GetEnvironmentStrings`, `GetEnvironmentStringsA` and
  `GetEnvironmentStringsW` give a block of `name=value` strings, each
  with its NUL and a NUL after the last, made afresh each time, which
  `FreeEnvironmentStrings` frees;
- `GetEnvironmentVariableA` finds a name ignoring its case, and gives the
  length it wrote, or with too little room the room it needs, its NUL
  counted, writing nothing; one that isn't there fails with
  `ERROR_ENVVAR_NOT_FOUND` (203);
- `SetEnvironmentVariableA` sets a variable, a new one where it sorts, an
  old one keeping its name's case, and deletes it with no value; a name
  that's empty or holds an `=` fails with `ERROR_INVALID_PARAMETER` (87)
  *(guessed)*, deleting one that isn't there succeeds *(guessed)*;
- `ExpandEnvironmentStringsA` and `W` put each `%name%`'s value in its
  place, ignoring the name's case; a name that isn't there, `%%`, and a
  `%` without its pair stay as they are, and the text goes on after the
  second `%` of a pair *(inferred)*. They give the characters the
  expanded text takes, its NUL counted, written only where they fit;
- `GetEnvironmentVariableW` and `SetEnvironmentVariableW` do the same in
  UTF-16, as code page 1252.

The C runtimes' `getenv` ([MSVCR71's](#visual-c-nets-runtimes-msvcr70-and-msvcr71))
asks `GetEnvironmentVariableA`, so it finds these too. Under a version,
`ExpandEnvironmentStringsA` and `W` and the two UTF-16 forms are there
as soon as a program imports them, or asks `GetProcAddress`; they take
no address before, so a version still adds no function to a program
that doesn't use them, and they stay once given, a version or none
after acting on the environment there is then.

#### The registry kept between runs

`Win32Process::keepRegistry(file)` keeps what the program changes in the
registry in a [REGEDIT4 file](reg-file.md): read when it's called, if
it's there, and written again at each change the program makes. Only the
program's changes go there, made through the registry's calls
(`RegCreateKeyExA`, `RegSetValueExA`, `RegDeleteKeyA`,
`RegDeleteValueA` and their other forms): the keys it made, the values
it wrote, as they are, and its deletions, a deleted key's first, so
that a default or an engine's value it deleted stays deleted in the
next run. What the engine or a version puts there isn't kept. It's for
after `setWindowsVersion` and the engine's own values, before the
program runs; a file that doesn't read is an error, and nothing is kept.
No host asks for it yet: the hosts of Jedi Knight and LEGO Island keep
their games' values in their own records, which stay as they are.

#### What doesn't follow the version

- `GetWindowsDirectoryA` gives `C:\WINDOWS` and `GetSystemDirectoryA`
  `C:\WINDOWS\SYSTEM`, Windows 95's folders, under every version, NT's
  too, and `GetTempPathA` `C:\WINDOWS\TEMP\`; the environment and the
  registry's defaults [follow them](#the-system-under-a-version).
- [VERSION.dll's functions](#files-versions-versiondll), the UTF-16
  forms too, are the same under every version, and the system's DLLs
  have no version under any.
- The processor's key under `HKEY_LOCAL_MACHINE\HARDWARE`, which a
  [CPU profile](cpu-profiles.md#what-windows-says) writes, is NT's
  form under 95 to Me too.
- A program reads the first page of memory, as 95 to Me let it, only
  where an engine sets `Cpu::readableFirstPage` (NFS's and Yahtzee's
  hosts), not by the version.
- The UTF-16 functions all work under 95 to Me, as on NT, and
  `VerifyVersionInfo` and `VerSetConditionMask` are there under 95 to Me
  and NT 4.0, which hadn't them (Microsoft's pages give Windows 2000 for
  both).
- A 16-bit program's `GetVersion` is Windows 3.10's ([win16.md](win16.md)).
- Yahtzee's and NFS's hosts answer `GetVersion` and `GetVersionExA`
  themselves (Windows 95's and 98's numbers of their own), and a version
  doesn't change those.

The launcher offers a version as the *Windows Version* setting
(`windows_version`) for the games whose hosts run their whole program on
these stand-ins: LEGO Island (`legoisland`), LEGO Alpha Team
(`netimmerse`), Jinx at the Sphinx (`scoobydoo`), and Jedi Knight and
Mysteries of the Sith (`sith`)
([launcher-integration.md](../../launcher-integration.md#options),
`src/engines/hosted_machine.h`). Each host gives it to
`setWindowsVersion` as soon as it makes the process, before any module
is loaded, so the version's loader holds for all of them, and leaves the
call out where it's unset. How each game plays under any version hasn't
been tried. Yahtzee and NFS aren't offered it, as their own answers
above would stay as they are.
`common.unit.hosted_machine` checks the row and how the setting and the
tools' `-windows` are read, `gui.unit.labels` that only these engines
offer it, and each engine's own test the process told of it
([processor profiles](cpu-profiles.md#used-by)).

[MS-RPRN]: https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-rprn/
[osversioninfoa]: https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-osversioninfoa
[osversioninfoexa]: https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-osversioninfoexa
[getversion]: https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getversion
[getversionexa]: https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getversionexa
[verifyversioninfoa]: https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-verifyversioninfoa
[versetconditionmask]: https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-versetconditionmask
[installer]: https://learn.microsoft.com/en-us/windows/win32/msi/operating-system-property-values
[platformid]: https://learn.microsoft.com/en-us/dotnet/api/system.platformid
[crt2008]: https://learn.microsoft.com/en-us/previous-versions/visualstudio/visual-studio-2008/ms235497(v=vs.90)

### Memory under a profile

What a program is told of the machine's memory, and how its addresses
are given out (`win32_memory.cpp`):

- **`setMemoryProfile(profile)`** tells it the machine has one of the
  memories below (`src/emulation/x86/memory_profile.h`).
  `x86::memoryProfiles()` lists them smallest first, and
  `x86::findMemoryProfile(id)` finds one by the
  [`memory`](../../launcher-integration.md#options) setting's value; it
  finds none for `legacy` (`x86::kLegacyMemory`) or an id no profile
  has. A process under one is meant to have the 2 GB a program's
  addresses reach (`x86::kProfileMemorySize`), which
  `x86::memorySizeFor(profile, usual)` gives a host to make its `Cpu`
  with, and the host's usual size without one. With less, the answers
  are the profile's, but there's only that much room.
  `setMemoryProfile` adds no function and takes no memory: the stand-ins
  it changes keep their addresses, and `GlobalMemoryStatusEx` is
  provided only when a program imports it.
- **Without one** (`legacy`, the default) the answers are those the
  engine tests' records rest on, pinned by `common.unit.windows_memory`:
  - `GlobalMemoryStatus` reports 256 MB, a page file twice that, the
    address space 0x7FFE0000 bytes, and as free, of all three, the
    arena's free bytes;
  - `VirtualAlloc` gives a block from the arena, 64 KB aligned, and a
    commit inside a block gives its pages back as they are; at an
    address it takes the 64 KB boundary below, whether reserving or
    committing, so committing pages never reserved works. `VirtualFree`
    frees a block given out with `MEM_RELEASE`, and says yes to anything;
  - `VirtualQuery` describes a block as committed from the page asked to
    its end, a module as its image, every page in memory as one page
    committed, and any page past memory as one page free;
  - the main thread's stack is 4 MB, whatever the EXE's header asks, and
    each of `CreateThread`'s is 1 MB, whatever size it's given.
- **Under a profile:**
  - `GlobalMemoryStatus` and `GlobalMemoryStatusEx` report the profile's
    memory, and as in use the system's quarter of it *(guessed)* and
    what the process has committed: what its arena has given out, less
    the pages reserved and not committed. What's free is the rest, but
    never under a sixteenth of the memory, as Windows pages out rather
    than run out *(guessed)*; `dwMemoryLoad` is the share in use, in
    whole percent, rounded down. The commit limit (`dwTotalPageFile`)
    is the memory and the page file, which is half as large again, as
    Windows XP's setup makes it *(inferred)*: Microsoft's
    [MEMORYSTATUS][ms] page calls it "physical memory plus the size of
    the page file, minus a small overhead", taken here as none. What
    can still be committed is the limit less what's in use. The address
    space (`dwTotalVirtual`) is NT's 0x7FFE0000 bytes, 64 KB to
    0x7FFEFFFF as `GetSystemInfo` gives it, or 95 to Me's 0x7FC00000, 4
    MB to 2 GB *(inferred)*; what's free of it is the arena's free bytes;
  - `GlobalMemoryStatus`'s 32 bits: over 2 GB and under 4 GB, the
    memory and what's free of it read as 2 GB unless the EXE is linked
    `/LARGEADDRESSAWARE`, and a count of 4 GB or more as -1, as
    Microsoft's [GlobalMemoryStatus][gms] page says. Which counts the
    -1 reaches is *(inferred)*: the page names no member, so every one
    that overflows does, the commit limit of the 2 GB and 3 GB profiles
    among them;
  - `GlobalMemoryStatusEx` gives the counts whole, in 64 bits, its
    `ullAvailExtendedVirtual` 0 ([MEMORYSTATUSEX][msx]), and fails with
    `ERROR_INVALID_PARAMETER` (87) unless `dwLength` is 64. It's there
    under no version and under 2000 and later, not under 95 to NT 4.0
    *(inferred)*: Microsoft's pages today give XP, the oldest release
    they list for anything, and that it came with 2000 is from the
    function's age, not from a page. `provideXpCalls` adds it under any
    version, as before;
  - `VirtualAlloc` keeps each page reserved or committed, as its
    [page][va] has it: a reservation of free pages, anywhere at 64 KB or
    at the 64 KB boundary below the address asked, ending at the last
    page the range touches; a commit of pages all in one reservation,
    those committed already kept as they are; or both at once, and
    `MEM_COMMIT` alone with no address reserves too. A commit of pages
    not all reserved fails with `ERROR_INVALID_ADDRESS` (487), as does
    a reservation where something is; a size or protection of 0, or
    no `MEM_COMMIT` or `MEM_RESERVE`, with 87; a range below 64 KB or
    past the address space with 87 *(inferred)*; and a reservation anywhere with no room
    with `ERROR_NOT_ENOUGH_MEMORY` (8) *(inferred)*. `MEM_RESET` keeps
    the pages as they are, which its page allows, and `MEM_TOP_DOWN` is
    ignored: the lowest room is taken;
  - `VirtualFree`'s `MEM_DECOMMIT` gives pages back to being reserved,
    zeroed, a size of 0 at a reservation's start meaning all of it;
    `MEM_RELEASE` frees a whole reservation, from its start with a size
    of 0 ([VirtualFree][vf]). Other sizes, addresses, or both flags or
    neither, fail with 87, and an address in no reservation with 487;
  - `VirtualQuery` describes, as [MEMORY_BASIC_INFORMATION][mbi] has
    it, the run of pages from the one asked with the same state and
    protection in its reservation (reserved pages' protection 0), the
    reservation's start and protection as the allocation's; a module as
    its image; the free run of the arena the page is in, the first 64 KB
    and everything past the emulated memory as free (`PAGE_NOACCESS`,
    no allocation); and a page of the process's other memory (its heap,
    stacks and blocks) as one page committed, as without a profile. Past
    the address space it fails with 87, and with a size under 28 bytes
    with `ERROR_BAD_LENGTH` (24) *(inferred)*;
  - the main thread's stack is as large as the EXE's
    `SizeOfStackReserve` ([PE format][pe-optional]), rounded up to 64
    KB, at most 256 MB, made again by `start` and `run` before the
    program's entry if nothing is on it yet. Where the stack was made at
    the top of memory with the thread's blocks (`stackAtTop`), the old 4
    MB stays given out. The thread's block's `StackLimit` is the bottom
    of the reserve, not of what Windows would have committed;
  - `CreateThread`'s stack, by Microsoft's
    ["Thread Stack Size"][stacksize]: the EXE's reserve (1 MB without
    one), unless the size asked is as large or larger, rounded up to 1
    MB then; with `STACK_SIZE_PARAM_IS_A_RESERVATION` (0x10000), under
    no version or XP and later, the size asked rounded up to 64 KB
    *(guessed)*: [CreateThread][createthread]'s page today names no
    release for the flag, and 2000 and earlier are taken to lack it.
    With no room for it, the thread isn't made, and the error is 8.

  The profiles, their page files half as large again:

  | `id` | Name | Memory | Page file |
  |---|---|---|---|
  | `16mb` | 16 MB | 16 MB | 24 MB |
  | `32mb` | 32 MB | 32 MB | 48 MB |
  | `64mb` | 64 MB | 64 MB | 96 MB |
  | `128mb` | 128 MB | 128 MB | 192 MB |
  | `256mb` | 256 MB | 256 MB | 384 MB |
  | `512mb` | 512 MB | 512 MB | 768 MB |
  | `1gb` | 1 GB | 1 GB | 1.5 GB |
  | `2gb` | 2 GB | 2 GB | 3 GB |
  | `3gb` | 3 GB | 3 GB | 4.5 GB |

  None is over 4 GB, which a 32-bit Windows of the time couldn't use.
- **The host's memory.** The arena zeroes what it gives out with
  `zeroPages`, which on Linux hands a large run's whole pages back with
  `madvise(MADV_DONTNEED)`, the system giving them zeroed when next
  touched ([cpu.md](cpu.md)); a 512 MB reservation, or a decommit,
  takes nothing then. On macOS and Windows it's a memset, as their calls
  of the kind don't promise zeros.

What's left out, under every profile:

- **Committing the emulated memory as it's used on a Windows host.** It
  stays reserved and committed at once, so 2 GB counts against the
  host's commit limit from the start, though only the pages touched
  take its memory. Committing on first touch would need a handler of
  the host's access faults, and the host's own `ReadFile`, which the
  file stand-ins read into the program's memory with, fails on pages not
  committed rather than faulting, so no handler would see them.
- The 3 GB a large-address-aware program has under 4GT, and 95 to Me's
  shared memory above 2 GB: the address space is 2 GB under every
  version.
- Pages' protection: it's kept for `VirtualQuery` alone, every page
  stays readable and writable, reserved ones too, `VirtualProtect`
  changes nothing, and there are no guard pages: a stack doesn't grow
  a page at a time, and a program reading past its stack's end doesn't
  fault there.
- `MEM_TOP_DOWN`'s placement, `MEM_WRITE_WATCH`, `MEM_PHYSICAL` and
  `MEM_LARGE_PAGES`.
- Heaps' sizes: `HeapCreate`'s maximum isn't kept, and a heap's blocks,
  like `GlobalAlloc`'s and `LocalAlloc`'s, are the arena's, so
  `VirtualQuery` sees them as single committed pages.
- `SizeOfStackCommit`, which is read from the header but changes
  nothing, as every page of a stack is there from the start.

The launcher offers a profile as the *Memory* setting (`memory`) to the
same games as the [Windows version](#what-doesnt-follow-the-version),
whose hosts give it to `setMemoryProfile` after `setWindowsVersion` and
make their `Cpu` with `memorySizeFor`; their tools take it as `-ram`
(LEGO Island's has a `-memory` of its own, the size in MB without a
profile). How each game plays with any profile hasn't been tried. The
same games offer a *Graphics Card* (`graphics_card`, `-card`) and its
*Card's Video Filter* (`card_video_filter`, `-video-filter`), which their
hosts give to `DirectX::useCard`
([directx.md](directx.md#the-card)), and a *Voodoo as Second Device*
(`voodoo_device`), given to `DirectX::offerVoodoo`
([directx.md](directx.md#a-voodoo-as-the-second-device)), and a *Sound
Card* (`sound_card`, `-sound-card`), given to `DirectSound::useCard`
([dsound.md](dsound.md#the-card)). Their *3D Sound For* (`sound_3d`,
`-sound-3d`) is how the player listens, not the machine: on
*Headphones* DirectSound's 3D buffers and A3D's sources are placed by
[a model of a head](../audio/binaural.md).

[gms]: https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-globalmemorystatus
[ms]: https://learn.microsoft.com/en-us/windows/win32/api/winbase/ns-winbase-memorystatus
[msx]: https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/ns-sysinfoapi-memorystatusex
[va]: https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualalloc
[vf]: https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualfree
[mbi]: https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-memory_basic_information
[pe-optional]: https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#optional-header-windows-specific-fields-image-only
[stacksize]: https://learn.microsoft.com/en-us/windows/win32/procthread/thread-stack-size
[createthread]: https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createthread

### Windows XP's calls (`provideXpCalls`)

Programs of Windows XP's early years, and Visual C++ 7 to 9's C runtimes,
call more than the above. `Win32Process::provideXpCalls` adds what they
commonly do (`win32_xp.cpp`, `win32_xp_user.cpp`, and the registry's in
`win32_registry.cpp`). An engine asks for it, after `addDrive`,
`useHostThreads` and stand-ins of its own, and before it loads the
program. Unasked, an import still says it's missing, and the addresses
the engine tests' records hold stay as they are. The `windows` engine
asks for it for the records that need it.

- **UTF-16 forms.** Each is its narrow twin's stand-in, called with the
  text in code page 1252 ('?' for what that lacks), so both do the same.
  A form whose twin isn't there isn't added: without drives there's no
  `GetFullPathNameW`.
- **The C runtime's start-up:** `GetStartupInfoW`, `GetCommandLineW`,
  `HeapSetInformation`, `InitializeCriticalSectionAndSpinCount`,
  `InterlockedCompareExchange` and the singly linked lists,
  `EncodePointer` (which changes nothing), `IsProcessorFeaturePresent` (as
  `CPUID` says, a [profile's](#the-processor) or not: no SSE),
  `GetSystemTimeAsFileTime`. `FlsAlloc` isn't
  there, as Windows XP hasn't got it (it came with Vista); a runtime asks
  for it by name and uses `TlsAlloc` instead, which needs host threads.
- **The system:** `GetVersionExW` and `VerifyVersionInfo` (Windows XP
  with no service pack, or a [version](#windows-versions)),
  `GlobalMemoryStatusEx`, affinity masks for the one processor, a
  priority class that's only kept, English (United States) as every
  default language, and the user's name, `User`.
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
  names in `WM_CREATE`'s structure, as code page 1252, unless the host
  asks for [Unicode windows](#unicode-windows). No other message's
  text is turned (a list box's strings, say).
- **The pointer:** `TrackMouseEvent` is accepted, but `WM_MOUSELEAVE` is
  never sent. `LoadImage` gives icons and cursors as `LoadIconA` and
  `LoadCursorA` do; for bitmaps and files it fails, saying so to
  `output`.
- **The display:** one monitor, `\\.\DISPLAY1`, all of it free for
  windows. `EnumDisplaySettings`, in all four forms, lists the
  [display modes](#display-modes), with 1280x1024 and 1600x1200 added,
  at 60 Hz. The display's description is Reluva's own, `Reluva`.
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
  there's no input method.
- **Given an address only when imported**, as Unreal Tournament 2003's
  demo imports them, so a program that doesn't has every address it
  would have had without them. From Microsoft's pages for each call:
  - `FindWindowEx` (both forms): the parent's children in the order
    they were made, from the one after its second argument; a parent of
    0 means the top-level windows. Class and title, where given, must
    match, the class ignoring case. `HWND_MESSAGE`'s message-only
    windows aren't kept apart from the others, so none is found there.
  - `GetClassInfoEx` (both forms): `GetClassInfoA`'s fields after the
    size the caller set. No small icon is kept, so `hIconSm` is 0. The W
    form gives back the class name it was asked for, and a menu named by
    text as 0, since the class keeps its names narrow.
  - The common controls' classes (`SysTabControl32`, `SysListView32`,
    `SysTreeView32`, `msctls_progress32`, `msctls_trackbar32`,
    `tooltips_class32`) and RICHED32's `RICHEDIT` are registered, drawn
    by `DefWindowProc` as the edit and static controls are here. On
    Windows, COMCTL32 and RICHED32 register them as they're loaded.
    UT2003's Window.dll loads RICHED32 without looking at the result,
    then asks `GetClassInfoEx` for each to make its own classes from.
  - `GetProcessWorkingSetSize`: the defaults Windows gives a process, 50
    pages at least and 345 at most *(published)*.
    `SetProcessWorkingSetSize` takes the request and changes nothing.
  - `Shell_NotifyIcon` (both forms): with no notification area, an icon
    added, changed or deleted is taken and never shown.
  - `GlobalAddAtomW` and `GlobalFindAtomW`: the narrow forms' table.
  - `DrawTextW`, where `useEraGdi()` gives `DrawTextA`.
  - `SetKeyboardState`: the table `GetKeyboardState` and `GetKeyState`
    read. Here that's the keys' own state, which `GetAsyncKeyState`
    reads too, and no key is ever toggled, so only each byte's top bit
    is kept *(inferred)*.
  - `RegisterHotKey` and `UnregisterHotKey`: taken, but no `WM_HOTKEY`
    ever comes. The keys go to the program's window as they're pressed.
- **Overlapped I/O** (`win32_files.cpp`), on a drive's files and devices:
  - `ReadFile` and `WriteFile` given an `OVERLAPPED` on a file start at
    its offset (+8, the high half +12; files up to 2 GB), and are done
    before they return, as Windows does for a disk file in its cache.
    Its status (+0) and bytes (+4) are written, and its event (+16) set.
    Before the call returns, the file pointer is moved to the end of the
    bytes moved, as for a handle opened without `FILE_FLAG_OVERLAPPED`
    *(published)*. Without the XP calls the offset is ignored, as before.
  - A read at or past the end fails with `ERROR_HANDLE_EOF`, and
    `GetOverlappedResult` says so too, from the status
    `STATUS_END_OF_FILE` *(published)*.
  - `ReadFileEx` and `WriteFileEx` do the same, but leave the event
    field alone (the program may keep its own data there). They then
    queue the completion routine (error, bytes, `OVERLAPPED`) to the
    calling thread. A read at the end succeeds, and its routine is told
    `ERROR_HANDLE_EOF` *(published)*.
  - A device's `ReadFileEx` with nothing there waits, its status
    `STATUS_PENDING`. Its routine is queued once there is something,
    when the thread waits alertably.
  - `CancelIo` ends the handle's pending reads with `STATUS_CANCELLED`:
    their routines are told `ERROR_OPERATION_ABORTED`, or their events
    are set.
  - mapPath's files (an engine without drives) aren't overlapped:
    `ReadFileEx` and `WriteFileEx` refuse them with
    `ERROR_INVALID_HANDLE`.
  - Windows 95 and 98 have no overlapped I/O on disk files *(published)*.
    That isn't followed under their [versions](#windows-versions): a
    game that falls back without it is given the NT behaviour.
- **APCs** (`win32_threads.cpp`), with host threads only:
  - `QueueUserAPC` queues a routine to a thread, to run with its one
    argument at the thread's next alertable wait.
  - Those waits are `SleepEx`, `WaitForSingleObjectEx`,
    `WaitForMultipleObjectsEx`, `MsgWaitForMultipleObjectsEx` with
    `MWMO_ALERTABLE`, and `SignalObjectAndWait`.
  - A wait the queue ends runs every routine queued for the thread, in
    the order queued, including those queued while they run. It then
    returns `WAIT_IO_COMPLETION` *(published)*.
  - An object already signalled ends the wait first, and leaves the
    routines queued *(guessed)*: Microsoft's pages don't give the order.
  - A wait that isn't alertable never runs them.
  - `SignalObjectAndWait` sets an event, releases a mutex or gives a
    semaphore one back, then waits. The two steps aren't one, but no
    other thread runs between them.
  - Without host threads the `Ex` waits are the plain ones, and nothing
    runs a routine.
- **Waitable timers** (`win32_xp_threads.cpp`), with host threads:
  - `CreateWaitableTimer` makes a timer, synchronization or manual
    reset. `SetWaitableTimer` sets it due in 100 ns units: from now if
    negative, else at a FILETIME in UTC (one past is due at once).
    Setting it leaves it not signalled *(published)*.
  - A wait signals it once due; a synchronization timer is taken by the
    wait that sees it. A period sets it again each time; one that falls
    behind is set a period from now, with no burst to catch up.
  - A completion routine is queued, as an APC, to the thread that set
    the timer, with its argument and the FILETIME it was signalled.
  - `CancelWaitableTimer` stops it, leaving it as signalled as it was.
    Setting it again or cancelling it takes back its routines still
    queued *(published)*.
  - `resume` gives `ERROR_NOT_SUPPORTED` with success: nothing wakes the
    computer. A timer's name doesn't let another program find it, as
    none runs.
- **Timer queues**, with host threads:
  - `CreateTimerQueueTimer` times are in milliseconds, and
    `WT_EXECUTEONLYONCE` drops the period. `ChangeTimerQueueTimer`
    changes both.
  - The callbacks, callback(parameter, TRUE), run one at a time on a
    thread of their own, of normal priority. Windows has a pool of
    threads for them *(published)*.
  - `DeleteTimerQueueTimer` and `DeleteTimerQueueEx` stop them. If a
    callback is running, `INVALID_HANDLE_VALUE` waits for it to return,
    and an event is set then. With neither, they fail with
    `ERROR_IO_PENDING`, the timer deleted all the same *(published)*.
    From the callback itself, they return at once.
- **Completion ports** (`win32_files.cpp`):
  - `CreateIoCompletionPort` makes a port, or ties a handle to one with
    a key. Each overlapped read or write the handle finishes then posts
    a packet (bytes, key, `OVERLAPPED`), unless the event field's low
    bit is set. A read that fails at once posts none *(published)*.
  - `PostQueuedCompletionStatus` posts one of the program's own.
  - `GetQueuedCompletionStatus` takes the oldest, waiting for one. A
    device read left pending on a handle of the port finishes, and
    posts, once there are bytes.
  - I/O that failed gives its packet with FALSE and its error. A wait
    that runs out gives FALSE, `WAIT_TIMEOUT` and no `OVERLAPPED`
    *(published)*.
  - However many threads a port allows, one runs at a time here.
- **Fibers** (`win32_xp_threads.cpp`):
  - `ConvertThreadToFiber` makes the thread's first fiber, and
    `CreateFiber` more, each with its own stack (1 MB, or as asked in
    multiples of 64 KB).
  - The thread block's +0x10 is the fiber running, and a fiber's first
    field is its data, which `GetCurrentFiber` and `GetFiberData` (both
    macros) read *(published)*. The rest of its record is Reluva's own.
  - `SwitchToFiber` keeps ESP, the registers a called function keeps
    (EBX, ESI, EDI, EBP), and the block's exception list and stack
    bounds. It then takes the other fiber's, and returns on that
    fiber's stack to where it last switched. A new fiber starts in its
    function as if it had called `SwitchToFiber`.
  - Its function returning ends the thread through `ExitThread`, as
    deleting the fiber running does *(published)*.
  - Calling `ConvertThreadToFiber` a second time fails with
    `ERROR_ALREADY_FIBER`, the error Vista's documentation names
    *(inferred)*. The x87 and SSE state isn't switched: XP's
    `SwitchToFiber` doesn't switch it either *(inferred)*.
- **Activation contexts** (`win32_xp_sxs.cpp`):
  - `CreateActCtx` reads a manifest: `lpSource`'s file, or with
    `ACTCTX_FLAG_RESOURCE_NAME_VALID` an RT_MANIFEST resource. That is
    in `hModule` with `ACTCTX_FLAG_HMODULE_VALID`, else in the loaded
    module that `lpSource` names. The context keeps the assemblies its
    `<dependentAssembly>` elements name (`manifest.h`).
  - A file that isn't a manifest gives `ERROR_SXS_CANT_GEN_ACTCTX`
    *(guessed)*: Windows' parser gives more particular errors.
  - `ActivateActCtx` and `DeactivateActCtx` keep a stack of them for
    each thread, with a cookie each, which `GetCurrentActCtx` and
    `QueryActCtxW`'s `QUERY_ACTCTX_FLAG_USE_ACTIVE_ACTCTX` read.
  - Deactivating one with others above it needs
    `DEACTIVATE_ACTCTX_FLAG_FORCE_EARLY_DEACTIVATION`, which takes
    those too. Without it, or with a cookie not on the thread's stack,
    Windows raises an exception *(published)*; here the run ends, naming
    the call.
  - A context is counted (`AddRefActCtx`, `ReleaseActCtx`, and each
    activation) and goes at 0. `QueryActCtxW` answers
    `ActivationContextBasicInformation` (1) alone.
  - Windows takes the assemblies from WinSxS, such as Microsoft.VC80.CRT
    for a program of Visual C++ 2005. Here a DLL is found as it would be
    without a context, as the stand-ins are the same whatever version
    is asked for. So nothing is redirected: `FindActCtxSectionString`
    and `FindActCtxSectionGuid` find nothing (`ERROR_SXS_KEY_NOT_FOUND`),
    and the program goes on with the plain names.

- **OLE Automation** (`win32_xp_oleaut.cpp`, `win32_xp_picture.cpp`).
  These are given only to a program that imports them, by name or by
  ordinal, so others' memory and natives stay as they were. The ordinals
  are read from the export table of the OLEAUT32.dll that Acrobat
  Reader 4 put on the Jinx disc *(confirmed)*.
  - **BSTRs:** the length in bytes before the text, a 16-bit NUL after
    it *(published)*; `SysAllocString` and its like, and
    `SysAllocStringByteLen`'s bytes as they are.
  - **VARIANTs:** `VariantInit`, `VariantClear` (a BSTR freed, an
    interface released, an array destroyed), `VariantCopy` (all of them
    copied), and `VariantChangeType` between the integers, `VT_R4`,
    `VT_R8`, `VT_BOOL` and `VT_BSTR`, in the "C" locale. Numbers round to
    the nearest, halves to the even one *(inferred)*: that is what
    Automation's conversions are known to do. A boolean becomes "-1" or
    "0", or "True" or "False" with `VARIANT_ALPHABOOL` *(published)*. A
    real becomes text with 15 digits *(guessed)*. Out of range gives
    `DISP_E_OVERFLOW`, and text that isn't a number
    `DISP_E_TYPEMISMATCH`. Dates, currency, decimals and the rest give
    `DISP_E_BADVARTYPE`.
  - **Safe arrays:** `SAFEARRAY` as oaidl.h lays it out, with
    `FADF_HAVEVARTYPE`'s type in the 4 bytes before it. The bounds are
    given left to right and kept the other way round, the rightmost
    first *(inferred)*. Indexes are taken with `rgIndices[0]` the
    rightmost dimension's *(published)*, which counts fastest. Elements
    are put, got and copied with their BSTRs copied and interfaces
    counted, and freed with the array. Locks are counted: a locked array
    can't be destroyed or written.
  - **Type libraries** aren't read: `LoadTypeLib` and its like give
    `TYPE_E_CANTLOADLIBRARY`, as on a machine where the library isn't
    registered.
  - **Pictures:** `OleLoadPicture` reads its bytes through the stream's
    own `Read`, all of them when the size is 0, and decodes BMP, JPEG,
    GIF (its first frame) and PNG. What it can't decode gives
    `CTL_E_INVALIDPICTURE`. `OleLoadPicturePath` takes a file's path or a
    `file:` URL; the web isn't reached.
  - The `IPicture` (or `IPictureDisp`) holds a DIB section of 32 bits.
    Its size is in HIMETRIC at 96 pixels to the inch, rounded, as the
    screen's is here. `Render` takes its source in HIMETRIC from the
    bottom up, so the whole picture is (0, height, width, -height)
    *(published)*, and draws it with `StretchBlt`.
  - `SelectPicture` puts its bitmap into a DC, and the bitmap is deleted
    with the picture. `IPictureDisp`'s properties by name aren't there,
    there being no type information. Neither are icons, metafiles or
    `SaveAsFile`.
  - **Streams** (ole32): `CreateStreamOnHGlobal` begins with the block's
    bytes, its whole `GlobalSize`, and grows. `GetHGlobalFromStream`
    puts what was written in the block. Windows grows the block in
    place; here one too small is swapped for one that fits, with a new
    handle. Clones share the bytes, each with a place of its own.

- **COM servers** (`win32_xp_com.cpp`). A class an engine stands in for
  is made by that still. `CoCreateInstance` looks any other up as
  Microsoft documents in-process servers *(published)*. The DLL is
  named by the default value of
  `HKEY_CLASSES_ROOT\CLSID\{class}\InprocServer32`, or of the same key
  under `HKEY_LOCAL_MACHINE\Software\Classes`. The DLL is loaded as
  `LoadLibraryA` loads one, its `DllGetClassObject` gives the class's
  `IClassFactory`, and the factory's `CreateInstance` makes the object.
  The factory is released after. `CoGetClassObject` gives the factory
  itself, for an in-process server alone. `CLSIDFromProgID` reads
  `HKEY_CLASSES_ROOT\name\CLSID`. These three are given only to a
  program that imports them.
  - A game's installer leaves the server's keys, so its record sets
    them in `registry`. `Win32Process::registerServer` does what regsvr32
    does instead: it loads the DLL and calls its `DllRegisterServer`.
  - The server's `ThreadingModel` isn't looked at: every object is made
    on the thread that asks. Nor is `DllCanUnloadNow`: a server's DLL
    stays loaded. Errors are the documented ones: `REGDB_E_CLASSNOTREG`
    with no key, `CO_E_DLLNOTFOUND` for a DLL that isn't there,
    `CO_E_ERRORINDLL` for one without `DllGetClassObject`, and
    `CO_E_CLASSSTRING` for a name with no class.

- **TrueType text in GDI** (`win32_xp_fonts.cpp`), drawn by the
  [TrueType rasterizer](../truetype.md). These faces have a TrueType font:
  - those the program adds with `AddFontResource` and `AddFontResourceEx`
    (A and W), by the family in the font's name table, until
    `RemoveFontResource` takes the file's fonts away;
  - those an engine adds (`Win32Process::addFont`);
  - Arial and Helvetica, as Liberation Sans, and Times New Roman and
    Times, as Liberation Serif. Their letters are as wide as the fonts
    they stand in for *(published)*, Liberation's makers say, so text is
    laid out as on Windows. Windows itself gives Arial for Helvetica and
    Times New Roman for Times *(published)*.
  
  A face there's none for is drawn in the bitmap font, as without the XP
  calls. Bold is a weight from 600 (`FW_SEMIBOLD`) up, the family's bold
  font if it has one; Liberation Serif has no bold here.
  - **Sizes** are LOGFONT's *(published)*: a negative height is the em's
    in pixels, a positive one the cell's (from the ascent to the descent).
    0 is taken as 12 points, an em of 16 pixels *(guessed)*. Arial at 16
    pixels to the em is 18 high, as Windows makes it *(inferred)* from
    the font's own ascent and descent.
  - **Measures:** `GetTextExtentPoint32A`, `GetCharWidthA` and `DrawTextA`
    (its lines broken where they grow wider than the rectangle) measure by
    the letters' own advances. `GetTextMetricsA` gives the cell's height,
    the ascent rounded and the descent what's left. The leading inside is
    the cell less the em, the leading outside the font's line gap. The
    average width is the "x"'s and the greatest the "W"'s *(guessed)*.
    The pitch says TrueType and variable.
  - **Edges:** a pixel is ink where the outline covers half of it or more,
    as Windows draws without font smoothing *(inferred)*. With
    `ANTIALIASED_QUALITY` or `CLEARTYPE_QUALITY` (grey, not coloured, here)
    the edges are blended over what's under them, on a bitmap of 16 bits
    or more.
  - Italic, underline, strike-out, escapement and a font's width aren't
    looked at. Text is Windows-1252.

- **`ShellExecute`**, `ShellExecuteEx` and `CreateProcessW`, and
  USER32's `WaitForInputIdle`, which returns at once: see
  [programs a program starts](#programs-a-program-starts).

- **Raw input** (`win32_xp_rawinput.cpp`), with the structures'
  layouts winuser.h gives *(published)*. There's one mouse and one
  keyboard, with the input the engine passes on, as DirectInput hears
  it. These calls are given only to a program that imports them.
  - `RegisterRawInputDevices` takes the mouse (usage page 1, usage 2) and
    the keyboard (usage 6), and `RIDEV_REMOVE` lets one go. Other
    usages, a size that isn't a `RAWINPUTDEVICE`'s, or a removal with a
    window are refused. `GetRegisteredRawInputDevices` lists them.
  - A registered device's input is posted as `WM_INPUT` (`RIM_INPUT`) to
    its window, else the window with the focus, else the main one. Its
    handle is read with `GetRawInputData`, whole or its header. A mouse
    gives its motion relative (`MOUSE_MOVE_RELATIVE`), each button's
    press and release, and the wheel (`RI_MOUSE_WHEEL`, the delta in
    `usButtonData`). A keyboard gives the scan code, `RI_KEY_BREAK` for a
    release, `RI_KEY_E0` for an extended key, the virtual key and
    `WM_KEYDOWN` or `WM_KEYUP`.
  - `GetRawInputBuffer` takes what's waiting, each `RAWINPUT` at a
    multiple of 8 bytes as `NEXTRAWINPUTBLOCK` steps, and the `WM_INPUT`
    messages with them. Input stays readable by its handle until it's
    taken so, or 1,024 newer have come *(guessed)*; Windows frees it as
    its message goes.
  - `RIDEV_NOLEGACY` keeps back the device's window messages: the
    mouse's moves, buttons and wheel, or the keys' `WM_KEYDOWN` and
    `WM_KEYUP`. `WM_SETCURSOR` still comes *(guessed)*.
    `RIDEV_INPUTSINK`, `RIDEV_CAPTUREMOUSE` and `RIDEV_NOHOTKEYS` change
    nothing, the window always being in front.
  - `GetRawInputDeviceList` lists the two devices.
    `GetRawInputDeviceInfo` (A and W) gives their names, made up with the
    published class GUIDs of mice and keyboards, and their
    `RID_DEVICE_INFO`: a mouse of three buttons, and an enhanced
    keyboard of 101 keys. `DefRawInputProc` does nothing.

Not there yet: the clipboard, the lists of processes, CryptoAPI, tokens
and security, and XInput.

### Unicode windows

`Win32Process::useUnicodeWindows()`, before `provideXpCalls()` (the
`windows` engine's `kUnicodeWindows`), gives windows and their messages
in UTF-16 (`win32_wide_windows.cpp`). Without it the UTF-16 message
calls are their narrow twins, as [above](#windows-xps-calls-providexpcalls),
and a window procedure sees narrow text whatever its class.

- **A window's form is its procedure's.** A class registered with
  `RegisterClassW` or `RegisterClassExW` has its windows take UTF-16,
  and `IsWindowUnicode` says so: "The character set of a window is
  determined by the use of the RegisterClass function" (Microsoft's
  `IsWindowUnicode` page) *(published)*. Reluva keeps the procedures
  given in that form, those set by `SetWindowLongW`'s `GWL_WNDPROC`
  among them, so a window subclassed in UTF-16 takes UTF-16; the
  `SetWindowLong` page doesn't say so *(inferred)*. A procedure given in
  both forms is taken as UTF-16's *(guessed)*.
- **Messages are turned** between a sender of one form and a procedure
  of the other, as "The system does automatic two-way translation
  (Unicode to ANSI) for window messages" (the same page) *(published)*:
  `WM_SETTEXT`'s text; `WM_GETTEXT`'s, written in the procedure's form
  and read back in the sender's, its count of characters cut to the
  room given; the window's and class's names in `WM_NCCREATE`'s and
  `WM_CREATE`'s `CREATESTRUCT`; and the character of `WM_CHAR`,
  `WM_DEADCHAR`, `WM_SYSCHAR`, `WM_SYSDEADCHAR` and `WM_MENUCHAR`'s low
  word, "UTF-16 code units in its wParam if the Unicode version of the
  RegisterClass function was used to register the window class.
  Otherwise ... the current process code page" (the `WM_CHAR` page)
  *(published)*. The program's code page is 1252, and a character it
  hasn't becomes `?`. A list box's or combo box's strings, and every
  other message, go as they are.
- **Who sends in which form:** `SendMessageA` and `W`, `PostMessageA` and
  `W` (the queue keeps each message's form, and `GetMessage` and
  `PeekMessage` give its character in the reader's), `DispatchMessageA`
  and `W`, `CallWindowProcA` and `W`, which turn the message for the
  procedure they're given as Microsoft's `CallWindowProc` page says
  ("The CallWindowProc function handles Unicode-to-ANSI conversion")
  *(published)*; `CreateWindowExA` and `W`. Reluva's own messages (the
  engine's input, paints, sizes) go as the narrow form's.
- **The calls:** `CreateWindowExW` (the narrow one with its names in
  code page 1252), `DefWindowProcW` and `DefDlgProcW` (the narrow ones
  given the message turned), `CallWindowProcW`, `IsWindowUnicode`,
  `SetWindowLongW`, `PostMessageW`, `GetMessageW`, `PeekMessageW`,
  `DispatchMessageW`, and `DialogBoxParamW`, `CreateDialogParamW` and
  their indirect forms, whose dialog procedure takes UTF-16.
- `GetWindowLongW` gives a procedure's own address whichever form asks,
  not the stand-in value Windows may give for the other form, which
  `CallWindowProc` turns all the same.
- **Titles beyond code page 1252.** A window's text given by
  `CreateWindowExW`, `SetWindowTextW` or `DefWindowProcW`'s `WM_SETTEXT`
  is kept whole, in UTF-8, beside its 1252 form (`?` for what that
  lacks), which the narrow calls and the rest of Reluva see; and
  `GetWindowTextW`, `GetWindowTextLengthW` and `DefWindowProcW`'s
  `WM_GETTEXT` and `WM_GETTEXTLENGTH` give it, counted in UTF-16 code
  units with a surrogate pair never cut in half. It holds while the 1252
  form is unchanged: once a narrow call sets other text, that is the
  title. `Win32Process::windowTitle` gives it in UTF-8, for a host.
  Text another procedure is sent, a control's included, is turned
  through 1252 as above *(from the code)*.
- **GDI's UTF-16 text.** `TextOutW`, `ExtTextOutW`,
  `GetTextExtentPoint32W` and `GetTextExtentPointW` draw and measure
  their text as given in the TrueType fonts
  ([above](#windows-xps-calls-providexpcalls)), as far as their
  characters go (Liberation Sans has Greek, which the test draws); the
  bitmap font has 1252's only. `DrawTextW` stays the narrow one with its text in 1252, as its
  lines are broken and drawn through `ExtTextOutA` *(from the code)*.

The tests (`common.unit.unicode_windows`) make a window of each form and
look at what a procedure of each is given, sent, posted, dispatched and
called through `CallWindowProc`; keep titles in Greek, Japanese and a
character beyond U+FFFF; and draw an omega by `TextOutW` and
`ExtTextOutW`, unlike the `?` it is without the switch.

### Programs a program starts

Launchers start the game and quit, or wait for it to end. Games start
themselves again after their settings change, and open web pages and
read-me files. One process runs at a time here, so a program started
waits until the program waits for it (`win32_programs.cpp`):

- **Started:** `CreateProcessA` and `W`, `WinExec`, and `ShellExecute`
  and `ShellExecuteEx` on a program find it and give its handles
  (`PROCESS_INFORMATION`, `hProcess` with `SEE_MASK_NOCLOSEPROCESS`). It
  isn't run yet. This happens only where the engine runs programs
  (`Win32Process::runProgram`); else the file isn't found, as without it.
- **Run when waited for:** a wait on its process or its thread, or
  `GetExitCodeProcess` on it, has the engine run it to its end on the
  program's thread. The wait then finds it signalled and the exit code
  is its own. A launcher that waits sees the game end, as on Windows.
  A program asking whether one still runs sees it ended instead
  *(inferred)*: it can't run beside it.
- **Run after:** one not waited for is the engine's to run once the
  program has ended (`programsToRun`), in the order started. A launcher
  that starts its game and quits hands over so, and so does a game that
  starts itself again. `TerminateProcess` on one that hasn't run ends it
  unrun, with the code given. `CREATE_SUSPENDED` and the other flags
  aren't looked at.
- **Found** as Microsoft documents for `CreateProcess` *(published)*.
  An application's name is taken as it is. Else the command line's first
  word is used: quoted, or unquoted up to each space in turn
  (`C:\Program Files\Game\run.exe` is tried as `C:\Program.exe`
  first),
  with ".exe" added where it has no extension. A name with no folder is
  looked for in the program's folder, then the current one. The system's
  folders hold no programs here.
- **`ShellExecute`** with "open" or no verb starts a program (by an
  `.exe` name, or one with no extension). Anything else, a web address
  or a document there is, goes to the engine's `openDocument`. Without
  it, or if it can't open it, the result is `SE_ERR_NOASSOC`, as on a
  Windows with no application for it, and `ShellExecuteEx` sets
  `ERROR_NO_ASSOCIATION`. A file that isn't there gives
  `ERROR_FILE_NOT_FOUND`. Other verbs ("print", "edit") give
  `SE_ERR_NOASSOC`.
- **The registry** is the machine's, and so the programs share it: one
  run gets the registry its starter left (`registryState`,
  `setRegistry`), and the starter gets it back as the other left it.

### Visual C++ .NET's runtimes (MSVCR70 and MSVCR71)

Programs built with Visual C++ .NET 2002 and 2003 import their C runtime
from `MSVCR70.dll` or `MSVCR71.dll`, which came with each program.
`addMsvcr70` and `addMsvcr71` (`msvcrt.h`) stand in for them; an engine
asks for the one its program imports, after `addDrive`, `useHostThreads`
and `provideXpCalls`. No engine asks for either yet.

Both have all of MSVCRT's stand-in, under their own names and with state
of their own (`rand`'s seed, `errno`, the open files), and the same
additions, though a few of them are in only one of the real DLLs:

- **Start-up:** the arguments, split as Microsoft documents it, also as
  UTF-16; the variables (`_osver`, `__argc`...) and the functions that give
  their addresses; Windows XP's version, or a
  [version's](#windows-versions).
- **C++:** `dynamic_cast` and `typeid`, by the type information in the
  program; `type_info`; `bad_cast` and its like; `new[]`. `name()` undoes
  the decoration of plain classes, structures, unions and enumerations,
  nested ones too, and gives any other type's as it is.
- **Text:** UTF-16's functions, whose cases and classes are ASCII's alone;
  `%S` and `%ls`, in code page 1252; the multibyte functions, for code
  page 1252, where a character is one byte. The only locale is "C".
- **Files:** by number (`_open`, `_read`...), from and to a `FILE`;
  `fscanf`, which looks at no more than 4096 characters in one call;
  `_findfirst`; `_stat` and searches with 64-bit sizes and times; the
  environment, which `_putenv` changes for the runtime alone.
- **Time:** `_time64` and its like, `strftime`, `mktime`.
- **Threads:** `_beginthreadex` by `CreateThread` where the engine uses
  host threads, else in turns with the main thread, as MSVCRT's.

Exceptions and `longjmp` are as MSVCRT's ([exceptions.md](exceptions.md)).
A failed `dynamic_cast` to a reference throws `bad_cast`, and `typeid` of
nothing `bad_typeid`; their messages are Reluva's own words.

What `atexit` was given isn't run. Not there: `swscanf`, `_ecvt` and
`_gcvt`, starting other programs, pipes, and the console's input (it's
always at its end). Calling one names it as missing.

Programs derive from the C++ library's classes and build them inline, so
a stand-in must lay them out as the real ones did. MSVCP71.dll is our own
DLL, with its layouts measured from Star Trek: Legacy's code
([msvcp71.md](msvcp71.md)), as MSVCP60's were from LEGO Alpha Team's
([msvcp60.md](msvcp60.md)). MSVCP70.dll isn't there: no game of ours
imports it to measure its layouts from.

### Visual C++ 2005's runtime (MSVCR80)

`addMsvcr80` (`msvcrt.h`) stands in for `MSVCR80.dll`, which a program
built with Visual C++ 2005 imports. The engine asks for it as it does for
MSVCR71. It has all of MSVCR71's stand-in, with state of its own, and
what 2005 added, as Microsoft's page for each function gives it:

- **The secure functions** (`strcpy_s`, `strncpy_s` and their `strcat`,
  UTF-16 and `strtok` forms, `memcpy_s`, `sprintf_s` and `_snprintf_s`
  with theirs, `_itoa_s`, `fopen_s`, `getenv_s`, `_dupenv_s`,
  `_splitpath_s`, `_makepath_s`, `mbstowcs_s`, `strerror_s`, the `_s`
  time functions):
  - A null pointer or a size of 0 sets errno, calls the invalid
    parameter handler, and gives `EINVAL`.
  - Too small a buffer empties it and gives `ERANGE` (`sprintf_s`, -1).
  - `_TRUNCATE` as the count cuts to fit instead, giving `STRUNCATE`
    (`_snprintf_s`, -1).
  - `memcpy_s` clears its destination when the copy won't fit;
    `memmove_s` leaves it.
  - The printing `_s` functions differ from the plain ones in checking
    their formats, so they are the plain ones.
- **The invalid parameter handler:** `_set_invalid_parameter_handler`
  sets it. It's called with no expression, function, file or line, as a
  release build's runtime calls it. With none set, the run ends naming
  the function, as Windows' default ends the program (`_invoke_watson`).
- **The rest:** `_initterm_e`, `_configthreadlocale` (the setting kept;
  the only locale is "C"), `_encode_pointer` and `_decode_pointer` (with
  a key of Reluva's own), `_get_errno` and `_set_errno`,
  `_set_purecall_handler`, `_controlfp_s`, `strnlen` and `wcsnlen`.
- **Time:** time_t is 64 bits in 2005's headers, whose inline `time` and
  `localtime` call `_time64` and `_localtime64`. The `32` forms are the
  plain ones.

Not there: `sscanf_s` and its like, whose `%s` takes a size, `qsort_s`,
`rand_s`, and `_except_handler4_common`. A program built with /MD may
import that last one for its exception frames *(guessed)*; none of ours
does yet. Nor is `MSVCP80.dll`, for the reason MSVCP70 isn't. It comes
inside Microsoft's `vcredist_x86.exe`, not beside the game.

## Sources and checks

- **Where the facts come from:** Microsoft's published API documentation,
  each function as it's documented. For Windows XP's calls, the numbers
  of arguments were checked against the Windows SDK's x86 import
  libraries (`_Name@bytes`), and the structures' layouts and constants
  are from its headers. The keys' names are facts read from the US layout
  in Microsoft's published driver samples (`kbdus.c`, of about 2000);
  Windows XP's own haven't been compared.
- **The [Windows versions](#windows-versions)** each have their sources
  in that section: Microsoft's pages for `OSVERSIONINFO`,
  `OSVERSIONINFOEX`, `GetVersion`, `GetVersionEx`, `VerifyVersionInfo` and
  `VerSetConditionMask`, its print system protocol, Windows Installer's
  property values and .NET's `PlatformID`; for 95 to Me, its Knowledge
  Base and Win32 reference of the time, read in archived copies.
- **[Memory under a profile](#memory-under-a-profile):** Microsoft's
  pages for `GlobalMemoryStatus`, `MEMORYSTATUS`, `MEMORYSTATUSEX`,
  `VirtualAlloc`, `VirtualFree`, `MEMORY_BASIC_INFORMATION`,
  `CreateThread` and "Thread Stack Size", and the PE format's optional
  header; the section tags what's inferred or guessed beyond them.
- **[The system under a version](#the-system-under-a-version):**
  - the environment's calls are from Microsoft's pages for
    `GetEnvironmentVariable`, `SetEnvironmentVariable`,
    `ExpandEnvironmentStrings` and `GetEnvironmentStrings`, and its
    "Environment Variables" and "Changing Environment Variables" (the
    block's form, a name without `=`, the block sorted by name ignoring
    case). Sorting by the names in capitals, which puts `_` after the
    letters, is *(inferred)*: the page says "case-insensitive, Unicode
    order";
  - the variables are those of Microsoft's "Recognized environment
    variables" for the User State Migration Tool (`ALLUSERSPROFILE`,
    `APPDATA`, `COMMONPROGRAMFILES`, `PROGRAMFILES`, `SYSTEMDRIVE`,
    `SYSTEMROOT`, `TEMP`, `TMP`, `USERPROFILE`, `WINDIR`, `HOMEPATH`),
    with the folders of Windows XP's time from Microsoft's CSIDL pages
    ("C:\Documents and Settings\username\My Documents" and the like).
    Which variables each line has, `COMSPEC`'s, `PATH`'s, `PROMPT`'s,
    `PATHEXT`'s and `winbootdir`'s values, their names' case, and that
    `PROCESSOR_IDENTIFIER` is the processor key's `Identifier` with the
    vendor after it, are *(guessed)*: common knowledge of those
    releases, which no page of Microsoft's found lists;
  - NT 4.0's profiles in `%SystemRoot%\Profiles\` are from Microsoft's
    "Windows registry for advanced users" (KB 256986), which puts
    `HKEY_CURRENT_USER`'s files in `%SystemRoot%\Profiles\Username`;
    95 to Me's folders are those `SHGetFolderPathA` gave without a
    version, `C:\WINDOWS\Desktop` added *(guessed)*;
  - `ProgramFilesDir` under `Windows\CurrentVersion` is named in
    Microsoft's KB 933700, on moving the Program Files folder, and its
    Scripting Guy's reading of it; `CommonFilesDir` *(guessed)* beside
    it, its folder from the CSIDL page's `CSIDL_PROGRAM_FILES_COMMON`;
  - 98's `VersionNumber` of `4.10.1998` is from Microsoft's driver page
    "Installation Issues for an Audio Driver in Windows 98", whose INF
    reads it; the other releases' follow its form *(inferred)*, from
    the builds of [the versions](#the-versions);
  - `CurrentVersion` under `Windows NT\CurrentVersion` is from
    Microsoft's Windows Server 2003 registry reference ("CurrentVersion
    Entry"), and `CSDVersion` from its Ask the Performance Team blog
    ("What OS / Service Pack am I running?"). `CurrentBuildNumber`,
    `ProductName` and `SystemRoot` there, and their values but for the
    build's, are *(guessed)*;
  - the DirectX key, its `Version` value and its strings for 7.0 and 8.0
    are from Microsoft's Scripting Guy post "How Can I Determine the
    Version of DirectX Installed on a Computer?". That the stand-ins
    make up 7.0 without `directX8` and 8.0 with it, not 8.1, is
    *(inferred)* from the interfaces they have;
  - the `Shell Folders` key is from Microsoft's "The long and sad story
    of the Shell Folders key" (The Old New Thing), which says Windows 95
    documented it for programs to read; its values' names are
    *(guessed)*.
- **[The thread's block and static TLS](#the-threads-block-and-static-tls)**
  are from the PE/COFF specification's `.tls` section, winternl.h's `TEB`
  and `PEB` as Microsoft's pages give them, winnt.h's `NT_TIB` as
  Microsoft's Windows metadata lists it, WinDbg's `!teb`, and the pages
  for `DllMain`,
  `DisableThreadLibraryCalls`, Thread Local Storage, `TlsAlloc`,
  `TlsGetValue`, `TlsSetValue`, `TlsFree` and `GetLastError`. The
  templates' ends were read with `pe-info` from two images other linkers
  made, which weren't kept. What they don't give is marked there.
- **[Files' versions](#files-versions-versiondll)** are from Microsoft's
  pages for `GetFileVersionInfoSize`, `GetFileVersionInfo`,
  `VerQueryValue`, `VerLanguageName`, the resource's structures
  (`VS_VERSIONINFO`, `VS_FIXEDFILEINFO`, `StringFileInfo`, `StringTable`,
  `String`, `VarFileInfo`, `Var`), the DLL search order, the system error
  codes and [MS-LCID]'s language identifiers. What they don't give is
  marked there.
- **[What GetProcAddress finds](#what-getprocaddress-finds)** is from
  Microsoft's pages for `GetProcAddress`, `LoadLibrary` and the system
  error codes, and the PE format's export address table and forwarder
  RVAs; what they don't give is marked there. The natives' numbers are
  counted by `windows_exports`' "every library" test.
- **`loadProgram`** follows Microsoft's pages on the DLL search order and
  on `DllMain` (a DLL's process attach comes after those it depends on)
  and the PE format's import directory. `windows_exports`' "load program"
  test loads a program, from a folder of its own, that imports from a
  DLL which imports from another asking for the program's place, from a
  stand-in and from a DLL that isn't there: each is loaded in that order,
  the second DLL is moved, the imports bind, the missing one is listed,
  and the program's call runs. "load program refused" checks a loop, a
  program that isn't there and a process not made to load one.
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
  the registry's keys, values, sizes and enumeration, and
  `CoCreateInstance`.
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
  its movement since the last read, its buffer) and keyboard.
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
  paths, a new file's folder, My Documents from `SHFOLDER.DLL`, and a
  serial port read plainly and overlapped.
- `tests/common/windows_more.cpp` (`common.unit.windows_more`) checks:
  - atoms, `FormatMessageA`, a DOS date and an INI file read;
  - a message posted to another thread kept from this one's, a
    notification sent at once, the thread's windows listed, properties,
    `MapWindowPoints` and the display's mode;
  - `FillRect` and `PatBlt` within a clipping rectangle and by a window
    origin, and `GetObjectA`.
  - [MCIWnd](mciwnd.md) and [MCI](mci.md) playing a movie.
- `tests/common/display_modes.cpp` (`common.unit.display_modes`) checks
  the [display modes](#display-modes):
  - a mode added before the first after it, none twice, and XP's fifteen
    in order;
  - more up to a laptop's 1366x768, to 1920x1200 with no desktop, and a
    desktop too large or too small;
  - with more, the same sizes through `EnumDisplaySettingsA`, DirectDraw
    and Direct3D 8, each listed pitch the one a primary surface has
    (2736 bytes at 1366x768 at 16 bits);
  - without, the lists of nine and six, and 1280x720 refused.
- `tests/common/windows_xp.cpp` (`common.unit.windows_xp`) checks
  `provideXpCalls`: that it replaces nothing and adds nothing unasked;
  the version and its comparison; text; files, INI files and times, with
  and without drives; the registry's two forms; windows, the display's
  modes and monitor; the keyboard; and paths. It checks overlapped reads
  and writes of a file at their offsets and at its end. `ReadFileEx` and
  `WriteFileEx` routines run only in an alertable wait. `QueueUserAPC`'s
  routines run in order, after a signalled object and never in a plain
  wait. `SignalObjectAndWait` is checked too. A device's `ReadFileEx`
  finishes once bytes come, and the next is cancelled. An APC queued to
  a thread asleep in `SleepEx` runs on that thread, and the sleep ends
  with `WAIT_IO_COMPLETION`. Without the XP calls, an `OVERLAPPED`'s
  offset is ignored. Waitable timers are checked: due after their time,
  taken or left signalled, set in the past, periodic with their
  routines, and cancelled. So are a timer queue's callbacks, once and
  periodic on a thread of their own, and stopped. Completion ports'
  packets are checked in order, a file's with its key but not with the
  event's low bit or at the end, and a device's once bytes come. A fiber
  is switched to and back, keeping its place, its exception list and the
  registers, and one whose function returns ends its thread. Activation
  contexts are made from a manifest file and from a module's resource,
  and refused for a file that isn't one, a file that isn't there, and a
  resource that isn't there. They are stacked as activated, deactivated
  in turn and forced, counted, and asked about.
- `common.unit.windows_xp`'s "raw input" case registers the mouse and a
  keyboard without legacy messages, and checks refusals and the devices
  listed. It moves the mouse, presses a button, turns the wheel and
  presses an arrow key, reading each `WM_INPUT`'s `RAWINPUT`, its sizes
  and errors. It checks the legacy messages that come and those that
  don't, reads six inputs as a buffer, removes the mouse, and asks for
  the devices' names and information.
- `common.unit.windows_xp`'s "starting programs" case starts programs
  in the ways a program can. It checks that nothing is found without the
  engine's `runProgram`. It finds programs in the program's folder, by
  quoted and unquoted paths with spaces, and by the application's name.
  A wait on the thread runs the program once, and its exit code comes
  back. It checks `TerminateProcess` on one unrun, `WinExec`, and the
  order of those left for the engine. It checks `ShellExecute` and
  `ShellExecuteExA` on programs, web addresses, documents and missing
  files, with and without `openDocument`, and the registry carried over.
- `common.unit.windows_xp`'s "TrueType text" and "TrueType metrics" cases
  measure and draw Arial, Helvetica bold and Times New Roman in a DIB.
  They check letters' own widths, Arial's height of 18 at an em of 16, a
  positive height as the cell's, sharp edges and smoothed ones, and a face
  there's no font for. They add a copy of Liberation Serif with
  `AddFontResourceA` and take it away. With the era's GDI they check
  `GetTextMetricsA`, `GetCharWidthA` and `DrawTextA`'s rectangle and line
  breaks, and that without the XP calls Arial is the bitmap font.
- `common.unit.windows_xp`'s "COM servers" case builds a server's DLL
  and registers it through its `DllRegisterServer`. It then makes the
  server's object with `CoCreateInstance`, calls it, and checks that the
  factory was released. It asks for the factory with `CoGetClassObject`
  and for the class by its name. It checks the errors for a DLL that
  isn't there, a class that isn't registered, and an outer object the
  factory refuses, and that nothing is looked up without the XP calls.
- `tests/common/oleaut32.cpp` (`common.unit.oleaut32`) checks OLE
  Automation through a program's imports, by name and by ordinal. BSTRs
  are made, cut, made again and freed. VARIANTs are copied, changed in
  place and between kinds, refused, and cleared. Safe arrays are checked
  in two dimensions and as vectors of BSTRs and VARIANTs, locked,
  copied, and given out of range. A stream is written, read, sought,
  asked about, and given its block. A BMP is loaded through a stream,
  measured, and drawn into a DIB section the right way up, and a PNG is
  loaded from a `file:` URL; a stream that isn't a picture is refused.
- `tests/common/windows_version.cpp` (`common.unit.windows_version`)
  checks the [Windows versions](#windows-versions). First the answers
  without one, byte for byte: `GetVersion`; `GetVersionExA`'s 156 bytes
  over a filled block at sizes 147, 148, 156 and 400; `GetVersionExW` at
  each size; `VerifyVersionInfoA` with each of the seven conditions and
  with the major version's standing for the rest, and `W`'s service
  pack; the runtimes' variables. Then each version's, typed from the
  sources: the packed form against the numbers; both structures in both
  forms, and the sizes refused; `VerifyVersionInfo` with its own
  version, a later service pack and minor version, XP or later, XP SP2
  or later, the page's examples of the major version's condition, and
  the suites; the runtimes' variables with the version given before
  them and after. Last, that null after a version gives the old answers
  again, and that setting one adds no function and takes no memory, the
  next function provided having the address it would have had; and,
  with none, what the calls leave, pinned: the memory free, the next
  functions' addresses and a hash of every byte of memory, the values
  the engine tests' records were made with.
- `tests/common/windows_profile.cpp` (`common.unit.windows_profile`)
  checks [the system under a version](#the-system-under-a-version), each
  call made as a program makes it. First without one: no
  `CurrentVersion`, DirectX or `Shell Folders` key, one empty block,
  `GetEnvironmentVariableA` failing with 203 whatever was set, no
  `ExpandEnvironmentStrings` even by `GetProcAddress`, and XP's shell
  folders. Then each version: the defaults read by `RegOpenKeyExA` and
  `RegQueryValueExA` against `GetVersionExA`'s numbers and
  `szCSDVersion`, the `Shell Folders` against
  `SHGetSpecialFolderLocation`, and DirectX once given; an engine's
  value kept, a default the program wrote over kept when the version
  changes, and every default gone with none. The environment: each
  line's variables, the block in both forms sorted and as
  `GetEnvironmentVariableA` gives each, the processor's variables,
  `GetEnvironmentVariableA`'s sizes, a variable set, changed and
  deleted, a name with `=`, `ExpandEnvironmentStrings` in both forms
  with an unknown name, `%%` and a lone `%`, and fresh blocks freed.
  `SHGetFolderPathA`'s XP folders, made on the drive when asked. Last,
  the registry [kept between runs](#the-registry-kept-between-runs)
  through a temporary file: a key, values and deletions kept, a default
  deleted staying deleted, the engine's values not written, a key's
  deletion kept, and a file that doesn't read refused.
- `tests/common/windows_memory.cpp` (`common.unit.windows_memory`)
  checks [memory under a profile](#memory-under-a-profile), each call
  made as a program makes it. First without one, pinned as the records
  have it: `GlobalMemoryStatus`'s eight counts before and after a
  reservation and a commit, the addresses `VirtualAlloc` gives, what
  `VirtualQuery` says of a block, the first 64 KB, memory not given out
  and past memory, and that setting none adds no function; the stacks,
  4 MB for the main thread whatever the EXE asks and 1 MB for a thread
  asking 8 MB. That the arena gives a block written over and freed again
  zeroed, and `zeroPages` on a run not on pages. Then every profile's
  counts, both functions, against its memory and page file; a fresh 64
  MB process's, pinned, and how a reservation and commits move them, to
  the least it leaves; the 3 GB profile's 2 GB and -1, and its memory
  whole once the EXE is large-address aware; 98's address space;
  `GlobalMemoryStatusEx` bound to a program importing it under 2000 and
  XP and missing under 95 to NT 4.0, the version set before the profile
  or after. 512 MB reserved, committed in pieces and queried, pages
  committed again kept and decommitted zeroed, 256 MB committed and
  decommitted, each failure's error, a release, a reservation at an
  address committed at once, and `VirtualQuery` past the address space;
  a profile in the host's usual memory. Last the stacks: the header's
  fields read, the main thread's from the EXE's reserve, `CreateThread`'s
  under it, over it, as a reservation, under 98 without the flag, and
  too large to make; the main thread's at most 256 MB through `start`.
- `tests/common/windows_tls.cpp` (`common.unit.windows_tls`) checks the
  [loader](#the-threads-block-and-static-tls) on small images it makes,
  with a template, an index and callbacks, and code that reads its block
  by the specification's steps. First the directory read, in PE32 and
  PE32+, none without one or cut short. Then `Loader{}`, as the records
  were made: the index's word left as the file has it, 0x2C 0 without
  host threads and the block's 0xE10 with, no callback, the next block
  where it would be without the directory, `DllMain` told of the process
  alone with `lpvReserved` 0, `DisableThreadLibraryCalls` 1, one last
  error, and `TlsAlloc`'s first index and its slots kept. Then the
  choosing: each loader and version before the first module, adding
  nothing, and neither after one. Then NT's: two modules' indexes and
  blocks, read by the code in the interpreter, through the cache and in
  the Jit's code; a thread's own copy of the template as it was when the
  thread was made, on host threads and on threads that take turns; a
  module put elsewhere than it asks; the callbacks' and `DllMain`'s order
  at the process's start and a thread's, and at its end by returning, by
  `ExitThread` and none by `TerminateThread`; a callback added by one,
  and one that faults; `DisableThreadLibraryCalls`; `lpvReserved`; a DLL
  `LoadLibraryA` loads while a thread runs; 1088 indexes, an index given
  again reading 0 in every thread, the errors; each thread's last error.
  Then 95's: static TLS without callbacks, and none for `LoadLibraryA`'s
  DLL. Last, the loader held and let go: a thread ended in its
  notifications by the process's end or `TerminateThread`, and one
  terminated while it waits for the loader, the run not failing;
  `lpvReserved` each load's while another thread's `LoadLibraryA`
  waits; a fault in a `LoadLibraryA` DLL's `DllMain` or callback going
  on out of it, caught, and another thread starting after; the EXE's
  callbacks holding the loader against a thread made before; a `Sleep`
  in a turn thread's notification; and a directory past the image's
  end.
- `tests/common/version_dll.cpp` (`common.unit.version_dll`) checks
  [files' versions](#files-versions-versiondll) through the import table
  of a small program it makes. First the parser and builder alone
  (`src/common/version_resource.h`): a resource read back, names in
  either case, a block cut short at every byte, a child of length 0 and
  one running past its parent, and the 64 KB limit. Then that nothing is
  there after a process is made, `LoadLibraryA("version.dll")` failing
  with 126, and each function imported taking the address and the name a
  missing import's stub has in a process that imports `NOSUCH.dll`, the
  Vista and installer forms left missing and the next function provided
  where it would be. Then the values: the block, the root, the
  translation, text in code page 1252 for the A form and in UTF-16 for
  the W form, an empty value, a structure without one, names that aren't
  there, buffers cut short, a filled buffer another block is put in and
  one filled over, a resource in a module's resources, and a copy in its
  image outside them. Then the search:
  each folder before the next, names ignoring case, full paths, relative
  ones from each folder, modules loaded already by name and
  by path, no file hook told, the errors, `mapPath` without drives, and
  the system's DLLs under every version. Last, `VerLanguageName`'s names
  and their cutting. `tests/engines/nfs/unit/host.cpp`
  (`nfs.unit.host`, `version`) checks that NFS's own three answer as
  they did, and are what a program importing them is given.
- `tests/common/msvcr7.cpp` (`common.unit.msvcr7`) checks both of Visual
  C++ .NET's runtimes: each under its own name and with its own state;
  arguments; `longjmp`, in machine code; casts to
  public, private and virtual bases; text; files by number and by `FILE`;
  numbers and time. A small program compiled by clang for Windows, with
  the same kinds of casts, files and jumps, was also run on each; no game
  has.
- `tests/common/msvcr80.cpp` (`common.unit.msvcr80`) checks Visual C++
  2005's runtime. It has MSVCR71's functions under its own name, and a
  bad parameter with no handler ends the run. With a handler, the secure
  string, formatting and number functions are checked fitting, emptied,
  cut with `_TRUNCATE`, and refused. So are files, the environment,
  paths and time through them. No game has been run on it.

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
