# Recordings

## What it is

A game's picture and sound recorded to an AVI file while it plays, with
the *Record* shortcut (`shortcut_record`, none by default). Three parts,
each usable alone:

- `src/video/recorder.{h,cpp}` (`reluva::avi::Recorder`) takes pictures
  and sound from the threads that have them, and codes and writes them on
  its own thread, so the game waits for neither.
- `src/video/avi_writer.{h,cpp}` (`reluva::avi::Writer`) writes the file:
  one video stream at a fixed rate and one of 16-bit PCM sound.
- `src/image/jpeg_write.cpp` (`image::encodeJpeg`) codes a picture as a
  baseline JPEG, for Motion JPEG.

`SdlSystem` starts and stops it, hands it the game's picture as each
frame is presented, and the sound as the player hears it.

## What Reluva supports

- **Where:** the game's saves folder's `recordings`, as
  `recording-<time>-<ticks>.avi`. A file is written as `.avi.part` and named once
  it's finished, so one by its own name is always whole. The shortcut
  does nothing in a game until it's bound: without it, the key is the
  game's. Going back to the launcher ends a recording.
- **The picture:** the game's own, at its size, as it drew it (as
  `screenshot_source=game` takes a screenshot): no window filters,
  cursor or toast. A picture of another size (a new display mode) starts
  the next file, `-2`, `-3` and on, as does a file past 1 GiB, inside
  AVI 1.0's 32-bit sizes.
- **Formats** (`recording_format`):
  - `mjpeg` (default): each frame a JPEG, `MJPG`, at quality 85. Players
    and editors read it, with its Huffman tables in every frame.
  - `uncompressed`: 24-bit DIBs, bottom row first, `DIB `. About
    28 MB a second for 640x480 at 30 frames.
- **Time** (`recording_fps`, 25, 30 (default), 50 or 60): each frame of
  the file shows the first picture presented in its time. A game drawing
  more has the rest left out; one drawing fewer, or none for a while, has
  its last shown again, as an empty chunk. The recording's clock is real
  time at the [Game Speed](../x86/hosted-program.md), so slow motion
  records as slow motion with its sound. A pause (the window's focus)
  isn't in it; a wait between frames of more than a second counts as a
  second.
- **Sound:** 44,100 Hz, 16-bit stereo, as it went to the device; mono
  heard in both channels, channels past two left out. Sound before the
  first picture begins the file. Where the sound falls more than a
  quarter second behind the picture (none played for a while, or it
  started late), silence makes it up.
- **Keeping up:** when coding falls eight frames behind, the next frames
  are left out, shown as the last again, and counted in the log. A
  640x480 frame takes about 12 ms to code as JPEG on one core of the
  machine the tests ran on.
- **Not handled:** the window as shown (its filters), OpenDML's large
  files, compressed sound, the JPEG quality as a setting, and other
  codecs.

## How it works

The file is hdrl (avih; a strl of strh and strf for video, then for
sound), movi with `00db` or `00dc` frames and `01wb` sound as they come,
then idx1. The header's frame count, the streams' lengths and the RIFF
and movi sizes are written last. The sound stream's unit of time is one
sound frame (`dwScale` its block, `dwRate` its bytes a second).

The JPEG encoder is the baseline sequential Huffman process: JFIF's
YCbCr, chroma averaged over 2x2 pixels, an 8x8 DCT computed as T.81's
formula, quantized by Annex K's example tables scaled by the quality (50
the tables, 100 ones), and coded with Annex K's Huffman tables. Blocks
past the picture's edge repeat its last row and column.

`SdlSystem::recordFrame` runs where a screenshot would be taken, before
the toast is drawn. It reads the picture back only when the recorder
wants one for the time (`Recorder::wants`). The audio callback hands
the recorder what it gives the device.

## Sources and checks

- **Where the facts come from:**
  - the AVI layout, from Microsoft's AVI RIFF file reference, and
    `BITMAPINFOHEADER` and `WAVEFORMATEX` from its documentation;
  - JPEG, from ITU-T T.81 (the baseline process, its Annex K tables and
    Annex C's code assignment);
  - YCbCr and the APP0 marker, from JFIF 1.02.

  Motion JPEG with full JPEG frames is what ffmpeg and others read
  *(seen, not traced)*.
- **Confidence:** from the code and the checks below. Quality 85, the
  rate choices and the 1 GiB files are choices *(guessed)*.
- `tests/common/recording.cpp` (`common.unit.recording`):
  - JPEGs of a size that isn't whole blocks, read back by stb_image near
    the picture, nearer at a finer quality, and a white one whose 0xFF
    bytes are stuffed;
  - both formats read back by Reluva's own [AVI reader](avi.md): size,
    rate, frames, an empty frame, the DIB's rows and decoded pixels, the
    sound, and a JPEG frame;
  - the recorder: frames by their time with repeats in the gaps, a new
    file at a new size, sound from before the first picture, mono in
    both channels, silence to the picture's time, nothing made when
    nothing's shown, and frames left out when coding falls behind;
  - the settings and the shortcut.
- A check not kept in the tests made two seconds of a 320x200 recording
  in each format. ffprobe read both at 30 frames a second with 44,100 Hz
  stereo sound. ffmpeg decoded them without an error, and their first
  frames' pixels were the pictures' (the JPEG's within 2).
- Not checked: a recording made in a game.

## Used by

- `src/backends/platform/sdl3/sdl_system.cpp`: the Record shortcut, for
  every game on the SDL system;
- `src/base/main.cpp` gives it the saves folder's `recordings` when the
  shortcut is bound.
