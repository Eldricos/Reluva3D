// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/graphics_card.h"
#include "emulation/x86/win32.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace reluva::glide {
struct Board; // graphics/glide/pipeline.h
} // namespace reluva::glide

namespace reluva::x86 {

/**
 * DirectDraw and Direct3D 7 for the programs of 1997 to 2001 that use
 * them (DDRAW.dll's DirectDrawCreate, DirectDrawCreateEx and
 * DirectDrawEnumerate, and the objects they lead to), written from
 * Microsoft's DirectX 7 documentation. Surfaces live in the process's
 * memory, as the programs lock them and write to them; Direct3D's drawing
 * is done into them by a software rasterizer. What reaches the screen
 * (flips to, and blits onto, the primary surface) is handed to the engine
 * as a frame.
 */
class DirectX {
public:
    /**
     * Adds DDRAW.dll's functions to `process`. They point into this object,
     * so it has to outlive the program's use of them.
     */
    explicit DirectX(Win32Process &process);
    ~DirectX();

    /**
     * Provides D3D8.dll too (dx::Direct3D8), for a program of DirectX 8;
     * call it once, before the program is loaded. It's asked for, not
     * always there, as its interfaces take room in the process's memory:
     * the programs without it keep the addresses their tests' records have.
     */
    void provideDirect3D8();

    /**
     * A Direct3D scene kept for the engine to draw itself (sceneCapture):
     * what the program drew into a buffer of the display's flipping chain,
     * in order, after projection.
     */
    struct Scene {
        /** A texture as a draw used it: its top level's pixels. */
        struct Texture {
            int width = 0;
            int height = 0;
            std::vector<uint32_t> argb;
            std::vector<uint8_t> keyed; // 1 where the surface's colour key matches
        };
        /**
         * A vertex on the screen: x and y in pixels, whole numbers at the
         * pixels' centres; z 0 to 1, as the viewport maps it; 1/w.
         */
        struct Vertex {
            float x;
            float y;
            float z;
            float rhw;
            uint32_t diffuse;  // 0xAARRGGBB
            uint32_t specular; // alpha: the fog factor
            float u;           // the first texture stage's coordinates
            float v;
        };
        /**
         * One draw's triangles (three vertices each), with the render
         * states they were drawn with; or, with clearColor or clearDepth,
         * a clear of the viewport instead.
         */
        struct Step {
            uint32_t first = 0; // in vertices
            uint32_t count = 0;
            bool clearColor = false;
            bool clearDepth = false;
            uint32_t color = 0; // the clear's, 0xAARRGGBB
            float depth = 0;    // the clear's, 0 to 1
            int viewport[4]{};  // x, y, width, height
            std::shared_ptr<const Texture> texture;
            // Render and texture stage states as Direct3D 7 numbers them
            // (D3DCMPFUNC, D3DBLEND, D3DTEXTUREOP, D3DTA_*, D3DTADDRESS).
            bool zTest = false;
            bool zWrite = false;
            uint32_t zFunc = 0;
            bool alphaTest = false;
            uint32_t alphaFunc = 0;
            float alphaRef = 0; // 0 to 1
            bool blend = false;
            uint32_t srcBlend = 0;
            uint32_t destBlend = 0;
            bool colorKey = false;
            bool linear = false; // bilinear filtering, magnified
            uint32_t addressU = 0;
            uint32_t addressV = 0;
            uint32_t colorOp = 0;
            uint32_t colorArg1 = 0;
            uint32_t colorArg2 = 0;
            uint32_t alphaOp = 0;
            uint32_t alphaArg1 = 0;
            uint32_t alphaArg2 = 0;
            bool fog = false;
            uint32_t fogColor = 0; // 0xAARRGGBB
            uint32_t fogTable = 0; // D3DFOGMODE: 0, vertex fog (the specular colour's alpha)
            bool specular = false;
            uint32_t cull = 0; // D3DCULL; the vertices are already culled by it
        };
        std::vector<Vertex> vertices;
        std::vector<Step> steps;
        // SceneCapture::kAlso: the target as drawn in software at EndScene
        // (0xAARRGGBB, the target's size), for comparing.
        std::vector<uint32_t> software;
        int width = 0; // the target's
        int height = 0;
        // The display's gamma ramp when it was shown (red, green and blue,
        // 256 each, 0 to 65535); empty for none.
        std::vector<uint16_t> gamma;
    };

