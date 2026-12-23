# MCIWnd

## What it is

`src/emulation/x86/mciwnd.cpp` (`x86::MciWnd`): Video for Windows' movie
window, as programs of the 1990s played their films in it, for the
[x86 emulator](README.md). A program registers the window class
(MSVFW32's `MCIWndRegisterClass`), makes a window of it, and drives it by
messages. An engine makes an `MciWnd` before the program is loaded, and
may give it a mixer for the films' sound.

## What Reluva supports

- **The window class** `MCIWndClass`, registered by
  `MCIWndRegisterClass`, its procedure a native one. Messages it doesn't
  answer go to `DefWindowProcA`.
- **Opening:** `MCIWNDM_OPEN` (0x499) with a file's name, found through
  `mapPath`. It answers 0, or MCI's error 275 (file not found) or 304
  (a file that isn't a movie decoded here). The movie has to be an AVI
  file in a codec [the AVI reader](../video/avi.md) decodes, Cinepak or
  Microsoft Video 1, or in [Indeo 5](../video/indeo5.md). Unless the window's style has
  `MCIWNDF_NOAUTOSIZEWINDOW`, the window takes the movie's size; one made
  at `CW_USEDEFAULT` goes to its parent's top left. The first frame is
  shown.
- **Playing:** MCI's commands as messages: `MCI_PLAY` (0x806, from where
  it is, or the start once at the end), `MCI_RESUME`, `MCI_STOP`,
  `MCI_PAUSE`, `MCI_SEEK` (0x807, to a frame, `MCIWND_START` -1 or
  `MCIWND_END` -2; a seek stops it) and `MCI_CLOSE` (0x804). Its sound,
  PCM, plays through the mixer from where the picture is.
- **Asking:** `MCIWNDM_GETPOSITION` (0x466), `GETSTART`, `GETLENGTH` and
  `GETEND` (0x469), in frames; `GETMODE` (0x46a), with its name
  ("playing", "stopped") in the buffer given.
- **The clock:** a movie playing is at the frame the process's clock
  (`milliseconds`) has reached, by the main header's time per frame, and
  stops at its end. Each message the window gets brings its picture up
  to that frame, drawn into the window's client area
  (`Win32Process::drawIntoWindow`), as programs poll the position while a
  film plays. `WM_PAINT` draws it again.
- **Not supported:** `MCIWndCreateA` and the window's play bar and menu;
  notifications to the parent (`MCIWNDF_NOTIFY...`); time formats other
  than frames; any other `MCIWNDM_` message, which answers 0.

## Sources and checks

- **Where the facts come from:** Microsoft's documentation of MCIWnd
  (the `MCIWNDM_` messages and styles, as in the Windows SDK's `vfw.h`)
  and of MCI's commands, modes and errors (`mmsystem.h`). What Jinx at
  the Sphinx sends, and in what order, is from its code
  ([running.md](../../engines/scoobydoo/games/jinx/systems/running.md)).
- **How it was checked:** `common.unit.windows_more` opens a movie of
  three frames in a window, plays it by a clock it sets, pauses it,
  seeks both ways and closes it, checking the frame drawn each time. Jinx
  at the Sphinx plays its three logos in it and goes on to its title.
- **Confidence:** published.

## Used by

- **`scoobydoo`**: Jinx at the Sphinx's logos
  ([running.md](../../engines/scoobydoo/games/jinx/systems/running.md)).
