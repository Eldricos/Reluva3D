// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What the player holds a program's Glide to (docs/common/graphics/glide.md,
// The player's overrides): the board options and settings they come in,
// the state they hold whatever the program asks, the gamma a frame is shown
// with; and the renderer a pipeline makes at its first open (drawAs), on
// the GPU where there is one (where there's none, the processor's drawing
// is checked in its place).

#include "backends/graphics/sdl3/sdl_compute.h"
#include "emulation/x86/glide/voodoo.h"
#include "graphics/glide/glide2.h"
#include "graphics/glide/glide3.h"
#include "graphics/glide/gpu_renderer.h"
#include "graphics/glide/pipeline.h"
#include "graphics/glide/pixel.h"
#include "graphics/gpu_compute.h"
#include "common/settings.h"
#include "tests/support/test.h"

#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace reluva::glide;

void testOptions() {
    Board b;
    CHECK(boardByName("voodoo2,sli=on", b) && b.sli);
    CHECK(boardByName("voodoo2,sli=off", b) && !b.sli);
    CHECK(!boardByName("rush,sli=on", b)); // its configuration has no SLI flag
    CHECK(boardByName("voodoo3,texfilter=point,lodbias=-0.5,dither=off,gamma=1.3", b) &&
          b.overrides.textureFilter == kFilterPoint && b.overrides.lodBias == -0.5f &&
          b.overrides.dither == kDitherDisable && b.overrides.gamma == 1.3f);
    CHECK(boardByName("voodoo3,texfilter=bilinear,dither=2x2", b) && b.overrides.textureFilter == kFilterBilinear &&
          b.overrides.dither == kDither2x2);
    CHECK(boardByName("voodoo3,texfilter=game,dither=game,gamma=game", b) && b.overrides.textureFilter == -1 &&
          b.overrides.dither == -1 && b.overrides.gamma == 0);
    CHECK(boardByName("voodoo2", b) && b.overrides.textureFilter == -1 && b.overrides.lodBias == 0 &&
          b.overrides.dither == -1 && b.overrides.gamma == 0 && !b.sli);
    for (const char *bad : {"voodoo2,texfilter=smooth", "voodoo2,lodbias=8", "voodoo2,lodbias=-8.5",
                            "voodoo2,lodbias=1x", "voodoo2,lodbias=", "voodoo2,dither=1", "voodoo2,gamma=0",
                            "voodoo2,gamma=21", "voodoo2,gamma=nan", "voodoo2,sli=1", "voodoo2,", "voodoo2,gamma"})
        CHECK(!boardByName(bad, b));

    // Over a board the host chose: the options before the one refused are
    // taken, and the refused one is named.
    Board own = voodoo2Board();
    CHECK(boardOptions("", own) && boardOptions("filter=on,dither=4x4", own) && own.videoFilter == VideoFilter::kOn &&
          own.overrides.dither == kDither4x4 && own.generation == Generation::kVoodoo2);
    std::string refused;
    CHECK(!boardOptions("gamma=1.3,dither=8x8,texfilter=point", own, nullptr, &refused) && refused == "dither=8x8" &&
          own.overrides.gamma == 1.3f && own.overrides.textureFilter == -1);
    Board rush = voodooRushBoard();
    CHECK(!boardOptions("desktop=640x480x4", rush, nullptr, &refused) && refused == "desktop=640x480x4");

    // From the settings as the launcher keeps them: those set, in turn.
    namespace keys = reluva::settings;
    const std::map<std::string, std::string> settings = {{keys::kGlideTextureFilter, "point"},
                                                         {keys::kGlideGamma, "1.7"},
                                                         {keys::kGlideDither, ""},
                                                         {keys::kGlideVideoFilter, "game"},
                                                         {"renderer", "glide"}};
    CHECK(playerOptions(settings) == "filter=game,texfilter=point,gamma=1.7");
    CHECK(playerOptions({}).empty());
    Board fromSettings = voodoo2Board();
    CHECK(boardOptions(playerOptions(settings), fromSettings) && fromSettings.videoFilter == VideoFilter::kGame &&
          fromSettings.overrides.textureFilter == kFilterPoint && fromSettings.overrides.gamma == 1.7f);
}

