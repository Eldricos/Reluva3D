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
  block's size.
- **`win32_system.cpp`: the system.** System information (one Pentium
  II-class processor, 256 MB), the performance counter (microseconds),
  `MulDiv`, the computer's name, and `GetDateFormatA`/`GetTimeFormatA` with
  English (United States) pictures. There's one thread, so critical
  sections do nothing, `Sleep` returns at once and a wait on an event finds
  it signalled.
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
  - `GetDIBits` gives a bitmap's format, or its scan lines in 16, 24 or
    32 bits (8 only from an 8-bit bitmap: colours aren't reduced to a
    table);
  - palettes: `CreatePalette`, `SelectPalette`, `GetNearestPaletteIndex`,
    `AnimatePalette` (only PC_RESERVED entries change) and an 8-bit DIB
    section's `SetDIBColorTable`. `RealizePalette` maps every entry on a
    desktop of 8 bits and none above, where `GetSystemPaletteUse` says
    SYSPAL_ERROR; at 8 bits it's SYSPAL_STATIC. A palette realized
    doesn't change how a DirectDraw surface's context matches colours.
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
- **`win32_locale.cpp`: the locale, the date and time, the user.** English
  (United States) LCIDs; the date and time the program is told
  (`GetLocalTime`, `GetSystemTime`, `GetTimeZoneInformation`,
  `FileTimeToLocalFileTime`, the date and time formats, and MSVCRT's
  `time`, `localtime` and `ctime`): by the system's clock and time zone,
  or by a date and time the engine gives (`Win32Process::dateTime`),
  local time then UTC, so a run repeats in any time zone; ADVAPI32's
  `GetUserNameA` ("Player"); and VERSION.dll's reading of a file's
  version information (`GetFileVersionInfoA`, `VerQueryValueA`, its
  texts given as ANSI in the block's second half).
- **`win32_ini.cpp`: INI files**, over the system's reading of them. `GetPrivateProfileStringA` (a value, a
  section's keys, the sections, or the default; quotes taken off, cut to
  fit), `GetPrivateProfileIntA` and `WritePrivateProfileStringA` (a key
  set, added or removed, a section added or removed, the rest of the file
  kept as it was), through `mapPath` or the drives, so a drive's writes
  go to its writable folder. A file named without a folder is in
  `C:\WINDOWS`.
