# The 3D renderer's extensions: plan

## Goal

`gfx::Renderer3D` (`src/graphics/gfx3d.h`) is how engines rewritten from
scratch draw in 3D. It grows here so that an engine can draw what a
Direct3D 9 game of 2006 drew, through effects of the engine's own written
as Reluva's shaders, first for Star Trek: Legacy's 36 effects
([stlegacy PLAN.md](engines/stlegacy/PLAN.md#phases), phase 7), and so that
every engine drawing through it now draws as it did, pixel for pixel. This
is a decision of its own beside
[graphics-audio-plan.md](graphics-audio-plan.md), whose games are hosted
and draw through the x86 emulator's DirectX instead.

### What Legacy's effects need

From the survey of their files ([effects.md](engines/stlegacy/research/effects.md)):
up to four textures a pass, of 2D, cube and volume textures, mostly DXT1
and DXT5; tangent frames (32 of 113 passes); pretransformed vertices;
render targets with full-screen passes (the five post-process effects, at
every Graphics Detail); a copy of the screen (`Warp`, at Low); a shadow
map at Medium and up; the stencil; Direct3D's fixed-function lighting (6
effects at Low); and shaders of `vs_1_1` to `ps_2_b` (11 of the 34
techniques Low draws with need `ps_2_0`). Every blend factor and
comparison they use is one `gfx::Blend` and `gfx::Compare` have.

## Phases

1. **Texture stages, render targets, full-screen passes** (done): what
   every effect needs that no engine shader does.

   ```cpp
   enum class StageOp : uint8_t { kCurrent, kTexture, kModulate, kModulate2x, kModulate4x,
                                  kAdd, kAddSigned, kBlendTextureAlpha, kBlendCurrentAlpha };
   struct TextureStage { TextureId texture; StageOp color, alpha; bool uv2; };
   DrawCall::stages;                      // kMaxTextures - 1 = 3, after DrawCall::texture
   std::array<float, 4> combine(...);     // the CPU's, as the GPU combines
   bool hasRenderTargets();
   Error createRenderTarget(int w, int h, const RenderTargetParams &, TextureId &);
   void setRenderTarget(TextureId target, const Color *clear);  // 0: the frame
   void copyTarget(TextureId to);         // what's drawn so far, scaled into a target
   void fullScreenQuad(std::vector<Vertex> &, std::vector<uint32_t> &);
   ```

   A render target is a texture id like any other, sampled as one, freed
   by `destroyTexture`. The frame keeps its colour, depth and stencil while
   draws land elsewhere.
2. **Textures in more forms** (done): DDS's own data straight to the GPU,
   with no decoding to RGBA.

   ```cpp
   enum class TextureFormat : uint8_t { kRgba8, kBc1, kBc2, kBc3, kR32Float, kRgba16Float };
   enum class TextureType : uint8_t { k2D, kCube, kVolume };
   enum class Address : uint8_t { kWrap, kClamp, kMirror };
   struct TextureDesc { TextureType type; TextureFormat format; int width, height, depth, levels;
                        TextureParams sampling; Address u, v, w; };
   Error createTexture(const TextureDesc &, const std::vector<const uint8_t *> &levels, TextureId &);
   size_t textureBytes(TextureFormat, int w, int h, int d);
   Error checkTexture(const TextureDesc &, const std::vector<const uint8_t *> &levels);
   enum class StageCoord : uint8_t { kUv, kUv2, kNormal, kReflection };
   TextureStage::coord, TextureStage::w;  // in place of TextureStage::uv2
   RenderTargetParams::format;            // kR32Float, kRgba16Float: float targets
   image::dds::toTexture(file, texture, TextureData &);  // a DDS file as a TextureDesc and levels
   ```

   - **Levels are given, not made**: DDS files carry their chains, a
     cube's six faces' face by face. The SDL backend uploads BC1 to BC3
     as they are where `SDL_GPUTextureSupportsFormat` says the device has
     them for the texture's type (Mesa's software Vulkan has them for 2D,
     cube and volume), and decodes them to RGBA8 itself otherwise, or
     where the top level isn't of whole blocks, by the shared decoder
     (`src/graphics/bc_decode.cpp`, [dds.md](common/graphics/dds.md)),
     which `image::decodeDxtBlock` and the x86 emulator's DirectX and
     OpenGL now call too. `Renderer3D`'s default makes a 2D texture of
     RGBA8 or blocks through the old `createTexture` (top level decoded,
     mipmaps made again, mirroring as wrapping); renderers of their own
     refuse the rest.
   - **Cubes and volumes in the built-in shader** are sampled by the
     texture stages, the first texture staying 2D: a stage's
     `StageCoord` is its first or second coordinates as given (with the
     stage's `w` as a volume's third), or, for a cube, the normal in the
     world or the camera's ray reflected off it, both worked out per
     vertex and interpolated. The fragment shader has each stage's
     texture three times over (2D, cube, volume: ten samplers in all),
     white where it isn't that type, the type in the stage's uniforms.
     Legacy's own effects (phase 5) will sample them through engine
     programs (phase 4) with coordinates of their own; the stages are what
     a fixed-function path and the tests need.
   - **Float targets** keep what's drawn unclamped (below 0, or finer
     than 1/255): the shadow map's depth in `kR32Float`, sampled nearest
     as Vulkan promises no more, or four channels in `kRgba16Float`. The
     pipeline is keyed by the target's format too.
   - **Addressing** per axis, wrap, clamp or mirror; samplers are made as
     first wanted, by addressing and filtering, the old ones' the same.
   - **Checked** by `common.unit.bc_decode` (blocks of every kind against
     the published rules), `common.unit.dds` (files as textures), and on
     Mesa's software Vulkan by `common.unit.renderer3d` (blocks kept and
     decoded against the CPU's decoding, within 1 kept and exactly
     decoded; a chain of levels; a cube's faces, where in a face each
     direction lands, and the reflection; volumes of RGBA8 and of blocks;
     the three addressings on u and v; float targets against an 8-bit
     one) and the render check's fourth frame. Every engine's records and
     the first three frames are unchanged, byte for byte.
