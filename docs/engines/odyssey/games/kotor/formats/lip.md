# Knights of the Old Republic: lip-sync (`.lip`)

> **Status:** partial · **Code:** `src/engines/odyssey/formats/lip.cpp` · **Checked on:** US 1.0, all 18,206 LIP files (946,460 keys), their voice lines and `visemes.2da` · **Confidence:** confirmed unless marked

## Overview

A LIP file moves a speaker's mouth through a voice line: a list of times,
each with one of 16 mouth shapes. Resource type 3004, named as the voice
line it goes with.

- 18,206 files, all in the [MOD archives](erf.md) in `lips/`: 15,610 in
  108 of the 117 `<module>_loc.mod` files, 2,596 in `localization.mod`.
  The other 14 archives are empty.
- 12,910 names. A name in more than one archive has the same bytes in
  each.
- The program has `LIPS:localization` and `LIPS:%s_loc` as text
  (0x73d870, 0x73d884) *(from the code)*. They're the archive every module
  shares and the one for the module loaded *(inferred)*.

No BioWare document describes the format; the layout was worked out from
the files.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 8 | `LIP V1.0`, as the program has it (0x7568f4) |
| 8 | 4 | Length of the line, 32-bit float, in seconds *(inferred)* |
| 12 | 4 | Keys, u32 |
| 16 | 5 × keys | The keys |

Every file is 16 + 5 × keys bytes.

### A key

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Time from the line's start, 32-bit float, in seconds *(inferred)* |
| 4 | 1 | Shape, 0 to 15: see [The shapes](#the-shapes) |

In every file the first key's time is 0 and the last's is the length, to
a ten-thousandth of a second. Times never fall from key to key, but 228
keys, in 227 files, have the time of the key before.

- **The length is in seconds.** Every LIP has a voice line of its name in
  `streamwaves/`. Worked out from the line's size at 48 kbit/s (every MP3
  frame in all 13,799 lines says 48 kbit/s), the line's
  length over the LIP's is 1.0 in 17,578 of the 18,182 LIPs longer than
  half a second, 1.1 in 567 and 1.2 in 37 *(inferred)*.
- **The longest** is `nstn57c01001009_`: 25.958 seconds, 182 keys, 926
  bytes.
- **The fewest keys:** 2 in 4 files, 3 to 9 in 293; 17,909 have 10 or
  more.

### The shapes

`visemes.2da`, only in `2da.bif`, names 16 visemes in rows labelled 1 to
16. Its `animname` column is empty in every row. Its `visemeid` column
numbers them 0 to 15, as a key's shape is numbered *(inferred)*.

| Shape | Viseme | Keys |
|---|---|---|
| 0 | Silence | 120,392 |
| 1 | Eat | 47,407 |
| 2 | If | 216,369 |
| 3 | Ox | 29,451 |
| 4 | Oat | 63,227 |
| 5 | Wet | 30,094 |
| 6 | Size | 73,524 |
| 7 | Church | 30,595 |
| 8 | Fave | 37,681 |
| 9 | Though | 33,569 |
| 10 | Told | 90,696 |
| 11 | Bump | 76,339 |
| 12 | New | 42,160 |
| 13 | Roar | 19,444 |
| 14 | Cage | 16,609 |
| 15 | Earth | 18,903 |

### The face's shapes

The program has a creature's models play an animation named `talk`,
handing it the LIP (0x696140, called on two of the creature's models)
*(from the code)*. 26 of the 2,832 models have one. It's half a second
long, rooted at `talkdummy`, and keys the face's nodes: `f_um_g`,
`f_lmc_g`, `f_rmc_g`, `f_jaw_g`, `f_Rlm_g`, `f_Llm_g` and
`f_tonguetip_g` in `S_Female03` and `S_Male02`. Each node's place has 16
keys a thirtieth of a second apart; its turn has 11 to 16 of those
times. The 16 times are the 16 shapes, shape n at n thirtieths of a
second *(inferred: as many as there are shapes, and time 0, silence,
close to the rest pose)*.

Of the heads, only six of the party's (`p_bastilah`, `p_candh`,
`p_carthbbh`, `p_juhanih`, `p_missionh`, `p_hk47`) have a `talk` of
their own. The others, such as `n_traskh`, have none in their
supermodels either, but have the same face's nodes. Their body's
supermodel has it: `S_Male02` for Trask *(inferred)*.

## In Reluva

- `LipSync` reads a LIP file: its length and keys. A bad signature, a
  file too short for its keys or a shape past 15 is refused. `at` gives
  the mouth at a time: the shapes of the keys either side and how far
  it is from one to the other, silence outside the keys. It goes from
  shape to shape in a straight line, and of two keys at one time takes
  the later *(guessed)*.
- As an entry's voice starts, its LIP of the same name is found, and
  the speaker's `talk`: its head's, else its body's. Each frame, the
  head is posed in `pause1`, then the nodes `talk` keys are set between
  the two shapes' frames, their turns by the nearer way round
  (`SceneModel::poseFace`). The mouth stops with the voice.
- `reluva-tool odyssey mainmenu` prints the keys and the model, as
  `voice: nm01aatras02000_, 5.62 seconds, 51 lip keys on S_Male02's
  talk`. All nine of Trask's voiced lines found theirs. Trask is out of
  the camera's sight as he speaks, so the mouth's moving wasn't seen.
- `odyssey.unit.conversations`' `lips` case reads a LIP built in the
  test, the mouth between its keys and silent outside them, and refuses
  three bad ones.

## Sources and checks

- **Where the facts come from:** the files and `visemes.2da`; the two
  strings, the version and the call that plays `talk` in `swkotor.exe` at
  the addresses given; every model's animations read with `odyssey
  model`.
- **How it was checked:** a throwaway reader over every LIP in the 123
  archives: the signature, the size against the key count, each key's
  time and shape, the first and last times against the length, the
  copies compared byte for byte. Another set each LIP's length against
  its voice line's size. The counts are theirs.

## Open questions

- How the program blends from one shape to the next, and whether the
  shapes are `talk`'s frames as taken here: `animname` is empty.
- Which of a creature's two models' `talk` the program takes, when both
  have one.
- Which of two keys at the same time the program shows.
- Why `visemes.2da` numbers its rows from 1 but its shapes from 0.