- **Windows Reluva draws** (`Win32Process::drawWindows`, which LEGO Loco
  sets: its windows are what's seen, not frames the engine shows). Over
  `win32_user.cpp`'s, as Windows itself does them: Making one sends `WM_NCCREATE` and `WM_CREATE`; besides the
  program's own classes, Windows' standard ones (`BUTTON`, `EDIT`,
  `STATIC`, `LISTBOX`, `SCROLLBAR`, `COMBOBOX`) are made with the
  controls' procedure the dialogs' items have (`win32_controls.cpp`).
  Showing it first activates it (`WM_ACTIVATEAPP`, `WM_ACTIVATE`,
  `WM_SETFOCUS`) and gives it the focus. `SetFocus` sends `WM_KILLFOCUS`
  to the window that had it and `WM_SETFOCUS` to the new one. Hidden
  (`SW_HIDE`), a window holding the focus, or whose child does, gives it
  up: to its parent or owner if that's shown, else to the main window.
  Microsoft's `ShowWindow` page says `SW_HIDE` hides the window "and
  activates another window"; which one is *(inferred)*. Left on the
  hidden window, the keys went there unseen: LEGO Loco's leave box took
  the next Escape while hidden, so only every other one showed it.
  `SetCapture` and `ReleaseCapture` send `WM_CAPTURECHANGED` to the window
  losing the capture, its lParam the one gaining it (0 when let go), as
  Microsoft's `WM_CAPTURECHANGED` page says, even when the window lets
  it go itself; sent after the change *(inferred)*. Taking the capture a
  window already holds sends nothing *(inferred)*.
  `SetWindowTextA` sends `WM_SETTEXT`, which `DefWindowProcA` keeps as the
  window's text. Other pieces:
  - places as Windows keeps them: a window's on the screen, a child's
    (`WS_CHILD`) in its parent's client area; a sunken edge
    (`WS_EX_CLIENTEDGE`, 2 pixels; `WS_EX_STATICEDGE`, 1) inside the
    border, painted with the frame; `windowArea` and
    `clientArea` work out where one is on the screen, for
    `GetWindowRect`, `ClientToScreen`, `ScreenToClient`, drawing and
    input;
  - a window made, or shown (`SW_MAXIMIZE`), maximized fills the screen
    (its frame past the edges), a child its parent's client area; the
    place the program gave is ignored, as Windows does;
  - a window shown gets `WM_PAINT`, and its children shown with it; one
    hidden or destroyed has every window shown that it covered painted
    again (their frames at once, where it was, then `WM_PAINT`), and the
    desktop where none is (GDI's `paintDesktop`, black); a
    window with a frame has it painted plainly as it's shown (GDI's
    `paintFrame`: grey borders, a navy caption, without its title or
    buttons, and its scroll bars);
  - moved or sized (`SetWindowPos`, `MoveWindow`), a window gets `WM_MOVE`
    and `WM_SIZE`, and is painted again with what it uncovered;
  - `DestroyWindow`, and `DefWindowProcA` closing one, destroys a
    window's children and the windows it owns (a popup's parent is its
    owner) with it, and their timers;
  - scroll bars (`WS_VSCROLL`, `WS_HSCROLL`) lie outside the client area,
    16 pixels each, and `AdjustWindowRect` leaves them out, as documented;
    `ShowScrollBar` shows and hides them by the style (`WM_SIZE` when the
    client area changes), `SetScrollRange`, `SetScrollPos`,
    `GetScrollPos` and `GetScrollRange` keep their range and position
    (0 to 100 at first); they're drawn as Windows 98 draws them (two arrow
    buttons, a pale track, a square thumb at the position);
  - `DefWindowProcA` works them: on `WM_NCLBUTTONDOWN` an arrow sends
    `WM_VSCROLL` or `WM_HSCROLL` with `SB_LINEUP` or `SB_LINEDOWN`, the
    track `SB_PAGEUP` or `SB_PAGEDOWN`, and the thumb is held: dragged,
    `SB_THUMBTRACK` as its position changes, then `SB_THUMBPOSITION`;
    letting go ends it with `SB_ENDSCROLL`. While held the mouse is the
    bar's, as Windows' own loop takes it. An arrow or the track held is
    repeated, 400 ms after the press and then every 50 ms *(guessed: the
    timings aren't documented)*, while the pointer stays on the part
    pressed (on the track, until the thumb reaches the pointer). Where
    Windows' loop sends the repeats, they're posted, so the program takes
    them in its own loop: `PeekMessageA` and `GetMessageA` post one when
    it's due, and a wait for messages (`GetMessageA`,
    `MsgWaitForMultipleObjects`) ends for it;
  - `DefWindowProcA` answers `WM_NCHITTEST` by the window's frame (client
    area, scroll bars, a caption's buttons, caption, border, or nowhere);
    a press on a caption's button posts its `WM_SYSCOMMAND` (on the
    press: Windows waits for the release over it), and `SC_CLOSE`
    closes the window, `SC_MAXIMIZE` fills the screen (a child its
    parent) with the window, its place kept, and `SC_RESTORE` puts it
    back; `SC_MINIMIZE` on a top-level window marks it `WS_MINIMIZE`, tells
    it as Windows does (`WM_ACTIVATE` inactive, `WM_ACTIVATEAPP` 0,
    `WM_SIZE` `SIZE_MINIMIZED`) and asks the player to put its own
    window away (`Win32Process::minimize`; unset, nothing happens); when
    it's back, `Win32Process::restored()` tells it `WM_ACTIVATEAPP`,
    `WM_ACTIVATE`, `WM_SIZE` `SIZE_RESTORED` and `WM_SETFOCUS`, and
    paints it and `WM_SETCURSOR` (a child's
    parent asked first; on the client area the class's cursor set, if it
    has one, elsewhere the arrow);
  - Windows' pointer: the cursor `SetCursor` sets (the arrow at first),
    shown while `ShowCursor`'s count is 0 or more, `Win32Process::pointer`
    giving its picture for the engine to show. `LoadCursorFromFileA` gives
    a handle while its file is there, its pictures read when it's first
    shown, an animated cursor's at the process's time
    ([cursors.md](../graphics/cursors.md)); Windows' own cursors
    (`LoadCursorA` with no instance) are all Reluva's own arrow, their
    pictures not Reluva's to have; a program's own cursor resources
    aren't read, and show nothing;
  - one message queue, which the engine posts its input to and
    `PeekMessageA` reads, calling `idle` when it's empty;
  - `DispatchMessageA`, and `TranslateMessage`, a key's character
    (`WM_CHAR`) as a US keyboard types it, Shift held or not: letters,
    digits and their symbols, the punctuation keys and the keypad's;
  - `DefWindowProcA` destroys a window it's asked to close;
  - frames and captions are Windows 98's sizes;
  - the mouse pointer, and the desktop's size and colour depth, which the
    engine sets;
  - `MessageBoxA` is reported and answered so the program goes on;
  - `GetSystemMetrics` answers for the screen, frames, icons and cursors,
    and that there's a mouse with three buttons.
  GDI32's own objects and drawing are [gdi.md](gdi.md)'s.
  - timers go off at the first tick of the system clock after they're
    due, as Windows NT and XP look at their timers: 64 ticks a second,
    15.625 ms *(inferred: the clock's documented rate, and a recording of
    a program's 10 ms timer on XP running slower than asked)*;
    `MsgWaitForMultipleObjects` with `QS_TIMER` ends for one due;
  - `WindowFromPoint` is the top window shown there, made last, then its
    child shown and enabled there, and so down (`windowAt`).
- **`win32_windows.cpp`: scroll bars**, a window's own: `ShowScrollBar`,
  `SetScrollRange`, `SetScrollPos`, `GetScrollPos` and `GetScrollRange`;
  drawn on its frame, and working, for windows Reluva draws. Rectangles
  (`IntersectRect`, `UnionRect`, `PtInRect`...) and
  `IsCharAlphaNumericA` are in `win32_user.cpp`.
- **`win32_controls.cpp`: drawn dialogs and controls**, for windows
  Reluva draws, over `win32_dialog.cpp`'s and `win32_user.cpp`'s. A dialog made from its template in a
  module's resources (`DLGTEMPLATE` or `DLGTEMPLATEEX`), sized in dialog
  units of MS Sans Serif 8 (6 by 13 pixels), its items child windows of
  the standard classes; `WM_INITDIALOG` to its procedure, which
  `DefDlgProcA` calls for every message; `CreateDialogParamA`,
  `DialogBoxParamA` (its own message loop until `EndDialog`, the parent
  disabled), `GetDlgItem` and `SendDlgItemMessageA`. The controls keep
  their state and answer their messages: text, buttons' checks (auto
  radio buttons unchecking their group, `BM_CLICK` telling the dialog),
  list boxes' items, selection and data. An edit control is a single
  line of text that's typed into and drawn: `WM_CHAR` (Backspace, and
  `ES_UPPERCASE` and `ES_LOWERCASE`), the arrows, Home and End (with
  Shift choosing), Delete, a click placing the caret by the nearest
  character and taking the focus; `EM_SETSEL`, `EM_GETSEL`,
  `EM_REPLACESEL`, `EM_LIMITTEXT` (30,000 at first), `WM_SETFONT`; the
  parent told of each change (`EN_CHANGE`); painted in the brush and
  text colour its parent gives (`WM_CTLCOLOREDIT`, on a DC of its own),
  white and black if none, its text in its font, the selection in the
  highlight's colours and the caret while it has the focus (GDI's
  `paintEdit`). Other controls aren't drawn yet,
  nor an edit control's several lines (`ES_MULTILINE`).
