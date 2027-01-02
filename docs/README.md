# Reluva's documentation

The [main README](../README.md) covers Reluva in general: what it is,
requirements, building, running and contributing. The rest is here.

| Folder | What's in it |
|---|---|
| [DEVELOPMENT.md](DEVELOPMENT.md) | Notes for working on Reluva: build options, tests, the render check, shaders, IDEs, troubleshooting |
| [ci-optimization.md](ci-optimization.md) | CI optimization plan and benchmark results |
| [graphics-audio-plan.md](graphics-audio-plan.md) | Plan for the graphics and sound systems of Windows 95 and 98 games: what there is, what's missing, and in what order |
| [win31-media.md](win31-media.md) | Windows 3.1 graphics and audio: what Reluva has, what's missing, and the plan to add it |
| [expansion-plan.md](expansion-plan.md) | Plan for DOS games, Windows games up to 2005, and the picture for every game: scaling, CRT filters, the graphics API and 3D card, higher resolution, anti-aliasing |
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
  [the graphics and sound libraries together](common/x86/media-libraries.md),
  [the compatibility scan](common/x86/windows-needs.md),
  [the hosted program's runner](common/x86/hosted-program.md),
  [DirectX](common/x86/directx.md), [DirectSound](common/x86/dsound.md),
  [DirectMusic's objects](common/x86/directmusic.md),
  [DirectShow](common/x86/directshow.md),
  [Direct3D Retained Mode](common/x86/d3drm.md) and [Aureal A3D](common/x86/a3d.md),
  [MSVCP60](common/x86/msvcp60.md), [MSVCP71](common/x86/msvcp71.md), and
  [a disassembler](common/x86/disasm.md).
- **[pc/](common/pc/devices.md):** the PC's devices a DOS program
  reaches through its ports: the clock and its events, the port bus, the
  interrupt controllers, the timer, the keyboard controller and the CMOS
  clock; [the VGA](common/pc/vga.md), with VBE 2.0's 256-colour modes;
  [the serial port's UART](common/pc/uart.md); [the Gravis
  UltraSound](common/pc/ultrasound.md).
- **[dos/](common/dos/files.md):** DOS's services: [its files](common/dos/files.md),
  for Win16 and DOS programs alike, and interrupt 21h for 32-bit
  programs; [a DPMI host](common/dos/dpmi.md), with their interrupts and
  exceptions; [the BIOS](common/dos/bios.md) and its data area;
  [the machine](common/dos/machine.md) that runs a DOS/4GW program on
  them, with MSCDEX and a mouse driver, [CD audio](common/dos/cd-audio.md),
  [child programs and crash reports](common/dos/programs.md),
  [DJGPP's programs](common/dos/djgpp.md),
  [Phar Lap's](common/dos/pharlap.md), [IPX](common/dos/ipx.md) and
  [Glide](common/dos/glide.md);
  [DOS for real-mode programs](common/dos/real-mode.md), MZ and COM,
  and [the real-mode machine](common/dos/real-machine.md) they run on,
  with [the PC speaker](common/pc/speaker.md), [XMS](common/dos/xms.md),
  [EMS](common/dos/ems.md) and [a DPMI host for 16-bit
  programs](common/dos/dpmi16.md), or as a PCjr or Tandy 1000 with [its
  video](common/pc/tandy-video.md) and [the SN76489](common/pc/sn76489.md).
- **[graphics/](common/graphics/):** [the Glide stand-in](common/graphics/glide.md),
  3dfx's Glide 2 and 3 in software and on the GPU, for a game's own Voodoo
  renderer; Windows' picture formats, drawn or decoded:
  [bitmaps](common/graphics/bitmaps.md),
  [icons and cursors](common/graphics/icons.md),
  [bitmap and vector fonts](common/graphics/windows-fonts.md) and
  [metafiles](common/graphics/metafile.md), on
  [GDI's shapes](common/graphics/shapes.md),
  [Windows' system palette](common/graphics/system-palette.md),
  [WinG's halftones](common/graphics/halftone.md); and [how a game's
  picture is presented](common/graphics/presentation.md) in the window,
  with [the Graphics page](common/graphics/graphics-options.md)'s
  anti-aliasing and texture filtering for 3D games.
- **[audio/](common/audio/):** [WAV formats](common/audio/wav.md) and
  [Creative Voice files](common/audio/voc.md); [MIDI](common/audio/midi.md)
  on [an FM chip](common/audio/fm.md) or a
  [SoundFont](common/audio/soundfont.md);
  [DirectMusic](common/audio/directmusic.md)
  music, played on [DLS](common/audio/dls.md) instruments by a
  synthesizer of Reluva's own; [MIDI music](common/audio/general-midi.md) (and [out to the computer's MIDI outputs](common/audio/midi-port.md), and [an MT-32's timbres mapped to it](common/audio/mt32-map.md))
  on instruments of its own too; [the tracker music player](common/audio/tracker.md)
  (MOD, S3M, XM, IT); [AIFF sounds](common/audio/aiff.md) and
  [IMA 4:1](common/audio/ima4.md); [ADPCM](common/audio/adpcm.md) and
  [MP3](common/audio/mp3.md) sounds;
  [the mixer](common/audio/mixer.md)'s filters, reverb and muffling, and
  [vintage sound](common/audio/vintage.md), an old card's output on the mix;
  [3D sound on headphones](common/audio/binaural.md), from a model of a head;
  [environments](common/audio/environments.md), EAX's reverberating places;
  and [the OPL chip](common/audio/opl.md), the FM chip as a DOS program
  writes to it.
- **[video/](common/video/):** [Bink](common/video/bink.md),
  [Smacker](common/video/smacker.md),
  [SMUSH](common/video/smush.md),
  [Cinepak](common/video/cinepak.md),
  [Microsoft Video 1](common/video/msvideo1.md), [uncompressed and Microsoft RLE](common/video/dib-video.md),
  [AVI files](common/video/avi.md), [recordings of a game to AVI](common/video/recording.md),
  [simple QuickTime movies](common/video/mov.md) read from a stream,
  [Intel Indeo 5](common/video/indeo5.md),
  [the frame decoder](common/video/frame-decoder.md),
  [MDEC frames](common/video/mdec.md),
  [FLIC animations](common/video/flic.md),
  [4X movies](common/video/fourxm.md), and
  [QuickTime movies](common/video/quicktime.md) with
  [Sorenson Video 1](common/video/svq1.md),
  [Apple Graphics](common/video/smc.md),
  [Apple Video](common/video/rpza.md) and
  [Apple Animation](common/video/qtrle.md); and pictures:
  [Macintosh ones](common/video/pict.md) and [TIFF](common/video/tiff.md).
- **[maths.md](common/maths.md):** the maths functions, the same to the
  last bit on every system, and what can still differ between them.
- **[random.md](common/random.md):** random numbers, the same from one seed
  on every system.
- **[state.md](common/state.md):** saved machines: a whole emulated DOS
  machine kept in a file and put back, for Continue Game.
- **[dcl.md](common/dcl.md):** PKWARE DCL ("implode") compression.
- **[ms-compress.md](common/ms-compress.md):** setup disks' compressed
  files (SZDD and KWAJ: `SETUP.EX_`).
- **[wise.md](common/wise.md):** Wise installers, taken apart without
  running them.
- **[installshield.md](common/installshield.md):** InstallShield
  cabinets (`data1.hdr`, `data1.cab`...), as games' CDs held their files.
- **[installshield-z.md](common/installshield-z.md):** Early InstallShield
  `.Z` archives with PKWARE DCL compression.
- **[setup-factory.md](common/setup-factory.md):** Setup Factory 5
  installers, taken apart without running them.
- **[install-archives.md](common/install-archives.md):** every installer,
  archive and disc image an import reads, opened the one way.
- **[ne.md](common/ne.md):** 16-bit Windows executables: their resources.
- **[le.md](common/le.md):** 32-bit LE and LX programs, as DOS extenders
  run them: read, and loaded with their fixups.
- **[coff.md](common/coff.md):** DJGPP's COFF programs, after their go32
  stub.
- **[p3.md](common/p3.md):** Phar Lap's flat P3 programs (`.EXP`), on
  their own or bound, packed or not.
- **[dos-programs.md](common/dos-programs.md):** telling DOS programs
  apart: real mode, which format, extender and packer.
- **[truetype.md](common/truetype.md):** TrueType fonts drawn as Windows
  draws them: their hinting programs run by Reluva's own interpreter.
- **[winhelp.md](common/winhelp.md):** Windows Help files (`.hlp`): their
  topics, links and pictures.
- **[winwrite.md](common/winwrite.md):** Windows Write documents (`.wri`):
  readmes, shown as web pages.
- **[x-files.md](common/x-files.md):** DirectX's model files (`.x`), as
  text and as binary.
- **[crypto.md](common/crypto.md):** encryption for network play: X25519
  key agreement and ChaCha20-Poly1305.
- **[benchmark.md](common/benchmark.md):** the emulator's speed on each
  platform, measured the same way, and CI's tables of it.
- **[disc-drive.md](common/disc-drive.md):** drives from disc images:
  a disc's files served to Windows and DOS programs from its image.
- **[meeting-server.md](common/meeting-server.md):** a meeting server
  for network play, for players who can't reach each other.
- **[net-links.md](common/net-links.md):** network play's links: a
  null-modem cable over TCP and IPX over UDP, for NFS and DOS games.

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
