# Reluva's documentation

The [main README](../README.md) covers Reluva in general: what it is,
requirements, building, running and contributing. The rest is here.

| Folder | What's in it |
|---|---|
| [DEVELOPMENT.md](DEVELOPMENT.md) | Notes for working on Reluva: build options, tests, the render check, shaders, IDEs, troubleshooting |
| [ci-optimization.md](ci-optimization.md) | CI optimization plan and benchmark results |
| [ADDING_AN_ENGINE.md](ADDING_AN_ENGINE.md) | Starting a new engine from the template, and taking it to a game that runs |
| [CODING_GUIDE.md](CODING_GUIDE.md) | How Reluva's code is written: names, braces, spacing, comments |
| [DOCUMENTATION_STANDARD.md](DOCUMENTATION_STANDARD.md) | How the docs are laid out, named and written |
| [launcher-integration.md](launcher-integration.md) | What the launcher can do for a game, and what each engine implements for it: a guide and checklist for every new game |
| [gameplay-integration.md](gameplay-integration.md) | Shared gameplay input, controller profiles, calibration, force feedback and engine integration |
| [COMMIT_STANDARD.md](COMMIT_STANDARD.md) | How commits, branches and pull requests are written |
| [common/](common/) | Formats and components shared by engines, matching `src/common/` |
| [engines/](engines/) | One folder per engine, matching `src/engines/<engine>/` |
| [templates/](templates/README.md) | The templates every page starts from |

## Shared: `common/`

Laid out as `src/common/` is, a page per component:

- **[x86/](common/x86/README.md):** the x86 emulator that runs 32-bit
  Windows game code: [the processor](common/x86/cpu.md),
  [native code for it](common/x86/jit.md), the stand-ins for
  [Windows](common/x86/windows.md),
  [DirectX](common/x86/directx.md), [DirectSound](common/x86/dsound.md),
  [Direct3D Retained Mode](common/x86/d3drm.md) and [Aureal A3D](common/x86/a3d.md),
  [MSVCP60](common/x86/msvcp60.md), and
  [a disassembler](common/x86/disasm.md).
- **[graphics/](common/graphics/):** [the Glide stand-in](common/graphics/glide.md),
  3dfx's Glide 2 and 3 in software and on the GPU, for a game's own Voodoo
  renderer.
- **[audio/](common/audio/):** [EA's sound headers and streams](common/audio/ea-streams.md),
  [DirectMusic](common/audio/directmusic.md)
  music, played on [DLS](common/audio/dls.md) instruments by a
  synthesizer of Reluva's own; [the tracker music player](common/audio/tracker.md)
  (MOD, S3M, XM, IT); [AIFF sounds](common/audio/aiff.md) and
  [IMA 4:1](common/audio/ima4.md); and [the mixer](common/audio/mixer.md)'s
  filters, reverb and muffling.
- **[video/](common/video/):** [Bink](common/video/bink.md),
  [Smacker](common/video/smacker.md),
  [SMUSH](common/video/smush.md),
  [Cinepak](common/video/cinepak.md),
  [EA's TQI movies](common/video/tqi.md),
  [Microsoft Video 1](common/video/msvideo1.md),
  [AVI files](common/video/avi.md),
  [Intel Indeo 5](common/video/indeo5.md),
  [MDEC frames](common/video/mdec.md),
  [FLIC animations](common/video/flic.md),
  [4X movies](common/video/fourxm.md), and
  [QuickTime movies](common/video/quicktime.md) with
  [Sorenson Video 1](common/video/svq1.md),
  [Apple Graphics](common/video/smc.md),
  [Apple Video](common/video/rpza.md) and
  [Apple Animation](common/video/qtrle.md); and pictures:
  [Macintosh ones](common/video/pict.md) and [TIFF](common/video/tiff.md).
- **[dcl.md](common/dcl.md):** PKWARE DCL ("implode") compression.
- **[image/](common/image/fsh.md):** [EA's picture banks](common/image/fsh.md)
  (`.fsh`, "SHPI").
- **[refpack.md](common/refpack.md):** EA's compression, RefPack and EA
  Huffman, as Electronic Arts' games of the late 1990s kept their files.
- **[wise.md](common/wise.md):** Wise installers, taken apart without
  running them.
- **[installshield.md](common/installshield.md):** InstallShield
  cabinets (`data1.hdr`, `data1.cab`...), as games' CDs held their files.
- **[installshield-z.md](common/installshield-z.md):** Early InstallShield
  `.Z` archives with PKWARE DCL compression.
- **[setup-factory.md](common/setup-factory.md):** Setup Factory 5
  installers, taken apart without running them.
- **[truetype.md](common/truetype.md):** TrueType fonts drawn as Windows
  draws them: their hinting programs run by Reluva's own interpreter.
- **[winhelp.md](common/winhelp.md):** Windows Help files (`.hlp`): their
  topics, links and pictures.
- **[crypto.md](common/crypto.md):** encryption for network play: X25519
  key agreement and ChaCha20-Poly1305.
- **[meeting-server.md](common/meeting-server.md):** a meeting server
  for network play, for players who can't reach each other.

## Engines: `engines/<engine>/`

Everything about one engine lives in its own folder, laid out the same way
for every engine ([DOCUMENTATION_STANDARD.md](DOCUMENTATION_STANDARD.md)).

Which engine runs which game, and how far each has got, is in the main
README's [games table](../README.md#games).

[Ultimate Yahtzee](engines/yahtzee/README.md) has notes on the retail
executable and checks for recording all five game modes.

## Adding docs

Every page follows [DOCUMENTATION_STANDARD.md](DOCUMENTATION_STANDARD.md):
where docs go, an engine's folder, engines for one game or a family,
shared code, naming, and how sources and confidence are recorded. Every
page starts from a template in [templates/](templates/README.md).