- **`win32_shell.cpp`: the common dialogs and SHELL32.**
  `GetOpenFileNameA` and `GetSaveFileNameA` (`OPENFILENAMEA`) ask the
  engine (`Win32Process::chooseFile`) for a file: the program's title,
  its filter's names and patterns, and the name it suggests are passed
  on, and the engine shows the system's own dialog, Windows 98's not
  being Reluva's to draw. The file's folder becomes the program's drive
  X:, readable and writable, and its buffer gets `X:\name`, with
  `nFileOffset`, `nFileExtension`, the title buffer, and, saving, the
  default extension added to a name without one. Cancelled, the answer
  is 0 with `CommDlgExtendedError` 0; a buffer too small, 0 with
  `FNERR_BUFFERTOOSMALL` and the size needed in its first two bytes.
  Without `chooseFile` every dialog is cancelled. The program's hook
  procedure and template aren't used. `ShellExecuteA` opens a web page
  (`http://`, `https://`, `www.`, and the `http:\\` Windows also took)
  through `Win32Process::openUrl`, which asks the player first: done
  (42) if it's opened, `SE_ERR_ACCESSDENIED` if not; anything else isn't
  run (`SE_ERR_NOASSOC`), reported.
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
    `WM_KEYDOWN`/`WM_KEYUP` with the scan code in lParam). For windows
    Reluva draws (`drawWindows`), the mouse's go to the window that has
    captured it, else the window under the pointer, in its client
    coordinates, and to none that's disabled; keys and the wheel to the
    window with the focus. Either falls back to the main window (the
    first still there). Without a capture each mouse message is led, as
    in Windows, by `WM_NCHITTEST` and `WM_SETCURSOR` sent to the window;
    off its client area it becomes the non-client message
    (`WM_NCMOUSEMOVE`, `WM_NCLBUTTONDOWN`...), with the hit-test code.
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
- the stand-ins cover files (`CreateFileA` with each disposition's errors,
  a new file only in a folder that's there, `NUL`), copies (`CopyFileA`,
  into the writable folder), searches, folders,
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

