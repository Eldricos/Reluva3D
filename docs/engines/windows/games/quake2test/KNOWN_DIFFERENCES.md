# Quake II Test: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **Its MiniGL.** Its own `3dfxgl.dll` is left unrun: Reluva's
  [MiniGL](../../../../common/x86/opengl.md#3dfxs-minigl) answers in its
  place, as 3dfx's does, but draws by Direct3D's pixel code at 8 bits a
  channel before the board's 16, not through Glide, so its blending and
  textures are close to a Voodoo's, not the same. With *MiniGL Drawing*
  set to *Voodoo Pipeline*, the board's own pipeline draws them; how
  3dfx's turns OpenGL's state into Glide's isn't traced, so that's the
  plain mapping of one to the other, not its own
  ([drawn by the Voodoo's pipeline](../../../../common/x86/opengl.md#drawn-by-the-voodoos-pipeline)).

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
- **`pvrgl.dll`**, PowerVR's OpenGL driver, hasn't been tried.
- **Its CD's music.** It finds no CD ("drive not ready") and plays
  none, as on a PC without its disc.

## Additions outside the game

None.
