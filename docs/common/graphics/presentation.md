# Presenting a game's picture

## What it is

A game draws its picture at its own size; the window is another. One
calculation, `layoutPicture` (`src/common/picture_layout.h`), says which
part of the picture is shown and where in the window, from the player's
display settings. The SDL backend's presenter
(`src/backends/platform/sdl3/sdl_presenter.h`) draws every game picture by
it: 2D frames, 3D frames and their overlays, the paused frame and the
cursor Reluva draws itself. It maps the mouse back into the picture's
pixels too. With no game running (the launcher), it changes nothing.

## What Reluva supports

| Setting | What it does |
|---|---|
| `fit` | `letterbox`: as large as fits, borders around; `stretch`: the whole window, the shape not kept; `fill`: the whole window, the shape kept, the edges cut off |
| `integer_scaling` | `1`: whole multiples across and down, the nearest to the picture's shape; `vertical`: whole multiples down, and across whatever keeps the shape. Either wins over `fit`; a window smaller than the picture falls back to it |
| `aspect` | `square` (the default): square pixels; `auto`: the shape the game says (`System::setDisplayAspect`), else 4:3 for the modes a 4:3 monitor filled, else square; `4:3`: any picture at 4:3 |
| `overscan` | 0 to 10: that percent of the picture cut off each edge, to whole pixels, before the rest is fitted |
| `zoom` | 100 to 400: the picture laid out in a window that much larger, about the real one's centre, the rest cut off |
| `window_scale` | a multiple of the picture at its shape: each pixel's shorter side that many of the window's, so 320x200 at 4:3 twice is 640x480 |