### Executables

- an EXE is loaded at 0x400000, which is kept clear (`loadsExe`);
- a DLL loaded before the EXE (one it imports) that asks for the EXE's
  place is put elsewhere, as Windows loads the program first: Jedi
  Knight's `SMACKW32.DLL` asks for 0x400000, as `JK.EXE` does, which has
  no relocations;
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
- `testEditControl` makes an `EDIT` with `CreateWindowExA`, its edge
  taken from the client area; sets its text, chooses it all and types
  over it past its limit (the parent told each change), deletes,
  places the caret with a click (the focus's messages sent), and paints
  it on a screen in memory, white and in its parent's brush.
- `testPointer` checks the arrow shown at first and hidden by
  `ShowCursor`, a cursor file loaded and set (and one missing), the
  arrow from `LoadCursorA`, `SetCursor(NULL)`, and `DefWindowProcA`'s
  `WM_SETCURSOR`: the class's cursor on the client area, the arrow on
  the caption.
- `testFileDialogs` checks the Open and Save dialogs with a pick given
  in the test: what the player is asked, the program's buffer and
  offsets, the file read and written through X:, a dialog cancelled and
  a buffer too small; and `ShellExecuteA`'s web pages, opened, declined,
  and a file that isn't one.
- `testScrollBars` checks `AdjustWindowRect` leaving scroll bars out,
  their range and position, `DefWindowProcA`'s hit test, a click on the
  track and on an arrow, a thumb dragged, an arrow held (repeated after
  the pause, steadily, and not once the pointer's off it), the track held
  until the thumb passes the pointer, and hiding them.
- **Confidence:** published unless marked.

- `tests/common/windows_dialogs.cpp` (`common.unit.windows_dialogs`)
  makes a dialog from a template in a DLL built in the test, clicks its
  radio buttons and fills its list box; it checks a window's longs and
  text, a timer's `WM_TIMER`, rectangles and `wsprintfA`. Its `places`
  case checks a maximized window, children's places, `WindowFromPoint`,
  where the pointer's, a captured mouse's and the keys' messages go,
  `DefWindowProcA`'s hit-test and a non-client move, `WM_MOVE` and
  `WM_SIZE`, a timer peeked, an owner's closing taking its popup and
  timer, the painting when a window is shown or destroyed, and
  `LoadCursorFromFileA`. Its `focus and capture` case hides a popup
  whose child has the focus (the focus to its owner, the keys with it),
  hides one without it (nothing sent), and checks `WM_CAPTURECHANGED`
  for a capture taken, taken again and let go.
- `tests/common/windows_kernel.cpp` (`common.unit.windows_kernel`)
  reads and writes an INI file on a drive (the writes kept apart), and
  checks the locale's answers, string comparison, global memory, a
  FILETIME's date and `FormatMessageA`, and that a search finds a folder
  of the drive's own though the writable folder has one beside it.
- `tests/common/drives.cpp` (`common.unit.drives`) checks the drives'
  paths, a new file's folder, My Documents from `SHFOLDER.DLL`, and a
  serial port read plainly and overlapped.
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
- **`scoobydoo`**: Jinx at the Sphinx's whole program, on drives, with
  host threads, each with its own windows and messages
  ([running.md](../../engines/scoobydoo/games/jinx/systems/running.md)).
- **`legoloco`**: LEGO Loco's whole program, on a drive, with host
  threads ([running.md](../../engines/legoloco/systems/running.md)).
