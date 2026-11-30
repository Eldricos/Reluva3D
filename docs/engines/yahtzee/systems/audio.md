# Ultimate Yahtzee: audio

> **Status:** done · **Code:** `src/engines/yahtzee/host.cpp` and `src/engines/yahtzee/cd_audio.cpp` · **Checked against:** original English CD image and a Windows 95 reference · **Confidence:** confirmed for effects, short loops, movie sound and original CD playback in Reluva

## Overview

**Options → Game Settings** lets the player set sound effects and choose
No Music, CD Music, or Short Loop Music. The intro and credits have
their own soundtracks in the two `.SMK` files at the root of the disc.

## How it works

The game reads the audio options from the `[Yahtzee]` section of
`YAHTZEE.INI`. The short loops and effects are WAV files in `WAVES`.
Classic uses `CLASLOOP.WAV` for its short loop. The English executable
uses the bundled Miles library for WAV playback and the bundled Smacker
library for movies. Miles submits PCM to WinMM. For CD Music, the game
opens a CD audio device and asks Miles for a track's start and end in
milliseconds before starting it (`YAHTZEE.EXE+0x8195` and `+0x81a9`).

## In Reluva

The WinMM playback bridge sends PCM from the retail libraries through
Reluva's mixer. The library still mixes and schedules effects, loops
and movie sound. The game settings dialog reads and changes the guest's
checkbox and radio selections. The launcher's master volume applies to
the result. The diagnostic host can still run silently.

The bundled Miles library normally reserves a 48 KiB WinMM queue, which
can hold over two seconds of Yahtzee's 22.05 kHz mono audio. Reluva
uses Miles' preference API to set a 4 KiB budget and a 512-byte minimum
fragment. This keeps the queue near 0.2 seconds at the game's usual
format. The PCM still plays in submission order. CD music uses Reluva's
mixer directly, with the quiet lead-in from the disc track intact.

To import CD music, use **Import Game…** on the folder containing the
CUE and the BIN files it names. Reluva reads the English data track and
extracts audio tracks with the same WAV writer as `reluva-tool cue-rip`.
The imported files keep their track numbers and sit beside
`YAHTZEE.EXE`.

For a copy you already have in Reluva, place ripped WAV or MP3 tracks
beside `YAHTZEE.EXE` or in its `MUSIC` subfolder. Reluva also looks in
the recognized CD folder. Names like `track03.wav` and `Track3.MP3` are
case-insensitive. Keep the disc numbering beginning at track 02. Import
copies an existing rip in preference to extracting the same track.
Select **CD Music** in **Options → Game Settings**. Short Loop Music
uses the WAV files in `WAVES`.

The headless `cd-music` scenario checks for Classic track 03 and PCM
output with effects and short-loop music disabled. It needs an installed
or imported folder containing that track.

```sh
reluva-tool yahtzee retail-check /path/to/YAHTZEE - /tmp/yahtzee-cd-check cd-music
```

## Sources and checks

- The English executable, Miles and Smacker libraries are from the
  [source inventory](../REVERSE_ENGINEERING.md#sources). The original
  startup and options checks are described in [Startup](startup.md).
- The hosted Miles trace shows `waveOutOpen` returning to
  `MSS32.DLL+0x9a09` and the buffer write returning to `+0x9676`.
  Miles waits for the startup probe buffer to finish and can suspend
  the submitting thread from its completion callback (`+0x98c0`).
  Reluva dispatches it on a separate guest thread.
- Miles sets its queue budget and minimum fragment defaults at
  `MSS32.DLL+0x1045` and `+0x1051`. The WinMM device chooses a fragment
  against the minimum at `+0x9c40` and divides the queue budget by the
  fragment size at `+0x9d72`.
- Recorded the SDL output and compared the intro and credits with the
  decoded Smacker soundtrack. Tested Classic with effects alone, short
  loop music alone, and both disabled. The rolls with both disabled
  produced zero samples. Relaunching restored the short loop selection
  and the disabled effects checkbox. Classic also starts when SDL has
  no audio device.
- The retail game played a generated 670 Hz `track03.wav` in Classic
  with CD Music selected. The captured output matched that frequency.
- Imported the original `YAHTZEE.CUE` and `YAHTZEE.BIN` without a
  separate game folder. All six WAVs, numbered 02 through 07, matched
  the corresponding audio sectors byte for byte at 44.1 kHz, 16-bit
  stereo. The retail executable selected track 02 at the title and
  track 03 in Classic. The mixer received audible PCM in Classic
  with effects and short-loop music disabled.
- With track 03 in `MUSIC` as `Track3.WAV` and then as `Track3.MP3`,
  the retail check played each file directly. Import also copied each
  rip byte for byte under the numbered track name. An import with both
  the image and the MP3 kept the rip and extracted the other five tracks.
- Windows 95 played track 02 at the title and track 03 after confirming
  Classic player setup. The virtual ATAPI drive in DOSBox-X reported
  one data track and six audio tracks. DOSBox-X needed a valid root
  record to attach the drive. The test copied the disc's root directory
  self record into the volume descriptor of a scratch image for that
  step, then restored the original sector and verified both CUE/BIN
  files byte for byte before booting Windows.
- Correlated the Windows 95 and Reluva mixer captures with the imported
  disc PCM at 44.1 kHz. Half-second windows at 0.5, 1, 2, 4 and 6
  seconds matched track 02 at the title and track 03 in Classic. The
  first half-second of track 03 also matched. The alignment in each
  recording was consistent to one 4.41 kHz analysis sample.