The modes `auto` shows at 4:3 are 160x200, 320x200, 640x200 (CGA and the
PCjr), 640x350 (EGA), 720x348 (Hercules), 720x350 (MDA), 320x400, 640x400,
360x400 and 720x400 (VGA's 400 lines, and its text), and 360x240, 320x480
and 360x480 (unchained VGA modes). 320x240, 640x480 and the larger modes
were square on a 4:3 screen already.

Every layout lands on whole window pixels: its position and its size are
rounded, so whole multiples stay sharp. The mouse's position is mapped
back without being brought inside the picture; its movement is divided
by the scale across and down. The cursor, as the system's pointer or drawn
by Reluva, is scaled across and down alike, by the picture's scale each
way.

No engine calls `setDisplayAspect` yet: the defaults keep every game as
it was, square pixels and the window's whole multiple of the picture's
size.

A 3D frame and its overlay are made one picture first, at the frame's
size: the overlay brought to it by the nearest pixel and blended over it
(`SdlGpuRenderer::compose`). That picture is what's scaled into the
window, so its edges are smoothed or kept sharp with the frame's, as a
game's own 2D drawn into its frame would be. Where the picture can't be
made (no render target), the two are shown one over the other.

**Not supported:** a picture that changes its shape between frames isn't
followed until the engine calls `initGraphics` or `init3D` again.

### The GPU post stage

| Setting | What it does |
|---|---|
| `shader_scaling` | `1`: *Pixels* done by the stage: Sharp by each window pixel's area, Smoothed as light |
| `scanlines` | 0 to 100: how dark the gaps between the picture's lines are, in percent |
| `brightness` | 50 to 200: percent of the picture's light |
| `contrast` | 50 to 200: percent, about middle grey |
| `colour_vision` | `off`; `protanopia`, `deuteranopia`, `tritanopia`: corrected for that colour blindness; `show-` and one: shown as it sees |

With any of them set from its default, and on SDL's GPU renderer, the
picture is drawn into the window through a fragment shader of Reluva's
(`src/backends/platform/sdl3/shaders/post.frag`, `SdlPost`) in place of
SDL's own. The presenter is the only place that draws the picture, so 2D
pictures, 3D frames with their overlays, and the paused frame all go
through it. The stage takes each value as sRGB's curve encodes it, works
on the light, and encodes it again:

- **Sharp** is the share of each picture pixel a window pixel covers. A
  window pixel holding an edge between two picture pixels is blended in
  proportion. The linear sampler gives the blend, read at the place that
  makes it so. It's the same as SDL's own sharp mode at a whole scale,
  and very close to it at any other. Shrinking, it's plain linear.
- **Smoothed**, with `shader_scaling`, blends the four nearest pixels as
  light. An edge between bright and dark doesn't darken in the middle as
  it does when the values are blended. Without it, the sampler blends the
  values, as SDL does.
- **Nearest** is the sampler's.
- **Scanlines** draw each picture line as a beam, brightest at its middle,
  a bell curve across it. The curve is wider where the line is brighter,
  from 0.16 of a line to 0.34 *(guessed)*, as a tube's spot grew with its
  current. It's made brighter at its middle so a line's light stays about
  what it was, up to twice. Each line is its middle's colour all the way
  down. They show only where a line is two or more window pixels high,
  fading in from one to two, as fewer can't draw a beam.
- **Contrast** raises the light to a power, about middle grey (0.214 of
  the light, 0.5 as a value), so black stays black and middle grey stays
  as it is. **Brightness** multiplies the light, as turning a set's knob
  up gave more of it. The numbers are Reluva's choice *(guessed)*.
- **Colour Vision** puts the light through a 3x3 matrix after them
  ([below](#colour-vision-and-the-processors-adjustments)).

The stage runs only on SDL's GPU renderer (Vulkan, or Metal on macOS).
With the software or another renderer, and where the shader can't be made,
brightness, contrast and colour vision are done by the processor on 2D
frames ([below](#colour-vision-and-the-processors-adjustments)), and the
others do nothing. The game's own gamma ramp, which a 3D game sets, is part of its frame
(`SdlGpuRenderer`'s brightness pass), not of this stage, except for 2D
frames given with `System::setGammaRamp` (below). Screenshots of
the window hold the stage's picture; those of the game's picture don't.

### Frames finer than the picture

`System::initGraphicsScaled(width, height, logicalWidth, logicalHeight)`
is `init3DScaled`'s for 2D frames: `updateScreen` takes RGBA32 frames of
width x height for a picture of the logical size, shown as that picture
(the window's multiples, its shape and the mouse in its pixels), the
frame cut from in proportion. A hosted Direct3D game supersampled on the
GPU shows its samples through it
([directx.md](../x86/directx.md#drawing-on-the-gpu)). On SDL's GPU
renderer and the others alike; where a backend has none, it fails, and
the game's frames are shown at its own size.

`System::setGammaRamp` gives the 2D frames a ramp of 256 values a channel
(DirectDraw's, 0 to 65535), which the post stage applies to the
picture's values before anything else it does, as a card's DAC put it
between them and the screen. Between two entries it's in proportion. It
takes the stage, so where there's none (another renderer) the call says
so, and the game applies the ramp to its frames itself, as before. Where
the sampler blends two pixels (Smoothed, or Sharp at an edge), the ramp is
of their blend, which differs from the blend of their ramps only where the
ramp bends. Screenshots of the game's picture are before it.

### The palette on the GPU

An 8-bit game gives Reluva its frame's indices and, apart, its palette.
By default the processor looks each pixel's colour up and uploads the
32-bit picture. With `palette_on_gpu` (*Palette On the GPU*), on SDL's
GPU renderer, `SdlIndexedPicture` uploads the indices as they are, an
8-bit texture with an SDL palette, a quarter of the bytes, and draws it
once, a texel a pixel, into the RGBA picture, a render target; SDL's
renderer looks the colours up in its shader. Everything after reads that
picture as it did the uploaded one, so the picture is the same.

- A palette change is seen at the game's next frame, as with the
  processor's lookup; until a palette is set, every index is black.
- 8-bit textures are sampled nearest by SDL's GPU renderer whatever the
  texture's mode *(from the code)*, so at a texel a pixel the colours
  are exact; Pixels then filters the RGBA picture as it does any.
- Elsewhere (no GPU renderer, a frame that isn't 8-bit, or a texture SDL
  won't make) the processor does it, and the log says so. The setting
  is read when the game sets its mode, so a change takes effect at the
  next one.
- If the device loses render targets' contents, the picture is wrong
  until the game's next frame redraws it *(inferred)*.

### Black frame insertion

Experimental. A tube's phosphors glowed for a moment and went dark
before the next frame; a modern panel holds each picture the whole
refresh, which smears motion as the eye follows it. On a display of 120
Hz or more, with vertical sync, `black_frames` (*Black Frame Insertion*,
under Advanced) follows each new picture with black refreshes: motion
sharper, the picture darker by as much.

- **How many:** `black_frames::count` (`common/black_frames.h`): a
  picture and its black ones take the whole number of refreshes nearest
  the display's rate over 60 a second, or over the game's *Maximum FPS*
  when it has one; halves round to the faster. So one black after each
  picture at 120 and 144 Hz (72 pictures a second there), two at 165 and
  180, three at 240. Below 119 Hz, or where a picture every refresh is
  nearest, none. It's Reluva's choice *(guessed)*.
- **Pacing:** each black frame is a present, which with vertical sync
  waits for its refresh, so they pace the game; the frame limiter
  stands aside while they're shown. The rate is read from the window's
  display at each picture, so it follows the window to another one, and
  the log says when the count changes.
- **Which pictures:** new ones alone, 2D and 3D; a picture shown again
  (a redraw, the paused screen) has none, nor is there any while
  paused. The cursor, toast and screenshot are the picture's.
- **Not verified:** on a real display of 120 Hz or more. Whether each
  present waits its own refresh is the platform's vertical sync
  *(inferred)*; under a compositor that doesn't, the black frames and
  pictures may not alternate. Xvfb, where the checks run, reports no
  refresh rate, so none are shown there.

### The frame cap and vertical sync

*Maximum FPS* (`fps_limit`), for engines whose games may be paced
(`GameplayCapabilities::minimumSafeFps` and `maximumSafeFps`), caps how
often the picture is presented:

- **Rates** are whole numbers or decimals of up to three places, kept
  exactly as a fraction (`FrameRate`): 59.94 is NTSC television's rate,
  70.086 a VGA's in its 400-line modes (25.175 MHz over 800 dots by 449
  lines; 70.0863 to four places) *(published)*. A rate the engine's range
  doesn't reach is none, not the lowest whole one: 29.97 under a range
  from 30 would slow the game.
- **As the Display** (`display`) is the display's refresh as SDL gives
  it, as a fraction where the driver gives one (60000/1001 for 59.94), kept to
  the engine's range: above it, its highest; below its lowest, no cap.
- **The grid:** frames keep to a grid at the rate (`FramePacer`), so a
  wait that ends a little late doesn't slow the average: a thousand
  frames each woken 0.2 ms late take a thousand sixtieths of a second
  exactly. A frame later than a quarter of one starts the grid again
  from it, so the frames after it aren't hurried.
- **Adaptive vertical sync** (`vsync=adaptive`, *Vertical Sync*:
  *Adaptive*) asks SDL for `SDL_RENDERER_VSYNC_ADAPTIVE`: a frame that's
  late is shown at once, torn, instead of waiting a whole refresh more.
  SDL's GPU renderer (Vulkan, Metal) doesn't take it *(from the code:
  its `GPU_SetVSync` chooses among vsync, immediate and mailbox)*; there
  vertical sync is on, as the log says once. Anything that reads the key
  as a flag sees it on. Black frame insertion needs vertical sync *On*.

A game at 70 Hz on a 60 Hz display still shows some frames for two
refreshes; the cap doesn't change that, only a display at 70 Hz or one
with variable refresh does.

### The basic tier

| Setting | What it does |
|---|---|
| `pixels=prescaled` | the picture by the nearest pixel to the largest whole multiple that fits, across and down, then smoothed the rest of the way |
| `scanlines` | where there's no post stage: each line's lower half darkened by that percent |
| `mask` | 0 to 100: the mask's phosphors ([the CRT model](#the-crt-model)), each letting its own colour through and the others by 100 less that percent |
| `vignette` | 0 to 100: the picture darkened from 0.6 of the way to its edge, by the square of how far past, to that percent less light in the corners |

These need only render targets and blending, so any SDL renderer draws
them (`SdlBasicLook`): the software one, OpenGL, and the GPU one. They're
modulated over the picture where it lands, after the post stage where
there is one.

- **Prescaled** is the usual "sharp bilinear" for a renderer whose Sharp is
  only Nearest: SDL's software renderer takes its sharp mode as nearest.
  The blur is at most one window pixel at each edge. Where the post stage
  runs, it does Prescaled as Sharp, by area, which is the same thing
  without the extra picture.
- **Scanlines** here have no beam: a line's lower half is darker, by
  nearest sampling of a two-row pattern, so at an odd number of window
  pixels a line the halves are a pixel apart. They show from two window
  pixels a line. The post stage, where there is one, draws its own
  instead.
- **The mask** is drawn at the window's pixels, not the picture's, as a
  tube's grille was finer than its picture. It takes away light: at 100,
  two thirds of a white picture's.
- The vignette's numbers, and the mask's stripes being one window pixel
  each, are Reluva's choice *(guessed)*.

### Colour vision and the processor's adjustments

*Colour Vision* (`colour_vision`, `DisplayOptions::colourVision`,
`common/picture_adjust.h`) is a matrix on the picture's light:

- **Shown as** (`show-protanopia`, `show-deuteranopia`,
  `show-tritanopia`) is Machado, Oliveira and Fernandes' simulation of
  each dichromacy, their matrices at severity 1.0, to see what a player
  with it sees *(published)*. Their rows each sum to one, so greys stay
  grey.
- **Corrected for** (`protanopia`, `deuteranopia`, `tritanopia`) adds
  back what that simulation loses, moved into colours the vision still
  tells apart (daltonization): red's and green's loss into green and
  blue, blue's into red and green, at 0.7 of it *(guessed)*. Greys stay
  grey; colours it confuses are further apart, as it sees them.
- It's applied on light, after brightness and contrast, as the
  simulation's matrices are for linear RGB *(inferred)*; what goes below
  black is black.

Where there's no post stage (SDL's software or another renderer without a
GPU device, or the shader couldn't be made), the processor does
brightness, contrast and colour vision (`PictureAdjustment`, the same
arithmetic): on an 8-bit frame's palette, 256 colours once each time it
changes, and on a 32-bit frame's pixels as each is uploaded. 3D frames,
which need the GPU renderer, always have the stage. Where the stage
runs, the processor does nothing, so nothing is applied twice.

### The CRT model

| Setting | What it does |
|---|---|
| `crt_preset` | `pc` (a PC monitor), `tv`, `arcade`, `lcd`: values for the settings below, and `mask`, `scanlines` and `vignette`; any of them set wins |
| `mask_type` | `grille` (the default): an aperture grille's stripes; `slot`: a slot mask's; `shadow`: a shadow mask's dots |
| `convergence` | 0 to 100: red that percent of a picture pixel right of green, and blue left |
| `double_scan` | `1`: each picture line as two of the tube's; `auto`: for pictures of 240 lines or fewer; `0` (the default) |
| `curvature` | 0 to 100: the picture bent as a tube's glass, the corners pushed outside it; the post stage's |
| `corners` | 0 to 100: the picture's corners rounded, to a fifth of its height across at 100; the post stage's |
| `bloom` | 0 to 100: the bright parts' glow; the post stage's |
| `halation` | 0 to 100: a wide, warm glow of all the picture's light; the post stage's |
| `composite` | 0 to 100: colour blurred across as a composite signal's, brightness kept; the post stage's |
| `persistence` | 0 to 100: each frame's light fading over the next, up to 0.9 of it kept a frame; the post stage's |
| `interlace` | `1`: a field of lines each frame, the others last frame's; the post stage's |
| `renderer_look` | `voodoo`: the picture in a 3dfx Voodoo's 16 bits, dither and video filter, unless the frame has its card's look already; `off` (the default); the post stage's |

The rules both tiers share are in `src/common/crt.h`, and the post
stage's shader has them again:

- **The masks** are by the window's pixels, each lit pixel a phosphor:
  - the grille is red, green and blue stripes;
  - the slot mask is the same stripes, with a dark row every four, every
    other triad two rows down from its neighbours;
  - the shadow mask is each row's triads a phosphor on from the last, so
    each colour's dots lie in a diagonal.

  A tube's dots weren't the window's pixels, so these are models to the
  pixel, not copies *(guessed)*. The other phosphors, and the slot mask's
  gaps, let through 1 less the mask's strength. The mask and the vignette
  multiply the values, not the light, in both tiers, so the two look the
  same.
- **Convergence** draws red sampled that far left and blue that far right,
  so each lands the other way. A 3D frame at a render scale moves by the
  picture's pixels, not the texture's. It needs the post stage.
- **Double scan** draws two of the tube's lines a picture line, as VGA's
  200-line modes were shown at 400 on its monitor (IBM's VGA documentation
  *(published)*). The scanlines follow the tube's lines in both tiers, and
  each picture line is still one colour.
- **Curvature** takes each window pixel's place in the picture's, from
  -1 to 1 across and down, and pushes each axis out by the square of the
  other: `x' = x (1 + k y²)`, `y' = y (1 + k x²)`, with k a quarter at
  100. The middle and the middles of the edges stay where they were;
  the corners fall outside the tube, and are black. It's a model to the
  eye, not a tube's optics *(guessed)*. The corners are rounded by their
  distance from a rounded rectangle, a pixel's edge blended.
- **The mouse** goes through the same warp: a point where the player
  sees it is moved to where the tube shows the picture, so a click lands
  on what's under the pointer. A cursor the system draws for the game
  goes the other way, by the warp's inverse (found by repeating
  `x = x' / (1 + k y²)`, `y = y' / (1 + k x²)`, which closes in on it six
  times each step at the strongest), and is drawn flat there.
- **Glow.** Where `bloom` or `halation` is set, the post stage first
  blurs the picture into a texture of its own, half its pixels each way
  (a 3D frame's render scale taken out), in two passes of `blur.frag`.
  Each pass is thirteen taps with a Gaussian's weights, a sigma of three
  taps. Across, the taps are two picture pixels apart, and the sampler
  blends each pair; down, they're a glow texel apart. So the glow
  reaches about a dozen of the picture's pixels, with a sigma of about
  six. The first pass makes the values light, so the glow keeps light,
  in 8 bits, which a faint glow over the picture doesn't show. The post
  shader then adds it to the picture's light after the scanlines, as a
  tube's glass spreads the light its phosphors give:
  - bloom adds the glow times its own brightness, twice, so bright parts
    glow and dim ones hardly;
  - halation adds half the glow, warmer (red 1, green 0.7, blue 0.55).

  Neither is measured from a tube: both are to the eye *(guessed)*. The
  glow is read through the curvature's warp, so it bends with the
  picture. SDL's GPU renderer binds a render state's own samplers after
  the texture drawn's (SDL_render_gpu.c *(from the code)*), so the glow
  is the post shader's sampler 1; without a glow it's a black texel.
  Each pass has its own render state, as SDL pushes a state's uniforms
  when it draws its batch, not when the draw is asked for.
- **Edge smoothing.** A hosted game's frames given with a mark of the
  3D's pixels (`System::setFrameMask`) are first smoothed where the mark
  lets, by the 3D renderer's three passes, into a texture of the frame's
  size, which every look below then takes
  ([graphics-options.md](graphics-options.md#how-it-works)).
- **The source pass.** Where `composite`, `persistence`, `interlace` or
  `renderer_look` is set, the post stage first draws the picture through `source.frag` into
  a texture of the picture's size, and then draws that in the picture's
  place, with every look above.
  - *The Voodoo look* (`renderer_look=voodoo`, *Renderer Look*) comes
    first, at the picture's own pixels, so a 3D frame at a render scale
    has it at the game's size. Each pixel, and its right, lower and
    lower-right neighbours, is cut to 5:6:5 with the 4x4 ordered dither by
    its own place, as Glide's pipeline dithers (`glide::kBayer4x4`,
    thresholds (2k + 1) / 32 of a step), widened to 8 bits as `from565`
    does, and the dither taken back out; then the four are averaged, a
    neighbour's channel more than 16 levels from the pixel's taken as the
    pixel's, and the last column and row are the pixel's alone: the video
    filter of [glide.md](glide.md#video-filter) (`glide::videoFilter`),
    in floating point. It's an approximation *(guessed)*: the frame wasn't
    drawn by a Voodoo, so its blends, textures and depth are as drawn, not
    as a Voodoo would have rounded them; only the picture's 16 bits and
    their filter are the card's.
  - *Composite* turns the values into NTSC's YIQ (the FCC's coefficients
    *(published)*), keeps Y and averages I and Q across thirteen taps, a
    sigma of up to two picture pixels, and turns them back. The values,
    not the light, as the signal carried them. A television's chroma had
    less bandwidth than its luma; the width here is to the eye
    *(guessed)*.
  - *Persistence* keeps each result as the next frame's last, and the new
    frame's light is at least the last's times a factor, 0.9 at 100
    *(guessed)*.
  - *Interlace* draws one field's lines a frame, the field turning each
    frame; the other lines are the last result's, times the persistence's
    factor, or a half without it *(guessed)*. A progressive picture shown
    so flickers and combs where it moves, as a television's did with a
    picture that wasn't sent interlaced.
  
  The passes step with the game's frames, not with presents: a picture
  presented again (a pause, a toast) shows the last result as it was.
  They take a frame's first texture only, the game's own picture, not
  what's drawn over it.
- **Frames already looked.** `System::setFrameLooked(true)` says the
  frames from now on have their renderer's look already, so the Voodoo
  look isn't added over it; the tube's looks are the player's either way.
  It lasts until the game says otherwise or ends. Who says so:
  - hosted Windows games (LEGO Island, LEGO Alpha Team, Jedi Knight and
    the `windows` engine), by each frame's `DirectX::Frame::looked`: a
    primary of 16 bits or fewer, whose card drew it in 16 bits (or 8)
    with its own rounding or dither, and what a Glide board's own video
    output shows (`DirectX::showScreen`), but not a frame with a scene
    under it, whose 3D Reluva's renderer draws in 32 bits;
  - Need for Speed III, for its own 16-bit frames, Glide's, DirectDraw's
    or THRASH's in software, and not for THRASH's frames drawn on the GPU.

  The other engines' frames, Scooby-Doo's among them, whose picture is
  put together from its windows' drawings, are drawn in 32 bits or by
  Reluva itself, and the look is added where it's asked for.
- **The presets** fill the settings in before any set on their own are
  read, at whichever level they're set, so `crt_preset=arcade` with
  `scanlines=10` is the arcade's look with lighter lines. The values are
  Reluva's choice *(guessed)*:

  | Preset | Mask | Strength | Scanlines | Vignette | Convergence | Double scan | Curvature | Corners |
  |---|---|---|---|---|---|---|---|---|
  | `pc` | shadow | 25 | 40 | 15 | 0 | auto | 10 | 10 |
  | `tv` | slot | 35 | 35 | 35 | 25 | off | 40 | 30 |
  | `arcade` | grille | 40 | 60 | 20 | 10 | off | 25 | 15 |
  | `lcd` | grille | 0 | 0 | 0 | 0 | off | 0 | 0 |

With the post stage there, the mask and vignette are drawn in it, by the
same rules. Without it, the basic tier tiles the mask's pattern.

### Display profiles

A display profile keeps a look under a name, as a controller profile
keeps a controller's calibration. Its keys are `settings::lookKeys()`:
the picture's filtering (`pixels`, `shader_scaling`, `brightness`,
`contrast`) and the tube's looks (`crt_preset` and every setting of the
CRT model above), not its size, fit or place. They're kept in the
section `[engine:display-profile:<name>]` of `reluva.ini`, the names a
list in `[reluva]`'s `display_profiles`.

`display_profile`, at any level, names the one a game uses (`none`, the
default, is none). When a game starts with one, its look keys are taken
from the profile alone, `settings::withDisplayProfile`: those the page's
own rows set are set aside, and those the profile doesn't set are at
Reluva's defaults. So a profile shows in every game as it was made. The
rest of the game's display settings are its own.

The launcher's *Display Profiles* window (`gui/launcher_display.cpp`)
makes, edits and deletes them. Each look row is the shared page's, a
percentage as a slider, and the rest as their lists. The window shows the
look live on the testbed's picture (`common/test_pattern.h`: its plasma,
moving by its palette as the testbed's does). It is drawn 640 x 480 by
`SdlLookPreview`, through the same presenter, post stage and basic tier
as a game's picture, so what the preview shows is what a game's window
of that size would. Without the post stage, the window says so: only the
basic tier's looks are shown, as in games.

### Screenshots

`screenshot_source` says what a screenshot holds:

- **`shown`** (the default) is the window as it is before it's shown: the
  borders, the scaling, the post stage and the basic tier, the cursor
  Reluva draws, at the window's size.
- **`game`** is the game's picture as it drew it. It's what the presenter
  was given to draw that frame (`SdlPresenter::readPicture`), each texture
  whole and by the nearest pixel, at the first one's size: a 2D game's
  picture at its own size, or a 3D frame at its render scale with its
  overlay over it. Nothing Reluva adds is in it. A 3D frame and an overlay
  that couldn't be made one picture are drawn into it one over the other,
  the overlay brought to the frame's size, as the window shows them.

Both leave out the toast, which is drawn after the screenshot is taken,
and the system's own pointer, which isn't in the window's picture.

### Shortcuts and the toast

Reluva's own keys in a game are one table (`src/common/shortcuts.h`):
each action's chord, a key with exactly these modifiers held, which no
other action has. The defaults are Ctrl+F5 (back to the launcher),
Alt+Enter (full screen), F12 (a screenshot; `screenshot_key`) and Pause
(with `manual_pause`). `shortcut_pixels` and `shortcut_aspect` add one to
step through Pixels and Aspect for the rest of the game, unset by
default; `shortcut_slower` and `shortcut_faster`, Game Speed a step down
or up (25, 50, 75, 100, 150, 200, 300, 400%) in a game whose engine
offers it (`System::offerGameSpeed`; the windows engine's), also unset;
`shortcut_record` starts and stops a [recording](../video/recording.md)
of the game's picture and sound, unset too. A setting naming a chord another action has is left out, so none
can take Ctrl+F5.

A key pressed with other modifiers is the game's: Ctrl+F12 reaches it
though F12 takes screenshots. A shortcut's key isn't sent to the game at
all, neither its repeats nor its release. A key a shortcut can't use now
(a screenshot with none set up, Pause without `manual_pause`) is the
game's too.

What a shortcut did, or a screenshot's result, shows for two seconds at
the window's top left, in SDL's own 8-pixel font, a whole multiple about
a thirtieth of the window's height, on a dark box. It's drawn after a
screenshot is taken, so none holds it, and the picture is shown again
when it goes, though the game shows nothing new.

## How it works

Overscan is cut first, in whole pixels of the picture. The shape gives a
pixel's width over its height. Whole multiples try each multiple down,
largest first, the multiple across it gives (rounded, with `1`) until the
picture fits; otherwise the fit's scale is taken. The result is centred,
rounded down to whole pixels, then cut to the window, the part of the
picture with it, so the source and destination rectangles are what's
drawn and a straight map between window and picture.

The presenter asks SDL for the renderer's output size each time it draws,
so a resized window needs nothing more. SDL's logical presentation is
left off: SDL converts the mouse's position to the output's pixels
(`SDL_ConvertEventToRenderCoordinates`), and the presenter takes it from
there. A 3D frame rendered larger than the picture is cut alike.

A game drawing its 3D finer than its own size says both sizes
(`System::init3DScaled`): the frame's pixels and the picture's, its
logical size. Everything above goes by the logical size: the shape the
`auto` table gives (a 640x480 game at twice is still 640x480, not
1280x960), the window's multiples, whole multiples, overscan's pixels,
the scanlines a row and the mouse, which comes in the picture's pixels,
its movement too. Only the textures are larger, cut in proportion.
`init3D` makes the frame at the player's render scale
([the Graphics page](graphics-options.md)), with the game's size as the
logical one.

## Sources and checks

- **The frame cap:** the VGA's dot clock and line totals from IBM's
  documentation *(published)*; SDL 3's headers for the refresh's fraction
  and adaptive vertical sync, and its GPU renderer's source for which
  present modes it takes *(from the code)*. Checked by
  `gui.unit.library_maintenance` ("frame pacing and supported ranges",
  "frame pacing sweep": the grid, exact at 70.086 over 70,086 frames, late
  frames, every whole rate) and `common.unit` (the setting read and
  fitted to an engine's range). Not watched on a display yet: the
  container has none.
- **Where the facts come from:** IBM's documentation of the CGA, EGA and
  VGA modes (each mode's lines, and that the VGA's 400-line modes are
  shown at 70 Hz on the same monitor as its 480-line ones) *(published)*;
  Michael Abrash's *Graphics Programming Black Book* for the unchained
  modes *(published)*; SDL 3's documentation of
  `SDL_ConvertEventToRenderCoordinates`, `SDL_GetCurrentRenderOutputSize`
  and `SDL_RenderTexture`. Which unchained modes the table holds is
  Reluva's choice *(guessed)*.
- `common.unit.picture_layout` checks each fit, both kinds of whole
  multiples (and the fall back to fit), the shapes and the table, the
  game's own shape, overscan, zoom, the window sizes and the mapping both
  ways. `common.unit.sdl_presenter` draws on SDL's software renderer and
  reads the pixels back: letterboxed, at 4:3, a frame rendered twice as
  large, and with no picture; and maps mouse motion, buttons and the
  wheel. `reluva-render-check`'s overlay cases check the composed picture
  on the GPU: overlays smaller and larger than the frame, and a
  see-through one against the check's own blend
  ([DEVELOPMENT.md](../../DEVELOPMENT.md#3d-rendering-and-shaders)).
  `reluva-render-check`'s post case draws through the stage on an
  offscreen GPU renderer and compares its pixels with the same sums done
  on the CPU: the values unchanged at the defaults, brightness, contrast,
  scanlines (a bright line's gaps shallower than a dark one's, and none at
  one window pixel a line), area scaling at a whole scale and at 2.5, and
  the blend as light against the sampler's. `common.unit.sdl_presenter`'s
  "post" case checks what it's told, and the picture drawn as it is with
  no stage. sRGB's curve is IEC 61966-2-1's *(published)*. That SDL's GPU
  renderer gives a fragment shader its colour at location 0 and its
  texture coordinate at 1, the texture as sampler 0 and uniforms in slot
  0, is from SDL's headers and its renderer *(from the code)*. On Metal
  it's *(inferred)*, as no Mac has run the stage.
  `common.unit.sdl_presenter`'s "basic look" case draws the tier on SDL's
  software renderer and reads it back: Prescaled at 2.5 against smoothing
  all the way, the scanlines' halves and none at one window pixel a line,
  the mask's stripes, and the vignette's middle and corners.
  `reluva-render-check` runs its overlay cases with Prescaled too.
  `common.unit.sdl_presenter`'s "read picture" case reads a picture
  drawn at 4:3 and smoothed with a half see-through texture over it, at
  the picture's own size, and nothing once the frame's done.
  `reluva-render-check` compares the game's picture of a 3D frame and a
  see-through overlay with its own blend of them, in each *Pixels* mode.
  `common.unit.crt` checks each mask's pattern and that it repeats at its
  period, double scan's choice, and the presets with keys of the player's
  own winning, and that unwarp undoes warp. `reluva-render-check`'s post
  case draws each mask, a pixel's convergence, double-scanned lines, the
  vignette, curvature and rounded corners against the same rules, a
  bar's bloom the same either side and fading, halation warmer than it's
  blue and none without either; a red bar's colour spread by the
  composite where a white one's brightness isn't; persistence's light
  kept 0.9 a frame and not stepped by a frame drawn again; interlace's
  fields, the other half the light, turning each frame; the Voodoo look
  of a shaded picture with a hard edge within 2 levels of the same
  picture dithered into 5:6:5 on the processor and put through
  `glide::videoFilter`, and a frame already looked drawn as with no look
  (the shader's edge threshold made too large to stop at the edge fails
  it); and
  maps a mouse point and a cursor through the warp.
  `common.unit.sdl_presenter` checks that the look asks for the source
  pass and its uniform is set, but not for a frame already looked, and
  that only `voodoo` reads as it; `common.unit.direct3d_caps`'s *video
  filter* that a 16-bit primary's frames and a card's own output are
  marked looked and a 32-bit primary's aren't.
  `common.unit.display_profiles` checks that a profile's look replaces
  a game's whole and leaves the rest, that each look key is one the
  display settings read, and that the pattern is its indices through its
  palette. `gui.unit.display_profiles` checks the editor's rows (each look
  key once, percentages as sliders, brightness and contrast 50 to 200),
  that each shared look row's first choice is its default, and the names
  a profile may have. `common.unit.sdl_presenter`'s "look preview" case
  draws the preview on the software renderer, with the basic tier's
  scanlines where there's room for them; `reluva-render-check`'s post case
  draws it bent through the GPU stage.
  `common.unit.sdl_presenter`'s "indexed picture" case draws an 8-bit
  frame through its palette on the software renderer, which takes such
  textures by its blitter: black before a palette, each index its colour,
  a changed entry seen at the next draw, entries past 255 ignored, the
  renderer's target put back, and frames of another size or format
  refused. `reluva-render-check`'s palette case does it on the GPU: each
  of 256 indices its colour exactly, a change seen, and the picture
  through the post stage, with scanlines and brightness, the same pixel
  for pixel as one expanded on the processor. Both fail when the palette
  isn't passed on. That SDL 3.4 takes 8-bit textures with a palette is
  its documentation of `SDL_SetTexturePalette` *(published)*.
  `common.unit.black_frames` checks the count at 60 to 360 Hz, with and
  without a frame limit, halves, and rates a display can't have, the
  rate shown, and the setting, off unless asked for.
  `common.unit.sdl_presenter`'s "present black" case presents black
  frames on the software renderer: none leaves the picture, any leave
  black. The system's own path was run with the count forced to one, as
  no display here reports a rate: the testbed ran, and the window showed
  black between its pictures.
  `common.unit.shortcuts` checks chords by name and back, exact
  modifiers, the defaults, the settings and the toast's time;
  `common.unit.sdl_presenter`'s "toast" case draws it.
  `common.unit.files` ("config") checks the settings as read from
  `reluva.ini`.
- The render check draws a frame of 320x240 for a 160x120 picture
  (`init3DScaled`) with the window at twice: the window is 320x240, and
  the mouse at its centre is at 80,60. With the frame's size laid out in
  its place, they were 640x480 and 160,120, and the check failed. It does
  the same with `initGraphicsScaled`, with the same results.
- The gamma ramp is the one `IDirectDrawGammaControl` takes, as DirectX's
  SDK documents it. The render check draws four greys through the stage
  with a ramp that turns red over and halves green: each comes out as the
  ramp says, within a step. With the ramp as 256 vec4s, 4,224 bytes of
  uniforms, its last entry read as 0 on lavapipe; at 192 it passes (3,248 bytes
  with the colour-vision matrix), and the stage's uniforms are kept
  within 4 KiB
  *(seen, not traced)*.
- **Colour vision:** the simulation matrices are from G. M. Machado,
  M. M. Oliveira and L. A. F. Fernandes, "A Physiologically-based Model
  for Simulation of Color Vision Deficiency" (IEEE TVCG, 2009), read from
  the authors' published table at
  <https://www.inf.ufrgs.br/~oliveira/pubs_files/CVD_Simulation/CVD_Simulation.html>.
  The correction's shape is the usual daltonization; its amount is
  Reluva's. `common.unit.picture_adjust` checks greys kept by every
  filter, the confused colours closer when shown and further apart as
  seen once corrected, brightness and contrast on the processor, a
  frame's alpha kept, and the setting read; the render check's post
  stage compares the stage's colours with `PictureAdjustment`'s.
  Not checked: the processor's path through `SdlSystem` on a renderer
  without the stage, or the filters by colour-blind players.
- **Confidence:** published unless marked.

## Used by

- Every engine, through the SDL backend (`SdlSystem`).