    /**
     * What's on the screen: the primary surface as of the last flip or
     * blit onto it, as 0xAARRGGBB, `width` × `height`.
     */
    struct Frame {
        int width = 0;
        int height = 0;
        /** Where it is on the screen: a window's client area's corner, windowed; 0, 0 full screen. */
        int x = 0;
        int y = 0;
        std::vector<uint32_t> pixels;
        /**
         * With presentDetail and supersampling, the primary's samples
         * (fine, `scale` times width x height, 0xffrrggbb); else scale
         * is 1 and fine empty.
         */
        int scale = 1;
        std::vector<uint32_t> fine;
        /**
         * With markDrawn, on the GPU: a byte a pixel of `pixels`, 1 where
         * the GPU drew it, 0 where the processor did (a locked surface, a
         * copy from one the processor drew); else empty.
         */
        std::vector<uint8_t> drawn;
        /**
         * With presentDetail, the gamma ramp the program set (red's 256,
         * green's, blue's), left for the host to apply; empty where it's
         * the identity, or where the frame has it applied.
         */
        std::vector<uint16_t> gamma;
        /**
         * Whether the frame has a card's look of its own already, for
         * System::setFrameLooked: a primary of 16 bits or fewer, or what a
         * card's own video output showed (showScreen).
         */
        bool looked = false;
        uint64_t number = 0; // counts the frames shown
        // With sceneCapture kInstead: the scene drawn in this frame, to be
        // drawn under `pixels`, whose alpha is then 0 where it shows.
        std::shared_ptr<const Scene> scene;
    };
    /** The frame shown last. */
    const Frame &frame() const;
    // Called each time a new frame is shown.
    std::function<void(const Frame &)> presented;

    /**
     * Shows a picture (0x00rrggbb, rows top first) over the whole screen, as
     * a card with a video output of its own does: DirectDraw's surfaces and
     * gamma ramp have no part in it.
     */
    void showScreen(const uint32_t *pixels, int width, int height);

    /**
     * The texture and Z buffer formats offered: every one there is here, or
     * (kPlain) only RGB textures and Z buffers without stencil. A program
     * chooses among them by its own rules, so one checked with the plain
     * ones may draw differently with the rest.
     */
    enum class Formats { kAll, kPlain } formats = Formats::kAll;