3. **Tangent frames**: a second vertex stream, so `gfx::Vertex` stays 44
   bytes for every engine.

   ```cpp
   struct Tangent { float tangent[3]; float binormal[3]; };
   Error createMesh(const std::vector<Vertex> &, const std::vector<uint32_t> &,
                    const std::vector<Tangent> &tangents, MeshId &);
   ```

   The built-in shader ignores it; engine programs read it.
4. **Shader programs an engine provides**:

   ```cpp
   struct ShaderCode { const uint8_t *spirv; size_t spirvSize; const char *msl; };
   struct ProgramDesc { ShaderCode vertex, fragment; int samplers;
                        uint32_t vertexUniformBytes, fragmentUniformBytes; bool tangents; };
   bool hasPrograms();
   Error createProgram(const ProgramDesc &, ProgramId &);
   void destroyProgram(ProgramId);
   DrawCall::program;                     // 0: the built-in shaders
   DrawCall::vertexUniforms, fragmentUniforms;  // bytes, copied at draw()
   DrawCall::stencil;                     // a general stencil function, for Legacy's two
   ```

   A program's samplers are `DrawCall::texture` then the stages' textures
   (their operations unused); blending, depth and culling are the
   `DrawState`'s. Uniform blocks are std140, mirrored by a C++ structure
   with its size checked by `static_assert`.
   - **The language** is GLSL 4.50 for Vulkan, as the built-in shaders are,
     in `src/engines/<engine>/shaders/`. A shared script, grown from
     `src/backends/graphics/sdl3/shaders/build.sh`, compiles them with
     `glslangValidator` to SPIR-V and with `spirv-cross` to Metal's
     language, into a committed `compiled.h` beside them: building Reluva
     needs no shader compiler.
   - **SDL GPU's formats:** the device is made for SPIR-V and MSL, so
     Vulkan on Linux and Windows and Metal on macOS; DXIL (Direct3D 12) isn't
     made. Were it wanted, the same script would add it (`spirv-cross` to
     HLSL, then `dxc`).
   - **Renderers without programs** (`hasPrograms()` false: the software
     renderer of `reluva-tool`, the tests' recording renderers) draw the
     call's built-in fields, which an engine fills as its fallback, as
     Legacy's own effects fall back to `FixedDiffuse`. Recording renderers
     keep the program and its uniforms with the call, so engines' records
     cover them.
5. **Legacy's effects** as programs (stlegacy phase 7's later slices):
   the techniques Low picks, then the rest, then 1.2's post-process
   effects' techniques.

