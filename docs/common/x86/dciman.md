# DCI

## What it is

`src/emulation/x86/dciman.{h,cpp}`: the Display Control Interface
(`dciman32.dll`), Microsoft's and Intel's way for a program to draw in the
screen's own memory, from before DirectDraw. For programs run in the
[x86 emulator](README.md).

## What Reluva supports

- The primary surface: `DCICreatePrimary`, `DCIBeginAccess`,
  `DCIEndAccess` and `DCIDestroy`, and the functions its
  `DCISURFACEINFO` points to, which the header's macros call.
- What's drawn is shown at `DCIEndAccess`. With a window in front, that
  window's part of the screen is what's shown, as with
  [DirectDraw](directx.md) windowed.
- On an 8-bit screen, the colours are those the program last realized with
  GDI, taken at `DCIEndAccess`.
- `WinWatchOpen` and its functions, `GetWindowRegionData` and
  `GetDCRegionData`: a window's client area is one rectangle, as if
  nothing covered it.
- **Not supported:** offscreen and overlay surfaces and `DCIEnum`, which
  answer `DCI_FAIL_UNSUPPORTED`, as on a card with none. `WinWatchNotify`
  says it failed; `WinWatchDidStatusChange` works. What GDI draws isn't in
  the surface's memory. Without DirectDraw's stand-in there's no primary
  surface.

## How it works

- The surface is a DirectDraw primary surface: `DCIEndAccess` unlocks it,
  which shows it.
- After the display mode changes, `DCIBeginAccess` answers
  `DCI_FAIL_INVALIDSURFACE` and the program is to make another
  *(inferred)*: the documentation doesn't say which error it is.
- A rectangle past the screen's edge is `DCI_ERR_INVALIDRECT`
  *(inferred)* from the name.

## Sources and checks

- **Where the facts come from:** Microsoft's documentation of
  [`dciman.h`](https://learn.microsoft.com/en-us/windows/win32/api/dciman/),
  and the Windows SDK's `dciman.h` and `dciddi.h` (10.0.22621) for the
  structures, the results and the functions it doesn't cover.
- `common.unit.dciman` draws in the primary surface through the functions
  and through the structure's, shows a realized and an animated palette,
  asks for what isn't there, and watches a window move.
- No game that uses it has been tried.
- **Confidence:** published unless marked.

## Used by

- Every program given [the media libraries](media-libraries.md).
