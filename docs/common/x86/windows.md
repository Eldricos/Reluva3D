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
  run, naming it. Threads and windows aren't there yet.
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

  Throwing a C++ exception, or reaching an exception handler, ends the run
  naming the type thrown, since dispatching isn't done yet.
- **Memory** (`win32.cpp`): `VirtualAlloc`'s blocks, which `VirtualQuery`
  and `VirtualQueryEx` describe (a block's pages committed, a module's as
  its image, other memory of the process committed, the rest free);
  `VirtualLock` and `VirtualProtect` need nothing, as every page is
  readable and writable and stays in memory. `GlobalSize` gives a
  block's size, `HeapValidate` finds every heap sound, `HeapCompact`
  says a megabyte could be had, and `LocalFlags` says a block is fixed
  (`LMEM_INVALID_HANDLE` for one that isn't a block).
- **`win32_system.cpp`: the system.** System information (one Pentium
  II-class processor, 256 MB), the performance counter (microseconds),
  `MulDiv`, the computer's name, `GetDateFormatA`/`GetTimeFormatA` with
  English (United States) pictures, the user's and the system's locale
  (`GetUserDefaultLCID`, `GetSystemDefaultLCID`: US English), and
  `GetProfileStringA`: WIN.INI holds nothing, so each key reads as its
  default. `GetPrivateProfileStringA` and `GetPrivateProfileIntA` read a
  program's own `.INI` files, through the drives or `mapPath`: sections
  and keys in any case, `;` comments, a value's quotes taken off; a file
  without a folder is in `C:\WINDOWS`; no key asks for the section's
  keys. Nothing writes them yet. The time and the time zone are the
  host's (`GetLocalTime`, `GetSystemTime`, `GetTimeZoneInformation`,
  `FileTimeToLocalFileTime`, `FileTimeToSystemTime`). No console can be
  made; what's written to one goes to `output`. The environment stays
  empty: `SetEnvironmentVariableA` is accepted, not kept. There's one thread, so critical
  sections do nothing, `InterlockedExchange` is a plain exchange, `Sleep` returns at once and a wait on an event finds
  it signalled. No other program can be run: `WinExec` and `LoadModule`
  fail with `ERROR_FILE_NOT_FOUND`, as for a program that isn't there,
  saying so to `output`. `DebugBreak` ends the run, naming it, there being
  no debugger; `FatalAppExitA` shows its message (`messageBox`) and ends
  the process as `ExitProcess` does. Besides:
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
    default; quotes around a value are taken off. `GetPrivateProfileIntA`
    reads the number a value starts with;
  - of WSOCK32, Windows Sockets 1.1's byte order: `htonl`, `htons`,
    `ntohl` and `ntohs`, by the specification's ordinals (8, 9, 14, 15)
    and by name; Streets of SimCity packs its DirectPlay messages with
    `htonl` and `ntohl`. The sockets aren't stood in for here (NFS III's
    host has its own).
