# Windows and drawing for 16-bit programs

## What it is

The `USER` and `GDI` of Windows 3.1, for a program on
[Windows for 16-bit programs](win16.md): windows that overlap on a screen
of 256 colours, with their frames, menus, dialogs and messages, all drawn
by Reluva. `x86::Win16User` (`src/emulation/x86/win16_user.h`) is the one,
`x86::Win16Gdi` (`src/emulation/x86/win16_gdi.h`) the other.

What runs a program makes both, gives the player's input to `Win16User`, and
shows `Win16Gdi`'s screen when `pump` is called:
[win16-host.md](win16-host.md) does, for an engine. While `takesKeys` says a
menu, a dialog or a box for text has the keys, they're to be given as they
are, whatever the player has bound them to.

## What Reluva supports

The functions SimAnt and SimFarm for Windows call, and a few that go with
them. SimFarm is written with Microsoft's class library, MFC, which uses
many that a plain program doesn't.

- **Windows** (`win16_windows.cpp`): classes, creating and destroying,
  children and owned windows, their order, minimizing and maximizing,
  painting only what came into sight, and scrolling.
- **Windows as a program changes them** (`win16_user.cpp`): another
  procedure for a window or a control, with `CallWindowProc` for the one
  before; its styles, number and memory of its own; several moved at once;
  what's drawn on its frame.
- **Hooks** (`win16_hooks.cpp`), called for a message that a dialog is about
  to have, one that's given out, one that's sent, and a window about to be
  made.
- **Documents** (`win16_mdi.cpp`): a frame with windows in it (MDI), one of
  them active, switched between by mouse, keys and the menu that lists
  them, or filling the frame. The frame's scroll bars show, and move them,
  while one of them reaches out of sight.
- **Messages and input** (`win16_input.cpp`): sending, posting, timers, the
  mouse with its capture and double clicks, the keyboard, who is active and
  who has the focus.
- **Frames** (`win16_frame.cpp`): captions, borders and scroll bars, moved,
  sized and scrolled by the player, and `DefWindowProc`.
- **Menus** (`win16_menu.cpp`): a window's bar, popups, submenus and the
  system menu, by mouse and by keyboard; made by the program, or from its
  resources.
- **Dialogs** (`win16_dialog.cpp`): from templates, in resources or in
  memory, with the keys for moving among controls; ones that wait for an
  answer, and ones the program's own loop runs (`IsDialogMessage`); message
  boxes; lists of files.
- **Controls** (`win16_controls.cpp`): push buttons, buttons the program
  draws, labels, lines of text to edit, lists, and scroll bars.
- **Opening and saving files** (`win16_commdlg.cpp`): `COMMDLG`'s
  `GetOpenFileName` and `GetSaveFileName`, with the program's kinds of file,
  its function if it gives one, and its *Help* button; and `GetFileTitle`.
- **Strings** (`win16_strings.cpp`): from resources, `wsprintf`, comparing,
  capitals, and `DrawText`.
- **Resources and the rest** (`win16_user.cpp`): icons, cursors, shortcut
  keys, atoms.
- **Drawing** (`win16_gdi.cpp`): on the screen, or on a bitmap in memory:
  pens, brushes of a colour or a pattern, lines, rectangles and polygons,
  the raster operations, clipping and regions, where a program's points
  start from, and [palettes](../graphics/system-palette.md).
- **Bitmaps** (`win16_bitmaps.cpp`): of two colours or as the screen's, made,
  loaded, and copied from context to context by any raster operation; and
  DIBs of 1, 4 and 8 bits, copied, stretched or made into bitmaps.
- **Text** (`win16_text.cpp`): fonts, their measures, and text in a
  rectangle or at distances the program gives.

These end the run with a message that names them:

- buttons other than push buttons and those the program draws, text to edit
  on more than one line, combo boxes, and dialogs with a menu or a class of
  their own;
- menu items that are bitmaps or drawn by the program;
- hooks of other kinds: for the keyboard, the mouse and journals;
- tiling and cascading documents, or arranging their icons;
- file windows with a layout of the program's own, or for many files;
- `DrawText` with tabs;
- mapping modes other than a unit to a pixel, bitmaps of more than 256
  colours, those that are Windows' own, and DIBs that are compressed or have
  more colours.