    /** A display mode offered: its size, and bits per pixel. */
    using Mode = DisplayMode;
    // The display modes DirectDraw and Direct3D 8 offer (EnumDisplaySettings
    // has the process's own, Win32Process::displayModes); the desktop's
    // comes from the process.
    std::vector<Mode> modes = {{640, 480, 16}, {800, 600, 16}, {1024, 768, 16},
                               {640, 480, 32}, {800, 600, 32}, {1024, 768, 32}};
    /**
     * Vertex blending (skinning) in Direct3D 7's and 8's fixed function:
     * the devices say they blend up to four world matrices (and Direct3D 8
     * 256 by index), and VERTEXBLEND blends each vertex between them by its
     * weights. Off, they say they don't, and VERTEXBLEND changes nothing:
     * a program reading the caps may choose another way to draw, so the
     * programs tested without it keep their records.
     */
    bool vertexBlending = false;
    /**
     * Direct3D 8's user clip planes: its device says it has six
     * (MaxUserClipPlanes), and the bits of CLIPPLANEENABLE clip what's drawn
     * by the planes SetClipPlane gives. Off, it says it has none, and the
     * planes are kept and clip nothing: a program reading the caps may draw
     * another way, so the programs tested without it keep their records.
     * Direct3D 7's planes clip either way.
     */
    bool userClipPlanes = false;
    /**
     * Whether Direct3D 1 and 2 list the Ramp device, lit in one colour's
     * shades (it's made when asked for either way).
     */
    bool rampDevice = false;
    /**
     * Offers what a game of 8-bit colour looks for: the display modes of 8
     * bits, before the others, and the Ramp device. Not to every game, as one
     * with a choice may take them.
     */
    void offerPalettized();
    /**
     * Lists `board`, a Voodoo Graphics or Voodoo2, as DirectDraw's second
     * device, past the primary display, as 3dfx's DirectX driver for them
     * did: a DirectDraw made by its GUID describes that card
     * (voodooDeviceCard) and its 16-bit modes, and its Direct3D draws are
     * drawn by the board's own pixel pipeline, as far as it can draw them
     * (docs/common/x86/directx.md#a-voodoo-as-the-second-device). Not
     * listed unless this is called.
     */
    void offerVoodoo(const glide::Board &board);
    // Video memory reported (bytes): what's free is this less the surfaces
    // made in it.
    uint32_t videoMemory = 32u << 20;
    /**
     * The card DirectDraw and Direct3D describe: its name and PCI ids, its
     * memory, texture limits and formats, whether it draws only in 16 bits
     * or transforms vertices itself, and what they then refuse
     * (docs/common/x86/directx.md#the-card). Their software devices are
     * Microsoft's either way. Null for the generic card, whose answers the
     * tests record.
     */
    const GraphicsCard *card = nullptr;
    /**
     * With a card whose video output filters (GraphicsCard::videoFilter), a
     * 16-bit primary shown through that filter, as 3dfx's boards scanned it
     * out (glide::videoFilter): the dither taken back out where `dither`
     * drew it, then each pixel averaged with its neighbours short of an
     * edge. Off as Reluva has always shown the frame; the player's say
     * (docs/common/x86/directx.md#the-cards-video-filter).
     */
    bool videoFilter = false;
    /**
     * Describes `with` from now on, and its video memory; null keeps the
     * generic card and videoMemory. `filter` is videoFilter.
     */
    void useCard(const GraphicsCard *with, bool filter = false) {
        card = with;
        videoFilter = filter;
        if (with)
            videoMemory = with->videoMemoryMb << 20;
    }
    /**
     * How a draw's triangles are drawn: on this thread (kOne), or by rows on
     * as many threads as there are processors, each at its own pace (kAuto
     * and kAlways, which do the same); what's drawn is the same either way.
     * Or on the GPU, by the same rules (kGpu, dx::GpuRaster), what's drawn
     * the same but for a little rounding; where there's no GPU, it becomes
     * kAuto when the first draw finds out, and says so in the process's
     * output.
     */
    enum class DrawThreads { kOne, kAuto, kAlways, kGpu } drawThreads = DrawThreads::kAuto;
    /** The pixels' bytes kGpu has moved between the surfaces' memory and its copies on the GPU. */
    struct GpuTraffic {
        uint64_t sent = 0;    // to the GPU
        uint64_t brought = 0; // back from it
    };
    /** So far; none before the first draw on the GPU. */
    GpuTraffic gpuTraffic() const;
    /**
     * With kGpu, each pixel drawn as this many samples each way (1 to 4),
     * their mean what the program reads and what's shown, so edges are
     * smoothed (supersampling). 1 draws the pixels themselves. A large
     * surface takes fewer (dx::GpuRaster::kMostSamples).
     */
    int supersampling = 1;
    /**
     * Whether frames carry the primary's samples (Frame::fine) and leave
     * the gamma ramp to the host (Frame::gamma), for a host that shows a
     * picture finer than the game's and applies the ramp on the GPU.
     */
    bool presentDetail = false;
    /**
     * Whether frames say which pixels the GPU drew (Frame::drawn), so a
     * host can smooth the 3D's edges and leave the processor's 2D sharp.
     * With kGpu only; it keeps the GPU's pixels with each copy of them.
     */
    bool markDrawn = false;
    /**
     * A game's own anti-aliasing requests, answered with supersampling on
     * the GPU (kGpu): 0 refuses them, as a card without it did; 2 to 4,
     * the most samples each way given. Direct3D 5 to 7's full-scene
     * anti-aliasing (D3DRENDERSTATE_ANTIALIAS) gets this many; Direct3D
     * 8's multisample types up to its square are offered, each given the
     * fewest each way that make its count. Drawn on the processor, a
     * request is taken and nothing is smoothed.
     */
    int antialiasing = 0;
    /**
     * Whether a game's D3DRENDERSTATE_DITHERENABLE dithers what Direct3D
     * draws into a 16-bit target, by a 4x4 ordered pattern, on the
     * processor and the GPU alike, as cards of the time did. Off, every
     * channel is rounded to the nearest, whatever the game asks.
     */
    bool dither = false;
    /**
     * The player's say over mipmapped textures (the Graphics page's
     * Texture Filtering and Texture Detail), for Direct3D and OpenGL
     * alike; at its defaults, each is drawn as the game asks.
     */
    struct TextureDetail {
        float lodBias = 0;      ///< added to a mipmapped texture's level: below 0 sharper, above softer
        bool trilinear = false; ///< smoothed textures blended between their two nearest levels
        bool operator==(const TextureDetail &) const = default;
    };
    /** Kept by each draw as it's made (dx::Draw::detail). */
    TextureDetail textureDetail;
    // Frames shown a flip late: at a flip the frame before is shown, its
    // drawing finished by then, and this one's drawing goes on while the
    // program works out the next. The program needn't wait for the drawing
    // unless it reads what's drawn. Off, a flip waits for its frame's
    // drawing and shows it at once, which tests and frame counts need.
    bool presentLate = false;
    /**
     * Direct3D's triangles drawn into the display's flipping chain drawn
     * here (kNone); kept for the engine (Frame::scene) instead (kInstead),
     * the buffer filled with a colour of its own where the scene is drawn,
     * so the 2D drawn after it is on top (Frame::pixels's alpha); or kept
     * and drawn (kAlso), with each scene the picture drawn
     * (Scene::software), for comparing. Draws into other surfaces are
     * drawn here whatever this says.
     */
    enum class SceneCapture { kNone, kInstead, kAlso } sceneCapture = SceneCapture::kNone;

    struct State;
    /** What its objects share, for the stand-ins built on it (Retained Mode's). */
    State &state() { return *_s; }

private:
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
