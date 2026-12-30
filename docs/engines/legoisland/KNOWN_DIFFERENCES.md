# LEGO Island: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

<!-- Each item: what the original does, what Reluva does, and why, with a
link to the page that has the details. Say whether a setting gives back
the original's way. -->

## By choice

<!-- Deliberate: conveniences, and what the original can't do on today's
systems (a CD check, a mode the hardware no longer has). -->
- **Turning:** the original turns the player a set amount each frame,
  so on today's machines, drawing many more frames a second, far too
  fast (known among its players). Reluva turns it by time, as fast as
  at 20 frames a second, however many it draws; the *Turning* setting
  gives back the original's way, with the *Frame Rate* setting at 20 to
  match ([systems/running.md](systems/running.md#in-reluva)).

## Bugs fixed

<!-- The original's own bugs that Reluva doesn't reproduce. -->
None yet.

## Not yet as the original

<!-- Known gaps: behaviour not done yet, or done differently for now. -->
- **The setup dialog's** (`CONFIG.EXE`) video memory and palette
  choices aren't offered: they're the stand-ins' to decide, and written
  as the setup's defaults. Its others are the engine's settings, each as
  the setup's default unless set, but for the 3D device: the hardware
  one, its textures smoothed, where the setup chose RGB Emulation on a
  player's machine. Its joystick is the first one connected.
- **No 256 colours:** the setup's 8-bit display (`Display Bit Depth` 8,
  for 1997's slower graphics cards) isn't offered. The DirectDraw
  stand-in lists no 8-bit modes, so the game plays in 16-bit colour
  whatever the registry says. Offering it would need 3D drawn into an
  8-bit surface: each shade matched to the palette, Retained Mode's
  shades (`SetShades`) and 8-bit textures, on the processor only, as the
  GPU draws 16- and 32-bit targets.
- **3D drawn on the GPU** (the *3D Drawn By* setting, the GPU unless
  set; the processor where there's none): the same pictures as drawn by
  the processor but for a little rounding, about 1 pixel in 130 a colour
  step off on the island.
- **Supersampling** (the Graphics page's *Supersampling*, off unless set):
  the 3D drawn on the GPU with 2x2, 3x3 or 4x4 samples a pixel, each pixel
  their mean, so edges are smoothed; the game still draws and reads its
  640x480 ([directx.md](../../common/x86/directx.md#drawing-on-the-gpu)).
  The window shows the samples themselves, a picture twice to four times
  as fine, where SDL's GPU renderer is there, and the game's gamma ramp,
  if it sets one, is applied as the picture is drawn into the window; on
  another renderer it shows the game's 640x480. Its 2D and what its
  program draws on the processor stay whole pixels. On the processor it
  does nothing.
- **Each frame is shown a frame late,** when the program gives the next,
  so its drawing goes on while the program works that one out: the
  island's frames are 40 to 54% quicker for it, for a frame's delay
  (17 ms at 60 frames a second) between the player's input and what's
  shown.

### Not supported

What the launcher offers other games, or the original had, that LEGO
Island doesn't have in Reluva, and why:

- **Releases but English 1.0:** 1.1 and the other languages are found by
  their files' names, as an unknown release, and started, but not
  promised to work: Reluva knows 1.0 alone by its files, and has run only
  its code ([systems/game-files.md](systems/game-files.md#telling-releases-apart)).
  Verify Game Files checks theirs by name and by reading them, not by
  size or hash.
- **Remapping controls:** no Game Controls. The game reads the arrow
  keys, the mouse and the joystick as they are, and its setup has no
  controls to set.
- **Continue Game:** the game keeps its saved games and picks a player
  from its own register book.
- **Pause/Break:** not offered until pausing by hand has been checked
  with the game; losing the window's focus pauses it.
- **The shared frame cap:** the engine's *Frame Rate* setting does it,
  as with turning by frame the frame rate is how fast the player turns.
- **Mindscape's Windows 95 guide** (`W95TECHS.HLP`, on the CD) isn't
  copied or offered: it's the publisher's troubleshooting for Windows 95,
  not the game's. The readme (`README.HLP`) is a Windows Help file,
  which today's Windows opens only with Microsoft's WinHlp32 added.
- **256 colours**, above.

## Additions outside the game

<!-- What Reluva adds around the game: viewers, tools, settings. -->
- **Importing** from the CD into one folder, so the game runs without
  it ([systems/game-files.md](systems/game-files.md#importing-it)).
- **The data viewer** and `reluva-tool legoisland` commands, for the SI
  files ([formats/si.md](formats/si.md#in-reluva)), the world
  database ([formats/wdb.md](formats/wdb.md#in-reluva)) and the worlds'
  animation lists ([formats/dta.md](formats/dta.md#in-reluva)).
