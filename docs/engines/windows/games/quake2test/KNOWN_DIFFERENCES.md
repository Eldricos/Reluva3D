# Quake II Test: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **Its writes.** The test writes its settings (`baseq2/config.cfg`)
  and its saves (`baseq2/save/`) into its own folder. Reluva keeps them
  in the game's saves folder, and leaves the game's folder as it was
  ([how it runs](../../README.md#how-it-runs)).
- **Its network.** On Windows it would have the PC's network. Here it
  has only the machine's own, so it reaches nothing outside; the test's
  multiplayer games are disabled in any case (its readme).

## Bugs fixed

None.

## Not yet as the original

- **Sound.** Its DirectSound goes through Reluva's DirectSound and
  mixer, but hasn't been heard: the runs checked had no sound output.
- **3dfx's MiniGL.** With `gl_driver 3dfxgl` the test loads its own
  `3dfxgl.dll`, which stops at its first Glide call: the windows engine
  gives its games no Voodoo, nor Reluva's
  [MiniGL](../../../../common/x86/opengl.md#3dfxs-minigl). `pvrgl.dll`
  hasn't been tried.
- **Its CD's music.** It finds no CD ("drive not ready") and plays
  none, as on a PC without its disc.

## Additions outside the game

None.
