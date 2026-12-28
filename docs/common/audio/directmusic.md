# DirectMusic segments, styles and bands (`.sgt`, `.sty`, `.bnd`)

## What it is

Microsoft DirectMusic's interactive music: segments (`.sgt`), styles (`.sty`) and bands (`.bnd`), composed as they play over DLS instruments ([dls.md](dls.md)). Read and played by `src/audio/directmusic.cpp` (`DmPerformance`, an `OutputStream` for the mixer).

## What Reluva supports

Style-based segments as DirectX 7 wrote them: their tracks (below), styles' parts, patterns and variations, bands, and music values turned into notes over the chord and scale, played by a performance of Reluva's own on its DLS synthesizer. Segments can be started, queued and stopped on musical boundaries, played over one another, and report what happens in them; a MIDI file or a style's motif becomes a segment too (`dmSegmentOf`, `dmMotifSegment`). What isn't read is listed under Playing.

## The format

### Music time

768 ticks to a quarter note. A beat is 768 x 4 / (the time signature's
beat note) ticks; a grid (`wGridsPerBeat` to a beat) a beat's share. A
note at grid g and offset o is at (g / grids) beats + (g % grids) grids
+ o ticks (Microsoft's formula, in whole numbers).

### Segment (`RIFF DMSG`)

`segh` (24 bytes here, the documented header's first six fields): u32
repeats, then music times: length, play start, loop start, loop end, and
a resolution (the default start boundary, `DMUS_SEGF_*`). Then `LIST trkl` of tracks, each `RIFF DMTK`: a `trkh`
(class, position, group, and the data chunk's id or list type), then
the data. The game's segments have:

| Track data | Segments | Contents |
|---|---|---|
| `LIST sttr` | 62 | `LIST strf`: `stmp` (time), `LIST DMRF` (the style: `name`, `file`) |
| `RIFF DMBT` | 62 | `LIST lbdl` of `LIST lbnd`: `bdih` (time), `RIFF DMBD` (a band) |
| `tetr` | 62 | u32 record size (16), each: time, 4 bytes, double: beats a minute (120-160) |
| `cmnd` | 61 | u32 record size (12), each: time, u16 measure, beat, command, groove level, groove range, and a byte the old format doesn't use (223 throughout) |
| `LIST cord` | 1 | `crdh` (key root << 24, key scale), `crdb` chords: u32 size of the chord (name, 16 UTF-16 characters, then its time), u32 subchords, u32 their size, then each: chord pattern, scale pattern, inversion points, levels, chord root, scale root |
| `seqt` | 1 | chunks inside: `evtl` (MIDI events: time, duration, channel, offset, status, two data bytes) and `curl` (curves) |
| `tims` | 1 | u32 record size (8), each: time, beats to a measure, beat note, u16 grids to a beat |
| `mute` | 0 | u32 record size (12), each: time, channel, the channel its notes go to (-1: none) |
| `LIST pftr` | 0 | `LIST pfrf` of a `LIST DMRF` naming a chordmap |

`bigair.sgt` is a sequence (a motif for a jump); every other segment is
style-based: its notes come from its style, chosen by its command track.

Each tune has a segment for each state of play
(`aud/dmusic/csv_files/singlerace.csv` and `singleroam.csv`, one row per
tune: start, return, idle, idle with cops, cop chase, pause, results; the
cruising file has cop chase before idle with cops, and no results).
They play for long: 99 repeats of their loop for most.

### Style (`RIFF DMST`)

`styh` (12 bytes: the time signature, then the tempo as a double, packed
with no padding), then:

- `LIST part`, each: `prth` (154 bytes, DirectX 7's: time signature, 32
  variation choice words, the part's GUID, u16 measures, play mode,
  inversion limits), `note` (u32 record size 22, each: grid, variation
  bits, duration, offset, music value, velocity, time, duration and
  velocity ranges, inversion group, play mode) and `crve` (u32 size 28,
  each: grid, variation bits, duration, reset duration, offset, start,
  end and reset values, type, shape, controller, flags).
- `LIST pttn`, each a pattern: `ptnh` (10 bytes: time signature, groove
  bottom and top, u16 embellishment, u16 measures), `rhtm` (chord
  rhythm), its name, and `LIST pref` of `prfc` (22 bytes, DirectX 7's:
  the part's GUID, u16 logical part, which is its channel here, variation
  lock, subchord level, priority, variation order). A motif's `mtfs`
  gives its repeats, play start, loop start, loop end and resolution.
- `LIST prrf` of `LIST DMRF`: its chordmaps' references.
- `RIFF DMBD` bands.

The game's patterns are plain (158), end (14) and motifs (11, played
over the music by the game, not chosen by the command track).

### Band (`RIFF DMBD`)

`LIST lbil` of `LIST lbin`: `bins` (40 bytes, DirectX 7's: patch,
assigned patch, 128 note bits, channel, flags, pan, volume, u16
transpose, channel priority) and a `LIST DMRF` naming the DLS file. The
patch is MSB << 16 | LSB << 8 | program: the game's are bank 1 (LSB 1),
as their DLS instruments are. Instruments with no DLS reference name
General MIDI ones, which the game's music doesn't play. `bins`'
flags say which fields count: 1 the patch, 0x20 pan, 0x40 volume, 0x80
transpose.

### Music values

A part's notes are music values, made a MIDI key over the chord playing
by the play mode (the part's, unless the note gives its own; 16 means
the part's). The game's parts are all 14 (`ALWAYSPLAY`: chord root,
chord and scale intervals) or 0 (fixed: the value is the key).

The four 4-bit fields, from the top: octave, chord position, scale
position, accidental (signed). Microsoft lists them in that order without
saying it's the bit order; it is, as the game's drum parts show: read so,
their notes land on keys their kits have sounds for (below).

The key: octave x 12 + the chord's root + the chord position's interval
(its nth note above the root) + as many steps up the scale as the scale
position + the accidental. Past the chord's top, normal-chord mode plays
nothing; always-play mode counts chord positions as every other note of
the scale (Reluva's reading of "a second try in melodic mode").

**The chord with no chord track.** 61 of the 62 segments have none, and
Microsoft doesn't say what plays then. Every part is chord-relative, the
drums too, so it matters. Checked against the drum kits' key ranges:
taking the chord as C major 7 (C, E, G, B) over the C major scale, 95-100%
of every style's notes land on a key its instrument has a region for
(London's 23,414 of 23,422; with a C major triad 22,410; with a single
C, 16,769). The few misses are parts whose band differs in the segment
from the style's. So: C major 7 in C major.

### Playing (Reluva's performance)

- **Commands**: at each measure the command there, if any, sets the
  groove level (randomised within its range) and the embellishment asked
  for (fill, intro, break, end).
- **Patterns**: a pattern plays out its measures; at a command (or its
  end) another is chosen: of the embellishment asked for (else a plain
  one), whose groove range holds the level (else the nearest), at
  random. Motifs aren't chosen here: they're played on request (below). How the original weighs `bDestGroove` and
  the chord rhythm isn't documented, and isn't used.
- **Variations**: each part plays one of its variations through a
  pattern. In use are the variations whose choice word has any chord bit
  (the game's are `0x3fffffff`, all, or `0x20000000`, the mode bit
  alone: not in use). The part reference's order applies (in order, at
  random, from a random start, never the same twice); parts with the same
  lock id play the same one.
- **Notes**: at their grid and offset, randomised by their time,
  duration and velocity ranges (Microsoft's range formula: 0-190 as is,
  then steps of 5, 10 and 50 ticks, up to 1,650; the time and duration
  within plus or minus half of it).
- **Time**: music time runs from the performance's start at the tempo
  there is (120 until one is set), whether or not anything plays.
- **Curves**: type 4 is a controller curve (its controller: 7 volume, 10
  pan, 11 expression, 1 mod wheel, 64 sustain), type 3 pitch bend (14
  bits, two semitones unless the bend range is set by controller).
  Aftertouch curves (types 5 and 6) aren't heard. The shapes are 0
  linear, 1 instant, 2 exponential, 3 logarithmic, 4 sine; the game uses
  1 and 4.
- **Bands** set each channel's instrument, volume, pan and transpose as
  their time comes; a segment with none uses its style's first.
- **Tempo**: the segment's tempo track, else the style's, unless the
  segment's `setsTempo` is off. A secondary segment's counts only if it's
  a control segment.
- **Mutes**: a mute track sends a channel's notes to another, or to none.
- **Instruments**: a band's own DLS collection, else one the program set
  for the patch, else General MIDI's if the performance has them.
- **Loops**: from the loop end back to the loop start, as many times as
  the segment repeats (-1: until stopped); at its length it ends.
- **Changes**: one primary segment plays at a time. A new one starts at
  once, at the next grid, beat or measure of the one playing (what
  `play` does), or, queued, once the one before it ends; the old one's notes are let go, and
  its events still to come dropped. Secondary segments play over it, by
  its chords *(inferred)* unless a control segment has its own.
- **Notices**: segments' starts, loops, ends and stops, music starting
  and stopping, measures and beats, commands and chords, each as its
  tick comes.
- The synthesizer's whole mix is taken down to 0.35, so the busiest
  bands stay under full scale.

Not read: `rhtm`, markers, resolutions, anticipations, chordmaps, audio
paths, scripts, lyrics, and system exclusive messages.

- **Motifs**: a style's motif (a pattern marked as one) is played over
  the segment playing, from that moment, on a band's instruments if one
  is given, by `DmPerformance::playMotif`, repeating as its settings say; the patterns chosen at a
  command are never motifs.

## Sources and checks

- The forms, chunks and structures are Microsoft's published DirectX SDK
  documentation (learn.microsoft.com, "previous-versions": DirectMusic
  File Format, the Segment, Track, Style and Band forms, the Reference
  List, the track chunks, and the `DMUS_IO_*` structures), as are the
  music value's fields, the play mode flags, the command types, the
  embellishment and pattern-repeat values, the grid-to-music-time formula
  and the randomisation ranges' formula.
- The curves' types and shapes, the instrument flags, the `mute`, `mtfs`
  and `prrf` chunks and the boundaries are from `dmusici.h` and
  `dmusicf.h`, and how segments start, wait and stop from the DirectX 7
  DirectMusic manual, both in Microsoft's DirectX 8.0 SDK. Only its headers
  and documentation were read.
- The game's files are older (DirectX 7) versions of several structures,
  shorter than the documentation's; each chunk's size says which (below).
- What the documentation leaves open was settled against the game's own
  files: which nibble of a music value is which, the chord a segment
  without a chord track plays over, and which variations are in use. How each was settled is given where it's used.

- **Confidence:** published; what the documentation leaves open inferred from one game's files unless marked (docs/DOCUMENTATION_STANDARD.md).

## Used by

- [DirectMusic's objects](../x86/directmusic.md), for hosted programs.
- [DirectMusic's objects](../x86/directmusic.md), for hosted programs.
- **`age`**: Midtown Madness 2's `aud/dmusic` (62 segments, 17 styles, a band, 14 DLS collections), for its music ([music.md](../../engines/age/games/mm2/systems/music.md)).