### Staying as it was for every engine

- New `DrawCall` fields default to off (no stages, no program), new
  methods have defaults in `Renderer3D` (none, fail, nothing), so every
  renderer there is (the SDL backend, `reluva-tool`'s software renderer,
  AWE's and the tests' recording renderers) builds and draws as before.
- The built-in shaders change only by branches that an existing draw's
  uniforms leave untaken: after phases 1 and 2, `reluva-render-check`'s
  frames before theirs, drawn on Mesa's software Vulkan, are byte for byte
  their references, and every engine's test records are unchanged (they record
  draw calls, which hold only defaults for the new fields).
- `gfx::Vertex` keeps its 44 bytes: new vertex data comes in streams of
  its own. Pipelines are keyed as before, new state in bits of its own.

### Testing without a GPU

- **On CI's Linux job,** Mesa's software Vulkan (lavapipe) is the GPU.
  `common.unit.renderer3d` (ctest) draws scenes made up in the test
  through the SDL backend, with SDL's offscreen video driver (no display),
  and checks their pixels against what `gfx::combine` and the scene give;
  where no Vulkan or Metal device can be made (Windows' runners) its GPU
  case says so and passes. `reluva-render-check`'s third and fourth frames try
  the same against committed references, on Linux and, when started by hand,
  macOS's Metal ([DEVELOPMENT.md](DEVELOPMENT.md#the-render-check)).
- **Each GPU computation has a CPU twin** tested to the bit where it can
  be (`gfx::combine`, as `gfx::evaluate` is for waves).
- **Engine programs** get a case each in their engine's tests, drawn the
  same way and skipped without a GPU; draws stay checked by records.

## Decisions

| Date | Decision | Why |
|---|---|---|
| December 2026 | Extend `gfx::Renderer3D`, not a second interface beside it | Engines already draw through it; one backend, one set of checks, and the new parts are optional for every engine |
| December 2026 | Fixed-function texture stages in the built-in shaders (Direct3D's operations), not only in engine programs | Every Direct3D-era engine combines textures this way (lightmaps, detail, glow); they cost an untaken branch, and need no program to try render targets |
| December 2026 | Engine programs in GLSL, compiled offline to SPIR-V and MSL, committed | As the built-in shaders are: no compiler to build Reluva, the same picture on every machine. Writing GLSL rather than HLSL keeps the rewritten effects apart from the shipped ones' text |
| December 2026 | No DXIL | The device is made for Vulkan and Metal, which cover Linux, Windows and macOS; the script can add DXIL if Direct3D 12 is ever wanted |
| December 2026 | Renderers without programs draw the engine's fallback fields | A software renderer can't run SPIR-V; Legacy's own effects fall back the same way, so `reluva-tool`'s pictures and the recording tests keep working |
| December 2026 | Tested on Mesa's software Vulkan in ctest and the render check | CI has no GPU; lavapipe is a conforming Vulkan, and the same scenes run on any real GPU or Metal |
| December 2026 | Cubes and volumes sampled by texture stages, a stage's coordinates named by `StageCoord` (replacing `uv2`), each stage's texture bound as all three types | A sampler's type is fixed in the shader, so each type needs a binding of its own; three a stage keep any mix of types in a draw, for an untaken branch and white textures bound. The first texture stays 2D, its coordinates the ones every engine's rows and texture generation shape |
| December 2026 | The DXT decoder moved from `src/image/` to `src/graphics/bc_decode.cpp`, `image::decodeDxtBlock` calling it | `Renderer3D`'s default and the SDL backend's fallback decode blocks, and the graphics library can't depend on the image one; one decoder, tested once |
| December 2026 | DDS files to textures by `image::dds::toTexture`, from the reader there was | Reluva's DDS reader already read every one of Legacy's 3,307 files; it gives a `TextureDesc` and levels, blocks as stored, the uncompressed formats decoded to RGBA8 (Legacy's 224 are A8R8G8B8 and X8R8G8B8) |
| December 2026 | Tangents and other new vertex data in streams of their own | `gfx::Vertex` is laid out in every engine's meshes and the pipeline; a stream leaves them alone |
