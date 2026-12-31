# The Graphics page

## What it is

Games drawn through `gfx::Renderer3D` (the 3D renderer on the graphics
card, `src/backends/graphics/sdl3/sdl_gpu.h`) can be drawn with the
player's own anti-aliasing and texture filtering, whatever their own
settings ask. The launcher offers these as a *Graphics* page, in a game's
settings and in the global ones. Only games that draw through the renderer
have it: an engine says which with `MetaEngine::graphicsCapabilities`
(`src/engines/engine.h`). The global page offers the rows any game takes.
LEGO Island, whose own program draws through the hosted Direct3D, has a
page too, with two rows: supersampling on the GPU's compute rasterizer,
and edge smoothing where that rasterizer drew.
The windows engine's games, drawn by the hosted Direct3D and OpenGL on
the processor, have two: *Texture Filtering* and *Texture Detail*, which
those rasterizers do themselves
([directx.md](../x86/directx.md#texture-detail)); they have no
anisotropic filtering, so no row for it.

## What Reluva supports

| Setting | Values | What it does |
|---|---|---|
| `dither` | `` (off) or `game` | *16-Bit Dithering*: where the game asks for it, hosted Direct3D's 16-bit 3D dithered in a 4x4 ordered pattern, on the processor and the GPU alike ([directx.md](../x86/directx.md#into-16-bits)). Off, each colour rounded to the nearest |
| `renderer` | the game's own: `direct3d`, `glide`, `opengl`, `software`, or an engine's (`voodoo2`) | The *Renderer* row, first on the page, for a game with more than one renderer: what its program is told of, or the 3D card it finds. Need for Speed III: `voodoo2` (*Voodoo 2*, the default: as for a Voodoo 2, through Reluva's THRASH), `direct3d`, `glide` (its own Voodoo renderer on Glide); NFS II SE: `software` (its software program, the default), `glide` (its 3dfx program). LEGO Island keeps it under its own key, `device`: `hardware` (the default) or `software` (Direct3D's RGB Emulation) |
| `renderscale` | `` (the game's default), `1` to `4`, `window` | The 3D drawn at that many times the game's size, or at the size the picture has in the window: the same picture, finer. The default is 2 for Jedi Knight, Mysteries of the Sith and Need for Speed III, as their own *Picture Size* rows had it, and 1 for the rest |
| `antialiasing` | `` (as the game), `off`, `2`, `4`, `8` | Multisampling: this many samples a pixel, or as many below it as the card has for both the frame's and the depth's formats; `off`, one, even where the game asks for more |
| `texture_filtering` | ``, `trilinear` | Mipmapped textures blended between their levels as well as between texels. A texture the game draws by the nearest texel keeps that, and its nearest level |
| `anisotropy` | ``, `off`, `2`, `4`, `8`, `16` | Mipmapped textures sampled along a slant, up to this many samples, for every texture; `off`, for none, even where the game asks |
| `lod_bias` | `-2` to `2`; the launcher offers -1, -0.5, 0, 0.5 and 1 | Mipmapped textures' level moved: below 0 a larger one (sharper, and it may shimmer), above 0 a smaller (softer) |
| `edge_smoothing` | `` (off), `morphological` | The 3D's edges smoothed after the frame is drawn, by the shapes their steps make, before the 2D over it: also edges inside textures and the alpha test's, which multisampling misses. Edges along a row or column and boxes stay sharp; so do steps more than 32 pixels long. For LEGO Island, where its GPU rasterizer drew, the processor's 2D left as it is |
| `sharp_2d` | `` (off), `on` | Under a render scale above 1, the 2D the game draws in 3D (menus, text, gauges laid on the screen a texel to each of its pixels) sampled by the nearest texel, so it is as sharp as at 1x rather than blurred by enlarging. 3D, and pictures the game stretches, stay bilinear. For Need for Speed III, which marks its flat pictures |
| `supersampling` | `` or `off` (none), `2`, `3`, `4` | Hosted Direct3D drawn on the GPU (LEGO Island): each pixel drawn as this many samples each way, the pixel their mean. Edges and textures are smoothed, at as many times the GPU's work; a surface over 2²³ samples takes fewer |

Every unset key, and an empty one, leaves the game's drawing as it was; so
does a value the launcher doesn't offer, read as the step below it (`6`
samples are 4, `12` anisotropy 8). Textures without mipmaps (the 2D drawn
in 3D: menus, text, gauges) are never changed by the texture rows.

The games with the page: Midtown Madness 2's races; Agatha Christie: And
Then There Were None and Murder on the Orient Express (the `awe`
engine's scenes); Star Trek: Voyager – Elite Force; Need for
Speed III's races on THRASH (NFS II SE draws on Glide, which has its own
settings, [glide.md](glide.md)); Jedi Knight and Mysteries of the Sith
with *3D Drawing* on the graphics card; and Deep Space Nine: The Fallen.

## How it works

- `settings::graphics` reads the keys into a `GraphicsOptions`
  (`src/common/system.h`); the program clears what the game's capabilities
  don't take and hands the rest to `System::setGraphicsOptions`. The SDL
  system gives it to each renderer `init3D` makes.
- **Render scale:** the game draws in its own pixels: `width()` and
  `height()`, its viewports and its captures are the size it gave
  `init3D`. The renderer's targets have the render scale's, and it scales
  each viewport into them. Nothing in the shaders is in pixels, and a
  mipmapped texture's level comes from the frame's own pixels, so a
  larger frame draws finer levels. A capture is brought back to the
  game's size on the processor, each pixel the average of the frame's
  whose centres fall in it (a whole multiple's own block), so screenshots
  and saves' pictures are as at 1x. As the window, the frame is the size
  the whole picture has in the window (at least the game's, at most
  8192 pixels a side), made again at the next frame when the window's
  pixels change. The 2D over the 3D is enlarged to the frame by the
  nearest pixel. Jedi Knight and NFS III kept a scale of their own,
  scaling their viewports by it; they draw in their 640x480 now.
- **Multisampling:** the renderer keeps what the game asked of
  `setMultisampling`, and uses the player's count in its place when set.
  The targets are made again at the next frame when the count changes.
- **Filtering:** each texture keeps the sampler the game chose for it
  (its clamping, mipmaps, nearest texels or levels, and anisotropy). At the
  draw, the player's settings change which of the renderer's 32 samplers it
  is bound with: trilinear clears the nearest-level bit, anisotropy sets
  or clears the anisotropic one. The samplers are made again when the
  anisotropy's most changes.
- **Level bias:** in the fragment shader (`draw.frag`), as the bias
  argument of its texture reads, from a fragment uniform. A sampler's own
  bias would do it on Vulkan, but Metal's samplers have none *(published)*.
  A texture without mipmaps has one level, which no bias moves.
- **On the hosted rasterizers** (`GraphicsCapabilities::textureDetail`):
  the windows engine reads the two keys into `DirectX::textureDetail`,
  which Direct3D's and OpenGL's draws take
  ([directx.md](../x86/directx.md#texture-detail)).
- **Edge smoothing:** at the end of the frame, before the 2D overlay is
  put over it, three passes over the frame, each of one triangle covering
  it (`smooth.vert`), reading whole pixels:
  - `edges.frag` marks an edge between a pixel and the one to its left,
    or above, where their brightness differs by more than a tenth, unless
    a difference beside it is more than twice as large: the local
    contrast of the SMAA paper *(published)*.
  - `weights.frag` follows each edge along its row or column, up to 32
    pixels each way, to its ends, and looks at each end for an edge
    crossing it, on one side, the other, or neither: the paper's L, Z and
    U shapes *(published)*. The edge's true line is taken to run from
    half a pixel up a crossing edge to the line's middle, and each pixel
    takes, of the one across the edge, the area between that line and
    the edge. A U, an end with no crossing and an end not found leave
    their half, or the whole line, sharp: Reluva's own choices, which
    keep boxes and text square.
  - `smooth.frag` mixes each pixel with its four neighbours by those
    areas, at most the whole pixel, and puts it through the brightness
    curve, into the frame the brightness pass draws. Captures, the
    overlay and the window then take that frame.
  The passes' shaders, pipelines and two frame-sized targets are made at
  the first smoothed frame; the targets again with the frame's. A HUD the
  game draws in 3D, not as the overlay, is smoothed with the rest.
- **Edge smoothing of a hosted game's frames**
  (`GraphicsCapabilities::edgeSmoothing`, LEGO Island's): its 2D frames
  come with a mark of which pixels its GPU rasterizer drew
  ([directx.md](../x86/directx.md#drawing-on-the-gpu)), given to
  `System::setFrameMask` before each. SDL's post stage
  ([presentation.md](presentation.md#the-gpu-post-stage)) then runs the
  same three passes over the frame, at its full size if it's
  supersampled, before anything else it does, with the mark at the
  picture's size beside them: no edge between two of the processor's
  pixels, and none of them changed, so the HUD, text and 2D backdrops
  stay as drawn; an edge between one and the 3D is smoothed on the 3D's
  side. The mark is sent to the GPU only when it changes. Without a post
  stage (another renderer), or with the 3D drawn on the processor, there
  is no mark and nothing is smoothed. Screenshots of the game's picture
  are before the stage, so without it.
- **Supersampling** is the compute rasterizer's, not the renderer's: the
  engine reads the key and sets `DirectX::supersampling`
  ([directx.md](../x86/directx.md#drawing-on-the-gpu)). What the game
  reads back is its own size. Its window shows the samples, through
  `System::initGraphicsScaled`
  ([presentation.md](presentation.md#frames-finer-than-the-picture)).
- **Sharp 2D:** a game's engine marks a draw `gfx::DrawCall::flat2D`
  where it is a flat picture at a texel a pixel. At 1x a bilinear sample
  there lands on about the texel's centre, so it reads as the nearest
  texel would; at a render scale of 2 each pixel of the game's is four of
  the frame's, a quarter texel from the centre, and neighbouring texels
  are mixed in. With `sharp_2d`, the GPU renderer swaps the draw's
  sampler for the same one by the nearest texel, only while the frame is
  larger than the game's size. Need for Speed III's lists don't say what
  is 2D: every triangle in them, the race's 3D as well, has the same 1/w
  at its three corners ([thrash.md](../../engines/nfs/games/nfs3/systems/thrash.md#on-the-gpu)).
  `ThrashGpu::flatPicture` marks a batch whose triangles all have equal
  1/w and whose texture advances one texel a pixel along x and along y,
  within 1/64 (mirrored allowed), and none across. A triangle under a
  pixel's area is skipped, and a batch of only those isn't marked. This
  is a heuristic: a 3D surface seen square at exactly that size would be
  marked too, and drawn by the nearest texel *(inferred)*.
- **Renderer:** an engine lists a game's renderers in
  `GraphicsCapabilities::renderers`, the first what an unset key does,
  with the key they're kept under (`rendererKey`, `renderer` unless the
  engine stored its choice under another first) and what the row says of
  the game. With two or more, the page offers the row first; with one,
  nothing. Under `renderer`, a shared value is named as
  `settings::rendererLabel` names it (*Direct3D*, *Glide*, *OpenGL*,
  *Software*), and an engine's own value by the engine. NFS's row was
  one for both its games, among the engine's options; it's each game's
  now, with the values it was stored with, so a value set for all NFS
  games still reaches both (`Config::settingsFor`), shown on each game's
  row as the one it inherits even where the row doesn't list it, and set
  over there; NFS II SE reads any value but `glide` as its software
  program, as before. LEGO
  Island's *3D Device* was among its options, under `device`, which it
  keeps. The windows engine's games have one renderer each in the
  launcher: of those [the scan](../x86/windows-needs.md#the-renderers)
  finds two for, UT2003's OpenGL would need `UT2003.ini`'s render
  device written, which no record does yet *(from the code)*.
- `antialiasing` was Jedi Knight's own key (`off`, `2` or `4`, read with
  `atoi`); the page's row keeps those values, so a stored one means what
  it did. Unset or empty, Jedi Knight asks for 4 as before.

## Sources and checks

- **Where the facts come from:** SDL 3's documentation of
  `SDL_GPUSamplerCreateInfo` (its anisotropy and its `mip_lod_bias`),
  `SDL_GPUTextureSupportsSampleCount` and the sample counts; Apple's Metal
  documentation, whose `MTLSamplerDescriptor` has no level bias
  *(published)*; GLSL's `texture` with a bias argument, in fragment shaders
  *(published)*. Edge smoothing follows the text of Reshetov's paper,
  "Morphological Antialiasing" (High Performance Graphics, 2009): edges
  found between pixels, their shapes from the edges crossing their ends,
  and each pixel's blend from the area under the line rebuilt; and of
  Jimenez, Echevarria, Sousa and Gutierrez's "SMAA: Enhanced Subpixel
  Morphological Antialiasing" (Eurographics, 2012) for the local
  contrast test *(published)*. No code from either was used; the passes,
  the reach and the choices for the ends are Reluva's own. Which games take the page is from each engine's code: the
  ones whose drawing goes through `init3D` *(from the code)*.
- The render check draws a 320x320 game through the system at a render
  scale of 2: the frame is 640x640; a viewport on the right half lands on
  the right half; a triangle's edges come back, at 320x320, with 270
  pixels between its colour and the clear one, none at 1x. As the
  window, at twice the picture, the frame is 640 wide, and 960 once the
  window is made three times. With the viewports left unscaled, the
  viewport check failed.
- The render check (`reluva-render-check`, on the graphics card) draws a
  checker of single texels, a texel a pixel: as the game, black and white;
  at a bias of 2, its grey average; at 0.4 by the nearest level, black and
  white; at 0.4 trilinear, 40% of the grey blended in. Stripes squeezed 16
  times one way go grey without anisotropy, keep their stripes with it
  forced to 16, and go grey with it forced off where the game asked for
  it. A triangle has no edge pixels between its colour and the clear one
  until multisampling is forced on, whatever the game asks, and none again
  forced off where the game asks for 4. With edge smoothing, the same
  triangle has 453 pixels between its colour and the clear one; a box
  none; and a frame brightened at a gamma of 2 the same red as the
  brightness pass gives. The post stage's check draws the same steps on
  both halves of a 2D picture with the right half marked the
  processor's, the mark at half the picture's size: the left's are
  smoothed, the right's pixels all as they were; marked the 3D's
  everywhere, 38 of the right's change, and it fails. Sharp 2D's check
  draws a 64x64 checker of single texels at a texel a pixel, bilinear,
  and counts the grey pixels in the capture: none at 1x; all 4096 at 2x;
  none at 2x with `sharp_2d` and the draw marked 2D; all 4096 again with
  `sharp_2d` but the draw not marked. All passed on Mesa's software
  Vulkan device (lavapipe); not run on Metal.
- `common.unit.direct3d`'s *supersampling on the gpu* checks the
  supersampled pixels ([directx.md](../x86/directx.md#sources-and-checks)).
- `common.unit.graphics_options` checks the keys read, the steps, the
  bias's range and edge smoothing's and sharp 2D's one value.
  `nfs.unit.host`'s *flat picture* checks the marking: a 32x16 picture
  at a texel a pixel, and mirrored, is marked; stretched 2%, twice the
  size, slanted, turned a quarter or with one corner's 1/w apart, it
  isn't; a sliver under a pixel changes nothing, and a batch of only
  slivers isn't marked. With the tolerance loosened to a tenth of a
  texel, the stretched case passed and the test failed.
- **Need for Speed III, in the launcher at a render scale of 2**
  (1280x960 window, Xvfb, Mesa's lavapipe): the Game Setup menu's text
  was visibly blurred. A measure of its sharpness (the mean of an edge
  filter over a 300x250 crop of its buttons, three screenshots each) was
  88.1, 88.2 and 88.2 at 1x; 71.3, 71.2 and 70.9 at 2x; and 88.0, 88.3
  and 88.1 at 2x with `sharp_2d`. Of the menu's 131 batches, 127 were
  marked. In the race demo with `sharp_2d`, the road, cars and scenery
  were bilinear, not blocky, and the *DEMO* caption sharp *(seen, not traced)*.
- `common.unit.graphics_options`'s *dither* checks that only `game`
  turns it on; `gui.unit.key_register` that only LEGO Island offers the
  row, after supersampling, and that its first choice reads as unset.
- `gui.unit.key_register`'s *renderer row* checks that the row is
  offered first on the page exactly where a game has two renderers or
  more (LEGO Island under `device`, NFS II SE and NFS III), and never for
  one; that no value is offered twice; that a shared value under
  `renderer` keeps the register's name and an engine's own has one, and
  is that engine's alone (`voodoo2`, NFS's); and that NFS's games offer
  the values stored before. Named its own way (*Voodoo on Glide*),
  NFS III's `glide` failed it. `legoisland.engine`'s record takes its
  defaults from the Renderer row too, and what the game is told is the
  same as with the row among its options.
- `gui.unit.key_register` checks that each game has the page
  if and only if it draws through the renderer (and supersampling and
  edge smoothing on its own for LEGO Island alone, sharp 2D for Need for
  Speed III alone, after edge smoothing's row, and the two texture
  rows alone for the windows engine's games), that each row's first
  choice reads as the game's own, and that each key a shared row uses has
  the same values wherever it's used (the [key
  register](../../expansion-plan.md#shared-rules)).
- **Confidence:** published unless marked.

## Used by

- `age` (`mm2`), `awe`, `idtech3`, `nfs` (`nfs3`), `sith` and `unreal`,
  through the SDL backend's GPU renderer.
- `nfs` (`nfs3`), `sharp_2d`, through THRASH's lists on the GPU.
- The Renderer row: `nfs` (`nfs2se`, `nfs3`) and `legoisland`.
- `dither`: `legoisland`, which draws in 16 bits and asks for it.
- `legoisland`, `supersampling` and `edge_smoothing`, through the hosted
  Direct3D.
