# Ultimate Yahtzee: startup, media and settings

> **Status:** partial · **Checked against:** English CD game on Windows 95 · **Confidence:** confirmed unless marked

## Overview

The English retail installer puts the game in
`C:\Program Files\Hasbro\Yahtzee`. The installed executable matched
the English disc executable byte for byte. The title screen offers
Painted, Triple, Classic, Battle and Pyramid.

### Installing from the disc in Reluva

**Import Game…** accepts the mounted or extracted English CD folder.
The importer identifies the release by the English `YAHTZEE.EXE`
signature and its required files. It copies the English game data,
the bundled runtime libraries, and the supplied help files. The
import keeps `YAHTZEE.ID`, `YAHTZEE.SMK` and `CREDITS.SMK` at the root
beside the `YAHTZEE` game directory, so the hosted game can use the
copied data CD files. The launcher adds the destination to its games.

A standalone game folder with the required bundled libraries can also
be imported. To import from the installer, select the folder containing
`DATA.Z`, the language archive, `RWWIN.Z` and `WIN95.Z`, or their parent
if that folder is named `SETUP`. The archives supply Classic. If the
disc marker and movies are present beside `SETUP`, import includes
those files for the disc modes and movies. [InstallShield .Z archives](../../../common/installshield-z.md)

## How it works

### Startup, renderer and disc

With the reconstructed Yahtzee CD mounted as `D:`, the Windows shortcut
plays the intro and reaches the title screen. With 640×480 and 256
colours, the process loads `RWX20.DLL` and `RWDX8D20.DLL` from
`C:\WINDOWS\SYSTEM`. The same sample includes `DDRAW.DLL`,
`DSOUND.DLL`, and the installed game's `MSS32.DLL` and
`SMACKW32.DLL`.

At 640×480 with High Color (16 bit) selected in Windows 95, the game
loads `RWDX6D20.DLL` from `C:\\WINDOWS\\SYSTEM`. The run reached the
title, opened Classic player setup and rolled the dice. The title
artwork remained visible behind setup. The player dropdown showed five
names at a time and scrolled to reveal the remaining choices.

In the English Windows 95 CD game, moving the pointer onto any of the
five title pedestals lights that pedestal. Its dice stay still while
the pointer rests there. The dice icons in High Scores animate when
selected.

The disc trace mapped data-sector reads to `YAHTZEE.SMK` on startup
and `CREDITS.SMK` on exit. With the virtual tray empty, the installed
shortcut reached the title screen directly without prompting, opened a
Classic table, and rolled dice. Exit returned to Windows without the
credits. The reconstructed CD contains the supplied loose data files.
Red Book playback needs a separate check with the original audio tracks.

### Persisted settings

**Options → Game Settings** offers advice boxes, sound effects, scoring
hints, and a choice of no music, CD music, or short loop music. Clearing
**Sound effects** and accepting the dialog wrote `soundEffects=0` in
the `[Yahtzee]` section of `C:\WINDOWS\YAHTZEE.INI`. The same
save wrote `cdMusic=0` and `loopMusic=1`, matching the selected
short loop mode. The effects checkbox was still clear after exit and
relaunch. The guest produced audio while the no-disc table was idle with
short loop music selected and effects off.

## In Reluva

The diagnostic host links the English executable to the original
MSVCRT40, MFC40, RenderWare, Miles and Smacker libraries from the disc
tree. The PE loader binds the matching ordinal exports directly. It
does not depend on a replacement list of those ordinal numbers.

Guest dialogs use **Tab** and **Shift+Tab** to move among enabled controls
marked as tab stops. Drop-downs and popup lists support **Home**, **End**,
and keypad **Enter**. The Save and Load picker supports cursor editing,
**Ctrl+A**, page navigation, and double-clicking a saved game to load it.
Closing Game Settings reveals the table immediately, even when the game
has no new RenderWare frame to draw.

