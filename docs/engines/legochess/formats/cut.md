# LEGO Chess: the captures (`cut.*`, `SFX.Pal`)

> **Status:** decoded · **Code:** `src/engines/legochess/formats/scene.cpp` · **Checked on:** the English release, all 60 captures' files (December 2026) · **Confidence:** from the code

## Overview

What's shown as one piece takes another, on the Pirates and Western sets:
a scene in 3D for each pair, 30 a set, in a folder named after it,
`western/kingvqueen/`. It's made of models with their animations
([msh.md](msh.md), [ani.md](ani.md), [mod.md](mod.md)) and four files:

| File | What it is |
|---|---|
| `cut.obj` | the models' names, as text, one to a line (0x40fe30) |
| `cut.cam` | where the camera is |
| `cut.sfx` | when the sounds are heard |
| `SFX.Pal` | which sounds they are |

The scene's loader is at 0x40fa80. Two more, `cut.spb` (the models' list
again, as numbers) and `.prj` (how the makers' tools built the folder),
aren't read by the program, nor is the second `.cam` that
`western/bishopvpawn` has.

## Layout

### The camera

`cut.cam` is the number of frames, then 32 bytes for each (0x450780):

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | the lens, a float: how far in front of the eye a picture 640 pixels across is, in pixels |
| 4 | 4 | how far it's rolled; 65536 is a whole turn *(inferred)* |
| 8 | 12 | the eye |
| 20 | 12 | what it looks at |

### The sounds' times

`cut.sfx` is four bytes for each frame (0x411040): a sound's number, what
to do with it, its volume, and 0.

| What | It does |
|---|---|
| 0 | nothing |
| 1 | stop it |
| 2 | play it |
| 3 | play it over and over |
| 4 | change its volume |

### The sounds' names

`SFX.Pal` is 39 bytes for each sound: its number, and its name in 35,
without `.wav`. The number says which folder it's in (0x410d70): from 146
`sounds/Ambient`, from 105 `sounds/dw`, from 20 `sounds/hb`, and below
that `sounds` itself. Some are in `sounds` all the same.

## Behaviour

A capture lasts 33.333 milliseconds for each of its frames (0x410296), 30
a second. The frame shown is the one for the time gone by (0x40cab0), so a
slow computer leaves some out, but not their sounds (0x410990) nor the
faces' changes ([mod.md](mod.md#behaviour)).

So it goes in a recording of the original *(confirmed)*: 61 captures, of 35
of the 60 kinds, each lasting its frames at 30 a second and then 0.9 to 1.3
seconds for the change from the board and back.

## In Reluva

`CameraPath`, `SoundCues`, `SoundNames` and `parseObjectList()` read them.
The viewer's third page plays each capture through its camera, with its
sounds; C gives a camera of your own. The sky behind the scene is a plain
colour there.

## Sources and checks

- **Where the facts come from:** the program, at the addresses above, and
  the files.
- **How it was checked:** every file read to its end; some of each
  set's captures looked at in the viewer: the camera follows what
  happens; `legochess.unit.scenes`. None has been held against the game
  playing it.
- **One sound isn't there:** `YAHOO`, which two Western captures name.
