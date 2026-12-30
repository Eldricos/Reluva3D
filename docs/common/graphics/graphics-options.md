# The Graphics page

## What it is

Games drawn through `gfx::Renderer3D` (the 3D renderer on the graphics
card, `src/backends/graphics/sdl3/sdl_gpu.h`) can be drawn with the
player's own anti-aliasing and texture filtering, whatever their own
settings ask. The launcher offers these as a *Graphics* page, in a game's
settings and in the global ones. Only games that draw through the renderer
have it: an engine says which with `MetaEngine::graphicsCapabilities`
(`src/engines/engine.h`). The global page offers the rows any game takes.

## What Reluva supports

| Setting | Values | What it does |
|---|---|---|
| `antialiasing` | `` (as the game), `off`, `2`, `4`, `8` | Multisampling: this many samples a pixel, or as many below it as the card has for both the frame's and the depth's formats; `off`, one, even where the game asks for more |
| `texture_filtering` | ``, `trilinear` | Mipmapped textures blended between their levels as well as between texels. A texture the game draws by the nearest texel keeps that, and its nearest level |
| `anisotropy` | ``, `off`, `2`, `4`, `8`, `16` | Mipmapped textures sampled along a slant, up to this many samples, for every texture; `off`, for none, even where the game asks |
| `lod_bias` | `-2` to `2`; the launcher offers -1, -0.5, 0, 0.5 and 1 | Mipmapped textures' level moved: below 0 a larger one (sharper, and it may shimmer), above 0 a smaller (softer) |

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
- `antialiasing` was Jedi Knight's own key (`off`, `2` or `4`, read with
  `atoi`); the page's row keeps those values, so a stored one means what
  it did. Unset or empty, Jedi Knight asks for 4 as before.

## Sources and checks

- **Where the facts come from:** SDL 3's documentation of
  `SDL_GPUSamplerCreateInfo` (its anisotropy and its `mip_lod_bias`),
  `SDL_GPUTextureSupportsSampleCount` and the sample counts; Apple's Metal
  documentation, whose `MTLSamplerDescriptor` has no level bias
  *(published)*; GLSL's `texture` with a bias argument, in fragment shaders
  *(published)*. Which games take the page is from each engine's code: the
  ones whose drawing goes through `init3D` *(from the code)*.
- The render check (`reluva-render-check`, on the graphics card) draws a
  checker of single texels, a texel a pixel: as the game, black and white;
  at a bias of 2, its grey average; at 0.4 by the nearest level, black and
  white; at 0.4 trilinear, 40% of the grey blended in. Stripes squeezed 16
  times one way go grey without anisotropy, keep their stripes with it
  forced to 16, and go grey with it forced off where the game asked for
  it. A triangle has no edge pixels between its colour and the clear one
  until multisampling is forced on, whatever the game asks, and none again
  forced off where the game asks for 4. All passed on Mesa's software
  Vulkan device (lavapipe); not run on Metal.
- `common.unit.graphics_options` checks the keys read, the steps and the
  bias's range. `gui.unit.key_register` checks that each game has the page
  if and only if it draws through the renderer, that each row's first
  choice reads as the game's own, and that each key a shared row uses has
  the same values wherever it's used (the [key
  register](../../expansion-plan.md#shared-rules)).
- **Confidence:** published unless marked.

## Used by

- `age` (`mm2`), `awe`, `idtech3`, `nfs` (`nfs3`), `sith` and `unreal`,
  through the SDL backend's GPU renderer.
