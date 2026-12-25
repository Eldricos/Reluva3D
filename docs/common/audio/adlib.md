# AdLib's registers

## What it is

The AdLib card's sound chip, Yamaha's OPL2 (YM3812), as a program sees it:
registers to write, and the sound that comes of them. `AdLib` in
`src/audio/adlib.cpp`. It's for games that drive the chip themselves, as
DOS games did; MIDI on the same family of chips is [FM synthesis](fm.md).

## What Reluva supports

- Every register the OPL2 shares with the OPL3, with its nine voices, four
  waves and drum mode.
- Any sample rate, mono.

The chip's timers, which programs used to find the card, and its status
port aren't there to read. The chip is an OPL3 left in its OPL2 mode, as a
later Sound Blaster's was, not an OPL2 to the last bit.

## How it works

The chip is [Nuked OPL3](https://github.com/nukeykt/Nuked-OPL3)
(`third_party/nuked_opl3/`), which works out each of its samples as the
real one does. Writes are taken in order, one every few of the chip's
samples, however fast they come: a key let go and pressed again at once is
heard as that. So a program's own waits between writes aren't needed. The
chip's
samples, about 49,716 a second, are turned into the rate asked for. Its
output is doubled, as one voice alone is quiet.

## Sources and checks

- **Confidence:** published for the registers, in Yamaha's YM3812 data
  sheet and AdLib's programming manual.
- **Checked** by `common.unit.adlib`: silence, a voice's pitch and end, and
  a key pressed again at once, and that reading a little at a time gives the
  same samples.
- How it was held to a game's own writes is in
  [Commander Keen's sounds](../../engines/keen/formats/galaxy-audio.md#sources-and-checks).

## Used by

- [Commander Keen](../../engines/keen/README.md): the music and sounds of
  episodes 4 and 5.
