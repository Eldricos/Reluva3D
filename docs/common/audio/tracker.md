# Tracker music

## What it is

Reluva's player for tracker modules, `src/audio/tracker.{h,cpp}`: MOD
(ProTracker and its multi-channel kin), S3M (Scream Tracker 3), XM
(FastTracker 2) and IT (Impulse Tracker). The loaders
(`loadTrackerModule`) turn each format into one common form
(`TrackerModule`), which `renderTrackerModule` plays into a sound, or
`TrackerStream` as it's heard. It was written from the formats' public
descriptions.

## What Reluva supports

- **MOD:** M.K., FLTn and xCHN modules.
- **S3M.**
- **XM:** instruments, envelopes, delta samples.
- **IT:** samples or instruments, envelopes, compressed samples.
- **Rendering:** a song from an order, at the rate asked (44,100 Hz for
  the Unreal engine), to where it jumps back to an order already played,
  at most a given length (ten minutes for the Unreal engine). That point
  is the sound's loop.
- **Streaming:** `TrackerStream`, below.
- **Not done:** new-note actions (a new note cuts the old),
  auto-vibrato, pitch and filter envelopes, tremor, panbrello, 15-sample
  MODs and S3M's ADPCM samples.

## Streaming

`TrackerStream::open` makes a mixer stream (`audio::Stream`,
[mixer.md](mixer.md)) of a module: 16-bit stereo at the rate asked, from
an order. Each read plays as many of the song's ticks as it needs, one
at a time, so it starts at once and holds only the module, the player's
state and a tick's sound, whatever the song's length. The same player
runs both ways: up to where the song first goes back to a row it has
played, the stream's samples are `renderTrackerModule`'s. Then:

- **Not looping**, it ends there, as the render does.
- **Looping**, it plays on from that row as a tracker would, keeping the
  notes sounding, the speed, tempo and global volume as they are, and
  each channel's pattern-loop count; a whole render's loop repeats its
  first lap instead, so the two differ after it where something carries
  over. A song with nothing playable after its end (orders only of the
  end marker before it) starts over from the order it started at, afresh. There is no
  length cap. `laps()` counts the times it has come back round.

Like any stream, it's read on one thread at a time: the mixer's, under
its lock, once it plays; nothing else touches it then.

## Sources and checks

- **Where the facts come from:** the formats' public descriptions.
- **How it was checked:** the unit tests (`common.unit.tracker`), on
  modules the tests build; not yet on a real song. Its `streams` case
  reads MOD, S3M, XM and IT modules through a stream in uneven pieces,
  the same samples as the render, then on round their loops, counting
  the laps, and a song that ends starting over the same.
- **Confidence:** published unless marked.

## Used by

- **`platformer`**: a game's music, played as a `TrackerStream`
  ([sound.md](../../engines/platformer/systems/sound.md#music)).
- **`unreal`**: the music modules (`.umx`) of Unreal Engine 1 games, on
  the data viewer's Sounds page. The Fallen has none
  ([sound.md](../../engines/unreal/games/ds9fallen/formats/sound.md)).