void testHeld() {
    Board b = voodoo2Board();
    b.overrides.textureFilter = kFilterBilinear;
    b.overrides.lodBias = -0.5f;
    b.overrides.dither = kDitherDisable;
    Glide2 g(b);
    CHECK(g.sstWinOpen(0, 7, 0, kColorArgb, 0, 2, 1));
    const State &s = g.pipeline().state();
    // From the open, and whatever the program asks after it.
    CHECK(s.dither == kDitherDisable && s.tmus[0].minFilter == kFilterBilinear &&
          s.tmus[1].magFilter == kFilterBilinear && s.tmus[0].lodBias == -0.5f);
    g.ditherMode(kDither4x4);
    g.texFilterMode(0, kFilterPoint, kFilterPoint);
    g.texLodBiasValue(0, 1.0f);
    CHECK(s.dither == kDitherDisable && s.tmus[0].minFilter == kFilterBilinear &&
          s.tmus[0].magFilter == kFilterBilinear && s.tmus[0].lodBias == 0.5f);
    // Added before the board's range and quarters.
    g.texLodBiasValue(0, -8);
    CHECK(s.tmus[0].lodBias == -8);
    g.texLodBiasValue(0, 0.3f);
    CHECK(s.tmus[0].lodBias == -0.25f);
    // A mipmap made current through the texture manager is held too.
    const uint32_t id = g.guTexAllocateMemory(0, kLevelsBoth, 64, 64, kTexRgb565, kMipmapDisable, 2, 2, 3, kClampWrap,
                                              kClampWrap, kFilterPoint, kFilterPoint, 2.0f, false);
    g.guTexSource(id);
    CHECK(s.tmus[0].minFilter == kFilterBilinear && s.tmus[0].lodBias == 1.5f);
    // Again at the next open.
    g.sstWinClose();
    CHECK(g.sstWinOpen(0, 7, 0, kColorArgb, 0, 2, 1) && s.dither == kDitherDisable &&
          s.tmus[0].minFilter == kFilterBilinear && s.tmus[0].lodBias == -0.5f);

    // Glide 3 opens through the same core.
    Glide3 g3(b);
    CHECK(g3.sstWinOpen(0, 7, 0, kColorArgb, 0, 2, 1));
    CHECK(g3.core().pipeline().state().dither == kDitherDisable &&
          g3.core().pipeline().state().tmus[0].minFilter == kFilterBilinear);

    // Without them, as the program asks.
    Glide2 plain;
    CHECK(plain.sstWinOpen(0, 7, 0, kColorArgb, 0, 2, 1));
    const State &p = plain.pipeline().state();
    CHECK(p.dither == kDither4x4 && p.tmus[0].minFilter == kFilterPoint && p.tmus[0].lodBias == 0);
    plain.texFilterMode(0, kFilterBilinear, kFilterPoint);
    plain.texLodBiasValue(0, 1.0f);
    CHECK(p.tmus[0].minFilter == kFilterBilinear && p.tmus[0].magFilter == kFilterPoint && p.tmus[0].lodBias == 1.0f);
}

// A grey's red channel as the monitor shows it.
int shownGrey(Board b, float programGamma, bool loadsTable) {
    Glide2 g(b);
    CHECK(g.sstWinOpen(0, 7, 0, kColorArgb, 0, 2, 1));
    g.ditherMode(kDitherDisable);
    g.gammaCorrectionValue(programGamma);
    if (loadsTable) {
        const std::vector<uint32_t> zero(32, 0);
        g.pipeline().loadGammaTable(32, zero.data(), zero.data(), zero.data());
    }
    g.bufferClear(0xff808080u, 0, 0);
    g.bufferSwap(0);
    reluva::Surface out;
    g.pipeline().present(out);
    return out.row(0)[0];
}

void testGamma() {
    Board held = voodoo2Board();
    held.overrides.gamma = 2.0f;
    const int asIs = shownGrey(voodoo2Board(), 1.0f, false);
    const int brighter = shownGrey(voodoo2Board(), 2.0f, false);
    CHECK(brighter > asIs);
    // The player's in place of the program's value, and of its table.
    CHECK(shownGrey(held, 1.0f, false) == brighter);
    CHECK(shownGrey(voodoo2Board(), 1.0f, true) == 0);
    CHECK(shownGrey(held, 1.0f, true) == brighter);
    // On a board without a gamma table too: it's the player's, not the board's.
    Board rush = voodooRushBoard();
    rush.overrides.gamma = 2.0f;
    CHECK(shownGrey(rush, 1.0f, false) == brighter);
}

void testFirstOpen() {
    Pipeline p(voodoo2Board());
    int made = 0;
    p.makeRenderer = [&made] {
        ++made;
        return makeSoftwareRenderer();
    };
    CHECK(!p.open(4096, 4096, 2, 1) && made == 0); // past the board: not opened
    CHECK(p.open(640, 480, 2, 1) && made == 1 && !p.makeRenderer);
    p.close();
    CHECK(p.open(640, 480, 2, 1) && made == 1);
    // None made keeps the software renderer, which draws.
    Glide2 q;
    q.pipeline().makeRenderer = [] { return std::unique_ptr<Renderer>(); };
    CHECK(q.sstWinOpen(0, 7, 0, kColorArgb, 0, 2, 1) && !q.pipeline().makeRenderer);
    q.ditherMode(kDitherDisable);
    q.bufferClear(0xff00ff00u, 0, 0);
    q.bufferSwap(0);
    reluva::Surface out;
    q.pipeline().present(out);
    CHECK(out.row(5)[5 * 4] == 0 && out.row(5)[5 * 4 + 1] == 255 && out.row(5)[5 * 4 + 2] == 0);

    // The processor: nothing to make. The GPU: made at the open, which says
    // what draws, a GPU or the processor where there's none.
    std::vector<std::string> said;
    auto say = [&said](const std::string &drawnBy) { said.push_back(drawnBy); };
    Pipeline r;
    drawAs(r, Drawing::kProcessor, say);
    CHECK(!r.makeRenderer);
    drawAs(r, Drawing::kGpu, say);
    CHECK(said.empty() && r.makeRenderer);
    CHECK(r.open(640, 480, 2, 1) && said.size() == 1);
    CHECK(said[0].starts_with("GPU (") || said[0].starts_with("software (no GPU: "));
}

