# Ultimate Yahtzee: RenderWare calls

> **Status:** done · **Code:** `src/engines/yahtzee/host.cpp` · **Checked against:** English retail executable and DLLs in Reluva, and Windows 95 module samples · **Confidence:** confirmed for the captured runs

## Overview

The English executable uses `RWX20.DLL` to load table shapes and draw
the animated table, cups and dice. RenderWare dispatches to a display
driver for the selected colour depth.

## How it works

The Windows 95 reference sampled `RWDX8D20.DLL` during 256-colour play
and `RWDX6D20.DLL` during High Color play. The hosted captures below
identify how the retail code chooses and calls those modules.

## In Reluva

### Driver selection

At startup the executable enters `RwOpenExt` (ordinal 298) through
its import thunk at `YAHTZEE.EXE+0x23cfe`. In both captures
`RWX20.DLL` enumerated the devices and opened each candidate. The
core called each driver's `_rwdev` export (ordinal 1) from
`RWX20.DLL+0x334d6` to the driver's `+0x04ae0`, queried the device
with `RwGetDeviceInfo`, and closed the candidate before selecting
the display driver. The selected driver received a second `_rwdev`
call followed by `RwStartDisplayDeviceExt` (ordinal 498).

| Display requested | Driver used from title through exit | Representative core-to-driver edge during table play |
|---|---|---|
| 640×480 at 8 bits | `RWDX8D20.DLL` | `RWX20.DLL+0x2cf65` to `RWDX8D20.DLL+0x18410` |
| 640×480 at 16 bits | `RWDX6D20.DLL` | `RWX20.DLL+0x21706` to `RWDX6D20.DLL+0x44d10` |

### The Classic table

After the title, opening Classic calls `RwCreateScene` (44),
`RwCreateCamera` (37), `RwCreateRaster` (43), and `RwReadShape` (322).
A roll uses matrix and clump calls, including `RwTranslateMatrix`,
`RwRotateMatrix`, and `RwTransformClump`. The frame goes through
`RwBeginCameraUpdate`, `RwClearCameraViewport`, `RwRenderScene`,
`RwEndCameraUpdate`, and `RwShowCameraImage`. Representative import
thunks are at `YAHTZEE.EXE+0x23cb6` for `RwRenderScene` and
`YAHTZEE.EXE+0x23c9e` for `RwShowCameraImage`.

The 256-colour path gets and sets palette entries and reaches the GDI
palette calls. The High Color path creates a DIB section and uses
`BitBlt` and `GdiFlush`. These are observed renderer-to-host edges
in Reluva. The trace selects edges by renderer module, so graphics
calls made independently by the game have their own Win32 trace
through `yahtzee host --trace`.

A normal exit destroys clumps, matrices and rasters. The game reaches
`RwClose` (27) through `YAHTZEE.EXE+0x23ce6`. The core stops and
closes the display device.

### Repeating a capture

Use a fresh output folder. Classic with an installed game folder can
run with `-` in the disc argument. The other modes use the English CD
root. Add `--high-color` for a second Classic capture.
Add `--full-match` in Classic to cover all 13 turns and the high-score
screen at either display depth.

```sh
reluva-tool yahtzee renderware-trace /path/to/YAHTZEE - /tmp/yahtzee-rw8 classic
reluva-tool yahtzee renderware-trace /path/to/YAHTZEE - /tmp/yahtzee-rw16 classic --high-color
reluva-tool yahtzee renderware-trace /path/to/YAHTZEE - /tmp/yahtzee-match classic --full-match
reluva-tool yahtzee renderware-trace /path/to/disc/YAHTZEE /path/to/disc /tmp/yahtzee-triple triple
```

The script waits for the title and table, rolls once, scores Chance in
Classic, then chooses **File → Exit**. The trace starts before DLL
initialisation and ends when the guest exits. The full-match script
checks the 13 scores and verifies the displayed high score against the
saved INI before exiting. The work folder contains
`renderware.tsv`, scratch saves, and a last-frame capture if a step
fails. For a CD-backed run, the tool mounts a scratch folder with the
supplied `YAHTZEE.ID`. The installed game supplies the renderer and
table assets. This keeps the trace clear of the Smacker intro and
credits. A full trace can take hundreds of megabytes.

The tab-separated rows start with a format version and field names.
Each `module` row gives its name, guest base, mapped size and entry
address. Subtract a module's base from an address to get its RVA.
Markers delimit startup, title, table, scoring and shutdown. Full-match
traces mark the roll and score for each turn, then the high score.
Each transfer records the
guest thread, the instruction and target addresses, the target label
and PE ordinal when available, ESP, EAX, EDX and five words at ESP.
For a call, the first word is its return address and the next four
are raw stack words. Return rows show the registers and stack after
the return.

Rows cover guest calls and returns with a RenderWare endpoint, private
routines included, plus jumps across module boundaries or to known
exports. Same-module jumps to private addresses are left as branches.
The address observer keeps decoded blocks and bypasses the JIT while
tracing. Use the raw rows for order and argument evidence. The number
of rendered frames varies with the clock.

## Sources and checks

- **Retail binaries.** The English `RWX20.DLL`, `RWDX8D20.DLL` and
  `RWDX6D20.DLL` have MD5 values
  `419a2c7cac8eb123440d09861d548129`,
  `9a7a900dab2c08980201a971cdf9c786` and
  `d028bf3dd7bd4a64b957161739d6698e`, respectively. Names and ordinals
  come from their loaded PE export tables. [Retail source inventory](../REVERSE_ENGINEERING.md#sources)
- **Runtime.** Captured the retail executable in Reluva through startup,
  an on-screen roll and clean shutdown on all five tables. Classic
  also committed a score at each display depth. Triple, Painted and Battle
  used the CD marker. Pyramid also completed with the full CD mounted. [Testing and Windows 95 samples](../TESTING.md#last-checked)
- **Full Classic matches.** The 256-colour and High Color traces
  contain 7,289,352 and 4,716,186 transfer rows respectively. Both
  contain all 13 roll and score pairs and end after `RwClose`. Only
  the selected display driver receives core calls during table play.
- **Emulator.** The transfer observer has a common unit check for a host
  entry, a direct guest call, an indirect native call and their returns
  with the cache enabled and disabled.