Differences from Windows:

- The program is alone on the screen: it's never made inactive, and
  Alt+Tab, Ctrl+Esc and `Switch To...` do nothing. `Move` and `Size` in the
  system menu do nothing either.
- A window follows the mouse as it's dragged, rather than an outline.
- A colour from outside the palette is drawn as the nearest of Windows' 20,
  not as a pattern of two.
- Message boxes have no icons, and Windows' own cursors are all the arrow.
- A document that fills its frame has its name in the frame's caption, but
  no boxes in the menu bar to restore or close it by: the *Window* menu,
  Ctrl+F4 and Ctrl+F6 work.
- The file window is laid out in Reluva's own way: the folders and the files
  are two lists, the kinds of file a third in place of a combo box, and
  there's neither a list of drives nor a *Read Only* box. Its controls have
  Windows' numbers, but a program isn't told as its lists change.
- `GetFreeSystemResources` always gives 90 per cent.
- The keyboard is an American one.
- A dialog's font is Windows' system font, whatever its template says.
- Text is in Reluva's own font (`src/graphics/font.h`), or in
  [one the program brings](../graphics/windows-fonts.md): Windows' fonts
  aren't ours to give. The one for `System` is bold, as Windows' was: each
  letter drawn again a pixel along, but `m`, `w`, `M` and `W` drawn twice
  as wide, which would fill in.

## How it works

**Procedures.** A window's procedure is the program's code, called on its own
stack from C++ while the function that sends the message is still running.
Controls and dialogs have procedures too, in C++, at addresses the program
can call. Any message may destroy the window it's for, so a window is looked
up again after each.

**What's in sight.** Each window keeps the part of the screen it still has to
paint, as an `Area` (`src/graphics/area.h`): rectangles that don't overlap.
When windows move, what was in sight before and after is compared; the
frames and backgrounds of what's new are drawn at once, and `WM_PAINT` comes
for the rest when there's nothing else to do.

**Loops of Windows' own.** While a menu is open, a window is dragged or a
dialog is up, C++ takes the input and gives out the other messages, so the
program's timers go on. A program that looks for input itself from one of
those messages may take the button's release: SimAnt does. So the loops for
a held button also end once it isn't held.

An open menu keeps the input: SimAnt's simulation goes on under one, by a
timer, and calls `PeekMessage`, which would take a key or click from the
menu every so often. `PeekMessage` passes input over until the menu closes
or another window, such as a dialog, becomes active. What Windows did in
this case isn't known *(guessed)*.

**Alt** let go alone opens the menu bar. After Alt+Enter, which is Reluva's
own, or as the window loses the keyboard, it's let go as after a shortcut,
and opens nothing.

**The order of messages** is: posted ones, input, `WM_QUIT`, `WM_PAINT`,
timers. A program may look past some, for the mouse's only, say. The input
it passes over waits, and `GetKeyState` answers as of the message last
given out: SimAnt looks for Shift as F1 arrives, by when a quick player has
let go of both.

**Timers** come by the PC's clock, 18.2 times a second: a period is rounded
down to whole ticks of 54.925 milliseconds, and is one tick at least, so a
timer asked for every millisecond comes 18.2 times a second *(published)*.
SimFarm asks for that, and counts on it. A timer that's late is told of
once, and the next is due when it would have been.

**What's drawn stays a moment.** SimFarm draws its airplane on a window and
then gives up the place to be painted (`InvalidateRect`), over and over. On
a PC the airplane was there until the paint came, and flickered. Reluva
shows a picture only so often, and might never have one with the airplane
in it: so after drawing by a window's own context, a paint that a program
asks for so waits until 60 milliseconds after it. `UpdateWindow` and what
comes into sight don't wait. The time is Reluva's own.

**A child's caption.** Clicking one brings the child to the front with
`WM_CHILDACTIVATE`. Windows never draws it as active: SimAnt does that
itself, with `WM_NCACTIVATE`. A document's is drawn as active by the client
window, for the one that is.

**Clicks.** Every window that the clicked one is in hears of a button going
down, by `WM_PARENTNOTIFY`; the client window for documents makes the one
that was clicked active by that.