- **`win32_user.cpp`: USER32 and GDI32.** Window classes and windows, kept
  as records (procedure, place, size, visibility) that the engine can show
  as it likes. Making one sends `WM_NCCREATE` and `WM_CREATE`. Showing a
  top-level window the first time activates it (`WM_ACTIVATEAPP`,
  `WM_ACTIVATE`, `WM_SETFOCUS`), whether by `ShowWindow` or by making it
  with `WS_VISIBLE`, as Windows does: Jedi Knight makes its window visible
  and waits for the activation before it starts. Other pieces:
  - the active window and the focus (`SetFocus`, with `WM_KILLFOCUS` and
    `WM_SETFOCUS`), and window longs (`GetWindowLongA`, `SetWindowLongA`:
    the procedure, style, identifier and user data, and the class's extra
    bytes, `cbWndExtra`, a long at a time from index 0);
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
    32 bits;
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
    from the arrow; `SetCursor(0)` hides the pointer (`cursorShown`).
    Nothing draws it, so an engine shows or hides the host's pointer by
    it, and a cursor of the program's own (`LoadCursorA` from its
    resources) is read for its picture (`cursorPicture`);
  - a window's scroll bars (`SetScrollRange`, `SetScrollPos` kept within
    the range, `ShowScrollBar`) are kept but not drawn: the programs
    that use them draw their own;
  - `WinHelpA` passes the help file and what was asked of it to the
    host (`help`), which can show it, and says Windows' viewer opened
    so the program goes on; without a host's, nothing is shown;
  - frames and captions are Windows 98's sizes;
  - the mouse pointer's place, and the desktop's size and colour depth,
    which the engine sets;
  - the pointer's picture: `LoadCursorA` from a module's resources reads
    its cursor group's 32-wide entry (else its first) and decodes the
    cursor (`cursor::fromWindowsCursor`: 1, 4, 8, 24 or 32 bits, the
    mask making pixels see-through, or a 32-bit one's alpha), and
    `SetCursor` makes it the one shown; the engine asks for it
    (`cursorPicture`). Windows' own cursors (no module) have no picture.
    `SetCursor(NULL)` hides the pointer, as `ShowCursor`'s count below 0
    does (`cursorShown`). A pixel that inverts what's under it, which a
    picture can't, is drawn black *(guessed)*;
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
  `desktopPixels` gives the screen, else as black. Text, the
  program's taken as Windows-1252, is drawn by `TextOutA` in the text
  colour, over the background colour unless the mode is transparent, as
  by `ExtTextOutA`, with its opaque and clipping rectangle;
  `GetTextExtentPoint32A` and `GetTextExtentPointA` measure it,
  `GetTextMetricsA` gives the font's sizes, and `DrawTextA` sets lines
  in a rectangle (broken at line breaks, and with DT_WORDBREAK at the
  last space that fits, a word too wide kept whole; DT_CENTER,
  DT_RIGHT, DT_VCENTER, DT_BOTTOM, DT_NOCLIP, DT_CALCRECT). Its font:
  - **TrueType**, where the engine turns it on
    (`Win32Process::trueTypeText`): the face `CreateFontA` names, in
    any case, from a font file the program added (`AddFontResourceA`)
    by its family, else this computer's (`graphics/system_fonts.cpp`:
    Arial, or Liberation Sans for it; Times New Roman, Courier New),
    else Arial for a face Windows wouldn't have *(guessed)*. Bold asked
    of a face with no bold is drawn twice a pixel apart, a pixel wider
    a character, as Windows emboldens it. It's sized as GDI sizes it
    and drawn in black and white, as on a screen of 256 colours
    ([../truetype.md](../truetype.md#for-windows-gdi)); a character's
    advance is whole pixels.
  - **Reluva's built-in bitmap font**, scaled to the height asked,
    otherwise, and for a font with no face named, as Windows gave a
    raster font then: `GetTextMetricsA` takes its lower two rows as the
    descent. The engines checked against it keep it.

  `EnumFontFamiliesA` tells of no font, so a program takes the face it
  asks for to be missing. Besides:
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
  - lines: `MoveToEx` and `LineTo` draw in the pen selected
    (`CreatePen`'s colour and width, the stock white, black and null
    pens, PS_NULL drawing nothing), the end point left out as Windows
    leaves it;
  - brushes: solid ones and the stock ones, selected into a context
    (`SelectObject`). `FillRect` fills with a brush or a system colour's
    index + 1, its right and bottom edges left out; `PatBlt` fills with
    the context's brush (`PATCOPY`), or inverts (`DSTINVERT`, and
    `PATINVERT` with white), or makes black or white. Its other
    operations fail. `GetSysColor` gives Windows' classic colour scheme.
    `UnrealizeObject` does nothing, as every `RealizePalette` maps the
    whole palette anyway;
  - regions are rectangles (`CreateRectRgn`). The one `SelectClipRgn`
    gives a context bounds `FillRect` and `PatBlt`, and the window origin
    (`SetWindowOrgEx`) moves them; blits and text don't take either yet.
    `SetTextAlign` is kept and given back, but text is drawn from its top
    left whatever it says;
  - `GetObjectA` describes a bitmap (a DIB section's `DIBSECTION`, if
    there's room, with its pixels' address), a palette, a font, a brush
    or a pen; `GdiSetBatchLimit` keeps the limit, every call being drawn
    at once;
  - `GetDIBits` gives a bitmap's format, or its scan lines in 16, 24 or
    32 bits (8 only from an 8-bit bitmap: colours aren't reduced to a
    table);
  - palettes: `CreatePalette`, `SelectPalette`, `GetNearestPaletteIndex`,
    `AnimatePalette` (only PC_RESERVED entries change) and an 8-bit DIB
    section's `SetDIBColorTable`. `RealizePalette` maps every entry on a
    desktop of 8 bits and none above, where `GetSystemPaletteUse` says
    SYSPAL_ERROR; at 8 bits it's SYSPAL_STATIC. On an 8-bit desktop the
    palette realized becomes the screen's colours, entry for entry
    (`screenPalette`), as PC_NOCOLLAPSE entries map; Windows' twenty kept
    colours aren't put back at the ends. `GetSystemPaletteEntries` gives
    those colours (greys before any is realized), and a DirectDraw
    primary surface without a palette of its own shows them. At 8 bits
    `GetDeviceCaps` says 20 for `NUMCOLORS` and `NUMRESERVED`, the colours
    Windows keeps, as Smacker reads them to know it can have the rest;
  - while a program has the screen in DirectDraw's fullscreen, a
    window's context draws on the primary surface itself
    (`screenSurface`, which DirectX sets), and its blits show the screen
    (`screenDrawn`) rather than the window's own surface: so a movie
    drawn with GDI lands among what DirectDraw drew, as on the hardware.
- **MSVFW32's `DrawDib`** (`win32_gdi.cpp`): `DrawDibDraw` draws an
  uncompressed DIB as `StretchDIBits` does, a width or height of -1 being
  the bitmap's. A compressed one fails, there being no codecs here. The
  palette `DrawDibSetPalette` gives is kept, not used: a DIB's colours are
  its own table's.
- **For other stand-ins** (`win32.h`): `registerWindowClass` registers a
  class whose procedure is a native function, as
  [MCIWnd](mciwnd.md)'s is, and `drawIntoWindow` draws pixels into a
  window's client area as a blit there would.
- **Other pieces:** `OpenFileMappingA` finds no mapping by name (they
  have none), and `MapViewOfFileEx` maps a view as `MapViewOfFile` does
  where no address is asked for; `OpenProcess` opens only the program's
  own process, and `CreateProcessA` runs nothing (not found);
  `MoveFileA` moves a file where writes go, or copies one from where
  they don't; WINMM's MIDI is as with no MIDI device (`win32_midi.cpp`).
  WINMM's buffered file functions (`win32_mmio.cpp`): `mmioOpenA` on a
  file, its reads, seeks, `mmioDescend` and `mmioAscend` through RIFF
  chunks, and the direct buffer access of `mmioGetInfo`, `mmioSetInfo`
  and `mmioAdvance`, for reading only. SHELL32's special folders
  (`SHGetSpecialFolderLocation`, `SHGetPathFromIDListA`) give Windows XP's
  folders under C:. `GetTempPathA` gives `C:\WINDOWS\TEMP\`, which the
  engine is to make where C:'s writes go; `GetShortPathNameA` gives the
  path back as it is.
- **`win32_comdlg.cpp`: comdlg32's Open and Save dialogs**
  (`GetOpenFileNameA`, `GetSaveFileNameA`), put to the host
  (`fileDialog`): the files the dialog would list in its folder
  (`lpstrInitialDir`, or the name's own), by the filter type chosen, or
  by the name when it has wildcards, as Windows lists them; the answer
  written back as the full path, with `nFileOffset`, `nFileExtension`,
  the title and `lpstrDefExt`'s extension where the name has none.
  The title is written even when `nMaxFileTitle` is 0: Streets of
  SimCity gives 0 and sends the title to the players joining its
  network game, so Windows 95's must have written it *(inferred)*.
  Without an answer it's Cancel; a buffer too short gives
  `FNERR_BUFFERTOOSMALL` (`CommDlgExtendedError`). Hooks and templates
  aren't run.
- **File versions** (`win32_resources.cpp`): `GetFileVersionInfoSizeA`,
  `GetFileVersionInfoA` and `VerQueryValueA`, from a file's version
  resource; the size asked for is twice the resource's, and text values
  are given in ANSI in the second half, as Windows NT does.
- **`win32_registry.cpp`: the registry and COM.** An in-memory registry,
  seeded with the installed locales. The engine can add an installer's
  values and hear of the program's writes. `RegDeleteKeyA` deletes a key
  and its values as Windows NT does, not one with keys under it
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
  can't find to `output`.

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
- a CD drive is read-only, with its label and serial;
- temporary files: `GetTempPathA` says `C:\WINDOWS\TEMP\`, and
  `GetTempFileNameA` names a file by its prefix's first three letters and
  a number in hex, making the first free one (with 0 asked) empty, where
  writes go; `CopyFileA` copies onto a writable drive, over a file there
  only if allowed; a file opened with `FILE_FLAG_DELETE_ON_CLOSE` (the
  C runtime's `_O_TEMPORARY`) is removed from where writes go once its
  last handle is closed, never from the drive;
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
  others run;
- with `starvedAfter` set, a thread kept ready that long by ones of
  higher priority gets a turn, the one ready longest first, as Windows
  boosts a thread that has waited too long to run (Microsoft's
  "Priority Boosts" and "Priority Inversion" pages). Streets of SimCity
  needs it: its network thread runs below normal priority and never
  waits, nor does its main thread
  ([network.md](../../engines/sparkal/games/streets/systems/network.md#the-network-thread)).
  How long Windows let a thread wait isn't published for Windows 95; the
  engine sets it. Off by default, so other programs keep priority alone.

`useHostThreads` puts their stand-ins in place: threads, events, mutexes
(a named one is found again by `CreateMutexA` and `OpenMutexA`; no other
program runs, so a name the program hasn't made isn't there), semaphores,
critical sections, the waits, thread-local storage (the TLS array at the
block's 0xE10, as Windows 95's), `Sleep`, `ExitProcess`, and the
multimedia timer (`timeSetEvent`), whose callbacks run on one timer
thread of time-critical priority, as WINMM's do. `run` runs an
executable's entry point on the main thread until it ends the process.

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
- `testStarvedThreadRuns` (`starved thread`) checks, with host threads
  and `starvedAfter`, that a thread below normal priority gets a turn
  while the main thread spins without waiting.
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
  loads a module with a string table and checks `LoadStringA`; one
  with a dialog found by its name; and one with a cursor group, its
  32-wide entry's picture read, `SetCursor` giving the one before, none
  hiding the pointer, and Windows' arrow having no picture.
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
  serial port read plainly and overlapped; and temporary files, copies, `.INI` files' strings,
  numbers and keys, a WAV walked by `mmio`,
  a file without a version, and font files; a file deleted on close;
  and the Open and Save dialogs: a name's wildcard, a filter's pattern,
  the folder, the answer written back, a title with no size given,
  Cancel and a buffer too short.
- `testUserAndKernelMore` checks a window's extra bytes.
- `testGdi` also checks the screen's colours once a palette is realized
  at 8 bits, and `NUMCOLORS`; `testOddsAndEnds` the heap's checks,
  `LocalFlags`, the locale, `DrawTextA` measuring and drawing, and
  `FatalAppExitA`.
- `testPanelDrawing` checks lines from each kind of pen, their end
  points and a wide one; `FillRect` with each kind of brush;
  `GetTextMetricsA` against `GetTextExtentPoint32A`; `DrawTextA`'s word
  breaks, a word too wide and the flags without them; scroll bars'
  ranges and places; and `WinHelpA`, given to the host but for
  `HELP_QUIT`.
- `testTrueTypeText` adds a font file made by the test
  (`tests/support/truetype_writer.h`) from its drive, and checks a
  missing one refused; fonts of it by its family in either case, their
  metrics, a cell of 18 giving an em of 16 by its tallest glyph, a
  negative height the em's; widths, a stem drawn in its pixels at the
  cell's ascent, words wrapped by their widths; and bold emboldened,
  a pixel wider a character with an overhang of 1.
- `tests/common/windows_more.cpp` (`common.unit.windows_more`) checks:
  - atoms, `FormatMessageA`, a DOS date and an INI file read;
  - a message posted to another thread kept from this one's, a
    notification sent at once, the thread's windows listed, properties,
    `MapWindowPoints` and the display's mode;
  - `FillRect` and `PatBlt` within a clipping rectangle and by a window
    origin, `GetObjectA`, and `DrawDibDraw` stretching an 8-bit DIB.
  - [MCIWnd](mciwnd.md) playing a movie.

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
- **`sparkal`**: Streets of SimCity's whole program and Smacker's DLL, on
  drives, with host threads, played from its menus to driving
  ([hosting.md](../../engines/sparkal/games/streets/systems/hosting.md),
  [playing.md](../../engines/sparkal/games/streets/systems/playing.md)).
- **`scoobydoo`**: Jinx at the Sphinx's whole program, on drives, with
  host threads, each with its own windows and messages
  ([running.md](../../engines/scoobydoo/games/jinx/systems/running.md)).