Dialogs use compact proportional glyphs with eight-pixel caps.
The title bars use a heavier weight, as in the Windows 95 player
setup and Battle captures. The setup instructions fit on one line
in the English edition. Longer captions wrap within their controls.
Editable fields and dropdown rows clip their text before the arrow
or scrollbar.
Raised buttons and recessed fields distinguish the interactive controls.
The default button and a focused button get an inner border. In the
scorecards, wider tabular digits keep the columns aligned and make
two-digit totals easier to read.

The executable reads its startup settings through the Win32 profile
calls. The retail dispatcher probes both drivers in `DLLS/RWWIN`.
At 256 colours it selects `RWDX8D20.DLL` and creates a logical
palette. At High Color it selects `RWDX6D20.DLL`.
The two passes through device setup are recorded in [RenderWare calls](renderware.md).
MFC creates the game's frame and child windows. The game clears its
640×480 canvas and opens `D:\\yahtzee.smk` for the intro. The bundled
Smacker DLL decodes frames and sends them through the Win32 bitmap
upload path. A no-disc run reaches the title screen and draws it from
`C:\\english\\Econes1.rle` and the executable's button resources.
The diagnostic host opens no audio devices. See [TESTING.md](../TESTING.md)
for the host command. Interactive playback is described in
[Audio](audio.md).

The launcher reports 256 colours by default or a 16-bit display when
**High Color (16-bit)** is selected. In the latter mode, the retail
code in `RWDX6D20.DLL` probes a device-dependent bitmap with
`SetPixel` and `GetBitmapBits`. Reluva represents that bitmap as
RGB565 at the Win32 API boundary. The GDI upload converts the resulting
16-bit DIB to RGBA for the host display, using the requested component
masks or RGB555 for an uncompressed DIB without masks.

## Sources and checks

- **Title and High Scores.** Compared settled hover frames for all five
  title pedestals in the English CD game on Windows 95 and in Reluva.
  The Windows 95 High Scores capture shows the selected Classic dice
  changing frames while the score panel stays fixed.
- **Where the facts come from.** The English executable and disc tree in
  [the source inventory](../REVERSE_ENGINEERING.md#sources). The
  executable installed by the retail installer was compared to the disc
  binary after the reference run.
- **How it was checked.** `classic-startup.mp4`, a Windows Toolhelp32
  module sample, QEMU ATAPI reads mapped to Joliet file extents, and
  before-and-after INI copies. The disc trace observes reads that reach
  the device. Cached data and opens without reads are outside its
  coverage. Module sampling shows which DLLs were present at each sample.
  `native-high-modules.txt`, `native-setup.png`, `native-dropdown.png`
  and `native-roll.png` record the High Color checks.
- **Time to the title.** About 19 seconds from opening the shortcut in
  the recorded VM run. The VM used instruction-counted time to boot
  Windows 95, so treat this as a description of the capture.
- **Reluva trace.** The English executable's import table contains 54
  RenderWare and 15 Smacker ordinal imports. Each matched the export
  table of the corresponding bundled DLL. The host trace also records
  `LoadLibraryA("RWDX8D20.dll")` and the driver's `CreatePalette`
  call through Reluva's Win32 layer. The first game settings read
  returns to `YAHTZEE.EXE+0x1827b`. Palette creation returns to
  `RWDX8D20.DLL+0x3d8e`. MFC's window creation returns to
  `MFC40.DLL+0x6db1`. The initial black blit returns to
  `YAHTZEE.EXE+0x800b`. The intro bitmap upload returns to
  `SMACKW32.DLL+0x1e9c`, and the title background blit returns to
  `YAHTZEE.EXE+0xa969`. These offsets are relative to each loaded
  image.

- **Original mixed-mode disc.** Windows 95 played track 02 at the title
  and switched to track 03 after confirming Classic player setup.
  [CD audio reference capture](audio.md#sources-and-checks)