Glide2Vertex corner(float x, float y, float s, float t) {
    Glide2Vertex v;
    v.x = x;
    v.y = y;
    v.r = v.g = v.b = v.a = 255;
    v.oow = 1;
    for (auto &m : v.tmuvtx) {
        m.sow = s;
        m.tow = t;
        m.oow = 1;
    }
    return v;
}

// A square textured bilinearly with a checker downloaded before the board
// opens, shown at a swap: the front buffer.
std::vector<uint16_t> texturedFrame(Drawing drawing, std::string &said, int &comparisons) {
    Glide2 g(voodoo2Board());
    drawAs(
        g.pipeline(), drawing, [&said](const std::string &drawnBy) { said = drawnBy; },
        [&comparisons](const FrameComparison &) { ++comparisons; });
    std::vector<uint16_t> texels(64 * 64);
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x)
            texels[size_t(y * 64 + x)] = uint16_t(((x / 8 + y / 8) & 1) ? 0xf800 : 0x07e0 | (x / 2));
    const Glide2TexInfo info{2, 2, 3, kTexRgb565}; // GR_LOD_64 alone
    g.texDownloadMipMap(0, 0, kLevelsBoth, info, reinterpret_cast<const uint8_t *>(texels.data()));
    CHECK(g.sstWinOpen(0, 7, 0, kColorArgb, 0, 2, 1));
    g.bufferClear(0xff203040u, 0, 0xffff);
    g.texSource(0, 0, kLevelsBoth, info);
    g.texFilterMode(0, kFilterBilinear, kFilterBilinear);
    g.colorCombine(kFuncScaleOther, kFactorLocal, kLocalIterated, kOtherTexture, false);
    g.drawTriangle(corner(20, 20, 0, 0), corner(300, 20, 256, 0), corner(300, 300, 256, 256));
    g.drawTriangle(corner(20, 20, 0, 0), corner(300, 300, 256, 256), corner(20, 300, 0, 256));
    g.bufferSwap(0);
    g.pipeline().sync();
    const uint16_t *front = g.pipeline().buffer(kBufferFront);
    return {front, front + 640 * 480};
}

void testOnGpu() {
    std::string said;
    int comparisons = 0;
    const std::vector<uint16_t> reference = texturedFrame(Drawing::kProcessor, said, comparisons);
    CHECK(said.empty() && comparisons == 0);
    // The texture is there: both of its colours (s 0-256 spans its 64
    // texels, so a cell of 8 is 35 pixels wide), and the clear colour beside it.
    const Rgba green = from565(reference[size_t(25 * 640 + 25)]);
    const Rgba red = from565(reference[size_t(25 * 640 + 70)]);
    CHECK(green.g > 200 && green.r < 50 && red.r > 200 && red.g < 50);
    CHECK(reference[size_t(10 * 640 + 10)] == reference[size_t(400 * 640 + 400)]);
    reluva::gfx::setComputeFactory(reluva::makeSdlCompute);
    for (const Drawing drawing : {Drawing::kGpu, Drawing::kCompared}) {
        said.clear();
        comparisons = 0;
        const std::vector<uint16_t> frame = texturedFrame(drawing, said, comparisons);
        const bool onGpu = said.starts_with("GPU (");
        CHECK(onGpu || said.starts_with("software (no GPU: "));
        CHECK(said.ends_with(", compared with the software reference") == (onGpu && drawing == Drawing::kCompared));
        CHECK(comparisons == (onGpu && drawing == Drawing::kCompared ? 1 : 0));
        int differing = 0;
        for (size_t i = 0; i < frame.size(); ++i)
            differing += frame[i] != reference[i];
        if (onGpu)
            std::printf("glide_player: %s: %d pixels differ from the processor's\n", said.c_str(), differing);
        // The GPU's few pixels of its own, as common.unit.glide_gpu allows a front buffer.
        CHECK(differing < (onGpu ? 640 * 480 / 1000 : 1));
    }
    reluva::gfx::setComputeFactory(nullptr);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.glide_player",
                                        {
                                            {"options", [](const std::filesystem::path &) { testOptions(); }},
                                            {"held", [](const std::filesystem::path &) { testHeld(); }},
                                            {"gamma", [](const std::filesystem::path &) { testGamma(); }},
                                            {"first open", [](const std::filesystem::path &) { testFirstOpen(); }},
                                            {"on the GPU", [](const std::filesystem::path &) { testOnGpu(); }},
                                        });
