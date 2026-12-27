# CD audio through MSCDEX

## What it is

A CD's audio tracks as a DOS game plays them: through MSCDEX's device
requests at interrupt 2Fh's 1510h, it asks the drive for the disc's
tracks, plays a run of sectors, asks where the play is, pauses and
resumes it, and sets the drive's volume. In `dos::Mscdex`
(`src/emulation/dos/mscdex.cpp`), its sound mixed into
[the DOS machine](machine.md)'s. It's item D14 of the
[expansion plan](../../expansion-plan.md#d-dos-games).

## What Reluva supports

- **A disc's image**: a cue sheet with its BINARY or MOTOROLA files, its
  data and audio tracks; or an .iso, one data track. The machine's
  `discs` setting names it for a CD drive, and the `dos` engine's
  `HostOptions::discs` for a game's record. Each track's first sector is
  where its INDEX 01 is in its file, or, in a file of its own, after
  the last track's whole file; PREGAP isn't counted, as it isn't in the
  files *(inferred)*. A data track can be raw (2352 bytes a sector) or
  bare (2048).
- **A folder for a disc's audio**: the `discs` setting may name a folder
  instead, as [the Windows CD audio](../x86/cdaudio.md) reads one
  (`x86::CdAudio::discIn`): a cue sheet's audio tracks, or tracks ripped
  as `trackNN.wav`, `.mp3`, `.ogg` or `.flac`, track 1 being the data
  track. They follow the drive's own data track, the volume made up for
  its folder, end to end, each as long as its sound, numbered from 2;
  each is decoded when it's first played, and played at the disc's rate
  from the nearest of its own samples, a mono one on both sides.
- **The tracks** (IOCTL input 0Ah, 0Bh): the first's and last's numbers
  and the lead-out, each track's start as a Red Book address and its
  control byte, 40h for data and 00h for two channels of audio
  *(published)*.
- **Playing** (84h): from a sector by HSG or Red Book address, for a
  count of sectors, to the disc's lead-out at most; a play replaces the
  last. The disc's samples play at 44.1 kHz, 588 frames a sector, on
  the machine's time: a play started at a cycle sounds from that cycle's
  frame, so the same program makes the same sound. The status word's
  busy bit (0200h) is set while it plays *(published)*.
- **Stopping and resuming** (85h, 88h): a stop while it plays pauses it
  where it is; a second forgets the pause; a resume plays on from it to
  the old end, or, with no pause, fails (error 0Ch, general failure).
  Eject and reset (IOCTL output 00h, 02h) stop it.
- **Where it is**: the head's place (IOCTL input 01h, in either address
  form); the Q channel (0Ch), its control and ADR byte, the track, index
  1, the time within the track and on the disc, all in binary
  *(guessed)*: no source says whether they're BCD; the audio status
  (0Fh): paused, and the play's start (or where it resumes) and end, as
  Red Book addresses *(guessed)*. The drive's status (06h) says it plays
  audio and has channel control.
- **The channels** (IOCTL output 03h, input 04h): each of the four
  outputs' input and volume; outputs 0 and 1 are the machine's left and
  right, from input 0 or 1 at volume / 255, so a game can swap, mute or
  lower them.
- **The mix**: the disc's sound added to the machine's at full scale, as
  a drive's line out into the card's *(guessed)*, with or without a
  sound card.

## What it leaves out

- **The disc's files through its image**: a CD drive's files are still a
  folder's; an image gives MSCDEX's sectors and audio only. Reading
  files from the image is item G13's shared file layer.
- **Cue sheets with WAVE, MP3 or AIFF files**: only BINARY and MOTOROLA
  images are read; tracks ripped to files are read from a folder, with
  their numbers in their names, not their places in such a sheet.
- **A ripped track's own pregap and a gap in the numbers**: the tracks
  follow each other with none, and one missing is left out.
- **The time a drive takes**: a play starts at once, with no seek, and
  sectors read at once.
- **Raw sectors** (the read's raw mode), the sub-channels' other data
  (UPC, ISRC), outputs 2 and 3, and the Sound Blaster mixer's CD volume:
  the CD plays at the drive's own volume whatever the card's mixer says.
- **A pause's frames in the slice it came in**: a stop takes the
  play's end back to its cycle, but a play that replaces another doesn't
  sound the other's last frames made in the same slice.

## How it works

A play is kept as where it started, in the machine's sound frames and
the disc's, and where it ends. The machine asks for each run of frames
it makes; MSCDEX works out which disc frames fall in it, reads them from
the track's file (swapping bytes for MOTOROLA), and adds them through
the channels' settings. Where the play is now is worked out from the
board's clock the same way, so the Q channel and the end of a play agree
with what was heard.

## Sources and checks

- **Where the facts come from:** Microsoft's *MS-DOS CD-ROM Extensions*
  function requests as Ralf Brown's Interrupt List gives them: the play,
  stop and resume requests' headers, the IOCTL blocks for the head, the
  channels, the tracks, the Q channel and the audio status, the status
  word's busy bit. Red Book's 75 frames a second and 2 seconds of lead-in.
  The cue sheet as [Reluva's reader](../cd-images.md) takes it.
- **Confidence:** published for the requests' layouts; guessed for the
  Q channel's binary, the audio status's addresses and the mix's level.
  Not checked with a game: none supported plays CD audio.

`common.unit.dos_machine` checks it on a disc made in the test, a raw
data track and two audio tracks of known samples in one BINARY file:

- **"cd audio"**: the tracks, their starts and kinds, a track that isn't
  there; the drive's status; sector 16 from the raw data track; a play
  from track 2 by Red Book address, busy, its first 200 frames; the Q
  channel and the head 5 sectors on; a stop's pause, silent after, the
  status's pause and places; the resume from it; the outputs swapped and
  the right at half; the play's end; track 3 by HSG address at its
  level; the second stop forgetting, a resume failing, a play past the
  lead-out refused.
- **"cd audio in the machine"**: a program's 1510h play from protected
  mode, and the track's samples, from the sector it asked for, in what
  the machine makes, with no sound card.
- **"ripped tracks"**: a folder with track02.wav at 22 kHz: track 2 after
  the made-up volume, its start at the volume's end, a second long, and
  its samples each played twice.

## Used by

- [The DOS machine](machine.md): its CD drives' discs and its sound.
- [The `dos` engine](../../engines/dos/README.md): a game's record can
  give a disc image (`HostOptions::discs`).
