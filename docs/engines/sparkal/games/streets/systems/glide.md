# Streets of SimCity: its 3dfx renderer on the Glide stand-in

> **Status:** partial · **Code:** `src/engines/sparkal/host/`, `src/emulation/x86/glide/`, `src/graphics/glide/` · **Checked against:** the English CD's `Streets.exe` run in Reluva's x86 emulator with a Voodoo Graphics board, its frames against the software renderer's, and its code where marked · **Confidence:** seen, not traced unless marked

## Overview

The plan's phase 7 ([PLAN.md](../PLAN.md#phases)): the game's own Glide 2
renderer, run on Reluva's Glide stand-in
([common/graphics/glide.md](../../../../../common/graphics/glide.md)) on a
Voodoo Graphics board, the 3dfx card of the game's year. The game finds
the board, opens Glide's screen when a drive starts and draws the city,
the cars and its dashboard there; its menus, the garage and the
settings panel stay in its software renderer, in DirectDraw, as the
readme says: "when you hit ESC from within the game to bring up the
menu, Streets will switch back to its software renderer to display the
menu". The launcher's Renderer setting chooses it (`renderer=3dfx`); the
software renderer is the default.

## How it works

### Finding the board

`Streets.exe` imports 37 of Glide 2's functions from `glide2x.dll`
*(confirmed)*. At start-up it asks `grSstQueryBoards`; with a board
there it calls `grGlideInit` and `grSstSelect`, and uses Glide for
its drives, as the readme says ("Streets auto-detects a 3Dfx enhanced
card and will switch to that mode"); `-o0` on its command line forces
the software renderer instead *(published, the readme; `-o0` not
tried)*.

### A drive

When the drive starts it opens Glide's screen, 640 by 480
(`grSstWinOpen`, once a drive). Each frame, counted over 167 frames of
an Arena drive:

- about 103 polygons (`grDrawPolygon`) and 8 lines (`grDrawLine`),
  textured, with one texture table (`grTexDownloadTable`) for the
  drive and the textures downloaded as they're needed
  (`grTexDownloadMipMap`, about 800 in the first ten seconds), wrapped,
  without mipmaps, nearly all bilinear and one set point-sampled a
  frame;
- table fog (`grFogMode` 2, `grFogTable` and `grFogColorValue` each
  frame, the table from `guFogGenerateExp2`, made three times);
- chroma-keying, switched on once a frame in one run and only twice in
  another (not followed);
- the dashboard and the car's roof as five linear frame buffer locks
  (below), and two `grLfbWriteRegion`s;
- `grBufferSwap`.

The frames look as the software renderer's do, with the sky, fog and
textures smoothed by the board.

### The dashboard

The dashboard and the roof's edge are pictures
written into the back buffer through 16-bit 1:5:5:5 locks with the
pixel pipeline (`grLfbLock` type 1, back buffer, mode 2, upper-left
origin, pixel pipeline on). Before them the game calls
`grDisableAllEffects`, sets the alpha test to GREATER than 0 and the
colour combine to the iterated colour, the frame buffer write's own,
and leaves the alpha combine on texture alpha
(`grAlphaCombine(SCALE_OTHER, ONE, CONSTANT, TEXTURE)`). Where the
picture is see-through its pixels are `0x03ff`: cyan with the alpha bit
0. So the alpha test must see the written pixel's own alpha, not the
alpha combine's, which is what the Glide guide says of frame buffer
writes through the pipeline; Reluva's stand-in at first gave the
combine's, and the dashboard's see-through parts were solid cyan
([common/graphics/glide.md](../../../../../common/graphics/glide.md#linear-frame-buffer-writes)).

The routine that does the locks (`0x51a900`, from the code) hands
`grLfbLock` a local that holds the blit's clipped height for its
`GrLfbInfo_t`, so the structure's size is the picture's height. Glide's
manual says an unrecognized size fails the lock; Reluva's stand-in
refused sizes under 20, which left out the 17-row roof each frame (one
lock in five unanswered, and no unlock for it, since the game skips the
unlock when a lock fails). Every dashboard piece's lock has its height
for a size, so the boards the game was sold for can't have checked it
*(inferred)*; the stand-in no longer does.

### Esc, and back

Esc in a drive closes Glide's screen (`grSstWinClose`) and the settings
panel is drawn in software, through DirectDraw; Continue opens Glide's
screen again (`grSstWinOpen`). On a Voodoo Graphics the monitor shows
the board's output while its screen is open, passed through its cable
from the Windows card, and the Windows card's otherwise, so Reluva shows
the Glide frames while the stand-in's screen is open and DirectDraw's
otherwise. During a drive the program keeps presenting DirectDraw
frames, a few a second, black.

### Ctrl-F9

The readme gives Glide's hot key Ctrl-F9 as a way out of a 3dfx mode
that seems frozen. That was 3dfx's driver's, not the game's; Reluva's
stand-in has none ([KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md)).

## In Reluva

- **`sparkal::GameProcess`** (`host/game_process.h`, `.cpp`): with
  `glide`, a `glide::Glide2Dll` on a Voodoo Graphics board
  (`glide::voodoo1Board()`) provides `glide2x.dll`, its `gu3dfLoad`
  files read through the program's own paths; without it, a stand-in
  `grSstQueryBoards` finds no board, so the software renderer is used.
- **`sparkal::Player`** (`host/player.h`, `.cpp`): with `glide`, each
  `grBufferSwap` presents the front buffer as the frame shown, at no
  more than 60 a second as DirectDraw's flips are; DirectDraw's frames
  are left out while Glide's screen is open.
- **The launcher's Renderer setting** (`renderer`: `software` or
  `3dfx`), read by `SparkalEngine::run()`.
- **The launcher's 3dfx drawn setting** (`glide`: `gpu`, the default,
  or `software`): with the 3dfx renderer, `Player` has
  `GameProcess::drawGlideOnGpu` hand the stand-in's pipeline its GPU
  backend (`glide::makeGpuRenderer`), made on the game's thread before
  the program starts, so Glide's calls draw there as before. With no
  GPU that can, it says why in the game's output and draws on the
  processor, as with `glide=software`.
- **`reluva-tool sparkal host -glide`**: the same board; `-shots`
  writes each `-every` Glide frame as `glide_NNNNN.png` too, and the run
  ends by counting each Glide function called and the modes asked for.
  `-glidegpu` draws on the GPU; `-glidegpucompare out.csv` draws on
  both and writes a row per buffer swap (`swap,mean,differing,over24,max`:
  the mean difference of a channel out of 255, the pixels differing, those
  by more than 24, the largest), as NFS's tool does. The run says what
  drew, and with a comparison ends with its mean. `-glidetimes` ends
  with where a frame's time went, from the first buffer swap to the
  last: in each Glide function, in the renderer within them, outside
  Glide, and on a GPU what its read-backs waited for
  ([common/graphics/glide.md](../../../../../common/graphics/glide.md#timing-a-frame)).
  `-glidebatches file` draws on the GPU and records its work, for
  `reluva-tool sparkal glidebench -replay file`; the file holds the
  game's textures and stays on the machine that made it.
- **The speed:** about 15 Glide frames a second on the processor, on
  the machine it was first tried on, against 30 to 60 in software. The
  stand-in draws on the game's thread, so the program waits while a
  frame is drawn.
  - **On a GPU,** a GeForce RTX 2080 through Vulkan on Windows, the
    70-second drive drew 242 Glide frames, against 229 on the processor
    on the same machine: hardly faster, until a lock's pixels were sent
    a tile at a time; then 303 with the timers on, against 227 before
    *(confirmed)*.
  - **Timed with `-glidetimes`,** the same drive, on that machine and
    on this one (Linux, where lavapipe is Mesa's Vulkan on the
    processor and says nothing of a card's speed):

    | A frame's | Processor, Windows | RTX 2080 | RTX 2080, by tile | Processor, Linux | lavapipe |
    |---|---|---|---|---|---|
    | Time | 96.0 ms | 91.6 ms | 68.7 ms | 78.0 ms | 126.5 ms |
    | Outside Glide (the program) | 40.0 ms | 38.7 ms | 35.7 ms | 28.8 ms | 36.6 ms |
    | `grDrawPolygon`, 1,150 to 1,450 | 41.2 ms | 2.4 ms | 2.5 ms | 36.7 ms | 1.3 ms |
    | `grLfbLock`, 3.6 to 4.7 | 0.6 ms | 10.8 ms | 9.9 ms | 0.7 ms | 49.7 ms |
    | `grLfbUnlock` | 12.4 ms | 34.0 ms | 15.1 ms | 9.6 ms | 31.7 ms |
    | `grLfbWriteRegion`, about 2 | 0.9 ms | 2.2 ms | 2.0 ms | 1.2 ms | 2.6 ms |
    | `grBufferSwap` | 0.6 ms | 2.0 ms | 1.8 ms | 0.6 ms | 3.7 ms |
    | The renderer drawing | 42.8 ms | 25.6 ms | 5.9 ms | 39.2 ms | 27.3 ms |
    | The renderer's syncs | 0.1 ms | 11.5 ms | 10.3 ms | 0.2 ms | 50.6 ms |

    "By tile" is after a lock's pixels were sent a tile at a time; the
    other columns are before.

    On the processor the polygons are most of Glide's time. On the
    RTX 2080 they take 2.4 ms, but the unlocks take 34: the renderer's
    drawing there is the locks' pixels, about 22,000 a lock reaching the
    renderer through the pixel pipeline, each a primitive of its own
    (52 words) to the GPU backend *(from the code)*. They're now sent a
    tile at a time
    ([common/graphics/glide.md](../../../../../common/graphics/glide.md#the-gpu-backend)):
    on lavapipe the unlocks went from 31.7 ms a frame to 11.5, and the
    renderer's drawing from 27.3 to 6.5; the locks took the drawing's
    place, as lavapipe draws on the processor at each sync. On the
    RTX 2080 the unlocks went from 34.0 ms to 15.1, the drawing from
    25.6 to 5.9, and a frame from 91.6 to 68.7: about 14.6 frames a
    second, against 10.4 on the processor. Of an unlock's time what's
    left is the processor's. Timed on lavapipe, a lock's 44,000 changed
    pixels took 0.44 ms to find in the copy, 0.83 to set up in the
    pipeline, and 1.0 for the GPU backend to pack. With the values the
    pixels share loaded once, and the see-through half dropped before
    it's set up, the set-up took 0.43 ms and the packing 0.66, and the
    unlocks went from 11.1 ms a frame to 7.4 *(confirmed)*. On the
    RTX 2080 they went from 15.1 ms to 10.1, but the locks from 9.9 to
    15.3, and a frame only from 68.7 ms to 65.7, about 15.2 frames a
    second *(confirmed)*: the time in Glide was the same. A lock is its
    sync, what the GPU drew waited for and read back, and it seems the
    processor now reaches the lock before the GPU is done *(inferred)*.
    `-glidetimes` split a read-back's wait from its copy: on the
    RTX 2080, 6.1 read-backs a frame waited 17.5 ms for the GPU's work,
    their copies took 3.9 and a wait for nothing 0.17, so it's the work
    *(confirmed)*. On lavapipe a batch, 7 a frame, held 293 primitives
    over 224 tiles, 5.5 a tile and 25 in the busiest, and 11 uploads
    sent 2.8 MB a frame: too little for 2.5 ms of a card's time each,
    so the busy tiles aren't the cause there *(inferred)*. On the
    RTX 2080 the same: 291 primitives a batch, 5.7 a tile, 22.5 in the
    busiest *(confirmed)*. `reluva-tool sparkal glidebench` times such
    batches alone
    ([common/graphics/glide.md](../../../../../common/graphics/glide.md#timing-a-frame));
    on lavapipe 300 small triangles took 7.6 to 11.2 ms, more than the
    whole screen drawn as a drive draws it, 8.3, and one pixel 0.1. On
    the RTX 2080, 300 triangles as a drive draws them took 0.37 ms of
    the GPU's work, flat ones 0.32, the screen 0.21, a lock's pixels
    0.17 and one pixel 0.04, the same with 10 ms gaps between as back
    to back *(confirmed)*: neither the shader, nor the card's clocks,
    nor sending work explains 2.4 ms a batch in a drive. What a drive's
    batches have that these hadn't is a size that changes each time,
    and so do its uploads, each made a transfer buffer of its own size
    *(inferred)*; the benchmark has a case for that. On the card it
    took 0.35 ms, as fast as the rest, with an upload made each time
    and with one kept *(confirmed)*: not the cause. The uploads share
    one transfer buffer all the same, which took the whole of a call
    with nothing sent from 0.20 ms to 0.08. A drive's own work, recorded
    with `-glidebatches` and played back with `glidebench -replay`,
    reads back the same data each time; on lavapipe its read-backs
    waited 5.5 to 6.9 ms each, as in the drive, half of them under
    1.4 ms and a tenth over 24. Outside Glide, the program on the emulated processor takes
    about 39 ms a frame, which alone would keep a drive under 26 frames
    a second.
  - **The renderer is synced** 4,700 to 5,800 times a frame, most with
    nothing new to read: a pixel written straight into a buffer syncs
    first (`Pipeline::lfbWrite`), and `grLfbWriteRegion` writes so
    *(from the code)*. Together they take 0.1 ms on the processor.
  - **Where a frame's time goes,** timed in a 70-second run on a later
    machine: the polygons about 40 ms; the dashboard's five locks, at
    first about 30 ms, now about 10
    ([common/graphics/glide.md](../../../../../common/graphics/glide.md#the-x86-bindings));
    the program's own work the rest.
  - **The same run** drew 199 Glide frames before the locks were made
    shorter, and 244 after.

## Sources and checks

- **Where the facts come from:** the readme's "3Dfx support" and
  command line sections; runs with `reluva-tool sparkal host -glide`, an
  Arena drive chosen through Player's Choice, its Glide calls counted
  and its frames written; the disassembly of `Streets.exe` at `0x51a900`
  for the lock's structure; the Glide 2.4 Reference Manual and
  Programming Guide, and the SST-1 specification, for what the board
  does ([common/graphics/glide.md](../../../../../common/graphics/glide.md#sources-and-checks)).
- **How it was checked:** the Glide frames of a drive looked at against
  the software renderer's of the same drive: the dashboard see-through
  where it should be, the roof drawn, the city fogged; locks and unlocks
  counted equal (835 each over 167 frames). Esc and Continue in a drive:
  one `grSstWinClose`, a second `grSstWinOpen`.
  `common.unit.glide_more` checks the frame buffer writes' alpha and the
  lock's size; `sparkal.unit.host` the board found and Glide's screen
  opened and closed, what draws said, and no GPU backend without a
  board.
- **The GPU backend, checked on lavapipe:** the drive above with
  `-glidegpucompare`, 149 frames each drawn on both: a mean difference
  of 0.0004 of 255 a channel, 43 to 61 pixels of a frame differing, by
  at most 9; its frames looked at *(confirmed)*. On the RTX 2080, 166
  frames: a mean of 0.0003, 43 to 47 pixels differing, by at most 9,
  but one frame of 259 *(confirmed)*.

## Open questions

- What the two `grLfbWriteRegion`s a frame draw.
- Whether the graphics settings the readme says 3dfx mode leaves out
  (High/Low resolution, the ground and object textures) are greyed in
  the panel.
- A career's drive, the rear-view mirror and the other views, in Glide.
- How much faster the unlocks are on the RTX 2080 with less of the
  processor's work a pixel. Reading back only the rows drawn made the locks slower
  on an RTX 2080, not faster
  ([common/graphics/glide.md](../../../../../common/graphics/glide.md#the-gpu-backend)).