**The focus.** `DefWindowProc` gives an active window the focus as it
answers `WM_ACTIVATE`. SimFarm's main window keeps that message to itself
and still has its keys: a window that has become active, and hasn't the
focus after that message, is given it *(guessed)*.

**Documents' styles.** A client window made with `MDIS_ALLCHILDSTYLES` gives
its documents the styles the program asks for. They're still kept off each
other as they draw, by `WS_CLIPSIBLINGS` *(inferred)*: SimFarm doesn't ask
for that, and its farm, which it draws all the time, lies under its map.
Other documents are shown as they're made *(inferred)*: Microsoft's list of
the styles they may ask for has no `WS_VISIBLE`.

**Copies from past a bitmap's edge.** A plain copy (`SRCCOPY`) that asks for
more than a bitmap in memory has leaves white where there's nothing to copy.
SimFarm's Map asks for a row and a column too many, and they're white in
pictures of it.

**Contexts in memory** draw on a bitmap that a program selects into them. A
bitmap of two colours has a byte to a pixel here all the same, 0 or 1. As
it's copied to one of many, 0 gets the target's text colour and 1 its
background's; the other way, the source's background becomes 1 and
everything else 0. Programs cut pictures out of their background with that.

**DIBs turned over.** `StretchDIBits` may be given a source whose height is
below 0. SimFarm gives its pictures so (`4:0x21a2`): from a row one above the
picture's top, which comes out whole if the first row that's taken is the
one under the given edge *(inferred)*.

## Sources and checks

- **Where the facts come from:** Microsoft's documentation of Windows 3.1's
  functions, messages and structures, much of it still in
  [today's](https://learn.microsoft.com/en-us/windows/win32/winmsg/windowing);
  ordinals and arguments are those of Open Watcom 1.9's `windows.lib` and
  headers, and so are the numbers of the file window's controls (`dlgs.h`).
  The dialog template's layout is
  [described by Microsoft](https://learn.microsoft.com/en-us/windows/win32/dlgbox/dlgbox-overviews)
  for its 32-bit form; the 16-bit one is *(inferred)* from it and SimAnt's.
- **The timers' ticks** are by Microsoft's
  [Q81592](https://www.infania.net/misc/kbarchive/kb/081/Q81592/index.html),
  on Windows 3.0 and 3.1, for the clock; that a period is rounded down, and
  is one tick at least, is as Petzold's *Programming Windows* has it for
  Windows 98 *(inferred)* for 3.1.
- **How frames look** is as in pictures of SimFarm on Windows 3.1: those in
  its help, made with the 640x480 VGA driver, and
  [six at 800x600](https://collectionchamber.blogspot.com/p/simfarm.html),
  made in DOSBox with a driver whose captions are taller. By the first, a
  caption is 20 pixels and a scroll bar 17, sharing a line with the frame
  or the other bar; thick frames are notched 22 pixels from each corner.
  Buttons, arrows and scroll bars were compared pixel by pixel. How ticks
  and message boxes are laid out and drawn is *(guessed)*: no picture shows
  one.
- That a frame's scroll bars for its documents come and go so is
  *(published)*, for the client window's `WS_HSCROLL` and `WS_VSCROLL`; how
  far a click on one scrolls is *(guessed)*.
- That the file window shows names in small letters, and gives the path so,
  is *(guessed)*; so is what it says when a name won't do.
- `common.unit.win16_windows`, `win16_windows_more`, `win16_documents`,
  `win16_commdlg`, `win16_gdi` and `win16_bitmaps` call the functions as a
  program does, with a player who clicks and types; `common.unit.area`
  compares `Area` with sets of pixels.
- **Checked by hand** with SimAnt for Windows (1.34, 1992): its title and
  new game, playing, its menus by mouse and keyboard, moving, scrolling,
  maximizing and minimizing its windows, saving a game and loading it, and
  quitting.
- **Checked by hand** with SimFarm for Windows (Maxis, 1.0c): its title and choice
  of region, a farm run at each speed, every item of its menus, saving a
  farm, replacing it and loading it, and quitting.
- **Confidence:** published, unless marked.

## Used by

- **`simant`**: SimAnt's windows, menus and dialogs
  ([running.md](../../engines/simant/systems/running.md)).
- **`simfarm`**: SimFarm's windows, menus and dialogs
  ([running.md](../../engines/simfarm/systems/running.md)).
